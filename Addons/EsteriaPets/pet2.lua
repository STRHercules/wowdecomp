-- The second pet: a unit frame in DragonUI's small art, right under the pet frame and moving with it until DragonUI's
-- move mode puts it elsewhere. The unit "pet2" comes from the Esteria client. The pet bar orders both pets; /pet2 is for macros that send them different ways.
local BARS = "Interface\\AddOns\\DragonUI\\Textures\\UnitFrames\\Bars\\UI-HUD-UnitFrame-TargetofTarget-PortraitOn-Bar-"
local POWERS = { MANA = "Mana", RAGE = "Rage", FOCUS = "Focus", ENERGY = "Energy" }
local ORDERS = { attack = true, follow = true, stay = true }

local frame = CreateFrame("Button", "EsteriaPet2Frame", UIParent, "SecureUnitButtonTemplate")
frame:SetSize(128, 53)      -- the pet frame's
frame:SetPoint("TOP", PetFrame, "BOTTOM", 0, 5)
frame:SetAttribute("unit", "pet2")
frame:SetAttribute("type1", "target")
frame:RegisterForClicks("AnyUp")

-- The same places as in DragonUI's modules/unitframes/pet.lua.
local portrait = frame:CreateTexture("EsteriaPet2Portrait", "BACKGROUND")
portrait:SetPoint("LEFT", 6, 0)
portrait:SetSize(34, 34)
local background = frame:CreateTexture(nil, "BACKGROUND")
background:SetDrawLayer("BACKGROUND", 1)

local function bar(x, y, width, height)
    local b = CreateFrame("StatusBar", nil, frame)
    b:SetPoint("LEFT", portrait, "RIGHT", x, y)
    b:SetSize(width, height)
    b:SetStatusBarTexture(BARS .. "Health")
    b.text = b:CreateFontString(nil, "OVERLAY", "TextStatusBarText")
    b.text:SetPoint("CENTER", 0, 0)
    b.text:SetFont((b.text:GetFont()), 9, "OUTLINE")
    -- The art is as long as the full bar, so it is cut off rather than squeezed.
    function b:Fill(now, most)
        self:SetMinMaxValues(0, math.max(1, most))
        self:SetValue(now)
        self:GetStatusBarTexture():SetTexCoord(0, most > 0 and now / most or 0, 0, 1)
    end
    return b
end
local health, power = bar(2, 1, 70.5, 10), bar(-1, -9, 74, 7.5)

local top = CreateFrame("Frame", nil, frame)    -- over the bars
top:SetAllPoints()
top:SetFrameLevel(health:GetFrameLevel() + 1)
local border = top:CreateTexture(nil, "ARTWORK")
local glow = top:CreateTexture(nil, "OVERLAY")
glow:SetBlendMode("ADD")
health.text:SetParent(top)
power.text:SetParent(top)
local name = top:CreateFontString(nil, "OVERLAY", "GameFontNormalSmall")
name:SetPoint("CENTER", frame, "CENTER", 10, 13)
name:SetSize(65, 12)
name:SetJustifyH("LEFT")

-- DragonUI has more than one frame art, and its options can change it and the pet frame's scale.
local function skin()
    local UF = DragonUI and DragonUI.UF
    if not UF then return end
    local art = UF.GetFrameSkin().small
    UF.ApplySkinPiece(background, art.background, "LEFT", portrait, "CENTER", -24, -9)
    UF.ApplySkinPiece(border, art.border, "LEFT", portrait, "CENTER", -24, -9)
    UF.ApplySkinPiece(glow, art.flash, "LEFT", portrait, "CENTER", -24, -9)
    if not InCombatLockdown() then frame:SetScale(PetFrame:GetScale()) end
end

local function paint()
    local now, most = UnitHealth("pet2"), UnitHealthMax("pet2")
    local energy, full = UnitPower("pet2"), UnitPowerMax("pet2")
    local _, kind = UnitPowerType("pet2")
    local over = frame:IsMouseOver()
    name:SetText(UnitName("pet2") or "Second Pet")      -- none in move mode
    health:Fill(now, most)
    power:SetStatusBarTexture(BARS .. (POWERS[kind] or "Mana"))
    power:Fill(energy, full)
    health.text:SetText(UnitIsDead("pet2") and DEAD or over and now .. " / " .. most or "")
    power.text:SetText(over and energy .. " / " .. full or "")
    -- Red and pulsing while it fights, like the pet frame's.
    glow:SetVertexColor(0.5 + 0.2 * math.sin(GetTime() * 9), 0, 0, UnitAffectingCombat("pet2") and 0.8 or 0)
end

local wait = 0
frame:SetScript("OnUpdate", function(_, elapsed)
    wait = wait - elapsed
    if wait > 0 then return end
    wait = 0.05
    paint()
end)
local function face() SetPortraitTexture(portrait, "pet2") end
frame:SetScript("OnShow", function() skin(); face(); paint() end)

-- Its box in DragonUI's move mode. widgets.pet2 in the DragonUI profile is where it was put, nil while it hangs under the
-- pet frame. The frame can't be moved in combat.
local box, late
local function place()
    late = InCombatLockdown()
    if late or not (DragonUI and DragonUI.db) then return end
    local spot = DragonUI.db.profile.widgets.pet2
    frame:ClearAllPoints()
    box:ClearAllPoints()
    if spot then
        box:SetPoint(spot.anchor, UIParent, spot.anchor, spot.posX, spot.posY)
        frame:SetPoint("CENTER", box)
    else
        frame:SetPoint("TOP", PetFrame, "BOTTOM", 0, 5)
        box:SetPoint("CENTER", frame)
    end
    DragonUI.SetEditorBoxScale(box, PetFrame:GetScale())
end
local function moved()
    local x, y = box:GetCenter()
    local midX, midY = UIParent:GetCenter()
    DragonUI.db.profile.widgets.pet2 = { anchor = "CENTER", posX = math.floor(x - midX + 0.5), posY = math.floor(y - midY + 0.5) }
    place()
end
if DragonUI and DragonUI.RegisterEditableFrame then
    box = DragonUI.CreateUIFrame(130, 44, "PetFrame2")
    box.editorText:SetText("Second Pet")
    box:HookScript("OnDragStop", moved)
    DragonUI:RegisterEditableFrame({
        name = "PetFrame2", frame = box, onNudge = moved,
        showTest = function() UnregisterUnitWatch(frame); frame:Show(); place() end,
        hideTest = function() if not UnitExists("pet2") then frame:Hide() end; RegisterUnitWatch(frame) end,
        isDefaultPosition = function() return not DragonUI.db.profile.widgets.pet2 end,
        resetPosition = function() DragonUI.db.profile.widgets.pet2 = nil; place() end,
    })
    hooksecurefunc(DragonUI, "RefreshPetFrame", function() skin(); place() end)
    frame:RegisterEvent("PLAYER_LOGIN")
    frame:RegisterEvent("PLAYER_REGEN_ENABLED")
end

frame:SetScript("OnEvent", function(_, event, unit)
    if event == "PLAYER_LOGIN" or event == "PLAYER_REGEN_ENABLED" and late then place() end
    if event == "UNIT_PET" and unit == "player" or unit == "pet2" then face() end
end)
frame:RegisterEvent("UNIT_PORTRAIT_UPDATE")
frame:RegisterEvent("UNIT_MODEL_CHANGED")
frame:RegisterEvent("UNIT_PET")
frame:SetScript("OnEnter", function(self)
    GameTooltip_SetDefaultAnchor(GameTooltip, self)
    GameTooltip:SetUnit("pet2")
    GameTooltip:Show()
end)
frame:SetScript("OnLeave", function() GameTooltip:Hide() end)
frame:Hide()
RegisterUnitWatch(frame)    -- shows it while there is a second pet, in combat too

SLASH_ESTERIAPETTWO1 = "/pet2"
SlashCmdList.ESTERIAPETTWO = function(text)
    text = text:lower():match("^%s*(%l*)")
    if ORDERS[text] then return SendAddonMessage("ESTPET", "order\t" .. text, "WHISPER", UnitName("player")) end
    DEFAULT_CHAT_FRAME:AddMessage("/pet2 attack, follow or stay: an order for your second pet alone.")
end
