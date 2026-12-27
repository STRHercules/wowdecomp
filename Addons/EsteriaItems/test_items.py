"""Behavior check for the bespoke items addon with UI mocks; does not prove native rendering or the server's rules."""
import sys
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "EsteriaCrates"))
from test_crates import MOCKS  # noqa: E402  shared frame/texture mocks

lua = LuaRuntime(unpack_returned_tuples=True)
lua.execute(MOCKS)
lua.execute(r'''
hooks = {}
function hooksecurefunc(name, fn)
    local old = _G[name]
    _G[name] = function(...) if old then old(...) end fn(...) end
end
local function tooltip()
    local t = CreateFrame("GameTooltip")
    t.HookScript = function(self, name, fn) self.scripts[name] = fn end
    t.GetItem = function(self) return "x", self.link end
    t.SetBackdropBorderColor = function(self, r) self.border = r end
    return t
end
UIParent = CreateFrame("Frame")
GameTooltip, ItemRefTooltip, ShoppingTooltip1, ShoppingTooltip2 = tooltip(), tooltip(), tooltip(), tooltip()
TOOLTIP_DEFAULT_COLOR = { r = 1, g = 1, b = 1 }
function SetItemRef() end
function GetTradePlayerItemLink() return LINK end
function GetTradeTargetItemLink() return nil end
function TradeFrame_UpdatePlayerItem() TradePlayerItem1Name:SetText("Sword") end
function TradeFrame_UpdateTargetItem() end
TradePlayerItem1Name = newObject()
chat = {}; DEFAULT_CHAT_FRAME = { AddMessage = function(_, text) table.insert(chat, text) end }
GetItemInfo = function(link) return "Sword", nil, 4 end
LINK = "|cffa335ee|Hitem:500:0:0:0:0:0:0:42:80|h[Sword]|h|r"

identities = { [42] = { name = "Dawnbreaker", description = "", creator = "Smith", label = 1, serial = 3 } }
function EsteriaItems_GetIdentity(id, item, suffix) return item == 500 and identities[id] or nil end
requested, looked, written, reported = 0, {}, nil, nil
function EsteriaItems_RequestList() requested = requested + 1 end
function EsteriaItems_RequestLooks(id, search) table.insert(looked, { id, search }) end
function EsteriaItems_Personalize(...) written = { ... } end
function EsteriaItems_Report(id) reported = id end
function EsteriaItems_GetList() return 10, { { id = 42, item = 500, serial = 3 } } end
function EsteriaItems_GetLooks() return 42, 1, { 700 } end
''')
for name in ("esteria_style.lua", "EsteriaItems.lua", "Familiar.lua"):
    lua.execute((HERE / name).read_text(encoding="utf-8"))
lua.execute(r'''
function fire(...) for _, f in ipairs(frames) do if f.scripts.OnEvent then f.scripts.OnEvent(f, ...) end end end
function buttonNamed(text)
    for _, f in ipairs(frames) do if rawget(f, "label") and f.label.text == text then return f end end
end
function find(field, value) for _, f in ipairs(frames) do if rawget(f, field) == value then return f end end end
''')
g = lua.globals()

# Names in other windows: the real one first, the custom one after it.
lua.execute('TradeFrame_UpdatePlayerItem(1)')
assert lua.eval('TradePlayerItem1Name.text') == 'Sword "Dawnbreaker"', lua.eval('TradePlayerItem1Name.text')

# Mastercraft border, put back when the tooltip shows something else.
lua.execute('GameTooltip.link = LINK; GameTooltip.scripts.OnTooltipSetItem(GameTooltip)')
assert abs(lua.eval('GameTooltip.border') - 0.91) < 1e-6
lua.execute('GameTooltip.scripts.OnTooltipCleared(GameTooltip)')
assert lua.eval('GameTooltip.border') == 1

# Report shows on a linked item with a text, and not on a random-suffix item or another kind of link.
lua.execute('SetItemRef("item:500:0:0:0:0:0:0:42:80")')
assert lua.eval('buttonNamed("Report text").shown')
lua.execute('''local b = buttonNamed("Report text"); b.scripts.OnClick(b)
StaticPopupDialogs.ESTERIA_ITEMS_REPORT.OnAccept(nil, popups[#popups].data)''')
assert g.reported == 42
for link in ("item:500:0:0:0:0:0:-7:42:80", "item:500:0:0:0:0:0:0:0:80", "player:Someone"):
    lua.execute(f'SetItemRef("{link}")')
    assert not lua.eval('buttonNamed("Report text").shown'), link

# The window: list, pick, look, finish.
lua.execute('EsteriaItems_Open(); fire("ESTERIA_ITEMS_LIST")')
assert g.EsteriaItemsFrame.shown and g.requested == 1
finish = 'buttonNamed("Finish item")'
assert not lua.eval(finish + '.enabled'), "nothing picked yet"
lua.execute('''local row; for _, f in ipairs(frames) do if rawget(f, "entry") then row = f end end
row.scripts.OnClick(row); fire("ESTERIA_ITEMS_LOOKS")''')
assert g.looked[1][1] == 42
assert not lua.eval(finish + '.enabled'), "nothing written yet"
lua.execute('local cell = find("item", 700); cell.scripts.OnClick(cell)')
assert lua.eval(finish + '.enabled'), "a look alone is enough"
lua.execute(f'local b = {finish}; b.scripts.OnClick(b)')
assert g.written is None, "asks before the one chance is used"
lua.execute('StaticPopupDialogs.ESTERIA_ITEMS_PERSONALIZE.OnAccept(nil, popups[#popups].data)')
assert list(g.written.values()) == [42, 700, "", ""], list(g.written.values())

# A refusal keeps the choice; success clears it and asks for the list again.
lua.execute('fire("ESTERIA_ITEMS_RESULT", 3, 42, 6)')
assert lua.eval(finish + '.enabled')
lua.execute('fire("ESTERIA_ITEMS_RESULT", 3, 42, 0)')
assert not lua.eval(finish + '.enabled') and g.requested == 2

# An engraving's own color goes before the Mastercraft gold.
lua.execute('''identities[42].frame = 0x336699
GameTooltip.scripts.OnTooltipSetItem(GameTooltip)''')
assert abs(lua.eval('GameTooltip.border') - 0x33 / 255) < 1e-6

# Familiar gear: pick an item, see what is open, choose, take off, and pay for an engraving only after a question.
lua.execute(r'''
chosen, hidden, asked = {}, nil, 0
function EsteriaItems_RequestFamiliar() fire("ESTERIA_ITEMS_FAMILIAR") end
function EsteriaItems_GetFamiliar() return { { id = 42, item = 500, points = 1600, next = 6000, tier = "Trusted" } } end
function EsteriaItems_RequestChoices(id) asked = asked + 1; fire("ESTERIA_ITEMS_CHOICES") end
function EsteriaItems_GetChoices()
    return { id = 42, dust = 25, kills = 700, bosses = 3, duels = 0, hidden = false,
        { kind = 1, id = 1, state = 2, text = "the Tested", needs = "Trusted, 500 kills" },
        { kind = 1, id = 2, state = 0, text = "the Relentless", needs = "Trusted, 5000 kills" },
        { kind = 2, id = 4, state = 1, text = "Let them come.", needs = "Bonded" } }
end
function EsteriaItems_Choose(...) table.insert(chosen, { ... }) end
function EsteriaItems_Hide(id, on) hidden = { id, on } end
EsteriaItems_OpenFamiliar()
local row; for _, f in ipairs(frames) do if rawget(f, "tier") then row = row or f end end
row.scripts.OnClick(row)
function lineNamed(text) for _, f in ipairs(frames) do if rawget(f, "note") and f.label.text == text then return f end end end
function click(text) local l = lineNamed(text); l.scripts.OnClick(l) end
''')
assert g.asked == 1
assert lua.eval('lineNamed("TITLES") ~= nil and lineNamed("GLOWS") == nil')
assert lua.eval('lineNamed("ENGRAVINGS").note.text') == "25 Relic Dust each"
assert lua.eval('lineNamed("the Relentless").note.text') == "Trusted, 5000 kills"
lua.execute('click("the Relentless"); click("TITLES")')
assert lua.eval('#chosen') == 0, "locked rows and headings do nothing"
lua.execute('click("the Tested")')
assert list(lua.eval('chosen[1]').values()) == [42, 1, 0], "a second click takes it off"
lua.execute('click("Let them come.")')
assert lua.eval('#chosen') == 1, "asks before dust is spent"
lua.execute('StaticPopupDialogs.ESTERIA_ITEMS_ENGRAVE.OnAccept(nil, popups[#popups].data)')
assert list(lua.eval('chosen[2]').values()) == [42, 2, 4]
lua.execute('local b = buttonNamed("Hide my name"); b.scripts.OnClick(b)')
assert list(g.hidden.values()) == [42, True]
lua.execute('fire("ESTERIA_ITEMS_RESULT", 7, 42, 6)')
assert g.asked == 2 and lua.eval('EsteriaFamiliarFrame.shown')

# Cosmic, Astral and Vanity tooltips: own border, stars for Astral only, drift for Cosmic unless motion is reduced.
lua.execute(r'''
quality = 8
local info = GetItemInfo
function GetItemInfo(...) return "Thing", nil, quality end
function GetItemQualityColor(q) return q / 100, 0, 0, "ffffffff" end
function plainLink() return "Thing", "item:500:0:0:0:0:0:0:0:80" end
GameTooltip.GetItem = plainLink
function hover(q) GameTooltip.scripts.OnTooltipCleared(GameTooltip); quality = q; GameTooltip.scripts.OnTooltipSetItem(GameTooltip) end
function tick() local art = GameTooltip.esteriaArt; art.scripts.OnUpdate(art) end
hover(5); assert(not GameTooltip.esteriaArt)
hover(8); assert(GameTooltip.border == 0.08 and not GameTooltip.esteriaArt.stars[1].shown)
tick(); assert(GameTooltip.border ~= 0.08)
EsteriaStyle.reduceMotion = true; hover(8); tick(); assert(GameTooltip.border == 0.08)
EsteriaStyle.reduceMotion = nil; hover(9); tick(); assert(GameTooltip.border == 0.09 and GameTooltip.esteriaArt.stars[4].shown)
hover(10); tick(); assert(GameTooltip.border == 0.1 and not GameTooltip.esteriaArt.stars[4].shown)
hover(4); assert(not GameTooltip.esteriaArt.shown)
''')
print("EsteriaItems: all checks passed")
