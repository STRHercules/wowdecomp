"""Behavior check for the Ascendant window with UI mocks: messages, locks, purchases, reset, level-ups, window states.
Does not prove native rendering."""
import re
import sys
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "EsteriaCrates"))
from test_crates import MOCKS  # noqa: E402  shared frame/texture mocks

EXTRA = r'''
ACCEPT, CANCEL = "Accept", "Cancel"
combat, dead = false, false
function InCombatLockdown() return combat end
function UnitIsDeadOrGhost() return dead end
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

HELPERS = r'''
for _, f in ipairs(frames) do if f.scripts.OnEvent then driver = f end end
function event(...) driver.scripts.OnEvent(driver, ...) end
function msg(body) event("CHAT_MSG_ADDON", "EASS", body, "WHISPER", "Tester") end
function lastSent() return sent[#sent][2] end
function tick(dt) now = now + dt; for _, f in ipairs(frames) do if f.shown and f.scripts.OnUpdate then f.scripts.OnUpdate(f, dt) end end end
function click(b) assert(b.enabled ~= false, "clicked a disabled button"); b.scripts.OnClick(b, "LeftButton") end
function node(slot) for _, f in ipairs(frames) do if rawget(f, "slot") == slot then return f end end end
function row(skill) for _, f in ipairs(frames) do if rawget(f, "skill") == skill and rawget(f, "wash") and f.shown then return f end end end
function labelled(prefix)
    for _, f in ipairs(frames) do
        local l = rawget(f, "label")
        if l and type(l.text) == "string" and l.text:sub(1, #prefix) == prefix then return f end
    end
end
function said(part) for _, t in ipairs(texts) do local s = rawget(t, "text"); if type(s) == "string" and s:find(part, 1, true) then return s end end end
'''

SQL = HERE.parents[2] / "EsteriaWoW/modules/mod-esteria-ascendant/data/sql/db-world/esteria_ascendant.sql"


def axes_tree():
    """The real Axes rows, as the realm sends them."""
    rows = re.findall(r"^\((44\d), (.*?),\n    '(.*)',\n    '(\w+)'\)", SQL.read_text(encoding="utf-8"), re.M)
    assert len(rows) == 9, len(rows)
    out = []
    for node, middle, text, icon in rows:
        skill, slot, level, req, ranks, cost, group, _, per_rank, base, param, name = middle.split(", ", 11)
        out.append("N\t" + "\t".join([node, skill, slot, level, req, ranks, cost, group, per_rank, base, param, icon,
                                      name.strip("'").replace("''", "'")]))
        out.append("D\t%s\t%s" % (node, text.replace("''", "'")))
    return out


def main():
    lua = LuaRuntime(unpack_returned_tuples=True)
    for source in (MOCKS, EXTRA, (HERE / "esteria_style.lua").read_text(encoding="utf-8"),
                   (HERE / "EsteriaAscendant.lua").read_text(encoding="utf-8"), HELPERS):
        lua.execute(source)
    ev, run, g = lua.eval, lua.execute, lua.globals()

    def feed(*lines):
        for line in lines:
            assert len(line) < 250, f"{len(line)} bytes: {line}"
            g.msg(line)

    # value, active, level, xp, start, next, free, spent, best, today, reset price
    def axes(points=24, spent=0, level=24, best=30, price=0, today=8400):
        feed(f"K\t44\t400\t1\t{level}\t59000\t58000\t63000\t{points}\t{spent}\t{best}\t{today}\t{price}")

    def hello():
        feed("H\t1\t1\t25000\t25\t2", "S\t44\t0\t400\t10\tAxes\tINV_Axe_01", "S\t43\t0\t400\t20\tSwords\tINV_Sword_04",
             "S\t186\t1\t450\t40\tMining\tTrade_Mining", "M\t1\t1\tYour Ascendant path opens", "M\t25\t3\tAdept",
             "M\t30\t4\t")
        axes()
        feed("K\t43\t371\t0\t1\t0\t0\t100\t0\t0\t0\t0\t0", "K\t186\t450\t1\t8\t900\t800\t1000\t0\t5\t8\t0\t100000", "E")

    run('event("PLAYER_LOGIN")')
    assert ev("sent[1][1]") == "EASC" and ev("lastSent()") == "HI\t1", "the window asks at login"
    feed("K\t44\t400\t1\t1\t0\t0\t100\t1\t0\t0\t0\t0")      # a message before the first answer is harmless

    # No answer: loading, then a retry that asks again.
    run("EsteriaAscendant_Toggle(); tick(0.6)")
    assert ev('said("Loading")'), "waiting for the realm"
    run("for _ = 1, 12 do tick(0.6) end")
    assert ev('said("did not answer")')
    before = ev("#sent")
    run('click(labelled("Try again"))')
    assert ev("#sent") == before + 1 and ev("lastSent()") == "HI\t1"
    feed("H\t1\t0\t0\t0\t1")
    assert ev('said("not available on this realm")'), "module off"

    # The answer picks the skill with points to spend and asks for its tree.
    hello()
    assert ev("lastSent()") == "T\t44", ev("lastSent()")
    feed(*axes_tree(), "O\t44\t")
    assert ev('said("Ascendant 24")') and ev('said("24 Expertise Points available")')
    assert ev('said("Catch-up x2 to level 30")') and ev('said("8,400 / 25,000")') and ev('said("1,000 / 5,000 XP to level 25")')
    assert ev('said("Next: level 25, 3 points  ·  Adept")')
    assert ev('said("371/400")'), "a locked skill shows its way to the cap"
    assert ev('said("have a 2% chance to finish it")'), "rank 1 of Execute in words"
    assert not ev('said("{a}")') and not ev('said("{p}")'), "every value is filled in"

    # Our own echoed request is never read as an answer.
    run(r'event("CHAT_MSG_ADDON", "EASC", "H\t1\t0\t0\t0\t1", "WHISPER", "Tester")')
    assert not ev('said("not available on this realm")')

    # Learn: one request, locked until the answer, then the new rank.
    run('click(node(1)); click(labelled("Learn rank 1"))')
    assert ev("lastSent()") == "B\t441\t1"
    assert ev('labelled("Learning...").enabled') is False
    feed("O\t44\t441:1,")
    axes(points=21, spent=3)
    feed("B\t441\t1")
    assert ev("node(1).state.text") == "1 / 3  ·  Ready", ev("node(1).state.text")
    assert ev('said("3% chance to finish it")'), "the next rank in words"

    # A lost answer unlocks the button; a refusal explains itself.
    run('click(labelled("Learn rank 2")); for _ = 1, 12 do tick(0.6) end')
    assert "did not answer" in g.lastError and ev('labelled("Learn rank 2").enabled')
    feed("F\t9\t441")
    assert g.lastError == "Not enough Expertise Points."

    # Requirements: the level, the filled specialization, the other capstone.
    axes(points=30, spent=3, level=80, best=80)
    run("click(node(8))")
    assert ev('said("Missing|r  Headsman 0 / 3")'), "a capstone needs its specialization filled"
    assert ev('labelled("Learn  ·  8 points").enabled') is False
    feed("O\t44\t441:1,446:3,447:3,")
    run('click(labelled("Learn  ·  8 points"))')
    assert ev("popups[#popups].name") == "ESTERIA_ASCENDANT_CAPSTONE" and ev("lastSent()") != "B\t448\t1", "asks first"
    run("StaticPopupDialogs.ESTERIA_ASCENDANT_CAPSTONE.OnAccept(nil, popups[#popups].data)")
    assert ev("lastSent()") == "B\t448\t1"
    feed("O\t44\t441:1,446:3,447:3,448:1,", "B\t448\t1")
    assert ev("node(8).state.text") == "Full" and ev("node(9).state.text") == "Excluded"

    # In combat or dead: view only.
    run("click(node(1)); combat = true; for _ = 1, 8 do tick(0.6) end")     # the refusal above stays for 4 seconds
    assert ev('said("In combat: view only.")') and ev('labelled("Learn rank 2").enabled') is False
    assert ev('labelled("Reset").enabled') is False
    # Level-ups wait for the end of combat, as one message.
    feed("L\t44\t81\t0\t", "L\t44\t82\t1\t")
    assert not ev("EsteriaAscendantToast"), "nothing pops up in combat"
    run('combat = false; event("PLAYER_REGEN_ENABLED")')
    assert ev("EsteriaAscendantToast.title.text") == "Axes: Ascendant 82"
    assert "+1 Expertise Point" in ev("EsteriaAscendantToast.sub.text")
    run("for _ = 1, 12 do tick(0.5) end")
    assert ev("EsteriaAscendantToast.shown") is False
    # A milestone while the window is open raises the banner; reduced motion still shows it.
    run("EsteriaStyle.reduceMotion = true")
    feed("L\t44\t100\t0\tMaster")
    assert ev('said("Axes: Ascendant 100")') and any("LevelUp" in str(s) for s in g.sounds.values())
    run("tick(0.6); EsteriaStyle.reduceMotion = false")
    feed("X\t44\t120")
    assert ev('said("+120 XP")')

    # Reset: the realm quotes the price, the player confirms, the realm answers.
    axes(points=5, spent=17, price=200000)
    run('click(labelled("Reset Axes: 200000c"))')
    assert ev("lastSent()") == "R\t44"
    feed("RC\t44\t200000")
    assert ev("popups[#popups].b") == "200000c"
    run("StaticPopupDialogs.ESTERIA_ASCENDANT_RESET.OnAccept(nil, popups[#popups].data)")
    assert ev("lastSent()") == "R\t44\t1"
    feed("O\t44\t", "P\t44")
    assert ev("node(8).state.text") == "Level 75" or ev("node(8).state.text") == "0 / 1", ev("node(8).state.text")

    # The list: Ready hides skills without a possible purchase; search; a locked skill can be looked at.
    run('click(labelled("Ready"))')
    assert ev("row(44) ~= nil") and not ev("row(186)") and not ev("row(43)")
    run('click(labelled("All")); click(row(43))')
    assert ev("lastSent()") == "T\t43" and ev('said("Your Ascendant path opens at 400")')
    assert ev('labelled("Reset").enabled') is False

    # Every weapon tree, as the realm sends it: more rows than fit, and Shield opens by character level.
    text = SQL.read_text(encoding="utf-8")
    weapons = re.findall(r"^\((\d+), 0, (\d+), (\d+), '(.*?)', '(\w+)', \d+\)", text, re.M)
    assert len(weapons) == 17, len(weapons)
    for skill, cap, sort, name, icon in weapons:
        feed(f"S\t{skill}\t0\t{cap}\t{sort}\t{name}\t{icon}", f"K\t{skill}\t0\t0\t1\t0\t0\t100\t0\t0\t0\t0\t0")
    run("tick(0.6)")
    assert ev('said("Scroll for ")'), "the list says that it goes on"
    run('EsteriaAscendant_Open("Shield")')
    assert ev("lastSent()") == "T\t433" and ev('said("Opens at character level 80")') and ev('said("Three blocks")')

    # Every profession too, and Lockpicking says how it earns.
    crafts = re.findall(r"^\((\d+), ([12]), (\d+), (\d+), '(.*?)', '(\w+)', \d+\)", text, re.M)
    assert len(crafts) == 15, len(crafts)
    for skill, kind, cap, sort, name, icon in crafts:
        if name == "Mining":
            continue                    # has its own progress above
        feed(f"S\t{skill}\t{kind}\t{cap}\t{sort}\t{name}\t{icon}", f"K\t{skill}\t{cap}\t1\t1\t0\t0\t100\t1\t0\t0\t0\t0")
    feed("S\t762\t3\t300\t80\tRiding\tAbility_Mount_RidingHorse", "K\t762\t300\t1\t10\t0\t0\t100\t1\t0\t0\t0\t0")
    run('EsteriaAscendant_Open("Riding")')
    assert ev("lastSent()") == "T\t762" and ev('said("Ride a mount you own")')
    run('EsteriaAscendant_Open("Lockpicking")')
    assert ev("lastSent()") == "T\t633" and ev('said("Pick locks that need 300")')
    assert ev('EsteriaAscendant_Info("First Aid") ~= nil') and ev('EsteriaAscendant_Info("Jewelcrafting") ~= nil')

    # What the Character and Professions windows use.
    assert ev('EsteriaAscendant_Info("Mining")')[0] == "Ascendant 8"
    assert ev('EsteriaAscendant_Info("Swords")') is None and ev('EsteriaAscendant_Info("Riding")') is not None
    run('EsteriaAscendantFrame:Hide(); EsteriaAscendant_Open("Mining")')
    assert ev("EsteriaAscendantFrame.shown") and ev('said("MINING")')

    # Rank names, frames, stars and rewards. The names are the realm's.
    text = SQL.read_text(encoding="utf-8")
    steps = re.findall(r"^\((\d+), (\d+), '(.*?)', '(.*?)', \d+\)", text, re.M)
    assert len(steps) == 16, len(steps)
    named = {int(level): name for level, _, name, reward in steps if reward}
    source = (HERE / "EsteriaAscendant.lua").read_text(encoding="utf-8")
    assert {int(a): b for a, b in re.findall(r'level = (\d+), name = "(\w+)"', source)} == named
    feed("H\t1\t1\t25000\t25\t2\t1", *("M\t" + "\t".join(step) for step in steps), "E")
    assert ev('said("Legend effects")') and not ev('labelled("Legend effects").shown'), "only from level 500 on"
    run('EsteriaAscendant_Open("Axes")')
    for level, name, upcoming in ((24, None, "Next: level 25, 3 points  ·  Adept  ·  Bronze frame"),
                                  (25, "Adept", "Next: level 30"), (99, "Expert", "Next: level 100"),
                                  (100, "Master", "Next: level 125  ·  Ascendant Cache and a star"),
                                  (249, "Master", "Next: level 250  ·  Grandmaster"),
                                  (250, "Grandmaster", "Next: level 275"), (1040, "Ascendant", "Next: level 1050")):
        axes(level=level)
        assert ev('EsteriaAscendant_Info("Axes")')[0] == f"Ascendant {level}"
        assert ev('select(3, EsteriaAscendant_Info("Axes"))') == name, (level, name)
        assert ev(f'said("{upcoming}")'), (level, upcoming, ev('said("Next: ")'))
    assert ev('said("|t 37")'), "a star for every 25 levels past 100"

    # The switch for the level 500 effects waits for the realm.
    assert ev('labelled("Legend effects: on").shown')
    run('click(labelled("Legend effects: on"))')
    assert ev("lastSent()") == "V\t0" and ev('labelled("Legend effects: on")')
    feed("V\t0")
    assert ev('labelled("Legend effects: off")')
    run('click(labelled("Legend effects: off"))')
    assert ev("lastSent()") == "V\t1"

    # Inspecting: asks once per player, shows only the player it asked about, and goes with the window.
    run("""InspectFrame = CreateFrame("Frame", "InspectFrame", UIParent); InspectFrame.unit = "target"; guid = "0x0000000000000123"
        function UnitGUID() return guid end function UnitIsPlayer() return true end
        event("ADDON_LOADED", "Blizzard_InspectUI"); event("ADDON_LOADED", "Other"); tick(0.6)""")
    assert ev("lastSent()") == "I\t291"
    before = ev("#sent")
    run("tick(0.6)")
    assert ev("#sent") == before
    feed("I\t999\t1\t44:700,")
    assert ev("EsteriaAscendantInspect") is None, "someone else's answer"
    feed("I\t291\t0\t")
    assert ev("EsteriaAscendantInspect") is None, "nothing to show"
    feed("I\t291\t14\t44:700,186:30,99999:5,")
    assert ev("EsteriaAscendantInspect.shown") and ev('said("Ascendant 700  ·  Legend")') and ev('said("and 12 more")')
    run('guid = "0x0000000000000124"; tick(0.6)')
    assert ev("lastSent()") == "I\t292" and not ev("EsteriaAscendantInspect.shown")
    longest = "I\t4294967295\t32\t" + "633:100000," * 12
    assert len(longest) + len("EASS\t") < 255
    print("EsteriaAscendant: all checks passed")


if __name__ == "__main__":
    main()
