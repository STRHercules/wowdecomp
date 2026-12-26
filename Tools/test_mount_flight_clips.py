"""Check the air clip a flying mount gets, using the ladders in Unit_C.cpp and the clip ids of real models."""
from pathlib import Path
import re
import unittest

SOURCE = Path(__file__).parents[1] / "WoW/Source/Object/ObjectClient/Unit_C.cpp"
LADDERS = {
    name: [int(i) for i in re.findall(r'\{ "\w+",\s*(\d+) \}', body)]
    for name, body in re.findall(r"FlightClipName k(\w+)Ladder\[\] = \{(.*?)\n    \};", SOURCE.read_text(encoding="utf-8"), re.S)
}
GROUND = {0, 4, 5, 11, 12, 13, 92, 93, 94, 143}
DRAKE = GROUND | {1, 16, 25, 37, 38, 41, 42, 43, 44, 45, 118, 124, 125, 183, 187, 193, 274}  # also stock netherwing
PROTO_DRAKE = (GROUND - {92, 93}) | {1, 37, 38, 39, 40, 41, 42, 43, 44, 45, 187}
DRAGONHAWK = {0, 4, 5, 11, 12, 13, 37, 39, 40, 41, 42, 43, 44, 45, 94, 187}
GRYPHON = GROUND | {1, 37, 40, 41, 42, 43, 44, 45, 135, 187, 193}
RETAIL = GROUND | {41, 42, 43, 44, 45, 548, 550, 552, 554, 556, 558, 560, 562, 1520, 1522, 1524, 1528, 1530, 1532, 1704}


def clip(model, state):
    """ChooseMountFlightAnim's order: the state's own ladder, then level, then hover."""
    return next((i for ladder in (state, "Level", "Hover") for i in LADDERS[ladder] if i in model), None)


class MountFlightClips(unittest.TestCase):
    def test_all_ladders_were_read(self):
        self.assertEqual(set(LADDERS), {"Hover", "Level", "Climb", "Dive", "Left", "Right", "Backward"})

    def test_stock_mounts_never_use_a_ground_clip_in_the_air(self):
        for model in (DRAKE, PROTO_DRAKE, DRAGONHAWK, GRYPHON):
            for state in LADDERS:
                self.assertNotIn(clip(model, state), GROUND, state)

    def test_stock_drake(self):
        self.assertEqual({s: clip(DRAKE, s) for s in LADDERS},
                         {"Hover": 193, "Level": 42, "Climb": 42, "Dive": 42, "Left": 43, "Right": 44, "Backward": 45})

    def test_modern_mounts_never_swim(self):
        for state in LADDERS:
            self.assertGreater(clip(RETAIL, state), 500, state)


if __name__ == "__main__":
    unittest.main()
