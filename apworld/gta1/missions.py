"""Missions and kill frenzies, read from the game's mission.ini.

All tables start with the section number of the level (items.py SECTIONS).
- command number: position of a command in the level's script, counted from 0
- label: the number in front of a script line in mission.ini
- object: the number of a phone, car or trigger in mission.ini
"""

# command number of each mission's MISSION_END, which the game runs when the mission is passed.
# some missions have an alternate ending, which gets treated the same as the other one.
MISSIONS: dict[int, list[int]] = {
    1: [162, 348, 608, 763, 877, 1008, 1106, 1219, 1340, 1446, 1513],  # Liberty City 1
    2: [
        142,
        281,
        449,
        583,
        799,
        953,
        1199,
        1316,
        1623,
        1761,
        1941,
        2168,
        2637,
    ],  # Liberty City 2, the last is the intro mission
    102: [
        95,
        158,
        253,
        380,
        501,
        563,
        691,
        910,
        972,
        1094,
        1283,
        1495,
        1600,
        1653,
        1729,
        1859,
        1964,
        2064,
    ],  # San Andreas 1
    103: [
        117,
        243,
        357,
        471,
        572,
        747,
        840,
        951,
        1041,
        1122,
        1224,
        2032,
        2150,
        2291,
        2336,
        2413,
    ],  # San Andreas 2
    202: [
        124,
        488,
        749,
        856,
        988,
        1153,
        1293,
        1409,
        1660,
        1807,
        1919,
        2067,
        2221,
        2625,
        2886,
        3106,
    ],  # Vice City 1
    203: [
        422,
        787,
        1047,
        1358,
        1514,
        1989,
        2074,
        2292,
        2503,
        2782,
        2971,
        3240,
        3400,
        3475,
        3634,
        3788,
    ],  # Vice City 2
}

# command number of each kill frenzy's FRENZY_CHECK.
# (the script waits there until the frenzy is passed)
FRENZIES: dict[int, list[int]] = {
    1: [1641, 1665, 1689, 1713, 1737, 1761, 1785],
    2: [1355, 1379, 1403, 1427, 1451, 1475, 1499],
    102: [2200, 2226, 2257, 2285, 2311, 2337, 2363, 2389, 2415, 2441, 2464, 2490],
    103: [1348, 1374, 1405, 1433, 1459, 1485, 1511, 1537, 1563, 1589, 1612, 1638],
    202: [
        241,
        302,
        3420,
        3464,
        3508,
        3551,
        3588,
        3625,
        3662,
        3699,
        3736,
        3773,
        3810,
        3847,
        3907,
    ],
    203: [
        197,
        233,
        4019,
        4056,
        4093,
        4130,
        4167,
        4204,
        4241,
        4278,
        4315,
        4352,
        4389,
        4426,
        4550,
        4594,
        4638,
    ],
}

# where each kill frenzy starts (map x, y), in the same order as FRENZIES
FRENZY_STARTS: dict[int, list[tuple[int, int]]] = {
    1: [(70, 85), (141, 208), (6, 1), (47, 214), (224, 103), (224, 231), (158, 77)],
    2: [(207, 25), (31, 52), (138, 38), (174, 134), (195, 206), (115, 241), (118, 111)],
    102: [
        (6, 9),
        (91, 176),
        (22, 92),
        (93, 53),
        (165, 138),
        (37, 201),
        (169, 78),
        (129, 252),
        (223, 14),
        (181, 43),
        (100, 155),
        (101, 14),
    ],
    103: [
        (60, 189),
        (190, 29),
        (183, 135),
        (177, 238),
        (168, 179),
        (102, 150),
        (122, 42),
        (239, 141),
        (246, 196),
        (10, 97),
        (232, 156),
        (242, 51),
    ],
    202: [
        (248, 131),
        (30, 6),
        (231, 82),
        (114, 219),
        (146, 24),
        (68, 1),
        (177, 189),
        (136, 210),
        (20, 112),
        (108, 48),
        (83, 116),
        (120, 2),
        (4, 4),
        (234, 20),
        (2, 187),
    ],
    203: [
        (248, 131),
        (30, 6),
        (230, 158),
        (170, 145),
        (68, 157),
        (46, 88),
        (228, 82),
        (155, 4),
        (199, 29),
        (114, 114),
        (174, 79),
        (10, 50),
        (201, 212),
        (66, 251),
        (202, 202),
        (1, 75),
        (121, 14),
    ],
}

# tables below are for mission_lock progressive and per_mission.
# MISSION_STARTS and STORYLINES are also used for the mission squares on the map

# object (phone, car, trigger) that starts each mission, in the same order as MISSIONS
# None: is a San Andreas mission that follows another one, see STORYLINES
MISSION_STARTS: dict[int, list[int | None]] = {
    1: [68, 69, 70, 71, 239, 296, 197, 298, 257, 486, 503],
    2: [375, 107, 197, 210, 334, 252, 349, 220, 105, 106, 108, 214, 396],
    102: [
        48,
        None,
        None,
        49,
        None,
        50,
        None,
        None,
        51,
        None,
        3500,
        None,
        3501,
        None,
        3502,
        None,
        3503,
        None,
    ],
    103: [
        5800,
        5801,
        None,
        5803,
        None,
        None,
        5900,
        None,
        None,
        5901,
        None,
        None,
        5802,
        5903,
        5902,
        None,
    ],
    202: [4, 5, 0, 6, 70, 7, 3, 1, 2, 495, 493, 494, 68, 67, 69, 497],
    203: [211, 69, 70, 6, 7, 0, 1, 2, 3, 67, 68, 4, 5, 14000, 15000, 16000],
}

# these missions start by themselves where the player spawns, and the phones only ring once they are over.
# while this type of mission is locked, the mod jumps to its ending, so the phones still ring.
# object that starts the mission -> label of its ending
LOCKED_START_GOES_ON: dict[int, dict[int, int]] = {
    2: {396: 31298},  # Sasha's mission
    203: {211: 1870},  # Mission 1
}

# San Andreas has a second set of phones that the game switches off at the start of a level.
# the mod changes these script lines (label, object) so that they switch the phones on instead.
SECOND_PHONES: dict[int, list[tuple[int, int]]] = {
    102: [(20685, 3540), (20687, 3550), (20700, 3540), (20710, 3550)],
    103: [(29637, 5940), (29638, 5950)],
}

# In San Andreas a phone starts a storyline (several missions in a row)
# With shuffled missions they need to be playable in any order.
# Each row is one storyline:
# - object of its phone
# - counter that tells the game the phone was answered
# - its missions (command numbers as in MISSIONS)
# - label where each of these missions starts
# - label the script goes to after the last mission
# - extra labels that also lead to a mission:
#   (label, position of the mission in this row, or the number of missions for the end of the storyline)
STORYLINES: dict[
    int, list[tuple[int, int, list[int], list[int], int, list[tuple[int, int]]]]
] = {
    102: [
        (48, 3961, [95, 158, 253], [140, 323, 600], 670, []),
        (49, 3962, [380, 501], [2600, 505], 599, []),
        (
            50,
            3963,
            [563, 691, 910],
            [4000, 3100, 17650],
            17530,
            [(17630, 3), (17780, 3), (17797, 3)],
        ),
        (51, 3964, [972, 1094], [8000, 1300], 1550, []),
        (3500, 3971, [1283, 1495], [15060, 1700], 2001, []),
        (3501, 3972, [1600, 1653], [15064, 2013], 2110, []),
        (3502, 3973, [1729, 1859], [15068, 760], 970, []),
        (3503, 3974, [1964, 2064], [15072, 2200], 2530, []),
    ],
    103: [
        (5800, 5861, [117, 747], [10000, 4310], 4968, []),
        (5801, 5862, [243, 1224], [10700, 6870], 7125, []),
        (5803, 5864, [471, 572], [10400, 3510], 4309, [(3511, 1)]),
        (5900, 5961, [840, 951], [10500, 5800], 6370, []),
        (5901, 5962, [1122, 2032], [10100, 18000], 19570, []),
        (5802, 5863, [2150, 1041], [10600, 6400], 6672, []),
        (5903, 5964, [2291, 357], [10200, 2000], 2560, []),
        (5902, 5963, [2336, 2413], [10300, 23000], 23450, []),
    ],
}
STORYLINE_RUNNING = 9420  # counter that is not 0 while a storyline runs, the level exit stays closed until then
