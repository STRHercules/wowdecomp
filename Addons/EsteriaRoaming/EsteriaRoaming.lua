-- Skulls for roaming bosses. While a boss lives, the server sends its position every 3 seconds to everyone in its zone:
-- "ERB" entry, map, x, y, z, level, name. No message for 10 seconds means it died, left, or you changed zone.
if not EsteriaHousing_GetPlayerPosition or not EsteriaShips_MapPoint then return end

local TIMEOUT = 10
-- Outdoor minimap diameter in yards per zoom level; roaming bosses only appear outdoors.
local MINIMAP_YARDS = { [0] = 466 + 2 / 3, 400, 333 + 1 / 3, 266 + 2 / 3, 200, 133 + 1 / 3 }
local bosses = {} -- [entry] = { map, x, y, z, level, name, seen, dist, mini = pin, world = pin }

local function newPin(parent, size, tooltip, boss)
    local pin = CreateFrame("Frame", nil, parent)
    pin:SetSize(size, size)
    pin:SetFrameLevel(parent:GetFrameLevel() + 7)
    pin:EnableMouse(true)
    local icon = pin:CreateTexture(nil, "OVERLAY")
    icon:SetAllPoints()
    icon:SetTexture("Interface\\TargetingFrame\\UI-RaidTargetingIcon_8")
    pin:SetScript("OnEnter", function(self)
        tooltip:SetOwner(self, "ANCHOR_RIGHT")
        tooltip:SetText(boss.name, 1, 0.25, 0.2)
        tooltip:AddLine("Level " .. boss.level .. " roaming boss", 1, 1, 1)
        if boss.dist then tooltip:AddLine(math.floor(boss.dist + 0.5) .. " yards away", 0.7, 0.7, 0.7) end
        tooltip:Show()
    end)
    pin:SetScript("OnLeave", function() tooltip:Hide() end)
    pin:Hide()
    return pin
end

local function hide(boss)
    boss.mini:Hide()
    boss.world:Hide()
end

local function placeMini(boss)
    local px, py, _, facing = EsteriaHousing_GetPlayerPosition()
    if not px then boss.mini:Hide() return end
    -- World x is north and y is west. A rotating minimap turns the world by the player's facing.
    local x, y = py - boss.y, boss.x - px
    boss.dist = math.sqrt(x * x + y * y)
    local f = GetCVar("rotateMinimap") == "1" and math.rad(facing) or 0
    x, y = x * math.cos(f) + y * math.sin(f), y * math.cos(f) - x * math.sin(f)
    local width = Minimap:GetWidth()
    local scale, edge = width / MINIMAP_YARDS[Minimap:GetZoom()], width / 2 - 8
    local far = boss.dist * scale > edge
    if far then scale = edge / boss.dist end -- out of range: a faded skull on the rim shows the way
    boss.mini:ClearAllPoints()
    boss.mini:SetPoint("CENTER", Minimap, "CENTER", x * scale, y * scale)
    boss.mini:SetAlpha(far and 0.6 or 1)
    boss.mini:Show()
end

local function placeWorld(boss)
    if not WorldMapButton:IsVisible() then return end
    local x, y = EsteriaShips_MapPoint(boss.map, boss.x, boss.y, boss.z)
    if not x then boss.world:Hide() return end
    boss.world:ClearAllPoints()
    boss.world:SetPoint("CENTER", WorldMapButton, "TOPLEFT", x * WorldMapButton:GetWidth(), -y * WorldMapButton:GetHeight())
    boss.world:Show()
end

local driver = CreateFrame("Frame")
driver:RegisterEvent("CHAT_MSG_ADDON")
driver:RegisterEvent("PLAYER_ENTERING_WORLD")
driver:SetScript("OnEvent", function(_, event, prefix, body, channel, sender)
    if event == "PLAYER_ENTERING_WORLD" then
        for _, boss in pairs(bosses) do boss.seen = nil; hide(boss) end
        return
    end
    if prefix ~= "ERB" or channel ~= "WHISPER" or sender ~= UnitName("player") then return end
    local entry, map, x, y, z, level, name = body:match("^(%d+)\t(%d+)\t(%-?%d+)\t(%-?%d+)\t(%-?%d+)\t(%d+)\t(.+)$")
    if not entry then return end
    local boss = bosses[entry]
    if not boss then
        boss = {}
        boss.mini = newPin(Minimap, 16, GameTooltip, boss)
        boss.world = newPin(WorldMapButton, 24, WorldMapTooltip, boss)
        bosses[entry] = boss
    end
    boss.map, boss.x, boss.y, boss.z = tonumber(map), tonumber(x), tonumber(y), tonumber(z)
    boss.level, boss.name, boss.seen = level, name, GetTime()
end)

local since = 0
driver:SetScript("OnUpdate", function(_, elapsed)
    since = since + elapsed
    if since < 0.05 then return end
    since = 0
    for _, boss in pairs(bosses) do
        if boss.seen and GetTime() - boss.seen > TIMEOUT then
            boss.seen = nil
            hide(boss)
        elseif boss.seen then
            placeMini(boss)
            placeWorld(boss)
        end
    end
end)
