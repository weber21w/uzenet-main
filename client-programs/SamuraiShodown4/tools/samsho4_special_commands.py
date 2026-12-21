"""Slash command candidates for the MVS capture fixture.

Directions use numpad notation relative to a fighter facing right. Each
command is exercised in the arcade before its resulting action is exported.
"""
from dataclasses import dataclass


@dataclass(frozen=True)
class Command:
    name: str
    motion: str
    buttons: str = "ABC"
    setup: str = "ground"
    together: bool = False


COMMANDS = {
    "zankuro": (Command("break_down_slash", "623"), Command("fists_of_the_lawless", "236", "D")),
    "haohmaru": (
        Command("senpu_retsuzan", "236"), Command("kogetsuzan", "623"),
        Command("shippu_kogetsuzan", "623", setup="run"), Command("resshinzan", "421"),
        Command("tenha_fujinzan", "462", "AB", "rage"),
    ),
    "genjuro": (
        Command("kouyokujin", "623"), Command("sanrensatsu", "236"),
        Command("oukazan", "214"), Command("kurenai", "421"),
        Command("shizukujin", "623", "D", "close"), Command("gokouzan", "462", "AB", "rage"),
    ),
    "kazuki": (
        Command("shakunetsukon", "236", "ABCD"),
        Command("daibakusatsu", "623", "ABCD", "close"),
        Command("enmetsu", "421"), Command("saien", "214", "ABCD"),
        Command("bakubou_kaengeki", "462", "AB", "rage"),
    ),
    "jubei": (
        Command("suigetsutou", "236"), Command("nikkakuratou", "623"),
        Command("hassouhappa", "5", "ABC", "rapid"),
        Command("zetsu_suigetsutou", "462", "AB", "rage"),
    ),
    "sogetsu": (
        Command("gekko", "623"), Command("fugetsu", "236", "ABCD"),
        Command("tsukigakure", "214"), Command("shoha_fugetsuzan", "462", "AB", "rage"),
    ),
    "kyoshiro": (
        Command("kaenkyokubu", "421"), Command("kaitenkyokubu", "623"),
        Command("chobijishi", "214"), Command("chikemurikuruwa", "2", "ABC", "air"),
        Command("gamajigoku", "236", "D"), Command("ootsunami", "236"),
        Command("oni_no_mai", "462", "AB", "rage"),
    ),
    "shizumaru": (
        Command("kirisamejin", "236"), Command("baiuensatsujin", "623"),
        Command("samidaregiri", "214"), Command("hisamegaeshi", "236", "D"),
        Command("shin_uryukyorakuzan", "5", "D", "charge"),
        Command("bouukyoufuzan", "462", "AB", "rage"),
    ),
    "charlotte": (
        Command("power_gradation", "623"), Command("splash_fount", "6", "ABC", "rapid"),
        Command("tri_slash", "236"), Command("splash_gradation", "462", "AB", "rage"),
    ),
    "gaira": (
        Command("buchinomeshi", "2", "ABCD", "air"),
        Command("jishingan", "22", "ABCD"), Command("kachiage", "623"),
        Command("midareuchi", "236"), Command("tsukamuzo", "421"),
        Command("kenbu", "462", "AB", "rage"),
    ),
    "ukyo": (
        Command("sasameyuki", "214", "ABCD"), Command("tsubamegaeshi", "41236", "ABC", "air"),
        Command("oborogatana", "236"), Command("tsubamerokuren", "462", "AB", "rage"),
    ),
    "hanzo": (
        Command("bakuenryu", "214"), Command("kagebunshin", "641236", "AB"),
        Command("migawari_tenbu", "5", "AC", "hurt"),
        Command("migawari_chizan", "5", "BD", "hurt"),
        Command("utsusemi_tenbu", "63214", "AC", together=True), Command("utsusemi_chizan", "63214", "BD", together=True),
        Command("reppushuriken", "236", "ABC", "air"),
        Command("mozuotoshi", "623", "ABC", "close"),
        Command("mozuotoshi_hayate", "623", "ABC", "run"),
        Command("mijingakure", "462", "AB", "rage"),
    ),
    "amakusa": (
        Command("oumagatoki", "236", "D"), Command("oumagatoki_ushiro", "214", "D"),
        Command("shireijin", "236"), Command("nyumetsuseyo", "623"),
        Command("tenshohouohjin", "214"), Command("shokidan", "623", "D"),
        Command("kyomeijisatsujin", "462", "AB", "rage"),
    ),
}


def cases_for(fighter):
    for command in COMMANDS[fighter]:
        buttons = [command.buttons] if command.together or command.setup in {"rage", "hurt"} else command.buttons
        for button in buttons:
            for distance in (("near",) if command.setup in {"hurt", "close"} else ("far", "near")):
                yield command, button, distance


def capture_plan(fighter):
    return ",".join(f"{command.motion}:{button}:{distance}:{command.setup}"
                    for command, button, distance in cases_for(fighter))

# ROM-confirmed primary-actor attacks. The other entries above are capture
# candidates for moves that still need their auxiliary actor/state modeled.
DIRECT = {
    "zankuro": (*(("break_down_slash",b,(0x157,0x158,0x15a)) for b in "ABC"),
                 ("fists_of_the_lawless", "D", (0x147,))),
    "haohmaru": (
        ("kogetsuzan", "B", (0x198, 0x19b, 0x19e)),
        ("kogetsuzan", "C", (0x199, 0x19c, 0x19f)),
        ("resshinzan", "A", (0x1ad,)),
        ("resshinzan", "B", (0x1ae,)),
        ("resshinzan", "C", (0x1af,)),
    ),
    "genjuro": (
        ("kouyokujin", "A", (0x157, 0x15a, 0x15d)),
        ("kouyokujin", "B", (0x158, 0x15a, 0x15e)),
        ("kouyokujin", "C", (0x159, 0x15a, 0x15f)),
    ),
    "kazuki": (("enmetsu", "A", (0x344, 0x345)),),
    "sogetsu": (
        ("tsukigakure", "A", (0x309, 0x30a)),
        ("tsukigakure", "B", (0x309, 0x30b)),
        ("tsukigakure", "C", (0x309, 0x30c)),
    ),
    "kyoshiro": (
        ("kaitenkyokubu", "A", (0x14e, 0x5c, 0x12, 0x5d)),
        ("kaitenkyokubu", "B", (0x14a, 0x145, 0x12, 0x147, 0x61)),
        ("kaitenkyokubu", "C", (0x14b, 0x146, 0x12, 0x148, 0x61)),
    ),
    "shizumaru": (
        ("baiuensatsujin", "A", (0x161, 0x162, 0x1a1)),
        ("baiuensatsujin", "B", (0x163, 0x164, 0x1a2)),
        ("baiuensatsujin", "C", (0x165, 0x166, 0x1a3)),
    ),
    "charlotte": (
        ("power_gradation", "A", (0x320, 0x329)),
        ("power_gradation", "B", (0x321, 0x32a)),
        ("power_gradation", "C", (0x322, 0x32b)),
    ),
    "gaira": (("kachiage", "A", (0x15d, 0x160)),),
}

# The ROM executes identical Kachiage scripts/damage with all three slash buttons.
# Retain one animation/reaction record and share its lookup entry.
DIRECT_ALIASES = {"gaira": {("kachiage", "A"): "BC"}}

RISING = {"kogetsuzan", "kaitenkyokubu", "kouyokujin", "baiuensatsujin", "power_gradation", "kachiage"}

MOTIONS = {"623": 0, "421": 1, "236": 2, "214": 3}


def direct_cases(fighter):
    allowed = {(name, button) for name, button, _ in DIRECT.get(fighter, ())}
    return [(move, button, distance) for move, button, distance in cases_for(fighter)
            if (move.name, button) in allowed]


def encode_plan(cases):
    return ",".join(f"{move.motion}:{button}:{distance}:{move.setup}"
                    for move, button, distance in cases)


def direct_capture_options(fighter):
    return ({"SAMSHO4_SPECIAL_DELAY": "1", "SAMSHO4_SPECIAL_INVULNERABLE": "1"}
            if fighter in {"genjuro", "charlotte", "sogetsu", "zankuro"} else
            {"SAMSHO4_SPECIAL_INVULNERABLE": "1"} if fighter in {"shizumaru", "gaira"} else {})
