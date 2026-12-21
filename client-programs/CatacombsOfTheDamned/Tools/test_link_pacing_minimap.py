#!/usr/bin/env python3
"""Source regression checks for linked mid-frame retry and remote map marker."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def main() -> None:
    game = (ROOT / "Game.c").read_text()
    minimap = (ROOT / "Map.c").read_text()
    serial = (ROOT / "SerialLink.c").read_text()
    makefile = (ROOT / "default" / "Makefile").read_text()

    first_tick = game.index("tickComplete = Game_Tick();")
    mid_wait = game.index("Game_WaitForVsyncCounter(GetVsyncCounter() + 1U);", first_tick)
    retry_tick = game.index("tickComplete = Game_Tick();", first_tick + 1)
    assert first_tick < mid_wait < retry_tick
    assert "GetVsyncCounter() == 0" in game
    exchange = game.index("SerialLink_ExchangeInputs(Game_globalTickFrame")
    assert exchange < game.index("ProjectileManager_Update()")
    assert exchange < game.index("EnemyManager_Update()")
    assert exchange < game.index("Player_Tick(player, input,")

    assert "Game_IsMultiplayer() && (Game_globalTickFrame & 8)" in minimap
    assert "Player *remotePlayer = Game_GetRemotePlayer();" in minimap
    assert "Map_DrawPlayerArrow(remoteScreenX, remoteScreenY, remotePlayer->angle)" in minimap
    assert minimap.index("Map_DrawPlayerArrow(remoteScreenX, remoteScreenY") < minimap.index(
        "Map_DrawPlayerArrow(playerScreenX, playerScreenY"
    )

    assert "#ifndef SERIAL_INPUT_DELAY_FRAMES" in serial
    assert "#define SERIAL_INPUT_DELAY_FRAMES 1" in serial
    assert "SERIAL_INPUT_DELAY_FRAMES ?= 1" in makefile
    assert "-DSERIAL_INPUT_DELAY_FRAMES=$(SERIAL_INPUT_DELAY_FRAMES)" in makefile
    assert "RENDER_CELL_WINDOW_W ?= 15" in makefile
    assert "RENDER_CELL_WINDOW_H ?= 15" in makefile
    assert "-DRENDER_CELL_WINDOW_W=$(RENDER_CELL_WINDOW_W)" in makefile
    assert "-DRENDER_CELL_WINDOW_H=$(RENDER_CELL_WINDOW_H)" in makefile

    assert "#define SERIAL_TX_PACKET_MAX 8" in serial
    assert "(int8_t)(rxPacket[5] - (uint8_t)currentFrame)" in serial

    print("Linked pacing/minimap source regression passed")


if __name__ == "__main__":
    main()
