"""Lua check of the shutdown toast with the inventory test's UI mocks: counts down, ignores other senders and cancels.
Does not prove in-game rendering."""
import re
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).resolve().parent
mocks = re.search(r"MOCKS = r'''(.*?)'''", (HERE.parent / "EsteriaInventory/test_inventory.py").read_text(encoding="utf-8"), re.S)[1]
lua = LuaRuntime()
lua.execute(mocks + '''
local texts = {}
local create = CreateFrame
CreateFrame = function(...) local f = create(...); f.CreateFontString = function()
  local s = New("FontString"); texts[#texts + 1] = s; return s end; return f end
function labels() local t = {}; for i, s in ipairs(texts) do t[i] = s:GetText() end; return unpack(t) end
''')
lua.execute((HERE / "EsteriaShutdown.lua").read_text(encoding="utf-8").replace("toast:GetAlpha()", "1"))
lua.execute(r'''
clock = 100
local events
for _, f in ipairs(frames) do if (rawget(f, "events") or {}).CHAT_MSG_ADDON then events = f end end
local function say(body, sender) events.scripts.OnEvent(events, "CHAT_MSG_ADDON", "ESTSTOP", body, "WHISPER", sender or "Zach") end
local toast = EsteriaShutdownToast
local function at(t) clock = t; toast.scripts.OnUpdate(toast); local title, time, line = labels(); return title, time, line end
toast:Hide()
say("30\trestart\t", "Mallory"); assert(not toast:IsShown(), "a message from someone else opened the toast")
say("30\trestart\tNew |cffpatch"); assert(toast:IsShown())
local title, time, line = at(100); assert(title == "SERVER RESTARTING" and time == "30" and line == "New ||cffpatch", line)
title, time = at(121); assert(time == "9", time)
say("8\trestart\t"); title, time = at(122); assert(time == "8", "a repeat within the drift should not move the clock: " .. time)
title, time, line = at(140); assert(time == "0" and line:find("Saving"), line)
say("0\tcancel\t"); title, time = at(141); assert(title == "SHUTDOWN CANCELLED" and time == "")
at(150); assert(not toast:IsShown(), "the cancel notice should close itself")
say("900\tshutdown\t"); title, time = at(150); assert(time == "15:00", time)
''')
print("ok: countdown, drift, foreign sender, cancel")
