-- Esteria housing: the Apartments window, for GMs (docs/housing/world-homes.md). Places, moves and edits the apartment
-- building closest to you (60 yd), as the .apartment commands do. Commands are "wh\tgm..." (EsteriaHousing_Commerce);
-- the server refuses them below GameMaster and answers with an "aptgm" record, "aptunit" and "whskirt" lines
-- (mod-esteria-housing HousingWorldHome.inc). Opened from the World Home window (GMs only) or /apartments.

if not EsteriaHousing_IsAvailable or not EsteriaHousingUI or not EsteriaHousingUI.Kit or not EsteriaHousingUI.PlotKey then return end
local H = EsteriaHousingUI
local K = H.Kit
local Fields, Num, LINE_H = K.Fields, K.Num, K.LINE_H

local function Send(...) EsteriaHousing_Commerce(strjoin("\t", "wh", ...)) end
local function F(v) return string.format("%.2f", v) end

local bld, tenants, skirts = nil, {}, {}
local wanted = false -- opened by hand: the next answer shows the window (a late poll answer after closing doesn't)

local W = K.Window("EsteriaHousingApartmentGM", 400, 420, "Interface\\Icons\\INV_Misc_Key_10")
W:SetPoint("CENTER", 60, 40)
W.title:SetText("Apartments (GM)")
local box = K.Inset(W, K.BOX_TOP + 24, 50)

local whichLine = K.Line(box, 1, -8, "Building")
local unitsLine = K.Line(box, 2, -8, "Units let")

-- the keys: yards along the building's own facing, like .apartment nudge; Shift is a fifth of a step
local function Nudge(forward, side, up, turn)
  if not bld then return end
  local q = IsShiftKeyDown() and 0.2 or 1
  Send("gmnudge", F(forward * 0.5 * q), F(side * 0.5 * q), F(up * 0.25 * q), F(turn * 5 * q))
end
local values = {}
local function KeyRow(i, label, keys)
  local line = K.Line(box, i, -8, label)
  local last
  for _, spec in ipairs(keys) do
    local b = H.PlotKey("Apt" .. spec[1], line, spec[2], spec[3], spec[4], spec[5])
    if last then b:SetPoint("LEFT", last, "RIGHT", 4, 0) else b:SetPoint("LEFT", 92, 0) end
    last = b
  end
  values[i] = line.value
  return line
end
KeyRow(3, "Position", {
  { "Left", "housing-hotkey-icon-arrow-left", function() Nudge(0, 1, 0, 0) end, "Move toward the building's left (facing its door)" },
  { "Out", "housing-hotkey-icon-arrow-up", function() Nudge(1, 0, 0, 0) end, "Move out of its front door" },
  { "In", "housing-hotkey-icon-arrow-down", function() Nudge(-1, 0, 0, 0) end, "Move back, away from its front door" },
  { "Right", "housing-hotkey-icon-arrow-right", function() Nudge(0, -1, 0, 0) end, "Move toward the building's right" } })
KeyRow(4, "Height", {
  { "Down", "housing-floor-arrow-down-default", function() Nudge(0, 0, -1, 0) end, "Lower it" },
  { "Up", "housing-floor-arrow-up-default", function() Nudge(0, 0, 1, 0) end, "Raise it" } })
KeyRow(5, "Rotation", {
  { "TurnLeft", "decor-ability-expert-rotate-default", function() Nudge(0, 0, 0, 1) end, "Turn left 5\194\176" },
  { "TurnRight", "decor-ability-expert-rotate-default", function() Nudge(0, 0, 0, -1) end, "Turn right 5\194\176", true } })
local function CycleSkirt(step)
  if not bld or #skirts == 0 then return end
  Send("gmskirt", tostring((bld.skirt + step) % #skirts))
end
KeyRow(6, "Foundation", {
  { "SkirtPrev", "housing-hotkey-icon-arrow-left", function() CycleSkirt(-1) end, "Previous foundation stone" },
  { "SkirtNext", "housing-hotkey-icon-arrow-right", function() CycleSkirt(1) end, "Next foundation stone" } })

local tenantText = box:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
tenantText:SetPoint("TOPLEFT", 14, -8 - 6 * (LINE_H + 2) - 6); tenantText:SetPoint("RIGHT", -14, 0)
tenantText:SetJustifyH("LEFT"); tenantText:SetJustifyV("TOP"); tenantText:SetHeight(60)

local add = K.Button(W, "Place new", 110); add:SetPoint("BOTTOMLEFT", 16, 16)
add:SetScript("OnClick", function() Send("gmadd") end)
local move = K.Button(W, "Move here", 110); move:SetPoint("LEFT", add, "RIGHT", 8, 0)
move:SetScript("OnClick", function() Send("gmmove") end)
local remove = K.Button(W, "Remove", 110); remove:SetPoint("BOTTOMRIGHT", -16, 16)
for _, spec in ipairs({ { add, "Place a new building", "16 yd in front of you, its front door toward you." },
  { move, "Move the closest building", "To 16 yd in front of you, tenants and all." },
  { remove, "Remove the closest building", "Only once nobody rents a unit there." } }) do
  spec[1]:SetScript("OnEnter", function(self)
    GameTooltip:SetOwner(self, "ANCHOR_TOP"); GameTooltip:AddLine(spec[2]); GameTooltip:AddLine(spec[3], 1, 1, 1, true)
    GameTooltip:Show()
  end)
  spec[1]:SetScript("OnLeave", function() GameTooltip:Hide() end)
end
StaticPopupDialogs["ESTERIA_HOUSING_APT_REMOVE"] = {
  text = "Remove apartment building %s?", button1 = ACCEPT, button2 = CANCEL, timeout = 0, hideOnEscape = true,
  OnAccept = function() Send("gmremove") end,
}
remove:SetScript("OnClick", function() if bld then StaticPopup_Show("ESTERIA_HOUSING_APT_REMOVE", bld.id) end end)

local function Draw(message)
  W.status:SetText(bld and string.format("Building %d, the closest within 60 yd.", bld.id) or "No apartment building within 60 yd.")
  W.note:SetText(message or "")
  if message and message ~= "" then UIErrorsFrame:AddMessage(message, 1, 0.82, 0) end
  whichLine.value:SetText(bld and string.format("%d, %s (%s yd)", bld.id, bld.zone, bld.dist) or "None near")
  unitsLine.value:SetText(bld and string.format("%d of %d", #tenants, bld.units) or "")
  values[3]:SetText(bld and "Shift: fine" or "")
  local sk = bld and skirts[bld.skirt + 1]
  values[6]:SetText(sk and sk.name or "")
  local list = {}
  for _, t in ipairs(tenants) do list[#list + 1] = string.format("Unit %d: %s", t.unit, t.name) end
  tenantText:SetText(bld and (#list > 0 and table.concat(list, "   ") or "|cffb0b0b0No tenants.|r") or "")
  for _, b in ipairs({ move, remove }) do if bld then b:Enable() else b:Disable() end end
end

local listener = CreateFrame("Frame")
listener:RegisterEvent("ESTERIA_HOUSING_COMMERCE")
listener:SetScript("OnEvent", function()
  local text = EsteriaHousing_GetCommerce()
  if not text:find("^aptgm\t") then return end
  tenants, skirts = {}, {}
  local message
  for line in text:gmatch("[^\n]+") do
    local f = Fields(line)
    if f[1] == "aptgm" then
      bld = Num(f[2]) == 1 and { id = Num(f[3]), units = Num(f[4]), zone = f[5] or "", skirt = Num(f[6]), dist = f[7] or "" } or nil
      message = f[8]
    elseif f[1] == "aptunit" then tenants[#tenants + 1] = { unit = Num(f[2]), name = f[3] or "" }
    elseif f[1] == "whskirt" then skirts[Num(f[2]) + 1] = { name = f[3] or "" }
    end
  end
  Draw(message)
  if wanted then wanted = false; W:Show() end
end)

-- the closest building changes as you walk: ask again every few seconds while open
local since = 0
W:SetScript("OnUpdate", function(_, elapsed)
  since = since + elapsed
  if since >= 3 then since = 0; Send("gmstatus") end
end)

function H.OpenApartmentGM()
  since = 0; wanted = true
  Send("gmstatus") -- the answer opens the window; a non-GM gets none
end
SLASH_ESTERIAAPARTMENTS1 = "/apartments"
SlashCmdList.ESTERIAAPARTMENTS = H.OpenApartmentGM
