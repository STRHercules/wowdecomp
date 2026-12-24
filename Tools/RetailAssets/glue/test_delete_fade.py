"""The character select row that fades out on a delete is visible again for the character that takes its place.

  python test_delete_fade.py ECS_Roster.lua ECS_Anim.lua     # both extracted from the client's patch-Z.MPQ
"""
import sys
from pathlib import Path

from lupa.lua51 import LuaRuntime

from patch_glue_fixes import patch_roster

RUN = """
local alpha, refreshed = 1, nil
local row = { SetAlpha = function(_, a) alpha = a end, GetAlpha = function() return alpha end }
ECS.Roster.AnimateDelete(row, function() refreshed = alpha end)
ECS.Anim.Update(0.1)
assert(alpha < 1, "the deleted row fades")
for i = 1, 20 do ECS.Anim.Update(0.1) end
return alpha, refreshed
"""


def run(roster, anim):
    lua = LuaRuntime(unpack_returned_tuples=True)
    lua.execute("ECS = { Const = { DELETE_DURATION = 0.26, ANIM_MAX_DT = 0.1, ANIM_EPSILON = 0.001, FADE_DURATION = 0.2 }, Order = {} }")
    lua.execute(anim)
    lua.execute(roster)
    return lua.execute(RUN)


roster, anim = (Path(p).read_text(encoding="utf-8") for p in sys.argv[1:3])
fixed = patch_roster(roster)
assert patch_roster(fixed) == fixed, "re-running changes nothing"
if fixed != roster:
    assert run(roster, anim) == (0, 0), "the unpatched file shows the bug"
assert run(fixed, anim) == (1, 1), "visible before the list redraws"
print("delete fade: ok")
