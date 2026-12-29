"""Runs inn_window.lua against the skin test's fake glue layer: the button, picking characters, the limits, the camera
buttons, a second click on the selected portrait and Escape."""
import re
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).parent
# shortcut: reuses the skin test's harness by slicing its source, like test_fate_page.py.
HARNESS = re.search(r"HARNESS = r'''(.*?)'''", (HERE / "test_creator_skin.py").read_text(encoding="utf-8"), re.S).group(1)

L = LuaRuntime()
L.execute(HARNESS)
L.execute(r'''
store, actions, exits, stockClicks, readonly = { WOW_INN_WMO = "x.wmo", WOW_INN_CAST = "18" }, {}, 0, 0, false
function InnGetSetting(k) return store[k] end
function InnSetSetting(k, v) if readonly then return false end store[k] = v; return true end
ready = false
function InnReady() return ready end
function InnCamera(a) actions[#actions + 1] = a; return true end
function GetNumCharacters() return 40 end
function GetCharacterInfo(i) if i <= 40 then return i == 7 and "Hero Seven" or "Hero" .. i, "Human", "Mage", i end end
GlueParent = CreateFrame("Frame", "GlueParent")
CharacterSelectUI = CreateFrame("Frame", "CharacterSelectUI", GlueParent)
CharSelectCreateCharacterButton = CreateFrame("Button", "CharSelectCreateCharacterButton", CharacterSelectUI)
CharacterSelect = CreateFrame("Frame", "CharacterSelect"); CharacterSelect.selectedIndex = 3
function CharacterSelect_OnKeyDown(_, key) if key == "ESCAPE" then exits = exits + 1 end end
function CharacterSelectButton_OnClick() stockClicks = stockClicks + 1 end
fav = CreateFrame("Button"); fav:SetScript("OnClick", function() stockClicks = stockClicks + 1 end)
ECS = { UI = { favorites = { rows = { fav } } }, Row = { GetCharacter = function() return { realIndex = favIndex } end } }
''')
L.execute((HERE / "esteria_style.lua").read_text(encoding="utf-8"))
L.execute("(function()\n" + (HERE / "inn_window.lua").read_text(encoding="utf-8") + "\nend)()")
L.execute(r'''
local function check(cond, msg) if not cond then error("FAIL: " .. msg, 2) end print("ok  " .. msg) end
for _, o in ipairs(created) do local f = o._scripts.OnUpdate if f then f(o, 0.1) end end
local function open() CharacterSelectInnButton._scripts.OnClick() EsteriaInnFrame._scripts.OnShow(EsteriaInnFrame) end
local function row(name) for _, o in ipairs(created) do if rawget(o, "name") == name and o._shown then return o end end end
local function click(o) o._scripts.OnClick(o) end
local f
local cover = EsteriaInnCover
local function frame(t) cover._scripts.OnUpdate(cover, t) end
frame(5); check(cover._alpha == 1, "the view stays covered while the inn is not ready")
ready = true; frame(0.05); check(cover._alpha < 1 and cover._alpha > 0.8, "then the cover fades")
for _ = 1, 20 do frame(0.05) end; check(cover._alpha == 0, "and is gone")
ready = false; frame(1); check(cover._alpha == 0, "and does not come back by itself")
cover._scripts.OnShow(cover); check(cover._alpha == 1, "the next visit starts covered")
local count = GetNumCharacters; GetNumCharacters = function() return 0 end
frame(0.05); check(cover._alpha == 1, "no list yet: covered")
cover._scripts.OnEvent(cover); for _ = 1, 20 do frame(0.05) end; check(cover._alpha == 0, "an account without characters is not left in the dark")
GetNumCharacters = count
check(CharacterSelectInnButton ~= nil, "the button is there while the inn is on")
open(); f = EsteriaInnFrame
check(f.count:GetText() == 18 and row("Hero1") and not row("Hero29"), "shows the current number and the first page")
f._scripts.OnMouseWheel(f, -1)
check(row("Hero29") and not row("Hero1"), "the wheel turns the page")
f._scripts.OnMouseWheel(f, -1); check(row("Hero40"), "the last page is the end")
f._scripts.OnMouseWheel(f, 1)

click(row("Hero2")); click(row("Hero5"))
check(store.WOW_INN_STAY_NAMES == "Hero2,Hero5", "picks are saved in order")
click(f.only); check(store.WOW_INN_CAST_ONLY == "1", "only the picked ones")
click(row("Hero2")); click(row("Hero5"))
check(store.WOW_INN_STAY_NAMES == nil and store.WOW_INN_CAST_ONLY == nil, "no pick left also ends 'only'")

click(row("Hero Seven")); check(store.WOW_INN_STAY_NAMES == "Hero Seven", "a surname is kept")
click(row("Hero Seven")); check(store.WOW_INN_STAY_NAMES == nil, "and can be taken off again")
store.WOW_INN_STAY_NAMES = "Stranger"
store.WOW_INN_CAST = "1"
for i = 1, 26 do if row("Hero" .. i) then click(row("Hero" .. i)) end end
check(store.WOW_INN_CAST == "24", "picking more raises the number, up to 24")
local _, commas = string.gsub(store.WOW_INN_STAY_NAMES, ",", "")
check(commas == 24 and string.find(store.WOW_INN_STAY_NAMES, "^Stranger,"), "24 picks at most; another account's pick stays")
click(f.less); check(store.WOW_INN_CAST == "24", "the number does not go below the picks")
store.WOW_INN_STAY_NAMES = nil
click(f.less); check(store.WOW_INN_CAST == "23", "one fewer")

click(f.rotate); check(store.WOW_INN_ROTATE == "0", "coming and going off")
click(f.rotate); check(store.WOW_INN_ROTATE == nil, "and on again")
click(f.speeds[3]); check(store.WOW_INN_EXPLORE_SPEED == "6", "camera speed")
click(f.wider); check(store.WOW_INN_FOV == "70" and f.fov:GetText() == "70\194\176", "a wider view")
click(f.narrower); check(store.WOW_INN_FOV == nil, "the usual view is not stored")
for _ = 1, 20 do click(f.narrower) end; check(store.WOW_INN_FOV == "40", "40 degrees at least")
for _ = 1, 40 do click(f.wider) end; check(store.WOW_INN_FOV == "120", "120 degrees at most")
store.WOW_INN_VIEW_X, store.WOW_INN_VIEW_TZ = "1", "2"
click(f.forget); check(store.WOW_INN_VIEW_X == nil and store.WOW_INN_VIEW_TZ == nil and actions[#actions] == "home", "the usual start again")
readonly = true; click(f.more); check(string.find(f.note:GetText(), "could not be saved"), "a failed save is said")
readonly = false

local n = #actions
CharacterSelectButton_OnClick({ GetID = function() return 4 end })
check(#actions == n and stockClicks == 1, "another portrait only selects")
CharacterSelectButton_OnClick({ GetID = function() return 3 end })
check(#actions == n + 1 and actions[n + 1] == "focus" and stockClicks == 2, "the selected portrait again focuses")
favIndex = 3; fav._scripts.OnClick(fav, "RightButton"); check(#actions == n + 1, "right-click on a favorite does not")
fav._scripts.OnClick(fav, "LeftButton"); check(#actions == n + 2, "a favorite focuses too")
CharacterSelect_OnKeyDown(CharacterSelect, "ESCAPE"); check(exits == 0 and not f:IsShown(), "Escape closes the window first")
CharacterSelect_OnKeyDown(CharacterSelect, "ESCAPE"); check(exits == 1, "then leaves the screen")
''')
print("inn window: ok")
