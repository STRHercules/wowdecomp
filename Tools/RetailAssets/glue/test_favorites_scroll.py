"""Favorites past the fourth can be reached with the mouse wheel, and the list never scrolls past its ends.

  python test_favorites_scroll.py [ECS_UI.lua]     # default: the copy in backup/ecs
"""
import re
import sys
from pathlib import Path

from lupa.lua51 import LuaRuntime

from patch_glue_fixes import patch_favorites

source = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).parent / "backup/ecs/ECS_UI.lua").read_text(encoding="utf-8")
fixed = patch_favorites(source)
assert patch_favorites(fixed) == fixed, "re-running changes nothing"
panel = re.search(r"U\.FAVORITES_MAX = 4;.*?(?=\nfunction U\.ShowNotesEditor)", fixed, re.S).group(0)
LuaRuntime().execute("""
local widget
function widget()
    return setmetatable({ s = {} }, { __index = function(_, k)
        if k == "CreateTexture" then return widget end
        if k == "Show" or k == "Hide" then return function(self) self.shown = k == "Show" end end
        if k == "SetHeight" then return function(self, h) self.height = h end end
        if k == "SetPoint" then return function(self, ...) self.y = select(5, ...) end end
        if k == "SetScript" then return function(self, event, fn) self.s[event] = fn end end
        return function() end
    end })
end
CreateFrame = widget
local U, C, drawn = {}, { ROSTER_WIDTH = 1, ROSTER_RIGHT = 1, FAVORITES_TOP = 1, ROW_HEIGHT = 70 }, {}
local function ApplySurface() end
local favorites = {}
ECS = { Integrate = { FavoriteCharacters = function() return favorites end },
        Row = { Update = function(row, character) drawn[row] = character and character.realIndex end } }
""" + panel + """
local p = U.BuildFavorites()
local function first() return drawn[p.rows[1]] end
local function last() return drawn[p.rows[4]] end
for i = 1, 8 do favorites[i] = { realIndex = i } end
U.RefreshFavorites(); assert(first() == 1 and last() == 4 and p.thumb.shown)
p.s.OnMouseWheel(p, 1); assert(first() == 1, "stops at the top")
for i = 1, 6 do p.s.OnMouseWheel(p, -1) end
assert(first() == 5 and last() == 8, "the last favorite is reachable, and it stops there")
assert(p.thumb.height == 140 and p.thumb.y - p.thumb.height == 8 - p.height, "the marker reaches the bottom")
assert(184 + p.height * 0.72 + 10 + 248 <= 680, "the details panel under it stays above the Legacy button")
for i = 4, 8 do favorites[i] = nil end
U.RefreshFavorites(); assert(first() == 1 and last() == nil and not p.thumb.shown, "a shorter list snaps back")
""")
print("favorites scroll: ok")
