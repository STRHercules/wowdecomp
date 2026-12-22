-- The Skate extension registers these CVars with empty defaults and reads them on world entry;
-- fill in the launcher-installed paths (relative to the client folder) only where a player has set none.
local defaults = {
    skateHelperPath = "Skate/wrath-skate-bridge.exe",
    skateAssetPath = "Skate/assets",
    skateAudioPath = "Skate/audio",
}
for name, value in pairs(defaults) do
    local current = GetCVar(name)
    if current ~= nil and current == "" then SetCVar(name, value) end
end

-- Leave button, styled like the vehicle exit, shown while the Skateboard aura (mod-esteria-skate) is up.
-- Cancelling the aura ends Skate. Shift-drag moves it.
local AURA = 914800
local leave = CreateFrame("Button", "EsteriaSkateLeaveButton", UIParent, "SecureActionButtonTemplate")
leave:SetSize(36, 36)
leave:SetNormalTexture("Interface\\Vehicles\\UI-Vehicles-Button-Exit-Up")
leave:SetPushedTexture("Interface\\Vehicles\\UI-Vehicles-Button-Exit-Down")
leave:SetHighlightTexture("Interface\\Vehicles\\UI-Vehicles-Button-Highlight", "ADD")
leave:SetAttribute("type", "macro")
leave:SetMovable(true)
leave:SetClampedToScreen(true)
leave:RegisterForDrag("LeftButton")
leave:SetScript("OnDragStart", function(self) if IsShiftKeyDown() then self:StartMoving() end end)
leave:SetScript("OnDragStop", function(self)
    self:StopMovingOrSizing()
    local point, _, relative, x, y = self:GetPoint()
    EsteriaSkateDB = EsteriaSkateDB or {}
    EsteriaSkateDB.point = { point, relative, x, y }
end)
leave:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_TOP")
    GameTooltip:SetText(LEAVE_VEHICLE or "Leave", 1, 0.82, 0.1)
    GameTooltip:AddLine("Step off your Skateboard. Shift-drag to move.", 1, 1, 1, true)
    GameTooltip:Show()
end)
leave:SetScript("OnLeave", function() GameTooltip:Hide() end)
leave:Hide()

local function skating()
    for i = 1, 40 do
        local name, _, _, _, _, _, _, _, _, _, spell = UnitBuff("player", i)
        if not name then return nil end
        if spell == AURA then return name end
    end
end

-- A secure button can't be shown, hidden or changed in combat; catch up when combat ends.
local function update()
    if InCombatLockdown() then return end
    local name = skating()
    if name then
        leave:SetAttribute("macrotext", "/cancelaura " .. name)
        leave:Show()
    else
        leave:Hide()
    end
end

leave:RegisterEvent("PLAYER_LOGIN")
leave:RegisterEvent("PLAYER_ENTERING_WORLD")
leave:RegisterEvent("PLAYER_REGEN_ENABLED")
leave:RegisterEvent("UNIT_AURA")
leave:SetScript("OnEvent", function(self, event, unit)
    if event == "UNIT_AURA" and unit ~= "player" then return end
    if event == "PLAYER_LOGIN" then
        local p = EsteriaSkateDB and EsteriaSkateDB.point
        self:ClearAllPoints()
        if p then self:SetPoint(p[1], UIParent, p[2], p[3], p[4]) else self:SetPoint("BOTTOM", UIParent, "BOTTOM", 0, 180) end
    end
    update()
end)

-- Skate volume in Sound options, below the stock sliders. The panel sets the control up from this entry on world entry.
local panel = AudioOptionsSoundPanel
if panel and panel.options and GetCVar("skateVolume") then
    panel.options.skateVolume = { text = "Skateboard", tooltip = "Volume of your skateboard's rolling, push and landing sounds.",
        minValue = 0, maxValue = 1, valueStep = 0.05 }
    AudioOptionsSoundPanelVolume:SetHeight(164)
    local slider = CreateFrame("Slider", "AudioOptionsSoundPanelSkateVolume", panel, "OptionsSliderTemplate")
    slider:SetWidth(100)
    slider:SetHeight(17)
    slider:SetPoint("TOPRIGHT", AudioOptionsSoundPanelAmbienceVolume, "BOTTOMRIGHT", 0, -10)
    for _, part in ipairs({ "Low", "High", "Text" }) do _G[slider:GetName() .. part]:Hide() end
    local label = slider:CreateFontString(nil, "ARTWORK", "GameFontNormalSmallLeft")
    label:SetWidth(64)
    label:SetHeight(14)
    label:SetPoint("RIGHT", slider, "LEFT", -4, 1)
    label:SetText("Skateboard")
    slider.type = CONTROLTYPE_SLIDER
    slider.cvar = "skateVolume"
    BlizzardOptionsPanel_RegisterControl(slider, panel)
    slider:SetScript("OnValueChanged", BlizzardOptionsPanel_Slider_OnValueChanged)
end

-- Trick display: the engine's own trick names and points, and the balance of a manual.
if not WrathSkateGetTrick then return end

-- "ID_TRICK_GROUND_TRICK_NOSE_MANUAL" -> "Nose Manual", "ID_TRICK_FLIP_KICKFLIP" -> "Kickflip"
local function pretty(name)
    name = name:gsub("^ID_TRICK_", ""):gsub("^GROUND_TRICK_", ""):gsub("^FLIP_", ""):gsub("^GRAB_", ""):gsub("^GRIND_", "")
        :gsub("^BS_", "BACKSIDE_"):gsub("^FS_", "FRONTSIDE_")
    return (name:gsub("_", " "):lower():gsub("(%a)(%w*)", function(first, rest) return first:upper() .. rest end))
end

local BALANCE_LIMIT = 25 -- degrees; the engine's manuals tip up to about 22
local hud = CreateFrame("Frame", "EsteriaSkateTrickFrame", UIParent)
hud:SetWidth(320)
hud:SetHeight(110)
hud:SetPoint("CENTER", UIParent, "CENTER", 0, -170)
hud:Hide()
local trick = hud:CreateFontString(nil, "OVERLAY", "GameFontNormalHuge")
trick:SetPoint("TOP")
local points = hud:CreateFontString(nil, "OVERLAY", "GameFontHighlightLarge")
points:SetPoint("TOP", trick, "BOTTOM", 0, -4)
local total = hud:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
total:SetPoint("BOTTOM")

local balance = CreateFrame("Frame", nil, hud)
balance:SetWidth(200)
balance:SetHeight(10)
balance:SetPoint("BOTTOM", total, "TOP", 0, 8)
local back = balance:CreateTexture(nil, "BACKGROUND")
back:SetAllPoints()
back:SetTexture(0, 0, 0, 0.6)
local middle = balance:CreateTexture(nil, "BORDER")
middle:SetWidth(2)
middle:SetHeight(10)
middle:SetPoint("CENTER")
middle:SetTexture(1, 1, 1, 0.5)
local needle = balance:CreateTexture(nil, "OVERLAY")
needle:SetWidth(6)
needle:SetHeight(18)
local held = balance:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
held:SetPoint("LEFT", balance, "RIGHT", 6, 0)

local COLORS = { { 1, 1, 1 }, { 0.3, 1, 0.3 }, { 1, 0.25, 0.25 } } -- going, landed, bailed
local shownKind
hud:SetScript("OnUpdate", function()
    local kind, amount, age, name, sum, angle, _, seconds = WrathSkateGetTrick()
    total:SetText("Session " .. math.floor(sum + 0.5))
    if kind > 0 then
        local color = COLORS[kind]
        trick:SetText(kind == 3 and "Bail!" or pretty(name))
        trick:SetTextColor(color[1], color[2], color[3])
        points:SetText((kind == 3 and "-" or kind == 2 and "+" or "") .. math.floor(amount + 0.5))
        -- A landed or lost trick fades over its last second (shown 3.5 s / 2.5 s).
        local alpha = kind == 1 and 1 or math.max(0, math.min(1, (kind == 2 and 3.5 or 2.5) - age))
        trick:SetAlpha(alpha)
        points:SetAlpha(alpha)
    elseif shownKind ~= 0 then
        trick:SetText("")
        points:SetText("")
    end
    shownKind = kind
    if seconds > 0 then
        local lean = math.max(-1, math.min(1, angle / BALANCE_LIMIT))
        needle:SetPoint("CENTER", balance, "CENTER", lean * 100, 0)
        needle:SetTexture(math.abs(lean), 1 - math.abs(lean) * 0.8, 0.1)
        held:SetText(string.format("%.1fs", seconds))
        balance:Show()
    else
        balance:Hide()
    end
end)

local watch = CreateFrame("Frame")
watch:RegisterEvent("PLAYER_ENTERING_WORLD")
watch:RegisterEvent("UNIT_AURA")
watch:SetScript("OnEvent", function(_, event, unit)
    if event == "UNIT_AURA" and unit ~= "player" then return end
    if skating() then hud:Show() else hud:Hide() end
end)
