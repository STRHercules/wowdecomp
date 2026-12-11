-- Esteria housing: world homes on the minimap (docs/housing/world-homes.md). Every few seconds the server is asked for
-- the standing world homes on this map ("wh\tpins", answered by "whpins" then "whpin" x y owner state lines); each gets
-- a house icon placed from the player's world position (EsteriaHousing_GetPlayerPosition), and its tooltip says whose
-- it is and whether you may go in.

if not EsteriaHousing_IsAvailable or not EsteriaHousingUI or not EsteriaHousingUI.Atlas then return end
if not EsteriaHousing_GetPlayerPosition or not EsteriaHousing_Commerce then return end
local H = EsteriaHousingUI

local ASK_EVERY = 10 -- seconds between asks; homes rarely move
-- minimap diameter in yards per zoom level, outdoors (stock client values)
-- shortcut: indoor zoom (smaller diameters) is not detected, so pins sit wrong in caves; homes stand outdoors
local DIAMETER = { [0] = 466.67, 400, 333.33, 266.67, 200, 133.33 }
local STATE = {
  [0] = { "|cff40ff40Open to you|r", false },
  [1] = { "|cffff6060Closed to you|r", false },
  [2] = { "|cffff6060Locked: its upkeep is unpaid|r", true },
  [3] = { "|cff80c0ffYour home|r", false },
}

local homes, pins = {}, {}

local function Pin(i)
  if pins[i] then return pins[i] end
  local p = CreateFrame("Button", nil, Minimap)
  p:SetSize(16, 16); p:SetFrameLevel(Minimap:GetFrameLevel() + 5)
  p.tex = p:CreateTexture(nil, "OVERLAY"); p.tex:SetAllPoints()
  p:SetScript("OnEnter", function(self)
    local h = self.home
    GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
    GameTooltip:AddLine(h.owner .. "'s home")
    GameTooltip:AddLine(STATE[h.state] and STATE[h.state][1] or "")
    GameTooltip:Show()
  end)
  p:SetScript("OnLeave", function() GameTooltip:Hide() end)
  pins[i] = p
  return p
end

local function Place()
  local px, py, _, facing = EsteriaHousing_GetPlayerPosition()
  if not px then
    for _, p in ipairs(pins) do p:Hide() end
    return
  end
  local radius = Minimap:GetWidth() / 2
  local perYard = Minimap:GetWidth() / (DIAMETER[Minimap:GetZoom()] or DIAMETER[0])
  local f = GetCVar("rotateMinimap") == "1" and math.rad(facing) or 0
  local c, s = math.cos(f), math.sin(f)
  for i, h in ipairs(homes) do
    local p = Pin(i)
    -- world x is north, y is west: north-up screen right = -west, up = north; a turning minimap keeps facing up
    local sx, sy = -(h.y - py) * perYard, (h.x - px) * perYard
    sx, sy = sx * c + sy * s, -sx * s + sy * c
    if sx * sx + sy * sy > (radius - 6) * (radius - 6) then
      p:Hide()
    else
      p:ClearAllPoints(); p:SetPoint("CENTER", Minimap, "CENTER", sx, sy)
      p:Show()
    end
  end
  for i = #homes + 1, #pins do pins[i]:Hide() end
end

local function Ask() EsteriaHousing_Commerce("wh\tpins") end

local listener = CreateFrame("Frame")
listener:RegisterEvent("ESTERIA_HOUSING_COMMERCE")
listener:RegisterEvent("PLAYER_ENTERING_WORLD")
listener:SetScript("OnEvent", function(_, event)
  if event == "PLAYER_ENTERING_WORLD" then
    homes = {}; Place(); Ask()
    return
  end
  local text = EsteriaHousing_GetCommerce()
  if not text:find("^whpins") then return end
  homes = {}
  for line in text:gmatch("[^\n]+") do
    local x, y, owner, state = line:match("^whpin\t([^\t]+)\t([^\t]+)\t([^\t]*)\t(%d+)")
    if x then homes[#homes + 1] = { x = tonumber(x), y = tonumber(y), owner = owner, state = tonumber(state) } end
  end
  for i, h in ipairs(homes) do
    local p = Pin(i)
    p.home = h
    H.Atlas(p.tex, h.state == 3 and "housefinder_main-icon" or "housefinder_friend-plot-icon")
    p.tex:SetDesaturated(STATE[h.state] and STATE[h.state][2] or false)
  end
  Place()
end)

local sinceAsk, sincePlace = 0, 0
listener:SetScript("OnUpdate", function(_, elapsed)
  sinceAsk, sincePlace = sinceAsk + elapsed, sincePlace + elapsed
  if sinceAsk >= ASK_EVERY then sinceAsk = 0; Ask() end
  if sincePlace >= 0.05 and #homes > 0 then sincePlace = 0; Place() end
end)
