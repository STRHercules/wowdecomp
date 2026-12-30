-- The second pet's abilities: a row right over the pet bar, in the same art. The game's own pet bar shows one pet only,
-- so the server says what is on this one (PetBar.cpp in mod-esteria-pets). Orders and stance stay on the pet bar.
local SLOTS = 10
local buttons, used = {}, 0

local bar = CreateFrame("Frame", "EsteriaPet2Bar", UIParent)
bar:Hide()

local function send(text) SendAddonMessage("ESTPET", text, "WHISPER", UnitName("player")) end

-- As DragonUI's modules/buttons.lua does for the pet bar, whose slots it finds by name.
local function dress(b)
    local ui = DragonUI
    if b.dressed or not (ui and ui.config and ui.IsModuleEnabled and ui:IsModuleEnabled("buttons")) then return end
    b.dressed = true
    b:SetNormalTexture(ui.config.assets.normal)
    b:SetHighlightTexture(ui.config.assets.highlight)
    local art, pushed = b:GetNormalTexture(), b:GetPushedTexture()
    art:ClearAllPoints()
    art:SetPoint("TOPRIGHT", 2.2, 2.3)
    art:SetPoint("BOTTOMLEFT", -2.2, -2.2)
    art:SetDrawLayer("OVERLAY")
    pushed:SetAtlasTexture("_ui-hud-actionbar-iconborder-pushed")
    pushed:SetAllPoints(art)
    b:GetHighlightTexture():SetAllPoints(art)
    b.icon:SetTexCoord(0.05, 0.95, 0.05, 0.95)
    b.icon:SetDrawLayer("BORDER")
    b.corners:ClearAllPoints()
    b.corners:SetPoint("TOP", 0, 14)
    b.corners:SetPoint("BOTTOM", 0, -15)
    local slot = b:CreateTexture(nil, "BACKGROUND")
    slot:SetAllPoints(art)
    slot:SetAtlasTexture("ui-hud-actionbar-iconframe-slot")
end

local function onClick(self, which)
    self:SetChecked(false)
    if which ~= "RightButton" then
        send("cast\t" .. self.spell)
    elseif self.automatic > 0 then
        send("auto\t" .. self.spell .. "\t" .. (self.automatic == 2 and 0 or 1))
    end
end

local function onEnter(self)
    if DragonUI and DragonUI.ShouldHideActionTooltip and DragonUI.ShouldHideActionTooltip() then return end
    GameTooltip_SetDefaultAnchor(GameTooltip, self)
    GameTooltip:SetHyperlink("spell:" .. self.spell)
    GameTooltip:AddLine((UnitName("pet2") or "") .. (self.automatic > 0 and "  \194\183  Right-click: automatic on/off" or ""),
        0.7, 0.7, 0.7)
    GameTooltip:Show()
end

for i = 1, SLOTS do
    local id = "EsteriaPet2Button" .. i
    local b = CreateFrame("CheckButton", id, bar, "ActionButtonTemplate")
    b.icon, b.cooldown = _G[id .. "Icon"], _G[id .. "Cooldown"]
    b.icon:SetAllPoints()
    b.cooldown:ClearAllPoints()
    b.cooldown:SetAllPoints()
    b.corners = b:CreateTexture(nil, "OVERLAY")
    b.corners:SetTexture("Interface\\Buttons\\UI-AutoCastableOverlay")
    b.corners:SetSize(58, 58)
    b.corners:SetPoint("CENTER")
    b.shine = CreateFrame("Frame", id .. "Shine", b, "AutoCastShineTemplate")
    b.shine:SetPoint("CENTER")
    b.shine:SetSize(28, 28)
    b.ready = 0
    b:RegisterForClicks("AnyUp")
    b:SetScript("OnClick", onClick)
    b:SetScript("OnEnter", onEnter)
    b:SetScript("OnLeave", function() GameTooltip:Hide() end)
    buttons[i] = b
end

-- The pet bar's size, place, fading and tint, which DragonUI's options and other bars can change.
local function layout()
    local first = PetActionButton1
    local size, gap = first:GetWidth(), select(4, PetActionButton2:GetPoint()) or 6
    bar:SetParent(first:GetParent())
    bar:SetFrameStrata(first:GetFrameStrata())
    bar:ClearAllPoints()
    bar:SetPoint("BOTTOMLEFT", first, "TOPLEFT", 0, gap)
    bar:SetSize(math.max(1, used) * (size + gap) - gap, size)
    bar.gap = gap
    for i, b in ipairs(buttons) do
        dress(b)
        b:SetSize(size, size)
        b:SetPoint("LEFT", (i - 1) * (size + gap), 0)
        if b.dressed and PetActionButton1NormalTexture2 then
            b:GetNormalTexture():SetVertexColor(PetActionButton1NormalTexture2:GetVertexColor())
        end
    end
end

-- Grey while it can't be cast: the pet is dead or too tired.
local function paintUsable()
    local dead, power = UnitIsDead("pet2"), UnitPower("pet2")
    for i = 1, used do
        local b = buttons[i]
        local grey = dead or power < b.cost
        if grey ~= b.grey then b.grey = grey; SetDesaturation(b.icon, grey) end
    end
end

local wait = 0
bar:SetScript("OnUpdate", function(_, elapsed)
    wait = wait - elapsed
    if wait > 0 then return end
    wait = 0.1
    paintUsable()
end)

local function show()
    if used > 0 and EsteriaPet2Frame:IsShown() then layout(); paintUsable(); bar:Show() else bar:Hide() end
end

-- <spell>:<casts itself: 0 never, 1 off, 2 on>:<cooldown left in ms>,...
function EsteriaPet2_Bar(text)
    local now = GetTime()
    used = 0
    for spell, automatic, left in text:gmatch("(%d+):(%d):(%d+)") do
        local name, _, icon, cost = GetSpellInfo(tonumber(spell))
        if name and used < SLOTS then
            used = used + 1
            local b = buttons[used]
            local same = b.spell == tonumber(spell)
            b.spell, b.automatic, b.cost = tonumber(spell), tonumber(automatic), cost or 0
            b.icon:SetTexture(icon)
            if b.automatic > 0 then b.corners:Show() else b.corners:Hide() end
            if b.automatic == 2 then AutoCastShine_AutoCastStart(b.shine) else AutoCastShine_AutoCastStop(b.shine) end
            -- The bar comes again for every change; a cooldown already turning is left alone.
            local seconds = left / 1000
            local ready = seconds > 0 and now + seconds or 0
            if not same or math.abs(ready - b.ready) > 0.5 then
                b.ready = ready
                CooldownFrame_SetTimer(b.cooldown, now, seconds, seconds > 0 and 1 or 0)
            end
            b:Show()
        end
    end
    for i = used + 1, SLOTS do buttons[i]:Hide() end
    show()
end

-- The cast bar and loot rolls sit over the pet bar until one of them is moved, so they make room for this row too.
if DragonUI and DragonUI.GetPetbarStackLift then
    local lift = DragonUI.GetPetbarStackLift
    function DragonUI.GetPetbarStackLift()
        local room = lift()
        if bar:IsVisible() and DragonUI.IsWidgetAtDefaultPosition and DragonUI.IsWidgetAtDefaultPosition("petbar") then
            room = room + (bar:GetHeight() + bar.gap) * bar:GetEffectiveScale() / UIParent:GetEffectiveScale()
        end
        return room
    end
    local function makeRoom()
        if DragonUI.ApplyPlayerCastbarPosition then DragonUI.ApplyPlayerCastbarPosition() end
        if DragonUI.RefreshLootRoll then DragonUI.RefreshLootRoll() end
    end
    bar:SetScript("OnShow", makeRoom)
    bar:SetScript("OnHide", makeRoom)
end

EsteriaPet2Frame:HookScript("OnShow", function() send("bar") end)
bar:RegisterEvent("PLAYER_LOGIN")   -- after a reload the frame is there before this file
bar:SetScript("OnEvent", function() send("bar") end)
EsteriaPet2Frame:HookScript("OnHide", function() used = 0; bar:Hide() end)
