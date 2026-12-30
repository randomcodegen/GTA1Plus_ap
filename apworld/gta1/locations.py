"""all locations and their ids.

Id = base + section * 100000 + a number (mod uses the same in src/ap.cpp):
- crate: its number in crates.py
- mission: 50000 + its number in missions.py
- kill frenzy: 60000 + its number in missions.py
- Level Complete: 99999
"""

from .crates import CRATES, REWARD_CRATES
from .items import SECTIONS
from .missions import FRENZIES, FRENZY_STARTS, MISSIONS

BASE_ID = 19970000  # same as kLocationBase in the mod (src/ap.h)
MISSION_OFFSET = 50000
FRENZY_OFFSET = 60000
COMPLETE_LINE = 99999

LOCATIONS: dict[str, str] = {}  # name -> level
LOCATION_NAME_TO_ID: dict[str, int] = {}
LOCATION_KINDS: dict[str, str] = (
    {}
)  # name -> type as in location_percentages (not for Level Complete)
LOCATION_BLOCKS: dict[str, tuple[int, int, int]] = (
    {}
)  # crate or kill frenzy -> section, map x, y


def add(name: str, section: int, line: int, kind: str = "") -> None:
    LOCATIONS[name] = SECTIONS[section]
    LOCATION_NAME_TO_ID[name] = BASE_ID + section * 100000 + line
    if kind:
        LOCATION_KINDS[name] = kind


for section, level in SECTIONS.items():
    add(f"{level}: Complete", section, COMPLETE_LINE)
    for number, line in enumerate(MISSIONS[section], 1):
        add(f"{level}: Mission {number}", section, MISSION_OFFSET + line, "missions")
    for number, (line, (x, y)) in enumerate(
        zip(FRENZIES[section], FRENZY_STARTS[section]), 1
    ):
        add(f"{level}: Kill Frenzy {number}", section, FRENZY_OFFSET + line, "frenzies")
        LOCATION_BLOCKS[f"{level}: Kill Frenzy {number}"] = (section, x, y)
    for obj, _, _, x, y in CRATES[section]:
        add(f"{level}: Crate {obj}", section, obj, "crates")
        LOCATION_BLOCKS[f"{level}: Crate {obj}"] = (section, x, y)
    for needs, crates in REWARD_CRATES[section].items():
        # crates for all kill frenzies of a level have their own type
        kind = (
            "frenzy_reward_crates"
            if needs[0].startswith("Kill Frenzy")
            else "reward_crates"
        )
        for obj, _, _, x, y in crates:
            add(f"{level}: Crate {obj}", section, obj, kind)
            LOCATION_BLOCKS[f"{level}: Crate {obj}"] = (section, x, y)
