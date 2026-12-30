"""districts of each city, read from the city's .cmp map file.
some locations are in no district."""

DISTRICTS: dict[str, list[tuple[str, int, int, int, int]]] = (
    {  # name, x, y, width, height
        "Liberty City": [
            ("Nixon Island", 155, 123, 14, 15),
            ("Island View", 204, 18, 7, 49),
            ("Law Island", 203, 70, 36, 23),
            ("Tellberg", 93, 212, 26, 43),
            ("Nolaw", 171, 4, 30, 38),
            ("Brocklyn Docks", 42, 232, 51, 23),
            ("Schelchberg", 51, 87, 24, 53),
            ("Eaglewood", 127, 1, 42, 35),
            ("Ardler", 119, 158, 46, 40),
            ("New Guernsey", 1, 153, 24, 83),
            ("Island Heights", 132, 48, 68, 33),
            ("Brocklyn", 119, 198, 46, 57),
            ("Fort Law", 51, 49, 72, 38),
            ("Brix", 211, 1, 43, 68),
            ("Park", 97, 84, 72, 53),
            ("Estoria", 176, 103, 78, 51),
            ("Island City", 34, 153, 75, 59),
            ("Guernsey City", 1, 49, 50, 104),
            ("Hackenslash", 1, 2, 126, 47),
            ("Kings", 165, 154, 89, 101),
        ],
        "San Andreas": [
            ("Chinatown", 55, 135, 51, 25),
            ("Potato", 0, 135, 55, 25),
            ("Excalibur", 64, 96, 46, 39),
            ("Market", 106, 135, 73, 25),
            ("Soviet Hill", 106, 32, 37, 51),
            ("Wood Hill", 64, 32, 42, 51),
            ("Eagleside", 0, 96, 64, 39),
            ("Glen Wood", 110, 96, 69, 39),
            ("Sunrise", 143, 32, 59, 51),
            ("Marina", 0, 160, 79, 39),
            ("Telephone Hill", 0, 32, 64, 51),
            ("Aye Valley", 0, 83, 255, 13),
            ("Sailors Wharf", 79, 160, 100, 39),
            ("Atlantic Heights", 202, 0, 54, 83),
            ("Richman", 0, 0, 202, 32),
            ("Woodside", 179, 96, 76, 103),
            ("Sunview", 0, 199, 254, 57),
        ],
        "Vice City": [
            ("Coral City", 63, 39, 65, 62),
            ("Little Bogota", 1, 128, 62, 73),
            ("Miramire", 1, 1, 127, 38),
            ("Little Dominica", 1, 39, 62, 89),
            ("Greek Heights", 63, 101, 65, 100),
            ("Felicity", 128, 131, 61, 111),
            ("Vice Beach", 193, 0, 58, 118),
            ("Richman Heights", 1, 201, 127, 55),
            ("Vice Shores", 128, 1, 56, 130),
            ("Banana Grove", 189, 125, 65, 130),
        ],
    }
)

CITY = {
    1: "Liberty City",
    2: "Liberty City",
    102: "San Andreas",
    103: "San Andreas",
    202: "Vice City",
    203: "Vice City",
}


def district_of(section: int, x: int, y: int) -> str | None:
    """district assigned to block (x, y) in the level's city, None if no district (always open)"""
    city = CITY[section]
    for name, rx, ry, w, h in DISTRICTS[city]:
        if rx <= x < rx + w and ry <= y < ry + h:
            return name
    return None
