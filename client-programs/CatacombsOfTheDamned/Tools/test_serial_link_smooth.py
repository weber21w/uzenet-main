#!/usr/bin/env python3
"""Build two host copies of SerialLink.c and exercise handshake/gameplay."""
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "SerialLink.c"
GAME = ROOT / "Game.c"
HARNESS = ROOT / "Tools" / "serial_link_host_regression.c"

PUBLIC = [
    "SerialLink_Init", "SerialLink_Stop", "SerialLink_Reset", "SerialLink_ResetSync", "SerialLink_BeginSync",
    "SerialLink_BeginGameplay",
    "SerialLink_AutoConnect", "SerialLink_Advertise", "SerialLink_Sync",
    "SerialLink_ExchangeSeed", "SerialLink_ExchangeInputs",
    "SerialLink_GetApproxPingFrames", "SerialLink_QueueChatPacket",
]
UART = [
    "InitUartRxBuffer", "InitUartTxBuffer", "UartUnreadCount",
    "IsUartRxBufferEmpty", "IsUartTxBufferEmpty", "IsUartTxBufferFull",
    "UartSendChar", "UartReadChar",
]
REGS = ["DDRD", "PORTD", "UBRR0H", "UBRR0L", "UCSR0A", "UCSR0B", "UCSR0C",
        "Network_workspace"]
HOST_CALLBACKS = [
    "LinkChat_TakeOutgoingByte", "LinkChat_ReceiveByte",
]


def write_stubs(path: Path) -> None:
    (path / "avr").mkdir(parents=True)
    (path / "avr" / "io.h").write_text(
        "#ifndef AVR_IO_H\n#define AVR_IO_H\n"
        "#include <stdint.h>\n#define _BV(x) (1U << (x))\n"
        "enum { PD3=3, RXEN0=4, TXEN0=3, UCSZ01=2, UCSZ00=1 };\n"
        "extern uint8_t DDRD, PORTD, UBRR0H, UBRR0L, UCSR0A, UCSR0B, UCSR0C;\n"
        "#endif\n"
    )
    (path / "avr" / "pgmspace.h").write_text(
        "#ifndef AVR_PGMSPACE_H\n#define AVR_PGMSPACE_H\n"
        "#define PROGMEM\n#define PSTR(s) (s)\n"
        "#define pgm_read_byte(p) (*(const unsigned char *)(p))\n"
        "#define pgm_read_word(p) (*(const unsigned short *)(p))\n"
        "#endif\n"
    )
    (path / "uzebox.h").write_text(
        "#ifndef UZEBOX_H\n#define UZEBOX_H\n#include <stdint.h>\n"
        "typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;\n"
        "struct PatchStruct { uint8_t dummy; };\n"
        "#endif\n"
    )
    (path / "keyboard.h").write_text("#ifndef KEYBOARD_H\n#define KEYBOARD_H\n#endif\n")


def compile_copy(build: Path, stubs: Path, prefix: str, with_chat: bool = True) -> Path:
    output = build / f"serial_{prefix}.o"
    renames = []
    for symbol in PUBLIC + UART + REGS + HOST_CALLBACKS:
        renames.append(f"-D{symbol}={prefix}_{symbol}")
    cmd = [
        "gcc", "-std=gnu99", "-O2", "-Wall", "-Wextra", "-Werror",
        "-DF_CPU=28636360UL", "-DNETWORK_WORKSPACE_DEFINE", f"-DWITH_LINK_CHAT={1 if with_chat else 0}",
        "-DUART_RX_BUFFER_SIZE=64",
        f"-I{stubs}", f"-I{ROOT}", *renames,
        "-c", str(SOURCE), "-o", str(output),
    ]
    subprocess.run(cmd, check=True)
    return output


def audit_source() -> None:
    source = SOURCE.read_text()
    game = GAME.read_text()
    menu = (ROOT / "Menu.c").read_text()
    required = [
        "#define SERIAL_LINK_SYNC_PACKET 0x5e",
        "SerialLink_ReadControlPacket",
        "SerialLink_BeginSync",
        "syncLateSeedAckPending",
        "SerialLink_BeginGameplay",
        "InitUartTxBuffer();",
        "SERIAL_STATUS_INPUT_SEEDED",
        "SerialLink_SendStoredLocalInput(frame, true)",
        "SerialLink_SendOldestUnsent",
        "SerialLink_ResyncGameplayPacket",
        "#define SERIAL_TX_PACKET_MAX 8",
        "#define SERIAL_INPUT_DELAY_FRAMES 1",
        "#define SERIAL_INPUT_FUTURE_WINDOW (SERIAL_INPUT_RING_SIZE + SERIAL_INPUT_DELAY_FRAMES)",
        "SERIAL_STATUS_REMOTE_ACK_VALID",
        "repairFrame = (uint16_t)(lastRemoteAcceptedLocalFrame + 1U)",
        "SerialLink_SendStoredLocalInput(repairFrame, true)",
        "SerialLink_RecordRemoteAck(ackFrame, currentFrame)",
        "SerialLink_RemoteFrameIsInWindow(frame, currentFrame)",
        "if(gameplayReadyFlags & SERIAL_GAMEPLAY_READY_ACTIVE)",
        "#if WITH_LINK_CHAT",
    ]
    for marker in required:
        assert marker in source, marker
    forbidden = [
        "SERIAL_INPUT_SEND_BUDGET",
        "resendScanIndex",
        "SERIAL_STATUS_DELAY_INCREASE_PENDING",
        "SERIAL_STATUS_DELAY_DECREASE_PENDING",
        "SerialLink_FrameAtOrAfter",
        "#define SERIAL_LINK_SYNC 0x00",
        "SERIAL_INPUT_RETRY_FRAMES",
        "Send each frame once as a lead and once when it becomes current",
    ]
    for marker in forbidden:
        assert marker not in source, marker

    begin_gameplay = source[source.index("void SerialLink_BeginGameplay(uint16_t readyToken)"):
                            source.index("void SerialLink_BeginSync(void)")]
    assert "InitUartRxBuffer();" not in begin_gameplay
    assert "InitUartTxBuffer();" in begin_gameplay

    makefile = (ROOT / "default" / "Makefile").read_text()
    assert "-DUART_RX_BUFFER_SIZE=64" in makefile
    assert "-DUART_RX_BUFFER_SIZE=32" not in makefile

    ack_process = source.index("SerialLink_RecordRemoteAck(ackFrame, currentFrame)")
    frame_window = source.index("SerialLink_RemoteFrameIsInWindow(frame, currentFrame)", ack_process)
    assert ack_process < frame_window

    assert "SerialLink_BeginSync();" in game
    assert "SerialLink_BeginGameplay(readyToken);" in game
    assert "SerialLink_Advertise(Game_localNetworkToken);" in game
    assert "GameState stateBeforeTick = Game_state;" in game
    assert "stateBeforeTick == GAME_STATE_ENTERING_LEVEL" in game
    assert "Game_state == GAME_STATE_PAUSED" in game
    assert "#define SERIAL_HANDSHAKE_TIMEOUT_FRAMES 240" in game
    assert len(re.findall(r"Game_linkLostFrames < SERIAL_HANDSHAKE_TIMEOUT_FRAMES", game)) == 2
    assert "Game_LinkLost();" in game

    connect = game.split("static bool Game_TickSerialConnect(void){", 1)[1].split(
        "static uint8_t Game_TickMapControls", 1
    )[0]
    assert "pressed & INPUT_A" in connect
    assert "Game_QuitRun(input);" in connect
    assert 'PSTR("A: CANCEL")' in menu


def main() -> None:
    audit_source()
    with tempfile.TemporaryDirectory(prefix="catacombs_serial_host_") as temp:
        build = Path(temp)
        stubs = build / "stubs"
        write_stubs(stubs)
        obj_a = compile_copy(build, stubs, "A")
        obj_b = compile_copy(build, stubs, "B")
        subprocess.run([
            "gcc", "-std=gnu99", "-fsyntax-only",
            "-Wno-implicit-function-declaration",
            "-DF_CPU=28636360UL", "-DWITH_ATTRACT_DEMOS=0",
            "-DWITH_LINK_CHAT=1",
            "-DUART_RX_BUFFER_SIZE=64",
            f"-I{stubs}", f"-I{ROOT}", str(GAME),
        ], check=True)
        exe = build / "serial_link_host_regression"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-Wall", "-Wextra", "-Werror",
            str(HARNESS), str(obj_a), str(obj_b), "-o", str(exe)
        ], check=True)
        subprocess.run([str(exe)], check=True)
    print("serial link source audit OK")


if __name__ == "__main__":
    main()
