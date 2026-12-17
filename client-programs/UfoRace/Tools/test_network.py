#!/usr/bin/env python3
"""Host regressions for UFO Race link cable, UzeNet, and input ordering."""
from pathlib import Path
import subprocess
import tempfile
from gen_network_config import generate

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "Tools"

SERIAL_PUBLIC = [
    "SerialLink_Init", "SerialLink_Stop", "SerialLink_Reset",
    "SerialLink_ResetSync", "SerialLink_BeginSync", "SerialLink_BeginGameplay",
    "SerialLink_AutoConnect", "SerialLink_Advertise", "SerialLink_Sync",
    "SerialLink_ExchangeSeed", "SerialLink_ExchangeInputs",
    "SerialLink_GetApproxPingFrames", "SerialLink_QueueChatPacket",
]
SERIAL_UART = [
    "InitUartRxBuffer", "InitUartTxBuffer", "UartUnreadCount",
    "IsUartRxBufferEmpty", "IsUartTxBufferEmpty", "IsUartTxBufferFull",
    "UartSendChar", "UartReadChar",
]
SERIAL_REGS = [
    "DDRD", "PORTD", "UBRR0H", "UBRR0L", "UCSR0A", "UCSR0B", "UCSR0C",
    "Network_workspace",
]
SERIAL_CALLBACKS = ["LinkChat_TakeOutgoingByte", "LinkChat_ReceiveByte"]


def write_stubs(path: Path) -> None:
    (path / "avr").mkdir(parents=True)
    (path / "avr" / "io.h").write_text(
        "#ifndef AVR_IO_H\n#define AVR_IO_H\n#include <stdint.h>\n"
        "#define _BV(x) (1U<<(x))\n"
        "enum { PA6=6, PA7=7, PD3=3, U2X0=1, RXEN0=4, TXEN0=3, UCSZ01=2, UCSZ00=1 };\n"
        "extern uint8_t DDRA,PORTA,DDRD,PORTD,UBRR0H,UBRR0L,UCSR0A,UCSR0B,UCSR0C;\n"
        "#endif\n"
    )
    (path / "avr" / "pgmspace.h").write_text(
        "#ifndef AVR_PGM_H\n#define AVR_PGM_H\n"
        "#define PROGMEM\n#define PSTR(s) (s)\n"
        "#define pgm_read_byte(p) (*(const unsigned char *)(p))\n"
        "#define pgm_read_word(p) (*(const unsigned short *)(p))\n"
        "#define memcpy_P(d,s,n) memcpy(d,s,n)\n"
        "#endif\n"
    )
    (path / "uzebox.h").write_text(
        "#ifndef UZEBOX_H\n#define UZEBOX_H\n#include <stdint.h>\n#include <stdbool.h>\n"
        "typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; "
        "typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;\n"
        "#define BTN_A 0x0001\n#define BTN_B 0x0002\n#define BTN_START 0x0004\n"
        "#define BTN_LEFT 0x0008\n#define BTN_RIGHT 0x0010\n"
        "#define BTN_UP 0x0020\n#define BTN_DOWN 0x0040\n"
        "#define WHITE 1\n#define BLACK 0\n"
        "struct EepromBlockStruct { uint16_t id; uint8_t data[30]; };\n"
        "typedef struct EepromBlockStruct EepromBlockStruct;\n"
        "void InitUartRxBuffer(void); void InitUartTxBuffer(void);\n"
        "uint8_t UartUnreadCount(void); int8_t UartSendChar(uint8_t); int16_t UartReadChar(void);\n"
        "uint16_t ReadJoypad(uint8_t); void WaitVsync(uint8_t); "
        "uint16_t GetVsyncCounter(void); uint8_t GetVsyncFlag(void);\n"
        "uint16_t GetTrueRandomSeed(void);\n"
        "int8_t EepromReadBlock(uint16_t, struct EepromBlockStruct*); "
        "int8_t EepromWriteBlock(struct EepromBlockStruct*);\n"
        "void ClearVram(void); void ClearDisplayBuffer(void); void Display(void); "
        "void SetPalette(uint8_t,uint8_t);\n"
        "#endif\n"
    )
    (path / "keyboard.h").write_text(
        "#ifndef KEYBOARD_H\n#define KEYBOARD_H\n#endif\n"
    )
    (path / "spiram.h").write_text(
        "#ifndef SPIRAM_H\n#define SPIRAM_H\n#include <stdint.h>\n"
        "void SpiRamReadInto(uint8_t,uint16_t,void*,uint16_t);\n"
        "void SpiRamInit(void);\n"
        "void SpiRamWriteFrom(uint8_t,uint16_t,const void*,uint16_t);\n"
        "#endif\n"
    )


def compile_serial_copy(build: Path, stubs: Path, prefix: str) -> Path:
    output = build / f"serial_{prefix}.o"
    renames = [
        f"-D{symbol}={prefix}_{symbol}"
        for symbol in SERIAL_PUBLIC + SERIAL_UART + SERIAL_REGS + SERIAL_CALLBACKS
    ]
    subprocess.run([
        "gcc", "-std=gnu99", "-O2", "-fno-strict-aliasing", "-Wall", "-Wextra", "-Werror",
        "-DF_CPU=28636360UL", "-DNETWORK_WORKSPACE_DEFINE",
        "-DWITH_LINK_CHAT=1", "-DUART_RX_BUFFER_SIZE=64",
        f"-I{stubs}", f"-I{ROOT}", *renames,
        "-c", str(ROOT / "SerialLink.c"), "-o", str(output),
    ], check=True)
    return output


def main() -> None:
    with tempfile.TemporaryDirectory(prefix="uforace_network_") as temp_name:
        build = Path(temp_name)
        stubs = build / "stubs"
        write_stubs(stubs)
        generate(build)

        serial_a = compile_serial_copy(build, stubs, "A")
        serial_b = compile_serial_copy(build, stubs, "B")
        serial_exe = build / "serial_link_host_regression"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-fno-strict-aliasing", "-Wall", "-Wextra", "-Werror",
            str(TOOLS / "serial_link_host_regression.c"),
            str(serial_a), str(serial_b), "-o", str(serial_exe),
        ], check=True)
        subprocess.run([str(serial_exe)], check=True)

        uzenet_exe = build / "uzenet_host_regression"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-fno-strict-aliasing", "-Wall", "-Wextra", "-Werror",
            "-DWITH_UZENET=1", "-DUART_RX_BUFFER_SIZE=64",
            "-DNETWORK_WORKSPACE_DEFINE", f"-I{stubs}", f"-I{ROOT}", f"-I{build}",
            f"-I{ROOT / 'vendor/uzenet'}",
            str(ROOT / "vendor/uzenet/un_minimal.c"),
            str(ROOT / "vendor/uzenet/un_pad.c"),
            str(ROOT / "vendor/uzenet/un_wire.c"),
            str(ROOT / "UzeNet.c"), str(TOOLS / "uzenet_host_regression.c"),
            "-o", str(uzenet_exe),
        ], check=True)
        subprocess.run([str(uzenet_exe)], check=True)

        game_exe = build / "ufo_game_logic_host"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-Wall", "-Wextra",
            "-Wno-unused-variable", "-Wno-unused-function",
            "-DWITH_UZENET=1", "-DUFORACE_ENABLE_GHOST_FILE=0",
            f"-I{stubs}", f"-I{ROOT}",
            str(TOOLS / "ufo_game_logic_host.c"), "-o", str(game_exe),
        ], check=True)
        subprocess.run([str(game_exe)], check=True)

        series_exe = build / "series_host_regression"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-fno-strict-aliasing", "-Wall", "-Wextra",
            "-Wno-unused-variable", "-Wno-unused-function",
            f"-I{stubs}", f"-I{ROOT}",
            str(TOOLS / "series_host_regression.c"), "-o", str(series_exe),
        ], check=True)
        subprocess.run([str(series_exe)], check=True)

        minimap_exe = build / "minimap_host_regression"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-fno-strict-aliasing", "-Wall", "-Wextra",
            "-Wno-unused-variable", "-Wno-unused-function",
            f"-I{stubs}", f"-I{ROOT}",
            str(TOOLS / "minimap_host_regression.c"), "-o", str(minimap_exe),
        ], check=True)
        subprocess.run([str(minimap_exe)], check=True)

        renderer_exe = build / "renderer_host_regression"
        subprocess.run([
            "gcc", "-std=gnu99", "-O2", "-fno-strict-aliasing", "-Wall", "-Wextra",
            "-Wno-unused-variable", "-Wno-unused-function",
            f"-I{stubs}", f"-I{ROOT}",
            str(TOOLS / "renderer_host_regression.c"), "-o", str(renderer_exe),
        ], check=True)
        subprocess.run([str(renderer_exe)], check=True)


    print("UFO Race network regressions OK")


if __name__ == "__main__":
    main()
