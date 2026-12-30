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
function GetSpellInfo(id) if id ~= 999 then return "Spell" .. id, "", "icon" .. id end end
function GetCursorPosition() return 0, 0 end
function HideUIPanel(f) f:Hide() end
PetStableFrame = CreateFrame("Frame"); PetStableFrame.shown = false
function PetStableFrame:HookScript(name, fn) self.scripts[name] = fn end
DEFAULT_CHAT_FRAME = { AddMessage = function(_, text) chat = text end }
''')
lua.execute('function RegisterUnitWatch(f) watched = f end')
for name in ("esteria_style.lua", "codex_data.lua", "pet2.lua", "EsteriaPets.lua"):
    lua.execute((HERE / name).read_text(encoding="utf-8"))
lua.execute(r'''
function fire(...) for _, f in ipairs(frames) do if f.scripts.OnEvent then f.scripts.OnEvent(f, ...) end end end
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

# Orders for the second pet: buttons and /pet2 alike, and the stance the server reports is marked.
assert check('watched ~= nil and watched == EsteriaPet2Frame')
lua.execute('SlashCmdList.ESTERIAPETTWO(" Attack ")')
assert check('last()') == "order\tattack"
lua.execute('SlashCmdList.ESTERIAPETTWO("dance")')
assert check('last()') == "order\tattack" and check('chat:find("/pet2 attack", 1, true)')
lua.execute('server("order\\tpassive")')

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
