"""Behavior check for the pet window (bank, training, codex) with UI mocks; does not prove native rendering or the server's rules."""
import sys
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "EsteriaCrates"))
from test_crates import MOCKS  # noqa: E402  shared frame/texture mocks

lua = LuaRuntime(unpack_returned_tuples=True)
lua.execute(MOCKS)
lua.execute(r'''
UIParent = CreateFrame("Frame")
function strsplit(sep, text)
    local parts = {}
    for part in (text .. sep):gmatch("(.-)" .. sep) do parts[#parts + 1] = part end
    return unpack(parts)
end
function GetSpellInfo(id) if id ~= 999 then return "Spell" .. id, "", "icon" .. id, id == 300 and 60 or 25 end end
function GetCursorPosition() return 0, 0 end
function HideUIPanel(f) f:Hide() end
PetStableFrame = CreateFrame("Frame"); PetStableFrame.shown = false
function PetStableFrame:HookScript(name, fn) self.scripts[name] = fn end
function tooltip()
    local tip = CreateFrame("Frame")
    tip.shown, tip.lines = false, {}
    function tip:HookScript(name, fn) self.scripts[name] = fn end
    function tip:AddLine(text) self.lines[#self.lines + 1] = text end
    function tip:AddDoubleLine(left, right) self.lines[#self.lines + 1] = left .. "=" .. right end
    function tip:GetItem() return "Pet Crate", self.link end
    function tip:Hover(link)
        self.scripts.OnTooltipCleared(self)
        self.lines, self.link, self.shown = {}, link, true
        self.scripts.OnTooltipSetItem(self)
    end
    function tip:Text() return table.concat(self.lines, "|") end
    return tip
end
GameTooltip, ItemRefTooltip = tooltip(), tooltip()
clock = 100
function GetTime() return clock end
date = os.date
PetFrame = CreateFrame("Frame")
getmetatable(PetFrame).__index = (function(was)
    return function(t, k)
        if k == "HookScript" then
            return function(self, name, fn)
                local old = self.scripts[name]
                self.scripts[name] = old and function(...) old(...); fn(...) end or fn
            end
        end
        if k == "GetStatusBarTexture" then return newObject end
        return was(t, k)
    end
end)(getmetatable(PetFrame).__index)
for i = 1, 2 do local b = CreateFrame("CheckButton", "PetActionButton" .. i); b.w = 30; function b:GetPoint() return "LEFT", nil, "RIGHT", 6, 0 end end
for i = 1, 10 do for _, part in ipairs({ "Icon", "Cooldown" }) do _G["EsteriaPet2Button" .. i .. part] = CreateFrame("Frame") end end
-- as much of DragonUI as its move mode needs
DragonUI = { db = { profile = { widgets = {} } }, editable = {}, UF = { GetFrameSkin = function() return { small = {} } end, ApplySkinPiece = function() end } }
function DragonUI.CreateUIFrame() local f = CreateFrame("Frame"); f.editorText = CreateFrame("Frame"); f.SetPoint = function(self, ...) self.at = { ... } end; return f end
function DragonUI:RegisterEditableFrame(info) self.editable[info.name] = info end
function DragonUI.SetEditorBoxScale() end
function DragonUI.RefreshPetFrame() end
function hooksecurefunc(t, name, fn) local was = t[name]; t[name] = function(...) was(...); fn(...) end end
function UnregisterUnitWatch(f) f.watched = false end
function InCombatLockdown() return fighting end
function UnitExists() return false end
function UnitIsDead() return dead end
function UnitPower() return 30 end
function UnitHealth() return 50 end
UnitHealthMax, UnitPowerMax, UnitPowerType = UnitHealth, UnitPower, function() return 2, "FOCUS" end
function UnitAffectingCombat() end
function SetPortraitTexture() end
function SetDesaturation(icon, grey) icon.grey = grey end
function AutoCastShine_AutoCastStart(shine) shine.on = true end
function AutoCastShine_AutoCastStop(shine) shine.on = false end
function CooldownFrame_SetTimer(cooldown, start, duration, on) cooldown.turns = (cooldown.turns or 0) + 1; cooldown.left = on == 1 and duration or 0 end
DEAD = "Dead"
DEFAULT_CHAT_FRAME = { AddMessage = function(_, text) chat = text end }
''')
lua.execute('function RegisterUnitWatch(f) watched = f; f.watched = true end')
for name in ("esteria_style.lua", "codex_data.lua", "pet2.lua", "pet2bar.lua", "crate.lua", "EsteriaPets.lua"):
    lua.execute((HERE / name).read_text(encoding="utf-8"))
lua.execute(r'''
function fire(event, ...) for _, f in ipairs(frames) do if f.scripts.OnEvent and (f ~= EsteriaPet2Bar or event == "PLAYER_LOGIN") then f.scripts.OnEvent(f, event, ...) end end end
function server(body, from) fire("CHAT_MSG_ADDON", "ESTPET", body, "WHISPER", from or "Tester") end
function last() return sent[#sent] and sent[#sent][2] end
function has(text)
    for _, t in ipairs(texts) do if rawget(t, "text") == text then return true end end
    return false
end
function rowNames()
    local names = {}
    for _, f in ipairs(frames) do if rawget(f, "item") and f.shown then names[#names + 1] = f.item.name end end
    return table.concat(names, ",")
end
function press(text)
    for _, f in ipairs(frames) do if rawget(f, "label") and f.label.text == text then f.scripts.OnClick(f); return end end
    error("no button " .. text)
end
function button(text)
    for _, f in ipairs(frames) do if rawget(f, "label") and f.label.text == text then return f end end
end
function pet(...) server("pet\t" .. table.concat({ ... }, "\t")) end
function list(place)
    server("list")
    pet(11, "B", 100, 80, 80, 0, 3, 1, 0, 0, "Wolf", "Timber Wolf", "Fang")
    pet(12, place, 200, 10, 80, 0, 1, 1, 1, 1, "Devilsaur", "King Mosh", "Mosh")
    pet(13, "S", 300, 40, 40, 25, 2, 0, 0, 2, "Spider", "Tarantula", "Webby")
    server("done")
end
''')
g = lua.globals()
check = lua.eval

# The Stable Master's window stays until the server has answered, then gives way to the bank.
lua.execute('PetStableFrame:Show()')
assert check('last()') == "list" and g.PetStableFrame.shown
lua.execute('list("A")')
assert not g.PetStableFrame.shown and g.EsteriaPetsFrame.shown, "the bank opens in the stable's place"
assert check('last()') == "list", "opening asks for a fresh list"
lua.execute('list("A")')

# The pet with you comes first, then the stable, then the bank; the first one is chosen and its sheet requested.
assert check('rowNames()') == "Mosh,Webby,Fang", check('rowNames()')
assert check('last()') == "sheet\t12"
assert check('has("Level 10 (reached 80)  ·  Tenacity  ·  Unhappy")'), "a pet held below its real level says so"
lua.execute(r'server("sheet\t12\t53508,999,61685")')
assert check('(function() for _, f in ipairs(frames) do if rawget(f, "spell") == 61685 and f.shown then return true end end end)()')
assert not check('(function() for _, f in ipairs(frames) do if rawget(f, "spell") == 999 then return true end end end)()')

# Someone else's whisper changes nothing.
lua.execute('server("list", "Stranger"); server("done", "Stranger")')
assert check('rowNames()') == "Mosh,Webby,Fang"

# Search looks at name, species and family.
lua.execute('EsteriaPetsSearch.text = "wolf"; EsteriaPetsSearch.scripts.OnTextChanged(EsteriaPetsSearch)')
assert check('rowNames()') == "Fang" and check('has("1 of 3")')
lua.execute('EsteriaPetsSearch.text = ""; EsteriaPetsSearch.scripts.OnTextChanged(EsteriaPetsSearch)')

# Storing locks the button until the server has answered, so a second click sends nothing.
lua.execute('press("Put in the bank")')
assert check('last()') == "store\t12"
before = check('#sent')
lua.execute('press("Put in the bank")')
assert check('#sent') == before and check('button("Put in the bank").enabled') is False
lua.execute(r'server("err\tYou can\'t do that in combat."); list("A")')
assert check('has("You can\'t do that in combat.")'), "the reason stays after the list is redrawn"
assert check('button("Put in the bank").enabled') is True

# Once it is in the bank the same button takes it out.
lua.execute('list("B")')
lua.execute('press("Take out")')
assert check('last()') == "take\t12", check('last()')

# A banked pet can come as the second one only beside a first; both places sort before the stable.
assert not check('button("As second pet").shown'), "no first pet is out"
lua.execute('list("A")')
lua.execute('for _, f in ipairs(frames) do if rawget(f, "item") and f.item.id == 11 then f.scripts.OnClick(f) end end')
assert check('button("As second pet").shown') and check('button("Take out").shown')
lua.execute('press("As second pet")')
assert check('last()') == "pair\t11", check('last()')
before = check('#sent')
lua.execute('press("Take out")')
assert check('#sent') == before, "one move at a time"
lua.execute('list("P")')
assert check('rowNames()') == "Mosh,Webby,Fang" and check('has("Second")')

# The second pet's frame is there while the pet is; only /pet2 orders it alone, never its stance.
assert check('watched ~= nil and watched == EsteriaPet2Frame')
lua.execute('SlashCmdList.ESTERIAPETTWO(" Attack ")')
assert check('last()') == "order\tattack"
lua.execute('SlashCmdList.ESTERIAPETTWO("passive")')
assert check('last()') == "order\tattack" and check('chat:find("/pet2 attack", 1, true)')

# DragonUI's move mode: under the pet frame until it is moved, back there on reset, never touched in combat.
lua.execute('''
two = EsteriaPet2Frame; two.SetPoint = function(self, ...) self.at = { ... } end
info = DragonUI.editable.PetFrame2; box = info.frame; function box:GetCenter() return 130.4, 220 end
function UIParent:GetCenter() return 100, 200 end
fire("PLAYER_LOGIN")
''')
assert check('two.at[2] == PetFrame and box.at[2] == two and info.isDefaultPosition()')
lua.execute('info.showTest()'); assert check('two.shown and not two.watched')
lua.execute('info.onNudge(); info.hideTest()')
assert check('two.at[2] == box and box.at[2] == UIParent and box.at[4] == 30 and box.at[5] == 20 and two.watched and not two.shown')
assert not check('info.isDefaultPosition()')
lua.execute('fighting = true; two.at = nil; DragonUI.RefreshPetFrame(); fire("PLAYER_REGEN_ENABLED")'); assert check('two.at') is None
lua.execute('fighting = false; fire("PLAYER_REGEN_ENABLED")'); assert check('two.at[2] == box')
lua.execute('info.resetPosition()'); assert check('two.at[2] == PetFrame and info.isDefaultPosition()')

# Its abilities have a bar of their own while it is there, asked for when it comes.
shown = '(function() local n = 0; for i = 1, 10 do if _G["EsteriaPet2Button" .. i].shown then n = n + 1 end end return n end)()'
lua.execute(r'EsteriaPet2Frame:Hide(); server("bar\t100:0:0,")')
assert not g.EsteriaPet2Bar.shown, "no pet, no bar"
lua.execute('EsteriaPet2Frame:Show()')
assert check('last()') == "bar"
before = check('#sent')
lua.execute('EsteriaPet2Bar.scripts.OnEvent(EsteriaPet2Bar, "PLAYER_LOGIN")')
assert check('#sent') == before + 1 and check('last()') == "bar", "after a reload the frame was there first"
lua.execute(r'server("bar\t100:0:0,200:1:0,300:2:8000,999:0:0,")')
one, two, three = (g[f"EsteriaPet2Button{i}"] for i in (1, 2, 3))
assert g.EsteriaPet2Bar.shown and check(shown) == 3, "a spell the client does not know is left out"
assert (one.corners.shown, two.corners.shown, two.shine.on, three.shine.on) == (False, True, False, True)
assert three.cooldown.left == 8 and not one.icon.grey and three.icon.grey, "too tired for the third"
turns = three.cooldown.turns
lua.execute(r'clock = clock + 2; server("bar\t100:0:1500,200:1:0,300:2:6000,")')
assert three.cooldown.turns == turns and one.cooldown.left == 1.5, "a cooldown that runs on is not started again"
lua.execute(r'server("bar\t100:0:0,200:1:0,300:2:0,")')
assert three.cooldown.left == 0 and one.cooldown.left == 0
lua.execute('EsteriaPet2Button1.scripts.OnClick(EsteriaPet2Button1, "LeftButton")')
assert check('last()') == "cast\t100"
before = check('#sent')
lua.execute('EsteriaPet2Button1.scripts.OnClick(EsteriaPet2Button1, "RightButton")')
assert check('#sent') == before, "nothing to switch"
for name, was in (("EsteriaPet2Button2", "auto\t200\t1"), ("EsteriaPet2Button3", "auto\t300\t0")):
    lua.execute(f'{name}.scripts.OnClick({name}, "RightButton")')
    assert check('last()') == was
lua.execute('dead = true; EsteriaPet2Bar.scripts.OnUpdate(EsteriaPet2Bar, 1)')
assert one.icon.grey, "a dead pet casts nothing"
lua.execute(r'server("bar\t")')
assert not g.EsteriaPet2Bar.shown
lua.execute(r'server("bar\t100:0:0,"); EsteriaPet2Frame:Hide()')
assert not g.EsteriaPet2Bar.shown, "it goes with the pet"

# Any pet can be boxed, one move at a time.
lua.execute('list("A"); press("Box")')
assert check('last()') == "box\t11", check('last()')
before = check('#sent')
lua.execute('press("Box")')
assert check('#sent') == before
lua.execute('list("A")')

# The Pet Bank spell opens the window; no slash command does.
lua.execute('EsteriaPetsFrame:Hide(); server("open")')
assert g.EsteriaPetsFrame.shown and check('SlashCmdList.ESTERIAPETS') is None
lua.execute('list("A")')

# A pet's past: its own side of the sheet, counts in the server's order.
lua.execute(r'server("history\t11\tMira\t0\t3\t1234,20,1,2,5,7,1500000,20500,40,900,6,3520,93780")')
for text in ("Mira", "Before records began", "3", "1234", "1.5M", "20.5K", "2.0 miles", "1 d 2 h"):
    assert check(f'has("{text}")'), text
lua.execute('press("History")')
assert check('button("Stats") ~= nil') and check('button("History")') is None
lua.execute('press("Stats")')

# A crate's tooltip asks once, is filled in when the answer comes, and knows it from then on.
CRATE = "|Hitem:3450300:0:0:0:0:0:0:77:80|h[Pet Crate]|h"
g.CRATE = CRATE
before = check('#sent')
lua.execute('GameTooltip:Hover("|Hitem:25:0:0:0:0:0:0:77:80|h[Worn Shortsword]|h")')
assert check('#sent') == before, "only crates are asked about"
lua.execute('GameTooltip:Hover(CRATE)')
assert check('last()') == "crate\t77"
lua.execute('GameTooltip:Hover(CRATE)')
assert check('#sent') == before + 1
lua.execute(r'server("crate\t77\t80\tFang\tTimber Wolf\tWolf\t1\t31,0,16,5,20,8\t10,0,0,0,0,0\t15,0,3,1,3,1")')
assert check('GameTooltip:Text()') == "", "not without the past"
lua.execute(r'server("past\t77\tMira\t86400\t2\t9,0,0,0,1,0,0,0,0,0,0,0,60")')
text = check('GameTooltip:Text()')
for part in ("Fang=Level 80", "Timber Wolf  ·  Wolf  ·  Exotic", "Health=31  |cffe8c46b+10|r  (15%)", "Attack=0  (0%)",
             "First owner=Mira", "Owners so far=2", "Kills=9", "Raid bosses=1"):
    assert part in text, (part, text)
assert "Deaths" not in text, "what never happened is left out"
lua.execute(r'server("past\t77\tMira\t86400\t2\t9,0,0,0,1,0,0,0,0,0,0,0,60")')
assert check('GameTooltip:Text()') == text, "never twice on one tooltip"
lua.execute('ItemRefTooltip:Hover(CRATE)')
assert check('ItemRefTooltip:Text()') == text and check('last()') == "crate\t77"
lua.execute(r'GameTooltip:Hover((CRATE:gsub(":77:", ":78:"))); server("crate\t78")')
assert check('GameTooltip:Text()') == "This crate is empty."

# A long list scrolls.
lua.execute(r'''
server("list")
for i = 1, 200 do pet(1000 + i, "B", 100, 80, 80, 0, 3, 1, 0, 0, "Wolf", "Timber Wolf", ("Wolf%03d"):format(i)) end
server("done")
EsteriaPetsSlider:SetValue(999)
''')
assert check('rowNames()').endswith("Wolf200") and check('rowNames()').startswith("Wolf187"), check('rowNames()')

# An empty bank explains itself.
lua.execute('server("list"); server("done")')
assert check('rowNames()') == "" and check('has("Tame a creature and it will show up here.")')

# Values and training: ranks can be spent only while the pet is out, and only up to 10 in one stat.
lua.execute('list("A")')
lua.execute(r'server("genes\t12\t31,0,16,5,20,8\t10,0,3,0,0,0\t15,0,6,1,3,1\t525\t14\t600\t1")')
trainable = '(function() local n = 0; for _, f in ipairs(frames) do if rawget(f, "train") and f.shown and f.train.shown then n = n + 1 end end return n end)()'
assert check(trainable) == 5, check(trainable)
assert check('has("Trained 13 of 25  ·  1 to spend")')
lua.execute('for _, f in ipairs(frames) do if rawget(f, "train") and f.value.text == 16 then f.train.scripts.OnClick(f.train) end end')
assert check('last()') == "train\t12\t2", check('last()')
lua.execute('press("Forget")')
assert check('popups[#popups].a') == "Mosh" and check('popups[#popups].b') == 10
lua.execute('StaticPopupDialogs.ESTERIA_PET_FORGET.OnAccept(nil, popups[#popups].data)')
assert check('last()') == "untrain\t12"
lua.execute(r'server("genes\t12\t31,0,16,5,20,8\t10,0,4,0,0,0\t15,0,7,1,3,1\t530\t14\t600\t1")')
assert check(trainable) == 0 and check('has("Trained 14 of 25  ·  next after 70 more effort")')
lua.execute(r'server("genes\t12\t31,0,16,5,20,8\t0,0,0,0,0,0\t5,0,3,1,3,1\t530\t14\t600\t0")')
assert check(trainable) == 0 and check('has("Trained 0 of 25  ·  14 to spend once it is with you")')

# The codex lists only the kinds this character can tame.
lua.execute('press("Pet Codex")')
assert check('last()') == "codex"
lua.execute(r'server("codex\t0"); server("seen\t")')
assert check('rowNames()') == "" and check('has("Learn Tame Beast or another taming ability in My Build first.")')
lua.execute(r'''
first = {}
for _, e in ipairs(EsteriaPetsCodex) do first[e[2]] = first[e[2]] or e; if e[2] == "Demon" then demons = (demons or 0) + 1 end end
server("codex\t32"); server("seen\t" .. first.Demon[1])
''')
assert check('has("1 of " .. demons)') and check('last()') == "look\t" + str(check('first.Demon[5]'))
assert check('has(first.Demon[4])') and not check('has(first.Beast[4])')
lua.execute('press("Pet Codex")')
assert check('last()').startswith("look"), "the open tab does nothing"
lua.execute('EsteriaPetsSearch.text = "recorded"; EsteriaPetsSearch.scripts.OnTextChanged(EsteriaPetsSearch)')
assert check('rowNames()') == check('first.Demon[4]')
lua.execute('EsteriaPetsSearch.text = "missing"; EsteriaPetsSearch.scripts.OnTextChanged(EsteriaPetsSearch); missing = EsteriaPetsCodex[#EsteriaPetsCodex]')
lua.execute(r'for _, e in ipairs(EsteriaPetsCodex) do if e[2] == "Demon" and e ~= first.Demon then another = e end end; server("new\t" .. another[1])')
assert check('chat:find(another[4], 1, true)') and check('has("2 of " .. demons)')

# Losing the bank's updates while the codex is open changes nothing on it.
names = check('rowNames()')
lua.execute('list("A")')
assert check('rowNames()') == names

# The dots: the choice is remembered and sent again at the next login.
lua.execute('press("Missing species on the minimap: on")')
assert check('last()') == "track\t0" and g.EsteriaPetsNoDots
lua.execute('fire("PLAYER_LOGIN")')
assert check('last()') == "track\t0"
lua.execute('press("Missing species on the minimap: off")')
assert check('last()') == "track\t1" and not g.EsteriaPetsNoDots

# The catalogue itself: complete rows, no species twice, every kind present.
lua.execute(r'''
ids, kinds = {}, 0
for _, e in ipairs(EsteriaPetsCodex) do
    assert(#e == 10 and not ids[e[1]] and e[5] > 0 and e[6] <= e[7] and e[8] ~= "", e[4]); ids[e[1]] = true
end
for _ in pairs(first) do kinds = kinds + 1 end
''')
assert check('kinds') == 7
print("EsteriaPets: all checks passed")
