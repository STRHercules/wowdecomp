-- Esteria proximity voice settings (wowdecomp client + EsteriaWoW mod-esteria-voice).
-- Client settings are CVars the client already saves; the audience lives on the realm, read and set with addon
-- whispers to yourself (prefix ESTVOICE, see EsteriaVoice.cpp).
local PREFIX = "ESTVOICE"
local panel = CreateFrame("Frame", "EsteriaVoicePanel", UIParent)
panel.name = "Proximity Voice"
panel:Hide()

local server = { audience = nil, hearing = 0, listening = false, speaking = false, banned = false, error = nil }

local function send(body) SendAddonMessage(PREFIX, body, "WHISPER", UnitName("player")) end

local function label(text, x, y, template)
    local fs = panel:CreateFontString(nil, "ARTWORK", template or "GameFontHighlight")
    fs:SetPoint("TOPLEFT", x, y)
    fs:SetText(text)
    return fs
end

-- An addon setting saved in EsteriaVoiceDB (default on), drawn like the CVar checkboxes.
local function option(text, key, x, y)
    local cb = CreateFrame("CheckButton", nil, panel, "InterfaceOptionsCheckButtonTemplate")
    cb:SetPoint("TOPLEFT", x, y)
    local fs = cb:CreateFontString(nil, "ARTWORK", "GameFontHighlight")
    fs:SetPoint("LEFT", cb, "RIGHT", 2, 1)
    fs:SetText(text)
    cb:SetScript("OnClick", function(self) EsteriaVoiceDB[key] = self:GetChecked() and true or false end)
    cb.Refresh = function() cb:SetChecked(EsteriaVoiceDB[key] ~= false) end
    return cb
end

local function checkbox(text, cvar, x, y)
    local cb = CreateFrame("CheckButton", nil, panel, "InterfaceOptionsCheckButtonTemplate")
    cb:SetPoint("TOPLEFT", x, y)
    local fs = cb:CreateFontString(nil, "ARTWORK", "GameFontHighlight")
    fs:SetPoint("LEFT", cb, "RIGHT", 2, 1)
    fs:SetText(text)
    cb:SetScript("OnClick", function(self)
        SetCVar(cvar, self:GetChecked() and "1" or "0")
        panel.Refresh()
    end)
    cb.Refresh = function() cb:SetChecked(GetCVar(cvar) == "1") end
    return cb
end

local dropdownCount = 0
-- choices: list of { value, text }. get() returns the current value; set(value) applies it.
local function dropdown(text, x, y, width, choices, get, set)
    dropdownCount = dropdownCount + 1
    label(text, x + 16, y, "GameFontNormalSmall")
    local dd = CreateFrame("Frame", "EsteriaVoiceDropDown" .. dropdownCount, panel, "UIDropDownMenuTemplate")
    dd:SetPoint("TOPLEFT", x, y - 14)
    UIDropDownMenu_SetWidth(dd, width)
    UIDropDownMenu_Initialize(dd, function()
        for _, choice in ipairs(type(choices) == "function" and choices() or choices) do
            local info = UIDropDownMenu_CreateInfo()
            info.text, info.value = choice[2], choice[1]
            info.checked = choice[1] == get()
            info.func = function()
                set(choice[1])
                panel.Refresh()
            end
            UIDropDownMenu_AddButton(info)
        end
    end)
    dd.Refresh = function()
        local current, shown = get(), nil
        for _, choice in ipairs(type(choices) == "function" and choices() or choices) do
            if choice[1] == current then shown = choice[2] end
        end
        UIDropDownMenu_SetText(dd, shown or "-")
    end
    return dd
end

local sliderCount = 0
-- A volume slider (max given) shows its value as a percentage in its title.
local function slider(text, cvar, x, y, lowText, highText, max)
    sliderCount = sliderCount + 1
    local s = CreateFrame("Slider", "EsteriaVoiceSlider" .. sliderCount, panel, "OptionsSliderTemplate")
    s:SetPoint("TOPLEFT", x, y)
    s:SetWidth(200)
    s:SetMinMaxValues(0, max or 1)
    s:SetValueStep(0.05)
    local title = _G[s:GetName() .. "Text"]
    title:SetText(text)
    _G[s:GetName() .. "Low"]:SetText(lowText)
    _G[s:GetName() .. "High"]:SetText(highText)
    s:SetScript("OnValueChanged", function(self, value)
        if max then title:SetText(string.format("%s: %d%%", text, value * 100 + 0.5)) end
        if not self.refreshing then SetCVar(cvar, string.format("%.2f", value)) end
    end)
    s.Refresh = function()
        s.refreshing = true
        s:SetValue(tonumber(GetCVar(cvar)) or 0)
        s.refreshing = false
    end
    return s
end

-- Devices are listed by name. Picking one switches it now and saves its name, which the client reads at startup.
-- Every VoiceEnumerate* call rescans all audio devices and stalls the client, so list them only when a dropdown is
-- clicked, once per panel opening; the client keeps the current device's name in the CVar.
local deviceLists = {}
local function deviceList(cvar, enumerate)
    if not panel:IsVisible() then return {} end -- UIDropDownMenu_Initialize also runs this at load
    if deviceLists[cvar] then return deviceLists[cvar] end
    local list, i = {}, 0
    while true do
        local name = enumerate(i)
        if not name then break end
        list[#list + 1] = { name, name }
        i = i + 1
    end
    if #list == 0 then return { { "", "Default (turn voice on to list devices)" } } end
    deviceLists[cvar] = list
    return list
end

local function deviceDropdown(text, x, enumerate, select, cvar)
    local dd = dropdown(text, x, -186, 220, function() return deviceList(cvar, enumerate) end, function()
        return GetCVar(cvar)
    end, function(name)
        if name == "" then return end
        select(name)
        SetCVar(cvar, name)
    end)
    dd.Refresh = function() UIDropDownMenu_SetText(dd, GetCVar(cvar)) end
    return dd
end

local title = label("Proximity Voice", 16, -16, "GameFontNormalLarge")
local status = label("", 16, -40, "GameFontHighlightSmall")
status:SetWidth(560)
status:SetJustifyH("LEFT")

local controls = {}
controls[#controls + 1] = checkbox("Enable voice chat", "EnableVoiceChat", 16, -64)
controls[#controls + 1] = checkbox("Enable microphone", "EnableMicrophone", 16, -92)

controls[#controls + 1] = dropdown("Who can hear you, and who you hear", 300, -64, 180, {
    { "everyone", "Everyone (both factions)" }, { "faction", "My faction" }, { "party", "My party or raid" },
    { "guild", "My guild" }, { "friends", "My friends" }, { "off", "Nobody (off)" },
}, function() return server.audience end, function(value)
    server.audience = value
    send("audience\t" .. value)
end)

controls[#controls + 1] = dropdown("Talk mode", 0, -128, 160, {
    { "0", "Push to talk" }, { "2", "Toggle (press to start/stop)" }, { "1", "Voice detection" }, { "3", "Always on" },
}, function() return GetCVar("VoiceChatMode") end, function(value) SetCVar("VoiceChatMode", value) end)

controls[#controls + 1] = dropdown("Audio quality", 300, -128, 180, {
    { "0", "Low (16 kbps, weak connections)" }, { "1", "Normal (32 kbps)" }, { "2", "High (48 kbps)" },
}, function() return GetCVar("VoiceChatQuality") end, function(value) SetCVar("VoiceChatQuality", value) end)

controls[#controls + 1] = deviceDropdown("Microphone", 0, VoiceEnumerateCaptureDevices,
    VoiceSelectCaptureDevice, "Sound_VoiceChatInputDriverName")
controls[#controls + 1] = deviceDropdown("Speakers", 300, VoiceEnumerateOutputDevices,
    VoiceSelectOutputDevice, "Sound_VoiceChatOutputDriverName")

-- Push-to-talk / toggle key: click, then press a key (with modifiers) or a mouse button; Escape cancels.
label("Push-to-talk / toggle key", 16, -246, "GameFontNormalSmall")
local keyButton = CreateFrame("Button", "EsteriaVoiceKeyButton", panel, "UIPanelButtonTemplate")
keyButton:SetPoint("TOPLEFT", 16, -262)
keyButton:SetSize(180, 22)
keyButton:RegisterForClicks("LeftButtonUp")
local function modifiers()
    return (IsLeftShiftKeyDown() and "LSHIFT-" or "") .. (IsRightShiftKeyDown() and "RSHIFT-" or "")
        .. (IsLeftControlKeyDown() and "LCTRL-" or "") .. (IsRightControlKeyDown() and "RCTRL-" or "")
        .. (IsLeftAltKeyDown() and "LALT-" or "") .. (IsRightAltKeyDown() and "RALT-" or "")
end
local function stopCapture(binding)
    keyButton.capturing = false
    keyButton:EnableKeyboard(false)
    if binding then SetCVar("PushToTalkButton", binding) end
    panel.Refresh()
end
keyButton:SetScript("OnClick", function(self)
    if self.capturing then return end
    self.capturing = true
    self:EnableKeyboard(true)
    self:SetText("Press a key...")
end)
keyButton:SetScript("OnMouseDown", function(self, button)
    if self.capturing and (button == "MiddleButton" or button == "Button4" or button == "Button5") then
        stopCapture(modifiers() .. button)
    end
end)
keyButton:SetScript("OnKeyDown", function(self, key)
    if key == "ESCAPE" then return stopCapture(nil) end
    if key:find("SHIFT$") or key:find("CTRL$") or key:find("ALT$") then return end -- wait for the real key
    stopCapture(modifiers() .. key)
end)
keyButton:EnableKeyboard(false)
keyButton.Refresh = function()
    if not keyButton.capturing then keyButton:SetText(GetCVar("PushToTalkButton") or "") end
end
controls[#controls + 1] = keyButton

local sensitivity = slider("Voice detection sensitivity", "VoiceActivationSensitivity", 316, -266, "Quiet", "Loud")
controls[#controls + 1] = sensitivity
controls[#controls + 1] = slider("Volume of other players", "InboundChatVolume", 316, -320, "0%", "100%", 1)

-- Live microphone level.
label("Microphone level", 16, -306, "GameFontNormalSmall")
local meterBack = panel:CreateTexture(nil, "BACKGROUND")
meterBack:SetTexture("Interface\\Buttons\\WHITE8X8")
meterBack:SetVertexColor(0.1, 0.1, 0.1, 0.9)
meterBack:SetPoint("TOPLEFT", 16, -322)
meterBack:SetSize(260, 12)
local meter = panel:CreateTexture(nil, "ARTWORK")
meter:SetTexture("Interface\\Buttons\\WHITE8X8")
meter:SetPoint("TOPLEFT", meterBack)
meter:SetHeight(12)
meter:SetWidth(1)
local meterNote = label("", 16, -338, "GameFontDisableSmall")

-- Boosts what your microphone sends; the meter above shows the result.
controls[#controls + 1] = slider("Microphone volume", "OutboundChatVolume", 16, -374, "0%", "500%", 5)

controls[#controls + 1] = option("Show a speaker icon above players who are talking", "heads", 16, -414)
controls[#controls + 1] = option("Show my talking bar with microphone level", "bar", 16, -442)

local function describe()
    if GetCVar("EnableVoiceChat") ~= "1" then
        return "|cffff7060Voice chat is off.|r Turn it on to hear and talk to players near you (40 yards)."
    end
    if server.error then return "|cffff7060" .. server.error .. "|r" end
    if not server.audience then return "Asking the realm..." end
    if server.banned then return "|cffff7060A GM has muted your voice.|r" end
    if server.audience == "off" then return "Your audience is set to nobody: you neither hear nor talk to anyone." end
    local talk = GetCVar("EnableMicrophone") == "1" and "you can talk" or "your microphone is off"
    return string.format("Voice is on and %s. Players you can hear right now: %d.", talk, server.hearing)
end

function panel.Refresh()
    for _, control in ipairs(controls) do control.Refresh() end
    local mode = GetCVar("VoiceChatMode")
    if mode == "1" then sensitivity:Show() else sensitivity:Hide() end
    status:SetText(describe())
end

panel:SetScript("OnShow", function()
    wipe(deviceLists)
    server.error = nil
    send("get")
    panel.Refresh()
end)

local elapsed = 0
panel:SetScript("OnUpdate", function(_, dt)
    local micOn = GetCVar("EnableVoiceChat") == "1" and GetCVar("EnableMicrophone") == "1"
    local level = EsteriaVoice.MicLevel()
    meter:SetWidth(math.max(1, level * 260))
    EsteriaVoice.LevelColor(meter, level)
    meterNote:SetText(micOn and "" or "Turn on voice chat and the microphone to see your level.")
    elapsed = elapsed + dt
    if elapsed > 3 then
        elapsed = 0
        send("get")
    end
end)

panel:RegisterEvent("CHAT_MSG_ADDON")
panel:RegisterEvent("PLAYER_LOGIN")
panel:SetScript("OnEvent", function(_, event, prefix, message, _, sender)
    if event == "PLAYER_LOGIN" then
        send("get")
        return
    end
    if prefix ~= PREFIX or sender ~= UnitName("player") then return end
    local kind, a, b, c, d, e = strsplit("\t", message)
    if kind == "state" then
        server.audience, server.listening, server.speaking = a, b == "1", c == "1"
        server.banned, server.hearing, server.error = d == "1", tonumber(e) or 0, nil
    elseif kind == "err" then
        server.error = a
    end
    if panel:IsShown() then panel.Refresh() end
end)

InterfaceOptions_AddCategory(panel)

SLASH_ESTERIAVOICE1 = "/pvoice"
SLASH_ESTERIAVOICE2 = "/proximityvoice"
SlashCmdList.ESTERIAVOICE = function()
    InterfaceOptionsFrame_OpenToCategory(panel)
    InterfaceOptionsFrame_OpenToCategory(panel) -- 3.3.5 needs the second call when the frame was closed
end
