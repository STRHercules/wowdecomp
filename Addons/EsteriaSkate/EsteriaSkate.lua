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
