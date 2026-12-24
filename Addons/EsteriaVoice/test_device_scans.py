"""Opening the voice panel must not scan audio devices (each scan stalls the client); volume sliders. Needs lupa.

  python test_device_scans.py
"""
import pathlib
import sys

from lupa.lua51 import LuaRuntime

STUBS = r'''
scans, shown, text, menu = 0, false, {}, {}
local function frame(name)
    local f = { scripts = {} }
    function f:SetScript(k, fn) self.scripts[k] = fn end
    function f:GetName() return name end
    function f:SetText(t) if name then text[name] = t end end
    function f:SetValue(v) if self.scripts.OnValueChanged then self.scripts.OnValueChanged(self, v) end end
    function f:IsShown() return shown end
    f.IsVisible = f.IsShown
    function f:CreateFontString() return frame() end
    f.CreateTexture = f.CreateFontString
    setmetatable(f, { __index = function(_, k) if k:match("^%u") then return function() end end end })
    if name then _G[name] = f end
    return f
end
function CreateFrame(_, name)
    local f = frame(name)
    if name then for _, s in ipairs({ "Text", "Low", "High" }) do frame(name .. s) end end
    return f
end
function wipe(t) for k in pairs(t) do t[k] = nil end return t end
cvars = { Sound_VoiceChatInputDriverName = "dev2", Sound_VoiceChatOutputDriverName = "dev0", EnableVoiceChat = "1",
    InboundChatVolume = "0.75", OutboundChatVolume = "1.0" }
function GetCVar(k) return cvars[k] end
function SetCVar(k, v) cvars[k] = v end
local function enumerate(i) scans = scans + 1; if i < 8 then return "dev" .. i end end
VoiceEnumerateCaptureDevices, VoiceEnumerateOutputDevices = enumerate, enumerate
function VoiceGetCurrentCaptureDevice() return 2 end
function VoiceGetCurrentOutputDevice() return 0 end
function VoiceSelectCaptureDevice() end
VoiceSelectOutputDevice = VoiceSelectCaptureDevice
function UIDropDownMenu_SetWidth() end
function UIDropDownMenu_Initialize(dd, fn) dd.initialize = fn; fn() end
function UIDropDownMenu_CreateInfo() return {} end
function UIDropDownMenu_AddButton(info) menu[#menu + 1] = info end
function UIDropDownMenu_SetText(dd, t) text[dd:GetName()] = t end
function SendAddonMessage() end
function UnitName() return "Me" end
function InterfaceOptions_AddCategory() end
SlashCmdList, UIParent = {}, frame()
'''


def scans_on_open(source):
    lua = LuaRuntime()
    lua.execute(STUBS)
    lua.execute(source)
    lua.execute('shown = true; EsteriaVoiceDB = {}; EsteriaVoicePanel.scripts.OnShow()')
    lua.execute('EsteriaVoicePanel.scripts.OnEvent(nil, "CHAT_MSG_ADDON", "ESTVOICE", "state\\teveryone", nil, "Me")'
                if lua.eval("strsplit") else "EsteriaVoicePanel.Refresh()")
    return lua, lua.eval("scans")


if __name__ == "__main__":
    path = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path(__file__).with_name("EsteriaVoice.lua")
    lua, scans = scans_on_open(path.read_text(encoding="utf-8"))
    print("device scans on load + open + one refresh:", scans)
    assert scans == 0
    assert lua.eval("text.EsteriaVoiceDropDown4") == "dev2" and lua.eval("text.EsteriaVoiceDropDown5") == "dev0"
    lua.execute("menu = {}; EsteriaVoiceDropDown4.initialize(); EsteriaVoiceDropDown4.initialize()")
    assert lua.eval("#menu") == 16 and lua.eval("menu[3].checked") is True, "all 8 devices, current one ticked"
    assert lua.eval("scans") == 9, "second click reuses the list"
    lua.execute("menu[5].func()")
    assert lua.eval("text.EsteriaVoiceDropDown4") == "dev4" and lua.eval("scans") == 9
    assert lua.eval("text.EsteriaVoiceSlider2Text") == "Volume of other players: 75%"
    assert lua.eval("cvars.OutboundChatVolume") == "1.0", "opening the panel changes nothing"
    lua.execute("EsteriaVoiceSlider3:SetValue(3)")
    assert lua.eval("cvars.OutboundChatVolume") == "3.00"
    assert lua.eval("text.EsteriaVoiceSlider3Text") == "Microphone volume: 300%"
    print("ok")
