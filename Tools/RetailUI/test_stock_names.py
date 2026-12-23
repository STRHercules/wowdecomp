"""EsteriaRetailUI must not write a stock global or widget method: stock code reading one would run tainted.

    python test_stock_names.py [built EsteriaRetailUI folder]

Runs the real Compat files on mock widgets (issecurevariable here means "still the stock value, or only post-hooked"),
and checks the Retail-named versions and the friends window routing. With a built addon it also runs retail's color.lua
and looks for stock names assigned by any file. Does not prove in-game rendering.
"""
import re
import sys
from pathlib import Path

from lupa.lua51 import LuaRuntime

COMPAT = Path(__file__).resolve().parents[2] / "Addons" / "EsteriaRetailUI" / "Compat"

MOCKS = r'''
unpack = unpack or table.unpack
UIPanelWindows, SlashCmdList, stockValue, hooked = {}, {}, {}, {}
log = {}
function DevHarness_Log(text) log[#log + 1] = text end
local common = { "Show", "Hide", "IsShown", "GetParent", "SetScript", "GetScript", "HookScript", "GetObjectType",
	"SetAttribute", "GetRect", "GetWidth", "GetHeight", "GetNumPoints", "GetPoint", "ClearAllPoints", "SetPoint", "SetAlpha",
	"GetFrameLevel", "SetWidth", "RegisterEvent", "UnregisterEvent", "UnregisterAllEvents" }
local extra = {
	FontString = { "SetText", "SetFormattedText", "GetStringWidth", "GetFont" },
	Texture = { "SetTexCoord", "SetTexture", "GetDrawLayer", "SetRotation", "RetailGetAtlas", "RetailSetAtlas" },
	Button = { "SetText", "SetFormattedText" }, GameTooltip = { "SetText" }, EditBox = { "SetText" }, Font = {},
}
local impl = {
	Show = function(s) if not s.shown then s.shown = true; if s.scripts.OnShow then s.scripts.OnShow(s) end end end,
	Hide = function(s) if s.shown then s.shown = false; if s.scripts.OnHide then s.scripts.OnHide(s) end end end,
	IsShown = function(s) return s.shown end, GetParent = function(s) return s.parent end,
	SetScript = function(s, k, f) s.scripts[k] = f end, GetScript = function(s, k) return s.scripts[k] end,
	HookScript = function(s, k, f) local o = s.scripts[k]; s.scripts[k] = function(...) if o then o(...) end f(...) end end,
	GetObjectType = function(s) return s.kind end, SetAttribute = function(s, k, v) s.attributes[k] = v end,
	SetText = function(s, t) s.text = t end, SetFormattedText = function(s, f, ...) s.text = f:format(...) end,
	SetTexCoord = function(s, ...) s.coords = { ... } end, GetDrawLayer = function() return "ARTWORK" end,
	GetRect = function() return 1, 2, 3, 4 end, RetailGetAtlas = function(s) return s.atlas end,
	GetNumPoints = function(s) return #s.points end, GetPoint = function(s, i) return unpack(s.points[i or 1]) end,
	GetWidth = function(s) return s.w or 10 end, GetHeight = function(s) return s.h or 10 end,
	GetStringWidth = function(s) return #(s.text or "") end, SetWidth = function(s, w) s.w = w end,
	GetFrameLevel = function() return 1 end,
}
local tables = {}
local function new(kind, parent)
	if not tables[kind] then
		local methods = {}
		for _, list in ipairs({ common, extra[kind] or {} }) do
			for _, name in ipairs(list) do
				local f = impl[name] or function() end
				methods[name] = function(...) return f(...) end
			end
		end
		if kind ~= "FontString" and kind ~= "Texture" and kind ~= "Font" then
			methods.CreateTexture = function(s) return new("Texture", s) end
			methods.CreateFontString = function(s) return new("FontString", s) end
			methods.CreateAnimationGroup = function(s) return new("AnimationGroup", s) end
		end
		if kind == "AnimationGroup" then methods.CreateAnimation = function(s, k) return new(k, s) end end
		tables[kind] = { __index = methods }
		stockValue[methods] = {}
		for name, f in pairs(methods) do stockValue[methods][name] = f end
	end
	return setmetatable({ kind = kind, parent = parent, scripts = {}, attributes = {}, points = {}, shown = false }, tables[kind])
end
frames = {}
function CreateFrame(kind, name, parent) local f = new(kind, parent); frames[#frames + 1] = f; if name then _G[name] = f end return f end
function CreateFont() return new("Font") end
function EnumerateFrames() end
function hooksecurefunc(t, name, hook)
	if type(t) == "string" then t, name, hook = _G, t, name end
	local old = t[name]
	t[name] = function(...) local r = { old(...) }; hook(...); return unpack(r) end
	if stockValue[t] and stockValue[t][name] == old then stockValue[t][name] = t[name] end
end
function issecurevariable(t, name)
	if type(t) == "string" then t, name = _G, t end
	if rawget(t, name) == stockValue[t][name] then return true end
	return false, "EsteriaRetailUI"
end
function ShowUIPanel(f) f:Show() end
function HideUIPanel(f) f:Hide() end
function PanelTemplates_GetSelectedTab(f) return f.selectedTab end
function PanelTemplates_SetTab(f, tab) f.selectedTab = tab end
function IsInGuild() return inGuild end
NORMAL_FONT_COLOR, NORMAL_FONT_COLOR_CODE = { r = 1, g = 0.82, b = 0 }, "|cffffd200"
RetailGetAtlasInfo = function(name)
	if name == "piece" then
		return { filename = "a.blp", width = 32, height = 32, leftTexCoord = 0, rightTexCoord = 0.5, topTexCoord = 0, bottomTexCoord = 0.5 }
	end
end
FriendsFrame = CreateFrame("Frame"); FriendsFrame.selectedTab = 1
-- The stock 3.3.5a function's behaviour.
function ToggleFriendsFrame(tab)
	if not tab then
		if FriendsFrame:IsShown() then HideUIPanel(FriendsFrame) else ShowUIPanel(FriendsFrame) end
	else
		if tab == 3 and not IsInGuild() then return end
		if tab == PanelTemplates_GetSelectedTab(FriendsFrame) and FriendsFrame:IsShown() then HideUIPanel(FriendsFrame) return end
		PanelTemplates_SetTab(FriendsFrame, tab)
		ShowUIPanel(FriendsFrame)
	end
end
stockValue[_G] = {}
for name, value in pairs(_G) do stockValue[_G][name] = value end
'''

CHECKS = r'''
local written = EsteriaRetailUI.WrittenStockNames()
assert(#written == 0, "stock names written: " .. table.concat(written, " "))
assert(log[#log] == "EsteriaRetailUI wrote 0 stock names", log[#log])

local parent = CreateFrame("Button")
local text, picture = parent:CreateFontString(), parent:CreateTexture()
text:SetText("|A:piece:14:14|a"); assert(text.text == "|A:piece:14:14|a", "stock SetText is untouched")
text:RetailSetText("x |A:piece:14:14|a"); assert(text.text == "x |Ta:14:14:0:0:64:64:0:32:0:32|t", text.text)
text:RetailSetFormattedText("%s |A:piece:14:14|a", "y"); assert(text.text:find("^y |Ta:"), text.text)
text:RetailSetFormattedText("%d%%", 5); assert(text.text == "5%")
text:RetailSetTextToFit("abc"); assert(text.text == "abc" and text.w == 3)
GetFontStringMetatable().__index.SetText(text, "|A:piece:14:14|a"); assert(text.text:find("^|Ta:"), text.text)
assert(GetFontStringMetatable().__index.GetStringWidth(text) > 0)
parent:RetailSetText("button"); assert(parent.text == "button", "other widgets have the Retail name too")
picture.atlas = "piece"; picture:RetailSetTexCoord(0, 1, 0, 1); assert(not picture.coords, "keeps the atlas piece")
picture:RetailSetTexCoord(1, 0, 0, 1); assert(picture.coords[1] == 1)
picture:SetTexCoord(0, 1, 0, 1); assert(picture.coords[1] == 0, "stock SetTexCoord is untouched")
local _, level = picture:RetailGetDrawLayer(); assert(level == 0)
assert(select("#", picture:GetDrawLayer()) == 1)
assert(parent:RetailGetRect() == 1 and picture:RetailGetRect() == 1)
parent.GetElementDescription = true; picture.points = { { "LEFT", nil, "LEFT", 5, 0 } }
assert(picture:RetailGetRect() == 5, "menu regions are measured from their anchors"); assert(picture:GetRect() == 1)

-- The friends window: the stock window never stays up, and each entry point does what it did.
local function nextFrame() for _, f in ipairs(frames) do if f.shown and f.scripts.OnUpdate then f.scripts.OnUpdate(f, 0) end end end
local function state() nextFrame(); assert(not FriendsFrame.shown); return (friends.shown and "F" .. friends.selectedTab or "-") .. (communities.shown and "C" or "-") end
local function expect(want, what) local got = state(); assert(got == want, what .. ": " .. got) end
ToggleFriendsFrame(); expect("F1-", "O opens")
ToggleFriendsFrame(); expect("--", "O closes")
ToggleFriendsFrame(5); expect("F3-", "raid tab")
friends:Hide(); inGuild = nil
ToggleFriendsFrame(3); expect("-C", "J without a guild opens communities")
ToggleFriendsFrame(3); expect("--", "J closes")
inGuild = true
ToggleFriendsFrame(3); expect("-C", "J in a guild"); ToggleFriendsFrame(3); expect("--", "J in a guild closes")
ToggleFriendsFrame(); expect("F1-", "O after J is the friends window, not the guild"); friends:Hide()
ToggleFriendsFrame(4); expect("--", "the chat tab stays shut")
PanelTemplates_SetTab(FriendsFrame, 2); ShowUIPanel(FriendsFrame); expect("F2-", "who results")
friends:Hide(); PanelTemplates_SetTab(FriendsFrame, 3); ShowUIPanel(FriendsFrame); expect("-C", "guild roster command")
assert(FriendsFrame.attributes["UIPanelLayout-defined"] and not FriendsFrame.attributes["UIPanelLayout-enabled"])
'''

RETAIL = r'''
friends, communities = CreateFrame("Frame"), CreateFrame("Frame")
RetailFriendsFrame, RetailCommunitiesFrame = friends, communities
friends.selectedTab = 1
function RetailPanelTemplates_SetTab(f, tab) f.selectedTab = tab end
function RetailFriendsFrame_OnShow() end
function RetailToggleFriendsFrame(tab)
	if friends.shown and (not tab or tab == friends.selectedTab) then friends:Hide() return end
	friends.selectedTab = tab or 1; friends:Show()
end
function RetailCreateColor(r, g, b, a) return { r = r, g = g, b = b, a = a, GenerateHexColorMarkup = function() return "code" end } end
'''


def main(built=None):
    lua = LuaRuntime()
    load = lua.eval("function(source, name) assert(loadstring(source, name))() end")

    def run(path):
        load(path.read_text(encoding="utf-8"), "@" + path.name)

    lua.execute(MOCKS)
    run(COMPAT / "Guard.lua")
    for name in ("Colors.lua", "Widgets.lua", "Events.lua"):
        run(COMPAT / name)
    lua.execute(RETAIL)
    if built:
        core = (COMPAT / "Providers" / "Core.lua").read_text(encoding="utf-8")
        lua.execute("RetailC_UIColor = {}\n" + core[core.index("RetailC_UIColor.GetColors"):core.index("\nend") + 4])
        color = next(built.glob("retail/blizzard_sharedxmlbase/color.lua")).read_text(encoding="utf-8")
        lua.execute("function GetCurrentEnvironment() return _G end\n" + color[color.rindex("\ndo"):])
        assert lua.eval("RetailNORMAL_FONT_COLOR.r == 1 and RetailNORMAL_FONT_COLOR_CODE == 'code'")
        assert lua.eval("NORMAL_FONT_COLOR.GenerateHexColorMarkup == nil")
        colors = set(re.findall(r'^\t\{ "(\w+)"', (COMPAT / "Colors.lua").read_text(encoding="utf-8"), re.M))
        assert len(colors) > 300
        pattern = re.compile(r"(?<![\w.])(?:%s)(?:_CODE)?\b" % "|".join(sorted(colors, key=len, reverse=True)))
        for path in (built / "retail").rglob("*.lua"):
            code = re.sub(r"--\[(=*)\[.*?\]\1\]|--[^\n]*", "", path.read_text(encoding="utf-8", errors="replace"), flags=re.S)
            found = pattern.search(code)
            assert not found, f"{path}: {found.group(0)} is not a Retail name"
        for path in (built / "retail").rglob("*.xml"):
            found = re.search(r'\bcolor="(?!Retail)\w+"', path.read_text(encoding="utf-8", errors="replace"))
            assert not found or found.group(0)[7:-1] not in colors, f"{path}: {found.group(0)}"
    run(COMPAT / "Glue.lua")
    run(COMPAT / "Report.lua")
    lua.execute(CHECKS)

    # The report does find a replaced method and global.
    lua.execute('EsteriaRetailUI.widgetTypes.FontString.SetText = function() end; ToggleFriendsFrame = function() end')
    assert lua.eval('table.concat(EsteriaRetailUI.WrittenStockNames(), " ")') == "FontString:SetText ToggleFriendsFrame"
    print("EsteriaRetailUI writes no stock names" + (" (built addon checked)" if built else ""))


if __name__ == "__main__":
    main(Path(sys.argv[1]) if len(sys.argv) > 1 else None)
