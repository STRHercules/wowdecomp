-- The second pet: a small unit frame with its own orders, and /pet2 for macros. The unit "pet2" comes from the Esteria
-- client and the orders go to mod-esteria-pets; the pet bar and the pet frame stay the first pet's.
local ES = EsteriaStyle
local W, H, ICON = 156, 62, 20
local ORDERS = {
    { "attack", "Attack your target", "Ability_GhoulFrenzy" },
    { "follow", "Follow", "Ability_Tracking" },
    { "stay", "Stay", "Spell_Nature_TimeStop" },
    { "aggressive", "Aggressive", "Ability_Racial_BloodRage" },
    { "defensive", "Defensive", "Ability_Defend" },
    { "passive", "Passive", "Ability_Seal" },
}
local buttons = {}

local function order(name) SendAddonMessage("ESTPET", "order\t" .. name, "WHISPER", UnitName("player")) end

-- The server tells which stance the pet has.
function EsteriaPet2_Stance(stance)
    for name, b in pairs(buttons) do b.on:SetAlpha(name == stance and 1 or 0) end
end

local frame = CreateFrame("Button", "EsteriaPet2Frame", UIParent, "SecureUnitButtonTemplate")
frame:SetSize(W, H)
frame:SetPoint("TOPLEFT", 24, -190)
frame:SetAttribute("unit", "pet2")
frame:SetAttribute("type1", "target")
frame:SetMovable(true)
frame:SetClampedToScreen(true)
frame:RegisterForClicks("AnyUp")
frame:RegisterForDrag("LeftButton")
frame:SetScript("OnDragStart", function(self) if not InCombatLockdown() then self:StartMoving() end end)
frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
ES.Solid(frame, "BACKGROUND", ES.INK, 0.85):SetAllPoints()
ES.Border(frame, ES.GOLD_DIM)

local name = ES.Text(frame, 11, ES.GOLD)
name:SetPoint("TOPLEFT", 6, -4)
name:SetWidth(W - 40)
name:SetHeight(12)
name:SetJustifyH("LEFT")
local level = ES.Text(frame, 10, ES.MUTED)
level:SetPoint("TOPRIGHT", -6, -5)

local function bar(y, height, color)
    local back = ES.Solid(frame, "BORDER", { 0.12, 0.12, 0.14 }, 1)
    back:SetPoint("TOPLEFT", 6, y)
    back:SetSize(W - 12, height)
    local fill = ES.Solid(frame, "ARTWORK", color, 1)
    fill:SetPoint("TOPLEFT", 6, y)
    fill:SetHeight(height)
    return fill
end
local health, focus = bar(-19, 11, { 0.18, 0.55, 0.22 }), bar(-31, 4, { 0.80, 0.45, 0.20 })
local text = ES.Text(frame, 9, ES.TEXT)
text:SetPoint("CENTER", frame, "TOP", 0, -24)

local function fill(region, now, most) region:SetWidth(math.max(1, (W - 12) * (most > 0 and now / most or 0))) end

local function paint()
    local now, most = UnitHealth("pet2"), UnitHealthMax("pet2")
    name:SetText(UnitName("pet2"))
    level:SetText(UnitLevel("pet2"))
    fill(health, now, most)
    fill(focus, UnitPower("pet2"), UnitPowerMax("pet2"))
    text:SetText(UnitIsDead("pet2") and "Dead" or now .. " / " .. most)
end

for i, entry in ipairs(ORDERS) do
    local b = CreateFrame("Button", nil, frame)
    b:SetSize(ICON, ICON)
    b:SetPoint("BOTTOMLEFT", 6 + (i - 1) * (ICON + 4) + (i > 3 and 4 or 0), 4)
    local icon = b:CreateTexture(nil, "ARTWORK")
    icon:SetAllPoints()
    icon:SetTexture("Interface\\Icons\\" .. entry[3])
    icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    b.on = ES.Solid(b, "OVERLAY", ES.GOLD, 0)
    b.on:SetPoint("BOTTOMLEFT")
    b.on:SetPoint("BOTTOMRIGHT")
    b.on:SetHeight(2)
    b:SetHighlightTexture("Interface\\Buttons\\ButtonHilight-Square", "ADD")
    b:SetScript("OnClick", function() order(entry[1]) end)
    b:SetScript("OnEnter", function(self)
        GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
        GameTooltip:SetText(entry[2])
        GameTooltip:AddLine("Second pet  ·  /pet2 " .. entry[1], 0.7, 0.7, 0.7)
        GameTooltip:Show()
    end)
    b:SetScript("OnLeave", function() GameTooltip:Hide() end)
    buttons[entry[1]] = b
end

local wait = 0
frame:SetScript("OnUpdate", function(_, elapsed)
    wait = wait - elapsed
    if wait > 0 then return end
    wait = 0.1
    paint()
end)
frame:SetScript("OnShow", function() paint(); order("") end)    -- an empty order only asks for the stance
frame:Hide()
RegisterUnitWatch(frame)    -- shows it while there is a second pet, in combat too

SLASH_ESTERIAPETTWO1 = "/pet2"
SlashCmdList.ESTERIAPETTWO = function(text)
    text = text:lower():match("^%s*(%l*)")
    if buttons[text] then return order(text) end
    DEFAULT_CHAT_FRAME:AddMessage("/pet2 attack, follow, stay, aggressive, defensive or passive: orders your second pet.")
end
