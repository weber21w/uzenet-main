#!/usr/bin/env python3
"""Audit the fixed-point turn path and its link transport."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def integrate(angle: int, fraction: int, angular_velocity: int, mouse_turn: int):
    fine = ((angle << 2) | fraction)
    fine = (fine + angular_velocity * 2 + mouse_turn) & 0xFFFF
    return (fine >> 2) & 0xFF, fine & 3


def main() -> None:
    player = (ROOT / "Player.c").read_text()
    player_h = (ROOT / "Player.h").read_text()
    serial = (ROOT / "SerialLink.c").read_text()
    game = (ROOT / "Game.c").read_text()

    assert "uint8_t angleFraction;" in player_h
    assert "((int16_t)player->angularVelocity << 1) + mouseTurn" in player
    assert "packet[4] = (uint8_t)mouseTurn;" in serial
    assert "#define SERIAL_TX_PACKET_MAX 8" in serial
    assert "rawLocalInput = Input_ReadLocalGameplay(&joy, &rawLocalTurn);" in game

    angle = fraction = 0
    for _ in range(4):
        angle, fraction = integrate(angle, fraction, 0, 1)
    assert (angle, fraction) == (1, 0)

    angle, fraction = integrate(0, 0, 0, 32)
    assert (angle, fraction) == (8, 0)
    angle, fraction = integrate(0, 0, 0, -1)
    assert (angle, fraction) == (255, 3)
    print("4x turn precision and signed link transport OK")


if __name__ == "__main__":
    main()
