#!/usr/bin/env python3
"""The commission board: orders and recipes read in the server's order, and the request form sends what it shows."""
from pathlib import Path

from lupa.lua51 import LuaRuntime  # the client's version

ADDON = Path(__file__).resolve().parents[2] / "Addons" / "EsteriaHousing"

HARNESS = r'''
local mt = {}
function Obj() return setmetatable({ values = {} }, mt) end
listeners, sent, named, popups, menu = {}, {}, {}, {}, nil
mt.__call = function() return Obj() end
mt.__index = function(t, k)
  if k == "SetScript" then return function(self, n, f) rawset(self, n, f); if n == "OnEvent" then listeners[#listeners + 1] = f end end end
  if k == "SetText" then return function(self, s) self.values.text = s end end
  if k == "GetText" then return function(self) return self.values.text or "" end end
  if k == "GetName" then return function(self) return self.values.name or "" end end
  if k == "Show" then return function(self) self.values.hidden = false end end
  if k == "Hide" then return function(self) self.values.hidden = true end end
  if type(k) == "string" and k:match("^%u") then return function() return Obj() end end
  return nil
end
CreateFrame = function(_, name) local o = Obj(); o.values.name = name; if name then named[name] = o; _G[name] = o end; return o end
local function Panel(name) local o = Obj(); named[name] = o; return o end
EsteriaHousingUI = setmetatable({ Panel = Panel, Button = function(_, text) local o = Obj(); o:SetText(text); buttons[text] = o; return o end },
  { __index = function() return function() return Obj() end end })
buttons = {}
strjoin = function(s, ...) local p = {}; for i = 1, select("#", ...) do p[i] = tostring(select(i, ...)) end; return table.concat(p, s) end
strtrim = function(s) return (s:gsub("^%s+", ""):gsub("%s+$", "")) end
tinsert, UISpecialFrames, StaticPopupDialogs = table.insert, {}, {}
StaticPopup_Show = function(which, text) popups[#popups + 1] = Obj(); popups[#popups].which = which; popups[#popups].shown = text; return popups[#popups] end
EasyMenu = function(m) menu = m end
MoneyInputFrame_GetCopper = function() return 5000 end
MoneyInputFrame_ResetMoney = function() end
GetCoinTextureString = function(c) return c .. "c" end
GetItemIcon = function(i) return "icon" .. i end
EsteriaHousing_IsAvailable = function() return true end
EsteriaHousing_Commerce = function(s) sent[#sent + 1] = s end
EsteriaHousing_GetCommerce = function() return answer end
setmetatable(_G, { __index = function(_, k) if k:match("^%u") then return Obj() end end })
function Answer(text) answer = text; for _, f in ipairs(listeners) do f() end end
'''

L = LuaRuntime()
L.execute(HARNESS)
L.execute((ADDON / "Commerce.lua").read_text(encoding="utf-8"))


def order(**changed):
    row = dict(id=7, state=0, item=50, name="Titansteel Destroyer", quantity=1, fee=5000, customer="Ann Lee", crafter="", role=0, knows=1,
               skill="Blacksmithing", materials="8x Titansteel Bar, ", audience=0, target="", minSkill=0, minAscendant=0, itemName="",
               itemText="", look="", rating=0, finished=0, stars="", whyNot="")
    row.update(changed)
    return "\t".join(["O", *(str(v) for v in row.values())])


def board(*rows, message=""):
    L.globals().Answer("\n".join(["board\t" + message, *rows]))


def rows(tab):
    L.execute(f'local b = named.EsteriaHousingBoardFrame; b.tab = "{tab}"; b.Redraw()')
    return L.eval("named.EsteriaHousingBoardFrame.items")


def sent():
    return L.eval("sent[#sent]").split("\t")


# A plain order is accepted at once; a personal one shows its text first.
board(order(), order(id=8, itemName="Dawnbreaker", itemText="For Ann", look="Old Hammer", audience=2, target="Bob", minSkill=450, minAscendant=20))
listed = rows("open")
assert len(listed) == 2
listed[1][4][1][2]()
assert sent() == ["accept", "7"]
listed[2][4][1][2]()
assert sent() == ["accept", "7"], "a personal order must be confirmed first"
assert L.eval("popups[1].shown") == "Name: Dawnbreaker\nDescription: For Ann\nLook: Old Hammer"
L.execute('StaticPopupDialogs[popups[1].which].OnAccept(popups[1], popups[1].data)')
assert sent() == ["accept", "8"]
tip = "\n".join(listed[2][5].values())
for line in ("Customer: Ann Lee", "Only for Bob", "Needs Blacksmithing 450", "Needs Ascendant level 20"):
    assert line in tip, (line, tip)

# No button when the server says no, and its reason in the tooltip.
board(order(knows=0, whyNot="You don't know that recipe."))
listed = rows("open")
assert listed[1][4] is None and "You don't know that recipe." in "\n".join(listed[1][5].values())

# A finished order is rated once.
board(order(state=2, role=1, crafter="Bob", finished=12, stars="4.6"), order(id=9, state=2, role=1, crafter="Bob", rating=5), "C\tBob\t12\t4.6\t9")
mine = rows("mine")
mine[1][4][1][2]()
assert L.eval("#menu") == 6
L.execute("menu[2].func()")
assert sent() == ["rate", "7", "5"]
assert mine[2][4] is None
assert "12 finished, 4.6 of 5 stars" in rows("crafters")[1][2]

# The form sends every field in the server's order, and keeps what was typed when the order is refused.
L.globals().Answer("recipes\nR\t111\t50\tTitansteel Destroyer\tBlacksmithing\t8x Titansteel Bar, \t1\t10")
rows("post")[1][4][1][2]()
L.globals().Answer("looks\nK\t60\tOld Hammer")
L.execute(r'''
local q = named.EsteriaHousingRequestFrame
assert(q.recipe.personal and q.recipe.dust == 10)
q.audience = 2; q.look = q.looks[1]
named.EsteriaHousingRequestCrafter:SetText(" Bob Ray ")
named.EsteriaHousingRequestSkill:SetText("450")
named.EsteriaHousingRequestName:SetText("Dawnbreaker")
named.EsteriaHousingRequestText:SetText("For Ann")
buttons["Post Commission"].OnClick()
''')
assert sent() == ["post", "111", "1", "5000", "2", "Bob Ray", "450", "0", "Dawnbreaker", "For Ann", "60"], sent()
board(message="No other character has that name.")
assert not L.eval("named.EsteriaHousingRequestFrame.values.hidden")
L.execute('buttons["Post Commission"].OnClick()')
board()
assert L.eval("named.EsteriaHousingRequestFrame.values.hidden")

# Several at once can't be personal.
L.execute('named.EsteriaHousingBoardQuantity:SetText("3")')
rows("post")[1][4][1][2]()
L.execute('named.EsteriaHousingRequestName:SetText("Dawnbreaker"); buttons["Post Commission"].OnClick()')
assert sent() == ["post", "111", "3", "5000", "0", "", "0", "0", "", "", "0"], sent()
print("ok")
