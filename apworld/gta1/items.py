"""all items and their ids"""

from BaseClasses import ItemClassification

from .crates import CRATES, REWARD_CRATES
from .districts import CITY, DISTRICTS
from .missions import MISSIONS

BASE_ID = 19970000  # same as kItemBase in the mod (src/ap.h)

LEVELS = (
    "Liberty City 1",
    "Liberty City 2",
    "San Andreas 1",
    "San Andreas 2",
    "Vice City 1",
    "Vice City 2",
)
SECTIONS = dict(
    zip((1, 2, 102, 103, 202, 203), LEVELS)
)  # section number in the game's mission.ini -> level

# order for apworld and mod is set to Access, Cash, Missions and Mission Pass
ITEMS: dict[str, ItemClassification] = {
    **{f"{level} Access": ItemClassification.progression for level in LEVELS},
    "Cash": ItemClassification.filler,
    # mission_lock: level_key, then progressive
    **{f"{level} Missions": ItemClassification.progression for level in LEVELS},
    **{f"{level} Mission Pass": ItemClassification.progression for level in LEVELS},
    # district_lock: per_city, then per_level
    **{
        f"{city}: {d[0]}": ItemClassification.progression
        for city, ds in DISTRICTS.items()
        for d in ds
    },
    **{
        f"{level}: {d[0]}": ItemClassification.progression
        for s, level in SECTIONS.items()
        for d in DISTRICTS[CITY[s]]
    },
    # mission_lock: per_mission
    **{
        f"{level}: Mission {n} Unlock": ItemClassification.progression
        for s, level in SECTIONS.items()
        for n in range(1, len(MISSIONS[s]) + 1)
    },
}

ITEM_NAME_TO_ID = {name: BASE_ID + index for index, name in enumerate(ITEMS)}
FILLER = "Cash"

# crate type in mission.ini -> item name.
# weapons also show their ammo, e.g. "Pistol (99)"
CRATE_TYPES = {
    1: "Pistol",
    2: "Machine Gun",
    3: "Rocket Launcher",
    4: "Flamethrower",
    5: "Firebomb",
    6: "Speed Up",
    9: "Bribe",
    10: "Armour",
    11: "Multiplier",
    12: "Get Out of Jail Free",
    13: "Extra Life",
}


# ammo the game gives if the amount in mission.ini is 0 (GTA.exe, table at 0x4B97C4)
DEFAULT_AMMO = {1: 20, 2: 20, 3: 5, 4: 10}


def crate_ammo(crate_type: int, amount: int) -> int:
    return amount or DEFAULT_AMMO.get(crate_type, 0)


def crate_item(section: int, crate_type: int, amount: int) -> str:
    if crate_type == 11:  # a multiplier belongs to one level
        return f"{SECTIONS[section]} {CRATE_TYPES[crate_type]}"
    return (
        f"{CRATE_TYPES[crate_type]} ({crate_ammo(crate_type, amount)})"
        if crate_type <= 5
        else CRATE_TYPES[crate_type]
    )


# add the crate items.
# ID: base + type * 1000 + amount
# Multipliers use their section as the amount
# (mod (src/ap.cpp) uses the same formula)
for section, crates in (
    *CRATES.items(),
    *((s, sum(g.values(), [])) for s, g in REWARD_CRATES.items()),
):
    for _, crate_type, amount, *_ in crates:
        name = crate_item(section, crate_type, amount)
        ITEMS[name] = (
            ItemClassification.useful
            if crate_type in (10, 11, 13)
            else ItemClassification.filler
        )
        ITEM_NAME_TO_ID[name] = (
            BASE_ID
            + crate_type * 1000
            + (section if crate_type == 11 else crate_ammo(crate_type, amount))
        )
