-- Esteria housing: the World Home window (docs/housing/world-homes.md). One house per account, placed anywhere allowed in
-- the open world and kept there by weekly upkeep from its coffer, plus materials for its condition. Commands start with
-- "wh\t" (EsteriaHousing_Commerce); the answer is a "worldhome" record with "whhouse", "whstyle" and "whmat" lines
-- (mod-esteria-housing HousingWorldHome.inc). Opened from the Neighborhood window or /worldhome. An apartment unit (rented
-- at an apartment building's door) is shown here too: same coffer and rent, no condition.

if not EsteriaHousing_IsAvailable or not EsteriaHousingUI or not EsteriaHousingUI.Kit then return end
local H = EsteriaHousingUI
local K = H.Kit
local Fields, Num, Show, LINE_H, BOX_TOP = K.Fields, K.Num, K.Show, K.LINE_H, K.BOX_TOP
if not H.PlotKey then return end -- Plot.lua's placement keys

local function Send(...) EsteriaHousing_Commerce(strjoin("\t", "wh", ...)) end
local function Coins(copper) return GetCoinTextureString and GetCoinTextureString(Num(copper)) or tostring(copper) end
local function Span(s)
  s = Num(s)
  local d, h = math.floor(s / 86400), math.floor(s % 86400 / 3600)
  if d > 0 then return string.format("%dd %dh", d, h) end
  return string.format("%dh %dm", h, math.floor(s % 3600 / 60))
end

local NONE, STANDING, LOCKED, PACKED = 0, 1, 2, 3
local home, houses, styles, materials, skirts = nil, {}, {}, {}, {}
local choice = 0 -- house to place: 0 a new one
local style = 0 -- house style to build it in: 0 the house's own look
-- where it goes from the spot in front of you, as the plot Placement keys: dx north, dy west, dz up, turn degrees,
-- scale (0: the house's own size). Before placing these ride on Preview/Place; a standing home answers with its own.
local nudge = { dx = 0, dy = 0, dz = 0, turn = 0, scale = 0 }
local skirt = 0 -- foundation style ("whskirt" index) before placing; a standing home keeps its own (home.skirt)
local foundation -- foundation on/off before placing; nil: as the house's look starts (none under StarCraft II buildings)
local REACH = 15
local quiet = false -- the next answer was asked for without opening this window

local W = K.Window("EsteriaHousingWorldHome", 400, 530, "Interface\\Icons\\INV_Misc_Map02")
W:SetPoint("CENTER", 0, 40) -- H.Panel leaves placing to the caller; an unanchored frame is never drawn
W.title:SetText("World Home")
local box = K.Inset(W, BOX_TOP + 24, 16)

local stateLine = K.Line(box, 1, -8, "Where")
local cofferLine = K.Line(box, 2, -8, "Coffer")
local dueLine = K.Line(box, 3, -8, "Next upkeep")
local owedLine = K.Line(box, 4, -8, "Owed")
local condLine = K.Line(box, 5, -8, "Condition")

-- condition: materials from the bags
local repair = K.Button(condLine, "Repair", 76); repair:SetPoint("RIGHT", -4, 0)
condLine.value:ClearAllPoints(); condLine.value:SetPoint("RIGHT", repair, "LEFT", -8, 0)
repair:SetScript("OnClick", function() Send("maintain") end)
repair:SetScript("OnEnter", function(self)
  GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
  GameTooltip:AddLine("Repair with materials")
  GameTooltip:AddLine("Takes wood, cloth bolts, leather, bars and stone from your bags until the home is in perfect condition.", 1, 1, 1, true)
  local carried = false
  for _, m in ipairs(materials) do
    if m.count > 0 then
      carried = true
      GameTooltip:AddDoubleLine(m.name .. " x" .. m.count, "+" .. m.points .. " each", 1, 1, 1, 0.5, 1, 0.5)
    end
  end
  if not carried then GameTooltip:AddLine("You carry none of them.", 1, 0.3, 0.3) end
  GameTooltip:Show()
end)
repair:SetScript("OnLeave", function() GameTooltip:Hide() end)

-- the coffer: gold in, owed weeks paid first
local depositLine = K.Line(box, 6, -8, "Deposit gold")
local depositButton = K.Button(depositLine, "Deposit", 76); depositButton:SetPoint("RIGHT", -4, 0)
local depositBox = K.Box(depositLine, 70, true); depositBox:SetPoint("RIGHT", depositButton, "LEFT", -6, 0)
local function Deposit()
  depositBox:ClearFocus()
  local gold = Num(depositBox:GetText())
  if gold > 0 then Send("deposit", tostring(gold * 10000)); depositBox:SetText("") end
end
depositButton:SetScript("OnClick", Deposit)
depositBox:SetScript("OnEnterPressed", Deposit)

-- placing: which house, preview, place
-- rows 2-3: shown only with no home standing, when the coffer rows they share are hidden
local houseLine = K.Line(box, 2, -8, "House")
local houseButton = K.Button(houseLine, "", 230); houseButton:SetPoint("RIGHT", -4, 0)
local function HouseName(id)
  if id == 0 then return "A new house" end
  for _, h in ipairs(houses) do if h.id == id then return h.label end end
  return "House " .. id
end
houseButton:SetScript("OnClick", function(self)
  local order, at = { 0 }, 1
  for _, h in ipairs(houses) do order[#order + 1] = h.id end
  for i, id in ipairs(order) do if id == choice then at = i end end
  choice = order[at % #order + 1]
  foundation = nil
  self:SetText(HouseName(choice))
  H.RedrawWorldHome()
end)
houseButton:SetScript("OnEnter", function(self)
  GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
  GameTooltip:AddLine("Which house")
  GameTooltip:AddLine("A new house, or one of yours mirrored here: the same rooms and decor, and the look of its plot.", 1, 1, 1, true)
  GameTooltip:Show()
end)
houseButton:SetScript("OnLeave", function() GameTooltip:Hide() end)
local styleLine = K.Line(box, 3, -8, "Style")
local styleButton = K.Button(styleLine, "", 230); styleButton:SetPoint("RIGHT", -4, 0)
local function StyleName(id)
  if id == 0 then return "Its own look" end
  for _, st in ipairs(styles) do if st.id == id then return st.name end end
  return "Style " .. id
end
styleButton:SetScript("OnClick", function(self)
  local own = 92 -- what a new house starts as: Human House (Small)
  for _, h in ipairs(houses) do if h.id == choice then own = h.style end end
  H.OpenStyles({ styles = styles, picked = style, own = own, pick = function(id)
    style = id
    foundation = nil
    self:SetText(StyleName(style))
    H.RedrawWorldHome()
  end })
end)
styleButton:SetScript("OnEnter", function(self)
  GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
  GameTooltip:AddLine("House style")
  GameTooltip:AddLine("Its own look keeps the look of the house's plot (a new house: the small human house). Any other style builds it in that style. Click to browse them all in 3D.", 1, 1, 1, true)
  GameTooltip:Show()
end)
styleButton:SetScript("OnLeave", function() GameTooltip:Hide() end)
-- Placement: the plot window's keys. Before placing they move the preview; a standing home moves (every rule checked).
local function F(v) return string.format("%.2f", v) end
local function PlaceArgs() return F(nudge.dx), F(nudge.dy), F(nudge.dz), F(nudge.turn), F(nudge.scale), tostring(skirt),
  foundation == nil and "" or foundation and "1" or "0" end
local function SendPreview() Send("preview", tostring(choice), tostring(style), PlaceArgs()) end
local function Standing() return home and (home.state == STANDING or home.state == LOCKED) and home.unit == 0 end
-- is there a foundation: a standing home's own, else the owner's pick, else what the chosen look starts with
local function Foundation()
  if Standing() then return home.foundation end
  if foundation ~= nil then return foundation end
  for _, look in ipairs(style ~= 0 and styles or houses) do
    if look.id == (style ~= 0 and style or choice) then return look.foundation end
  end
  return true
end
-- an island in mid-air (the Floating styles): no foundation
local function Floating() return H.styleCategory[Standing() and home.style or style] == "Floating" end
local function Nudge(north, west, turn, up, grow)
  local n = Standing() and home.look or nudge
  -- fine steps: 0.2 yd and 4 degrees, Shift a quarter of that (0.05 yd, 1 degree, size 0.01)
  local q = IsShiftKeyDown() and 0.25 or 1
  local step = 0.2 * q
  local dx, dy = n.dx + north * step, n.dy + west * step
  local d = math.sqrt(dx * dx + dy * dy)
  if d > REACH then dx, dy = dx * REACH / d, dy * REACH / d end
  local dz = math.max(-15, math.min(15, n.dz + (up or 0) * step))
  local scale = n.scale
  if grow then scale = math.max(0.5, math.min(1.5, (scale > 0 and scale or 1) + grow * 0.05 * q)); scale = math.floor(scale * 100 + 0.5) / 100 end
  local t = (n.turn + turn * q) % 360
  if Standing() then Send("adjust", F(dx), F(dy), F(dz), F(t), F(scale > 0 and scale or 1))
  else nudge = { dx = dx, dy = dy, dz = dz, turn = t, scale = scale }; H.RedrawWorldHome(); SendPreview() end
end
local values, placeRows = {}, {}
local function PlaceRow(label, keys)
  local line = K.Line(box, 1, -8, label)
  local last
  line.keys = {}
  for _, spec in ipairs(keys) do
    local b = H.PlotKey("WH" .. spec[1], line, spec[2], spec[3], spec[4], spec[5])
    if last then b:SetPoint("LEFT", last, "RIGHT", 4, 0) else b:SetPoint("LEFT", 92, 0) end
    last = b
    line.keys[#line.keys + 1] = b
  end
  local value = line:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
  value:SetPoint("RIGHT", -10, 0); value:SetJustifyH("RIGHT")
  values[#placeRows + 1] = value
  placeRows[#placeRows + 1] = line
  return line
end
PlaceRow("Position", {
  { "West", "housing-hotkey-icon-arrow-left", function() Nudge(0, 1, 0) end, "Move west" },
  { "North", "housing-hotkey-icon-arrow-up", function() Nudge(1, 0, 0) end, "Move north" },
  { "South", "housing-hotkey-icon-arrow-down", function() Nudge(-1, 0, 0) end, "Move south" },
  { "East", "housing-hotkey-icon-arrow-right", function() Nudge(0, -1, 0) end, "Move east" } })
PlaceRow("Height", {
  { "Down", "housing-floor-arrow-down-default", function() Nudge(0, 0, 0, -1) end, "Lower the house" },
  { "Up", "housing-floor-arrow-up-default", function() Nudge(0, 0, 0, 1) end, "Raise the house" } })
PlaceRow("Rotation", {
  { "TurnLeft", "decor-ability-expert-rotate-default", function() Nudge(0, 0, 4) end, "Turn left 4\194\176" },
  { "TurnRight", "decor-ability-expert-rotate-default", function() Nudge(0, 0, -4) end, "Turn right 4\194\176", true } })
PlaceRow("Size", {
  { "Smaller", "-", function() Nudge(0, 0, 0, 0, -1) end, "Make the house smaller" },
  { "Bigger", "+", function() Nudge(0, 0, 0, 0, 1) end, "Make the house bigger" } })
-- the foundation: on or off, and the stone it shows where the ground drops away under the house
local function CycleSkirt(step)
  if #skirts == 0 then return end
  local at = ((Standing() and home.skirt or skirt) + step) % #skirts
  if Standing() then Send("skirt", tostring(at))
  else skirt = at; H.RedrawWorldHome(); SendPreview() end
end
local skirtLine = PlaceRow("Foundation", {
  { "SkirtPrev", "housing-hotkey-icon-arrow-left", function() CycleSkirt(-1) end, "Previous foundation stone" },
  { "SkirtNext", "housing-hotkey-icon-arrow-right", function() CycleSkirt(1) end, "Next foundation stone" } })
local skirtPrev, skirtNext = skirtLine.keys[1], skirtLine.keys[2]
local skirtCheck = CreateFrame("CheckButton", nil, skirtLine, "UICheckButtonTemplate")
skirtCheck:SetSize(24, 24); skirtCheck:SetPoint("LEFT", 90, 0)
skirtPrev:ClearAllPoints(); skirtPrev:SetPoint("LEFT", skirtCheck, "RIGHT", 4, 0)
skirtCheck:SetScript("OnClick", function()
  local on = not Foundation()
  if Standing() then Send("foundation", on and "1" or "0")
  else foundation = on; H.RedrawWorldHome(); SendPreview() end
end)
skirtCheck:SetScript("OnEnter", function(self)
  GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
  GameTooltip:AddLine("Foundation")
  GameTooltip:AddLine("A stone base under the house, reaching down to the ground where it drops away. Unchecked, the house stands straight on the ground.", 1, 1, 1, true)
  GameTooltip:Show()
end)
skirtCheck:SetScript("OnLeave", function() GameTooltip:Hide() end)
local resetLine = K.Line(box, 1, -8, "Back to the first spot")
placeRows[#placeRows + 1] = resetLine
local reset = K.Button(resetLine, "Reset", 76); reset:SetPoint("RIGHT", -4, 0)
reset:SetScript("OnClick", function()
  if Standing() then Send("adjust", "0", "0", "0", "0", F(home.look.scale > 0 and home.look.scale or 1))
  else nudge = { dx = 0, dy = 0, dz = 0, turn = 0, scale = 0 }; H.RedrawWorldHome(); SendPreview() end
end)
local hint = box:CreateFontString(nil, "OVERLAY", "GameFontDisableSmall")
function H.RedrawWorldHome()
  local n = Standing() and home.look or nudge
  values[1]:SetText(string.format("%.2f N  %.2f W", n.dx, n.dy))
  values[2]:SetText(string.format("%+.2f yd", n.dz))
  values[3]:SetText(string.format("%g\194\176", n.turn))
  values[4]:SetText(n.scale > 0 and string.format("x%.2f", n.scale) or "Its own")
  local sk = skirts[(Standing() and home.skirt or skirt) + 1]
  local floating = Floating()
  local on = Foundation() and not floating
  values[5]:SetText(floating and "Floating" or not on and "None" or sk and sk.name or "")
  Show(skirtCheck, not floating)
  hint:SetText(floating and "Built in front of you at your own height: fly to where you want it, or stand where the door should face. Water and steep ground below don't matter. Not over cities, or near flight masters or entrances."
    or "Stand where the front door should face: the house is built in front of you, then the keys move it. Not in cities, or near quest givers, vendors, flight masters or entrances. Or rent a unit at an apartment building's door.")
  skirtCheck:SetChecked(on)
  Show(skirtPrev, on); Show(skirtNext, on)
end
-- K.Line places a row by number; the window moves the placement rows under whichever rows show
local function RowAt(line, i) line:ClearAllPoints(); line:SetPoint("TOPLEFT", 6, -8 - (i - 1) * (LINE_H + 2)); line:SetPoint("RIGHT", -6, 0) end

hint:SetPoint("TOPLEFT", resetLine, "BOTTOMLEFT", 4, -6); hint:SetPoint("RIGHT", -10, 0); hint:SetJustifyH("LEFT")
local preview = K.Button(box, "Preview", 110); preview:SetPoint("TOPLEFT", resetLine, "BOTTOMLEFT", 30, -50)
preview:SetScript("OnClick", SendPreview)
local place = K.Button(box, "Place here", 150); place:SetPoint("LEFT", preview, "RIGHT", 12, 0)

StaticPopupDialogs["ESTERIA_HOUSING_WORLDHOME_PLACE"] = {
  text = "Build your home here?", button1 = ACCEPT, button2 = CANCEL, timeout = 0, whileDead = false, hideOnEscape = true,
  hasMoneyFrame = 1,
  OnShow = function(self) MoneyFrame_Update(self.moneyFrame, home and home.placePrice or 0) end,
  OnAccept = function() Send("place", tostring(choice), tostring(style), PlaceArgs()) end,
}
place:SetScript("OnClick", function() StaticPopup_Show("ESTERIA_HOUSING_WORLDHOME_PLACE") end)

StaticPopupDialogs["ESTERIA_HOUSING_WORLDHOME_PACK"] = {
  text = "%s",
  button1 = ACCEPT, button2 = CANCEL, timeout = 0, whileDead = false, hideOnEscape = true,
  OnAccept = function() Send("pack") end,
}
local pack = K.Button(box, "Pack up", 110); pack:SetPoint("BOTTOMRIGHT", -10, 10)
-- GMs only (the server says so): place and edit apartment buildings (ApartmentGM.lua)
local aptGM = K.Button(box, "Apartments (GM)", 130); aptGM:SetPoint("BOTTOMLEFT", 10, 10)
aptGM:SetScript("OnClick", function() if H.OpenApartmentGM then H.OpenApartmentGM() end end)
pack:SetScript("OnClick", function()
  StaticPopup_Show("ESTERIA_HOUSING_WORLDHOME_PACK", home and home.unit > 0
    and "Move out of your apartment? Your rooms, decor and coffer are kept; the unit is let to someone else."
    or "Pack up your world home? It leaves the world; its rooms, decor and coffer are kept. Placing it again costs the placement fee.")
end)

local function Draw()
  if not home then return end
  local s = home.state
  local standing = s == STANDING or s == LOCKED
  local apartment = standing and home.unit > 0
  local where = apartment and string.format("Unit %d, %s, %s", home.unit, home.building, home.zone) or home.zone
  W.status:SetText(s == NONE and "You have no world home yet." or s == PACKED and "Packed up: place it again anywhere allowed."
    or s == LOCKED and "|cffff6060Locked: pay what's owed to open it.|r"
    or apartment and "Your apartment: unit " .. home.unit .. " in " .. (home.zone ~= "" and home.zone or "the world") .. "."
    or "Standing in " .. (home.zone ~= "" and home.zone or "the world") .. ".")
  W.note:SetText(home.message)
  if home.message ~= "" then UIErrorsFrame:AddMessage(home.message, 1, 0.82, 0) end -- the note line is easy to miss
  stateLine.value:SetText(s == NONE and "None" or s == PACKED and "Packed up" or where)
  cofferLine.value:SetText(Coins(home.coffer))
  dueLine.value:SetText(standing and (Coins(home.weekCost) .. "  in " .. Span(home.dueIn)) or Coins(home.weekCost) .. " a week")
  owedLine.value:SetText(home.owed > 0 and string.format("%s  (%d of %d weeks)", Coins(home.owed), home.owedWeeks, home.packWeeks) or "Nothing")
  condLine.value:SetText(home.condition .. "%" .. (home.condition == 0 and "  |cffff6060(upkeep costs more)|r" or ""))
  for _, line in ipairs({ cofferLine, dueLine, owedLine, depositLine }) do Show(line, standing) end
  Show(condLine, standing and not apartment) -- apartments need no materials
  pack:SetText(apartment and "Move out" or "Pack up")
  Show(houseLine, not standing); Show(styleLine, not standing); Show(hint, not standing); Show(preview, not standing); Show(place, not standing)
  -- placement rows: under House/Style before placing, under the coffer rows for a standing home, none for an apartment
  for i, line in ipairs(placeRows) do RowAt(line, (standing and 6 or 3) + i); Show(line, not apartment) end
  H.RedrawWorldHome()
  Show(pack, s == STANDING)
  Show(aptGM, home.gm and H.OpenApartmentGM ~= nil)
  if home.room > 0 then depositButton:Enable() else depositButton:Disable() end -- 3.3.5 has no SetEnabled
  place:SetText("Place here  " .. Coins(home.placePrice))
  houseButton:SetText(HouseName(choice))
  styleButton:SetText(StyleName(style))
end

local listener = CreateFrame("Frame")
listener:RegisterEvent("ESTERIA_HOUSING_COMMERCE")
listener:SetScript("OnEvent", function()
  local text = EsteriaHousing_GetCommerce()
  if not text:find("^worldhome\t") then return end
  houses, styles, materials, skirts = {}, {}, {}, {}
  for line in text:gmatch("[^\n]+") do
    local f = Fields(line)
    if f[1] == "worldhome" then
      home = { state = Num(f[2]), house = Num(f[3]), zone = f[4] or "", coffer = Num(f[5]), weekCost = Num(f[6]),
        dueIn = Num(f[7]), owed = Num(f[8]), owedWeeks = Num(f[9]), packWeeks = Num(f[10]), condition = Num(f[11]),
        placePrice = Num(f[12]), room = Num(f[13]), message = f[14] or "", unit = Num(f[15]), building = f[16] or "",
        look = { dx = Num(f[17]), dy = Num(f[18]), dz = Num(f[19]), turn = Num(f[20]), scale = Num(f[21]) }, skirt = Num(f[22]), gm = Num(f[23]) == 1,
        foundation = f[24] ~= "0", style = Num(f[25]) }
    elseif f[1] == "whhouse" then houses[#houses + 1] = { id = Num(f[2]), label = f[3] or "", foundation = f[4] ~= "0", style = Num(f[5]) }
    elseif f[1] == "whskirt" then skirts[Num(f[2]) + 1] = { name = f[3] or "" }
    elseif f[1] == "whstyle" then
      styles[#styles + 1] = { id = Num(f[2]), name = f[3] or "", foundation = f[4] ~= "0" }
      if (f[5] or "") ~= "" then H.styleCategory[Num(f[2])] = f[5] end
    elseif f[1] == "whmat" then materials[#materials + 1] = { item = Num(f[2]), points = Num(f[3]), count = Num(f[4]), name = f[5] or "" }
    end
  end
  -- a packed-up home goes back up as the house it held, unless another was picked
  if home.state == PACKED and choice == 0 then choice = home.house end
  H.worldHome = home
  H.RedrawStyles()
  if H.RedrawNeighborhood then H.RedrawNeighborhood() end
  -- asked by the Neighborhood window (or a Go): no window, only the server's word if any
  if quiet and not W:IsShown() then
    quiet = false
    if home.message ~= "" then UIErrorsFrame:AddMessage(home.message, 1, 0.82, 0) end
    return
  end
  quiet = false
  Draw()
  W:Show()
end)

-- for the Neighborhood window's My Homes: the world home's state, and the way to its front door
function H.AskWorldHome() quiet = true; Send("status") end
function H.GoWorldHome() quiet = true; Send("go") end

-- open at once and ask; the server's "worldhome" answer fills it in
function H.OpenWorldHome()
  if not home then
    W.status:SetText("Asking the server...")
    W.note:SetText("")
    for _, w in ipairs({ cofferLine, dueLine, owedLine, condLine, depositLine, houseLine, styleLine, hint, preview, place, pack, aptGM }) do w:Hide() end
    for _, w in ipairs(placeRows) do w:Hide() end
  end
  W:Show()
  Send("status")
end
SLASH_ESTERIAWORLDHOME1 = "/worldhome"
SlashCmdList.ESTERIAWORLDHOME = H.OpenWorldHome
