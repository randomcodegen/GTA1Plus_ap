"""Grand Theft Auto (1997) for Archipelago.

Six levels with crates, missions, kill frenzies and level completion as checks.
"""

from collections import Counter
from typing import Any

from BaseClasses import Item, ItemClassification, Location, Region, Tutorial
from Options import OptionError
from worlds.AutoWorld import WebWorld, World
from worlds.generic.Rules import add_rule

from .crates import CRATES, GATED_CRATES, REWARD_CRATES
from .districts import CITY, district_of
from .items import FILLER, ITEM_NAME_TO_ID, ITEMS, LEVELS, SECTIONS, crate_item
from .locations import LOCATION_BLOCKS, LOCATION_KINDS, LOCATION_NAME_TO_ID, LOCATIONS
from .missions import (
    LOCKED_START_GOES_ON,
    MISSION_STARTS,
    MISSIONS,
    SECOND_PHONES,
    STORYLINE_RUNNING,
    STORYLINES,
)
from .options import DistrictLock, GTA1Options, LocationPercentages, MissionLock

COMPLETED = "Level Completed"  # event item, the goal counts these
START_CHECKS = 2  # for district_lock: the start district has at least this many checks, if possible
SECTION_OF = {level: s for s, level in SECTIONS.items()}
STORY_PHONES = {s: {row[0] for row in rows} for s, rows in STORYLINES.items()}


class GTA1Item(Item):
    game = "Grand Theft Auto"


class GTA1Location(Location):
    game = "Grand Theft Auto"


class GTA1Web(WebWorld):
    tutorials = [
        Tutorial(
            "Setup Guide",
            "Install GTA1Plus and connect from its console.",
            "English",
            "setup_en.md",
            "setup/en",
            ["Rando"],
        )
    ]


class GTA1World(World):
    """The original top-down Grand Theft Auto"""

    game = "Grand Theft Auto"
    web = GTA1Web()
    options_dataclass = GTA1Options
    options: GTA1Options
    item_name_to_id = ITEM_NAME_TO_ID
    location_name_to_id = LOCATION_NAME_TO_ID
    origin_region_name = "Menu"
    removed: set[str]  # locations that are not in the seed (location_percentages)
    lock_items: dict[str, list[str]]  # level -> items that unlock its missions
    picked: dict[str, list[str]]  # level -> its missions that are in the seed
    district_items: dict[str, str]  # location -> district item it needs
    start_level: str  # random level that is open from the start
    start_items: list[str]  # items the player starts with

    def generate_early(self) -> None:
        self.start_level = self.random.choice(LEVELS)
        self.removed = set()
        for kind in LocationPercentages.default:
            names = [name for name, k in LOCATION_KINDS.items() if k == kind]
            keep = (
                len(names) * self.options.location_percentages.value.get(kind, 100) + 99
            ) // 100
            self.removed.update(self.random.sample(names, len(names) - keep))
        # names of the items that unlock missions in each level, depending on the mission_lock option
        self.lock_items = {}
        self.picked = {}
        for level in LEVELS:
            self.picked[level] = [
                n
                for n, where in LOCATIONS.items()
                if LOCATION_KINDS.get(n) == "missions"
                and where == level
                and n not in self.removed
            ]
            checks = len(self.picked[level])
            lock = self.options.mission_lock
            self.lock_items[level] = (
                []
                if not checks or lock == MissionLock.option_off
                else (
                    [f"{level} Missions"]
                    if lock == MissionLock.option_level_key
                    else (
                        [f"{level} Mission Pass"] * checks
                        if lock == MissionLock.option_progressive
                        else [f"{n} Unlock" for n in self.picked[level]]
                    )
                )
            )
        # district_lock: one item for each district that has a crate or kill frenzy in the seed
        self.district_items = {}
        per_city = self.options.district_lock == DistrictLock.option_per_city
        if self.options.district_lock != DistrictLock.option_off:
            for name, (s, x, y) in LOCATION_BLOCKS.items():
                district = district_of(s, x, y)
                if district and name not in self.removed:
                    owner = CITY[s] if per_city else SECTIONS[s]
                    self.district_items[name] = f"{owner}: {district}"
        # start with one district of the start level, or one mission if it has no crates or frenzies
        self.start_items = [f"{self.start_level} Access"]
        gated = GATED_CRATES.get(SECTION_OF[self.start_level], {})
        first_checks = [
            n
            for n, kind in LOCATION_KINDS.items()
            if kind in ("crates", "frenzies")
            and LOCATIONS[n] == self.start_level
            and n not in self.removed
            and n not in {f"{self.start_level}: Crate {obj}" for obj in gated}
        ]
        districts = Counter(
            self.district_items[n] for n in first_checks if n in self.district_items
        )
        locks = self.lock_items[self.start_level]
        if districts:
            # skip districts with a single check, seeds sometimes fail to generate with them
            enough = min(START_CHECKS, max(districts.values()))
            self.start_items.append(
                self.random.choice([d for d, n in districts.items() if n >= enough])
            )
        elif not first_checks:
            # one mission is usually enough.
            # with district_lock (or if there are no other open checks) seeds often fail to generate.
            # in that case, start with as many missions as the level exit needs.
            only_missions = all(
                kind == "missions" or n in self.removed
                for n, kind in LOCATION_KINDS.items()
            )
            count = (
                self.options.missions_per_level.value
                if only_missions or self.district_items
                else 1
            )
            self.start_items += self.random.sample(locks, min(count, len(locks)))

    def missions_open(self, state, level: str, count: int) -> bool:
        """True if <count> missions of the level are unlocked"""
        return sum(self.mission_open(state, n) for n in self.picked[level]) >= count

    def mission_open(self, state, name: str) -> bool:
        """check if mission can be started, based on whichever mission_lock is set"""
        need = self.mission_need(name)
        return need is None or state.has(need[0], self.player, need[1])

    def mission_need(self, name: str) -> tuple[str, int] | None:
        """the item that unlocks a mission and how many of it are needed, None if the mission is never locked"""
        level = LOCATIONS[name]
        picked = self.picked[level]
        lock = self.options.mission_lock
        if lock == MissionLock.option_level_key and picked:
            return f"{level} Missions", 1
        if lock == MissionLock.option_progressive and name in picked:
            return f"{level} Mission Pass", picked.index(name) + 1
        if lock == MissionLock.option_per_mission and name in picked:
            return f"{name} Unlock", 1
        return None

    def create_item(self, name: str) -> GTA1Item:
        return GTA1Item(name, ITEMS[name], self.item_name_to_id[name], self.player)

    def create_regions(self) -> None:
        menu = Region("Menu", self.player, self.multiworld)
        self.multiworld.regions.append(menu)
        for level in LEVELS:
            region = Region(level, self.player, self.multiworld)
            for name, where in LOCATIONS.items():
                if where == level and name not in self.removed:
                    region.locations.append(
                        GTA1Location(
                            self.player, name, self.location_name_to_id[name], region
                        )
                    )
            # the event for the goal, its rule is in set_rules
            event = GTA1Location(self.player, f"{level}: {COMPLETED}", None, region)
            event.place_locked_item(
                GTA1Item(COMPLETED, ItemClassification.progression, None, self.player)
            )
            region.locations.append(event)
            self.multiworld.regions.append(region)
            menu.connect(
                region,
                rule=lambda state, item=f"{level} Access": state.has(item, self.player),
            )

    def create_items(self) -> None:
        names = [f"{level} Access" for level in LEVELS]
        names += sorted(set(self.district_items.values()))
        names += [name for level in LEVELS for name in self.lock_items[level]]
        for name in self.start_items:
            names.remove(name)
            self.multiworld.push_precollected(self.create_item(name))
        items = [self.create_item(name) for name in names]
        # add the contents of every crate in the seed
        items += [
            self.create_item(crate_item(s, t, a))
            for s, level in SECTIONS.items()
            for obj, t, a, _, _ in CRATES[s] + sum(REWARD_CRATES[s].values(), [])
            if f"{level}: Crate {obj}" not in self.removed
        ]
        # more items than locations: remove filler to make room
        excess = len(items) - (len(LOCATIONS) - len(self.removed))
        for item in [i for i in items if i.classification == ItemClassification.filler][
            : max(excess, 0)
        ]:
            items.remove(item)
        if len(items) > len(LOCATIONS) - len(self.removed):
            raise OptionError(
                f"{self.player_name}: too few checks for the district items, raise location_percentages"
            )
        items += [
            self.create_item(FILLER)
            for _ in range(len(LOCATIONS) - len(self.removed) - len(items))
        ]
        self.multiworld.itempool += items

    def set_rules(self) -> None:
        # reward crates appear after certain missions or kill frenzies.
        # gated crates are behind a gate that a mission opens
        # Both need the missions and frenzies listed for them
        for s, groups in REWARD_CRATES.items():
            gated = [
                (needs, [(obj,)]) for obj, needs in GATED_CRATES.get(s, {}).items()
            ]
            for needs, crates in [*groups.items(), *gated]:
                names = [f"{SECTIONS[s]}: {n}" for n in needs]
                missions = tuple(n for n in names if LOCATION_KINDS[n] == "missions")
                # frenzies that are not in the seed are never locked
                frenzies = tuple(
                    n
                    for n in names
                    if LOCATION_KINDS[n] == "frenzies" and n not in self.removed
                )
                for obj, *_ in crates:
                    if f"{SECTIONS[s]}: Crate {obj}" in self.removed:
                        continue
                    self.get_location(f"{SECTIONS[s]}: Crate {obj}").access_rule = (
                        lambda state, missions=missions, frenzies=frenzies: all(
                            self.mission_open(state, n) for n in missions
                        )
                        and all(
                            state.can_reach_location(n, self.player) for n in frenzies
                        )
                    )
        for name, kind in LOCATION_KINDS.items():
            if kind == "missions" and name not in self.removed:
                self.get_location(name).access_rule = (
                    lambda state, name=name: self.mission_open(state, name)
                )
        # the level exit opens after "missions_per_level" missions, or after all of them if the level has fewer
        for level in LEVELS:
            needed = min(self.options.missions_per_level.value, len(self.picked[level]))
            for name in (f"{level}: Complete", f"{level}: {COMPLETED}"):
                self.get_location(name).access_rule = (
                    lambda state, level=level, n=needed: self.missions_open(
                        state, level, n
                    )
                )
        for name, item in self.district_items.items():
            add_rule(
                self.get_location(name),
                lambda state, item=item: state.has(item, self.player),
            )
        self.multiworld.completion_condition[self.player] = lambda state: state.has(
            COMPLETED, self.player, self.options.levels_to_complete.value
        )

    def fill_slot_data(self) -> dict[str, Any]:
        # progressive and per_mission lock each mission on its own
        single = self.options.mission_lock in (
            MissionLock.option_progressive,
            MissionLock.option_per_mission,
        )

        def unlock(s: int, n: int) -> list[int] | None:
            """mission n of section s: [id of the item that unlocks it, how many of it are needed]"""
            need = self.mission_need(f"{SECTIONS[s]}: Mission {n}")
            return need and [self.item_name_to_id[need[0]], need[1]]

        return {
            "missions_per_level": self.options.missions_per_level.value,
            "levels_to_complete": self.options.levels_to_complete.value,
            "death_link": self.options.death_link.value,
            "mission_lock": self.options.mission_lock.value,
            # section -> phone/car/trigger -> command numbers of the missions it starts (see MISSIONS)
            "start_missions": {
                s: {
                    line: [end]
                    for line, end in zip(MISSION_STARTS[s], MISSIONS[s])
                    if line is not None
                }
                | {row[0]: row[2] for row in STORYLINES.get(s, ())}
                for s in SECTIONS
            },
            # section -> phone/car/trigger that starts a mission -> what unlocks it
            "mission_unlocks": {
                s: {
                    line: unlock(s, n)
                    for n, line in enumerate(MISSION_STARTS[s], 1)
                    if line is not None
                    and line not in STORY_PHONES.get(s, ())
                    and unlock(s, n)
                }
                for s in SECTIONS
                if single
            },
            # San Andreas only, see missions.py
            "storylines": {
                s: [list(row) for row in rows]
                for s, rows in STORYLINES.items()
                if single
            },
            "storyline_running": STORYLINE_RUNNING,
            # see missions.py
            "locked_start_goes_on": {
                s: dict(rows)
                for s, rows in LOCKED_START_GOES_ON.items()
                if single
            },
            # see missions.py
            "second_phones": [
                list(row)
                for rows in SECOND_PHONES.values()
                for row in rows
                if single
            ],
            # San Andreas: one phone starts several missions, so the unlocks are listed per mission, not per phone
            # section -> command number of the mission (see MISSIONS) -> what unlocks it
            "story_unlocks": {
                s: {
                    end: unlock(s, MISSIONS[s].index(end) + 1)
                    for row in rows
                    for end in row[2]
                    if unlock(s, MISSIONS[s].index(end) + 1)
                }
                for s, rows in STORYLINES.items()
                if single
            },
            # location id -> id of the district item it needs
            "district_locks": {
                self.location_name_to_id[name]: self.item_name_to_id[item]
                for name, item in self.district_items.items()
            },
        }

    def get_filler_item_name(self) -> str:
        return FILLER
