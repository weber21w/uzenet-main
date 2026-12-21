#!/usr/bin/env python3
"""Audit floor progression and the floor-ten boss without AVR dependencies."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def enemy_type(floor: int, roll: int) -> str:
    if roll < 136 - floor * 8:
        return "skeleton"
    if roll < 204 - floor * 12:
        return "spider"
    if roll < 248 - floor * 8:
        return "bat"
    return "mage"


def main() -> None:
    enemy = (ROOT / "Enemy.c").read_text()
    game = (ROOT / "Game.c").read_text()
    generator = (ROOT / "MapGenerator.c").read_text()

    assert "(uint8_t)(8 + Game_floor)" in generator
    assert "EnemyManager_SelectType()" in enemy
    assert "enemy->hp = EnemyArchetype_GetHP" in enemy
    assert "((Game_floor - 1) << 1)" in enemy
    assert "((Game_floor - 1) >> 2)" in enemy

    floor1 = [enemy_type(1, roll) for roll in range(256)]
    floor10 = [enemy_type(10, roll) for roll in range(256)]
    assert floor1.count("mage") == 16
    assert floor10.count("mage") == 88
    assert floor1.count("skeleton") == 128
    assert floor10.count("skeleton") == 56

    assert "ENEMY_FLAGS_BOSS 0x80" in enemy
    assert "boss->hp = 220;" in enemy
    assert "EnemyManager_SpawnBoss();" in game
    assert "Game_floor == 10 && EnemyManager_HasBoss()" in game
    assert 'PSTR("Defeat the Lich Lord!")' in game
    print("floor progression and boss audit OK")


if __name__ == "__main__":
    main()
