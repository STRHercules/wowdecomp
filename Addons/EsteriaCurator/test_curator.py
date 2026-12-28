"""Behavior check for the Curator window with UI mocks; does not prove native rendering or the server's rules."""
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
chat = {}; DEFAULT_CHAT_FRAME = { AddMessage = function(_, text) table.insert(chat, text) end }
function GetItemInfo(link) return "Sword", link, 4 end
function GetItemQualityColor() return 1, 1, 1, "|cffa335ee" end
function UnitLevel() return 80 end
function StaticPopup_Hide(name) hidden = name end
''')
for name in ("esteria_style.lua", "EsteriaCurator.lua"):
    lua.execute((HERE / name).read_text(encoding="utf-8"))
lua.execute(r'''
function fire(...) for _, f in ipairs(frames) do if f.scripts.OnEvent then f.scripts.OnEvent(f, ...) end end end
function server(body, from) fire("CHAT_MSG_ADDON", "ECUS", body, "WHISPER", from or "Tester") end
function buttonNamed(text)
    for _, f in ipairs(frames) do if rawget(f, "label") and f.label.text == text then return f end end
end
function click(text) local b = buttonNamed(text); b.scripts.OnClick(b) end
function last() return sent[#sent] and sent[#sent][2] end
function accept() local p = popups[#popups]; StaticPopupDialogs[p.name].OnAccept(nil, p.data) end
function visibleRows()
    local n = 0
    for _, f in ipairs(frames) do if rawget(f, "note") and f.shown then n = n + 1 end end
    return n
end
function row(i) local n = 0; for _, f in ipairs(frames) do if rawget(f, "note") then n = n + 1; if n == i then return f end end end end
''')
ev, run = lua.eval, lua.execute
ITEM = "item:500:0:0:0:0:0:0:42:80"

run('fire("PLAYER_ENTERING_WORLD")')
assert ev("last()") == "HI"
run('server("OPEN:1", "Someone")')
assert ev("EsteriaCuratorFrame") is None, "only our own server whisper counts"

# At the Curator: three pages, his rate, a question before anything is destroyed.
run('server("OPEN:1")')
assert ev("EsteriaCuratorFrame.shown") and ev("last()") == "L:S:0"
assert ev('buttonNamed("Visit the museum").shown')
run(f'server("B:S:0:12"); server("R:S:7,4,1,{ITEM};8,20,0,{ITEM}"); server("R:S:9,0,0,{ITEM}"); server("E:S")')
assert ev("visibleRows()") == 3, "rows split over two messages"
assert ev("row(1).note.text") == "4 or 5 Relic Dust"
assert ev("row(2).note.text") == "22 Relic Dust"
assert ev("row(3).note.text") == "Part of its materials"
sent = ev("#sent")
run('click("Salvage")')      # the tab
assert ev("last()") == "L:S:0" and ev("#popups") == 0
run(f'server("B:S:0:12"); server("R:S:7,4,1,{ITEM}"); server("E:S")')
ACTION = '''(function() for _, f in ipairs(frames) do if rawget(f, "label") and f.label.text == "Salvage" and not rawget(f, "kind") then return f end end end)()'''
run(f'local b = {ACTION}; b.scripts.OnClick(b)')
assert ev("popups[#popups].a") == "|cffa335eeSword|r (upgraded)" and ev("last()") == "L:S:0"
run("accept()")
assert ev("last()") == "S:7:1"
run(f'local b = {ACTION}; b.scripts.OnClick(b)')
assert ev("#popups") == 1, "one at a time"
run('server("S:951080,5;300,1")')
assert ev("last()") == "L:S:0", "the page is asked for again"
assert ev('(function() for _, t in ipairs(texts) do if t.text == "You got 5 Relic Dust, 1 Sword." then return true end end end)()')

# Pages: next asks for page 1, and never past the end.
run('click("Next")')
assert ev("last()") == "L:S:1"
run(f'server("B:S:1:12"); server("R:S:9,4,0,{ITEM}"); server("E:S"); n = #sent; click("Next")')
assert ev("#sent == n")

# The museum, a gift, and an answer for a page already left.
run('click("Visit the museum")')
assert ev("last()") == "L:M:0"
run(f'server("B:S:0:1"); server("R:S:7,4,0,{ITEM}"); server("E:S")')
assert ev("visibleRows()") == 0
run('server("B:M:0:2"); server("R:M:42,500,Giver,Smith,Dawn-breaker;43,501,,,"); server("E:M")')
assert ev("row(1).name.text") == "Dawn-breaker" and ev("row(1).note.text") == "Given by Giver"
assert ev("row(2).name.text") == "Sword" and ev("row(2).note.text") == "Given by someone long gone"
assert ev("row(1).entry.link") == "item:500:0:0:0:0:0:0:42:80"
run('click("Give to the museum")')
run(f'server("B:D:0:1"); server("R:D:7,4,0,{ITEM}"); server("E:D"); click("Give"); accept()')
assert ev("last()") == "G:7"
run('server("G")')
assert ev("last()") == "L:D:0"

# Walking away closes it.
run('server("C")')
assert not ev("EsteriaCuratorFrame.shown") and "too far" in ev("chat[#chat]")

# From the inventory: the server is asked, the plain rate shown, the outcome goes to chat.
run('EsteriaCurator_Ask(7)')
assert ev("last()") == "Q:7"
run(f'server("Q:7,4,0,{ITEM}")')
assert ev("popups[#popups].b") == "4 Relic Dust"
run("accept()")
assert ev("last()") == "S:7:0", "no bonus away from him"
run('server("S:951080,4")')
assert "4 Relic Dust" in ev("chat[#chat]")
run('server("X:That item cannot be salvaged.")')
assert "cannot" in ev("chat[#chat]")

# From the professions window: salvage alone.
run("EsteriaCurator_Open()")
assert ev("EsteriaCuratorFrame.shown") and not ev('buttonNamed("Visit the museum").shown')
run(f'server("B:S:0:1"); server("R:S:7,4,0,{ITEM}"); server("E:S")')
assert ev("row(1).note.text") == "4 Relic Dust"
run("EsteriaCurator_Open()")
assert not ev("EsteriaCuratorFrame.shown")
print("EsteriaCurator: all checks passed")
