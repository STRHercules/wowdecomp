"""Behavior check for the Legacy window with UI mocks: protocol, purchase rules, respec, celebrations, animation ticks.
Does not prove native rendering."""
import sys
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "EsteriaCrates"))
from test_crates import MOCKS  # noqa: E402  shared frame/texture mocks

EXTRA = r'''
ACCEPT, CANCEL = "Accept", "Cancel"
UIErrorsFrame = { AddMessage = function(_, m) lastError = m end }
function PlaySoundFile(f) table.insert(sounds, f) end
function strsplit(sep, s)
    local out, start = {}, 1
    while true do
        local i = s:find(sep, start, true)
        if not i then out[#out + 1] = s:sub(start); break end
        out[#out + 1] = s:sub(start, i - 1); start = i + 1
    end
    return unpack(out)
end
'''

# The phase-2 node rows (mod-esteria-legacy data/sql/db-world/esteria_legacy.sql), as the realm sends them.
NODES = [
    (1, 0, 255, 0, 1, 1, 0, "Spell_Holy_SurgeOfLight", "Legacy"),
    (101, 0, 0, 1, 3, 1, 1, "Ability_Warrior_BattleShout", "Veteran's Insight"),
    (102, 0, 0, 1, 2, 1, 1, "Ability_Hunter_SniperShot", "Elite Hunter"),
    (103, 0, 0, 2, 2, 1, 1, "INV_Misc_Key_03", "Dungeon Delver"),
    (201, 0, 1, 1, 3, 1, 1, "Ability_Mount_RidingHorse", "Swift Hooves"),
    (501, 0, 4, 1, 3, 1, 1, "INV_Misc_Coin_02", "Silver Tongue"),
    (105, 0, 0, 3, 5, 1, 1, "Ability_Warrior_Rampage", "Warborn", 1),
]


def main():
    lua = LuaRuntime(unpack_returned_tuples=True)
    lua.execute(MOCKS)
    lua.execute(EXTRA)
    for name in ("esteria_style.lua", "EsteriaLegacy.lua"):
        lua.execute((HERE / name).read_text(encoding="utf-8"))
    lua.execute(r'''
for _, f in ipairs(frames) do if f.scripts.OnEvent then driver = f end end
function event(...) driver.scripts.OnEvent(driver, ...) end
function msg(body) event("CHAT_MSG_ADDON", "ELGS", body, "WHISPER", "Tester") end
function lastSent() return sent[#sent][2] end
function tick(dt) now = now + dt; for _, f in ipairs(frames) do if f.shown and f.scripts.OnUpdate then f.scripts.OnUpdate(f, dt) end end end
function nodeButton(id)
    for _, f in ipairs(frames) do local n = rawget(f, "node"); if n and n.id == id and f.shown ~= false then return f end end
end
function labelled(prefix)
    for _, f in ipairs(frames) do
        local l = rawget(f, "label")
        if l and type(l.text) == "string" and l.text:sub(1, #prefix) == prefix and f.scripts.OnClick then return f end
    end
end
function click(b) b.scripts.OnClick(b, "LeftButton") end
''')
    lua.execute('event("PLAYER_LOGIN")')
    assert lua.eval('lastSent()') == "HI", "the window announces itself at login"
    assert lua.eval('sent[1][1]') == "ELGC", "requests use the client prefix"

    for n in NODES:
        aff = n[9] if len(n) > 9 else 0
        lua.execute(f'msg("N\\t{n[0]}\\t{n[1]}\\t{n[2]}\\t{n[3]}\\t{n[4]}\\t{n[5]}\\t{n[6]}\\t{aff}\\t{n[7]}\\t{n[8]}\\tDescription of {n[8]}.")')
    lua.execute(r'msg("F\t120,0,0,0,0,0,0,0,0\t250\t1000"); msg("NE\t7"); msg("T\t1:1,101:2,"); msg("TE"); msg("S\t9000\t5\t8000\t12000\t3\t400\t50000\t10000\t10000")')

    # Our own echoed request (client prefix) must never be read as a reply.
    lua.execute(r'event("CHAT_MSG_ADDON", "ELGC", "B\t999", "WHISPER", "Tester")')

    lua.execute('EsteriaLegacy_Toggle()')
    assert lua.eval('EsteriaLegacyFrame.shown'), "/legacy opens the window"
    for _ in range(40):
        lua.execute('tick(0.05)')

    # Elite Hunter: root learned, tier 1, 2 points free -> learnable; the Learn button sends the request.
    lua.execute('click(nodeButton(102))')
    learn = 'labelled("Learn")'
    assert lua.eval(f'{learn}.enabled') is True, "an affordable tier-1 talent can be learned"
    lua.execute(f'click({learn})')
    assert lua.eval('lastSent()') == "B\t102", lua.eval('lastSent()')

    # Dungeon Delver: tier 2 needs 5 points in Warfare (2 spent) -> locked, with the reason listed.
    lua.execute('click(nodeButton(103))')
    assert lua.eval(f'{learn}.enabled') is False, "tier 2 stays locked below 5 branch points"
    reasons = lua.eval('(function() local t = {} for _, f in ipairs(texts) do local s = rawget(f, "text"); '
                       'if type(s) == "string" and s:find("points in Warfare") then t[#t+1] = s end end return table.concat(t, "|") end)()')
    assert "(2/5)" in reasons, reasons

    # Warborn (tier III) lists its Affinity gate with progress, and an Affinity update moves it.
    lua.execute('click(nodeButton(105))')
    find_text = ('(function(pat) for _, f in ipairs(texts) do local s = rawget(f, "text"); '
                 'if type(s) == "string" and s:find(pat, 1, true) then return s end end end)')
    assert lua.eval(f'{find_text}("Warfare Affinity 120 / 250")'), "the Affinity gate shows its progress"
    lua.execute(r'msg("C\t0\t30"); msg("F\t300,0,0,0,0,0,0,0,0\t250\t1000"); click(nodeButton(105))')
    assert lua.eval(f'{find_text}("Warfare Affinity 250 / 250")'), "a met Affinity gate reads full"
    lua.execute(r'msg("AU\t0\t1")')
    assert lua.eval(f'{find_text}("TIER III OPENS")'), "an opened gate raises the banner"
    lua.execute(r'msg("BF\t123456")')
    assert lua.eval(f'{find_text}("+123,456 LEGACY XP")'), "the launch grant raises its banner"
    lua.execute(r'msg("CX\t1")')
    assert lua.eval('EsteriaLegacyFrame.context.text.text') == "Combat: PvP Tree", "the badge shows the active combat set"
    lua.execute(r'msg("CX\t2")')
    assert lua.eval('EsteriaLegacyFrame.context.text.text') == "Combat talents off"

    # The realm confirms: rank and points update, the burst plays and the tween driver finishes cleanly.
    lua.execute(r'msg("B\t102\t1"); msg("S\t9000\t5\t8000\t12000\t4\t400\t50000\t10000\t10000")')
    for _ in range(40):
        lua.execute('tick(0.05)')
    assert lua.eval('nodeButton(102).badge.text.text') == "1/2", lua.eval('nodeButton(102).badge.text.text')

    # Out of points: nothing is learnable.
    lua.execute(r'msg("S\t9000\t4\t8000\t12000\t4\t400\t50000\t10000\t10000"); click(nodeButton(201))')
    assert lua.eval(f'{learn}.enabled') is False, "no free points: Learn is off"

    # XP gain floats; rank-up shows the banner while open.
    for _ in range(6):
        lua.execute(r'msg("X\t35")')
    lua.execute(r'msg("R\t6")')
    assert any("LevelUp" in str(s) for s in lua.globals().sounds.values()), "rank-up plays the level-up sound"
    for _ in range(80):
        lua.execute('tick(0.05)')

    # Respec asks first, then sends the tree.
    lua.execute('click(labelled("Reset"))')
    assert lua.eval('popups[#popups].name') == "ESTERIA_LEGACY_RESPEC"
    lua.execute('StaticPopupDialogs.ESTERIA_LEGACY_RESPEC.OnAccept()')
    assert lua.eval('lastSent()') == "P\t0", lua.eval('lastSent()')
    lua.execute(r'msg("E\t101\t0")')
    assert lua.eval('lastError') == "You don't have enough gold to reset that tree."

    # The PvP tab shows the shared root, learned already, above its own (here empty) branches.
    lua.execute('click(labelled("PvP Tree"))')
    for _ in range(10):
        lua.execute('tick(0.05)')
    shown = lua.eval('(function() local t = {} for _, f in ipairs(frames) do local nd = rawget(f, "node") '
                     'if nd and nd.id == 1 then t[#t + 1] = f.badge.text.text end end return table.concat(t, " ") end)()')
    assert shown == "1/1 1/1", f"both trees draw the learned root ({shown})"

    # Closed window: a rank-up raises the toast instead.
    lua.execute(r'EsteriaLegacy_Toggle(); msg("R\t7")')
    assert lua.eval('EsteriaLegacyToast.shown'), "rank-up while closed shows the toast"
    for _ in range(120):
        lua.execute('tick(0.05)')
    assert not lua.eval('EsteriaLegacyToast.shown'), "the toast fades away"
    glue()
    print("EsteriaLegacy: all checks passed")


def glue():
    """Character select: no addon channel; the data rides the character list through two client natives."""
    lua = LuaRuntime(unpack_returned_tuples=True)
    lua.execute(MOCKS)
    lua.execute(EXTRA)
    blob = "\\n".join(
        [f"N\\t{n[0]}\\t{n[1]}\\t{n[2]}\\t{n[3]}\\t{n[4]}\\t{n[5]}\\t{n[6]}\\t{n[9] if len(n) > 9 else 0}\\t{n[7]}\\t{n[8]}\\tDesc."
         for n in NODES] + ["NE\\t7", "T\\t1:1,", "TE", "S\\t9000\\t5\\t8000\\t12000\\t1\\t0\\t50000\\t0\\t0",
                            "F\\t0,0,0,0,0,0,0,0,0\\t250\\t1000"]) + "\\n"
    lua.execute(f'''
SendAddonMessage, UIParent, GameTooltip, UIErrorsFrame, StaticPopupDialogs, SlashCmdList, UISpecialFrames = nil
GlueParent = newObject()
OptionsButton2 = newObject(); OptionsButton2.GetParent = function() return GlueParent end
glueBlob = "{blob}"
learned = {{}}
function GetLegacyGlueData() return glueBlob end
function LegacyGlueLearn(id) table.insert(learned, id) end
''')
    for name in ("esteria_style.lua", "EsteriaLegacy.lua"):
        lua.execute((HERE / name).read_text(encoding="utf-8"))
    lua.execute(r'''
for _, f in ipairs(frames) do if f.scripts.OnEvent then driver = f end end
function tick(dt) now = now + dt; for _, f in ipairs(frames) do if f.shown and f.scripts.OnUpdate then f.scripts.OnUpdate(f, dt) end end end
function nodeButton(id)
    for _, f in ipairs(frames) do local n = rawget(f, "node"); if n and n.id == id and f.shown ~= false then return f end end
end
function labelled(prefix)
    for _, f in ipairs(frames) do
        local l = rawget(f, "label")
        if l and type(l.text) == "string" and l.text:sub(1, #prefix) == prefix and f.scripts.OnClick then return f end
    end
end
''')
    assert lua.eval('CharacterSelectLegacyButton ~= nil'), "character select gets a Legacy button"
    lua.execute('driver.scripts.OnEvent(driver, "CHARACTER_LIST_UPDATE"); CharacterSelectLegacyButton.scripts.OnClick()')
    assert lua.eval('EsteriaLegacyFrame.shown'), "the button opens the window"
    for _ in range(20):
        lua.execute('tick(0.05)')
    lua.execute('local b = nodeButton(101); b.scripts.OnClick(b); local l = labelled("Learn"); l.scripts.OnClick(l)')
    assert lua.eval('learned[1]') == 101, "Learn at character select goes through LegacyGlueLearn"
    # the refreshed list carries the answer
    lua.execute(r'glueBlob = glueBlob .. "T\t1:1,101:1,\nTE\nB\t101\t1\n"; driver.scripts.OnEvent(driver, "CHARACTER_LIST_UPDATE")')
    for _ in range(20):
        lua.execute('tick(0.05)')
    assert lua.eval('nodeButton(101).badge.text.text') == "1/3", lua.eval('nodeButton(101).badge.text.text')
    assert lua.eval('labelled("Reset").enabled') is False, "resets stay in game"
    lua.execute(r'glueBlob = glueBlob .. "E\t7\t102\n"; driver.scripts.OnEvent(driver, "CHARACTER_LIST_UPDATE")')
    hint = lua.eval('(function() for _, f in ipairs(texts) do local s = rawget(f, "text"); '
                    'if type(s) == "string" and s:find("no Legacy Points", 1, true) then return s end end end)()')
    assert hint, "a refusal shows in the window (no UIErrorsFrame at character select)"
    print("EsteriaLegacy glue: checks passed")


if __name__ == "__main__":
    main()
