from dataclasses import dataclass

from Options import (
    Choice,
    DeathLink,
    OptionDict,
    OptionError,
    PerGameCommonOptions,
    Range,
)


class MissionsPerLevel(Range):
    """Number of missions you have to pass in a level to open its exit."""

    display_name = "Missions per Level"
    range_start = 1
    range_end = 11  # Liberty City 1 has 11 missions
    default = 5


class LevelsToComplete(Range):
    """Number of levels you have to complete to reach the goal."""

    display_name = "Levels to Complete"
    range_start = 1
    range_end = 6
    default = 6


class LocationPercentages(OptionDict):
    """How many locations of each type are checks, in percent (0-100).
    crates: crates that are there from the start.
    reward_crates: crates that only spawn during or after missions.
    frenzy_reward_crates: crates that spawn after passing all kill frenzies (San Andreas/Vice City).
    missions: passed missions.
    frenzies: passed kill frenzies.
    Crates that are no check give their normal content.
    Completing a level is always a check.
    """

    display_name = "Location Percentages"
    default = {
        "crates": 100,
        "reward_crates": 100,
        "frenzy_reward_crates": 100,
        "missions": 100,
        "frenzies": 100,
    }
    valid_keys = frozenset(default)

    def __init__(self, value: dict[str, int]) -> None:
        super().__init__(value)
        for key, percentage in self.value.items():
            if key not in self.valid_keys:
                raise OptionError(
                    f"Location percentages: unknown type {key!r}. Valid keys: {', '.join(self.default)}."
                )
            if type(percentage) is not int or not 0 <= percentage <= 100:
                raise OptionError(
                    f"Location percentages: {key} must be a whole number from 0 to 100."
                )


class MissionLock(Choice):
    """off: all missions can be played from the start
    level_key: one item per level unlocks all its missions, e.g. "Liberty City 1 Missions"
    progressive: each "Liberty City 1 Mission Pass" unlocks the next mission of that level
    per_mission: each mission has its own item, e.g. "Liberty City 1: Mission 3 Unlock"
    """

    display_name = "Mission Lock"
    option_off = 0
    option_level_key = 1
    option_progressive = 2
    option_per_mission = 3
    default = 0


class DistrictLock(Choice):
    """You need unlock items for the crates and kill frenzies of each district.
    You start with one random district of your first level.
    Crates and frenzies outside of district regions are never locked.
    off: no district is locked.
    per_city: one item unlocks a district in both levels of its city, e.g. "Liberty City: Kings".
    per_level: one item unlocks a district in one level, e.g. "Liberty City 1: Kings".
    """

    display_name = "District Lock"
    option_off = 0
    option_per_city = 1
    option_per_level = 2
    default = 0


@dataclass
class GTA1Options(PerGameCommonOptions):
    missions_per_level: MissionsPerLevel
    levels_to_complete: LevelsToComplete
    location_percentages: LocationPercentages
    mission_lock: MissionLock
    district_lock: DistrictLock
    death_link: DeathLink
