-- Esteria Ships: the Shipwright window (hulls, upgrades, services), the Ship window (status, cargo, logbook) and
-- minimap pins for pirates, wrecks and other captains' ships. The server (EsteriaWoW mod-seamless-ocean,
-- SeamlessShips.cpp "ship windows") owns every rule: this file shows its state lines and sends commands.
--   client -> server  SendAddonMessage("ESHIP", "<command>\t<args>", "WHISPER", me)
--   server -> client  CHAT_MSG_ADDON prefix "ESHIPS": begin / me / track / tier / up / hull / repair / ship / hold /
--                     item / stats / end, then "open\t<window>"; "radar\t<kind,dx,dy;...>" once a second at sea.
local ES = EsteriaStyle
local PREFIX_OUT, PREFIX_IN = "ESHIP", "ESHIPS"
local TIMBER, DOUBLOON, WHISTLE = 961051, 961052, 961050
local TIMBER_PRICE = 50000 -- copper per Salvaged Timber, sold in fives (SeamlessShips.cpp TimberPrice)

-- What the state lines don't carry: base speed (creature speed_run x 7) and places aboard, gunners included
-- (creature_template, tools/make_test_map.py and tools/stage_ships.py HULLS). Rigging ranks add 5% speed each.
local TIER_INFO = {
    [1] = { speed = 12, crew = 2, blurb = "A pair of oars and a plank to sit on. Free to every sailor from level 20." },
    [2] = { speed = 16, crew = 7, blurb = "Longboats and canoes: quick, light and roomy enough for a small crew." },
    [3] = { speed = 27, crew = 8, blurb = "The first hulls with guns: fit up to two cannons at the Shipyard." },
    [4] = { speed = 28, crew = 8, blurb = "Fast, armed and armoured: four cannons and a hold for serious cargo." },
    [5] = { speed = 22, crew = 15, blurb = "Six cannons, a main deck for eight more crew and the deepest hold afloat." },
}
local hullGuns = { [9610008]=true, [9610011]=true, [9610071]=true }
local STATS = { "Yards sailed", "Yards with passengers", "Sea crossings", "Seas", "Hulls", "Shots fired",
    "Shots on others' guns", "Cannon kills", "Pirates sunk", "Doubloons looted", "Hull patches", "Ships sunk",
    "Times sunk", "Wrecks salvaged" }
local PIN = {
    a = { "Alliance patrol", { 0.3, 0.65, 1 } }, h = { "Horde patrol", { 1, 0.45, 0.28 } },
    d = { "Driftwood - Salvage", { 0.82, 0.64, 0.4 } }, c = { "Floating cargo - Salvage", { 0.35, 1, 0.66 } },
    b = { "Lost strongbox - Salvage", { 1, 0.84, 0.18 } },
    p = { "Pirate ship", { 0.95, 0.30, 0.25 } }, w = { "Shipwreck", ES.GOLD }, e = { "Enemy ship", { 1, 0.45, 0.1 } },
    s = { "Ship", { 0.85, 0.85, 0.85 } }, f = { "Group ship", ES.GOOD } }

local PIN_ICON = {
    a = "INV_BannerPVP_02", h = "INV_BannerPVP_01", d = "UI_LumberResource",
    c = "INV_Crate_03", b = "INV_Misc_TreasureChest03b", w = "INV_Misc_Anchor",
    p = "INV_Misc_Bone_HumanSkull_01", e = "INV_ShipMount", s = "INV_11XP_Generic_PandarenBoat01",
    f = "INV_AllianceShipMount",
}

local S = {}           -- the last complete state
local Digital, digitalBuilding = {}, nil -- stowable Esteria Inventory storage items: { guid, entry, count }
local building         -- the state being received
local swFrame, shipFrame
local refreshShipwright, refreshShip, SetSailing

-- Our windows are DIALOG strata and come to the front when clicked, which hid the confirm popups behind them.
local function shipPopup(...)
    local d = StaticPopup_Show(...)
    if d then
        if not d.shipLowers then
            d.shipLowers = true
            d:HookScript("OnHide", function(self) self:SetFrameStrata("DIALOG") end)
        end
        d:SetFrameStrata("FULLSCREEN_DIALOG")
    end
    return d
end

local function send(...) SendAddonMessage(PREFIX_OUT, table.concat({ ... }, "\t"), "WHISPER", UnitName("player")) end
local function shown(region, on) if on then region:Show() else region:Hide() end end
local function money(c) return GetCoinTextureString and GetCoinTextureString(c) or (math.floor(c / 10000) .. "g") end
local function costText(m, t, d)
    local parts = {}
    if m and m > 0 then parts[#parts + 1] = money(m) end
    if t and t > 0 then parts[#parts + 1] = t .. " |TInterface\\Icons\\INV_TradeskillItem_03:0|t Timber" end
    if d and d > 0 then parts[#parts + 1] = d .. " |TInterface\\Icons\\INV_Misc_Coin_09:0|t Doubloons" end
    return #parts > 0 and table.concat(parts, "  ") or "Free"
end
local function affordable(m, t, d)
    return GetMoney() >= (m or 0) and (S.me and S.me.timber or 0) >= (t or 0) and (S.me and S.me.doubloons or 0) >= (d or 0)
end
local function commas(n)
    local s = tostring(math.floor(n or 0))
    while true do local r, k = s:gsub("^(-?%d+)(%d%d%d)", "%1,%2"); s = r; if k == 0 then return s end end
end
local function bits(n) local c = 0; n = n or 0; while n > 0 do c = c + n % 2; n = math.floor(n / 2) end; return c end

-- ------------------------------------------------------------------------------------------------ widgets
-- The Collections look (EsteriaCosmetics.lua): flat gold-bordered buttons, underline tabs, gold header band.
local function button(parent, width, text, primary, height, template)
    local b = CreateFrame("Button", nil, parent, template)
    b:SetSize(width, height or 28)
    b.primary = primary
    b.bg = ES.Solid(b, "BACKGROUND", primary and { 0.36, 0.25, 0.06 } or ES.INK, primary and 0.95 or 0.9); b.bg:SetAllPoints()
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0); b.glow:SetAllPoints()
    b.lines = ES.Border(b, primary and ES.GOLD or ES.GOLD_DIM)
    b.label = ES.Text(b, primary and 13 or 12, primary and { 1, 0.92, 0.7 } or ES.TEXT); b.label:SetPoint("CENTER", 0, 1); b.label:SetText(text)
    b:SetScript("OnEnter", function(self)
        if self:IsEnabled() == 1 then self.glow:SetAlpha(0.12); ES.Tint(self.lines, ES.GOLD, 1) end
        if self.tip then GameTooltip:SetOwner(self, "ANCHOR_TOP"); GameTooltip:SetText(self.tip, 1, 1, 1, 1, true); GameTooltip:Show() end
    end)
    b:SetScript("OnLeave", function(self) GameTooltip:Hide(); self.glow:SetAlpha(0); ES.Tint(self.lines, self.primary and ES.GOLD or ES.GOLD_DIM, 1) end)
    b.Active = function(self, on)
        if on then self:Enable() else self:Disable(); self.glow:SetAlpha(0) end
        self.label:SetAlpha(on and 1 or 0.35); self.bg:SetAlpha(on and (self.primary and 0.95 or 0.9) or 0.5)
    end
    return b
end

local function tabButton(parent, width, text)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(width, 32)
    b.wash = ES.Solid(b, "BACKGROUND", ES.GOLD, 0); b.wash:SetAllPoints()
    b.accent = ES.Solid(b, "ARTWORK", ES.GOLD, 0)
    b.accent:SetPoint("BOTTOMLEFT", 6, 0); b.accent:SetPoint("BOTTOMRIGHT", -6, 0); b.accent:SetHeight(2)
    b.label = ES.Text(b, 12, ES.MUTED); b.label:SetPoint("CENTER", 0, 1); b.label:SetText(text)
    b.SetSelected = function(self, on)
        self.selected = on
        self.wash:SetAlpha(on and 0.10 or 0); self.accent:SetAlpha(on and 1 or 0)
        self.label:SetTextColor(unpack(on and ES.GOLD or ES.MUTED))
    end
    b:SetScript("OnEnter", function(self) if not self.selected then self.wash:SetAlpha(0.05); self.label:SetTextColor(unpack(ES.TEXT)) end end)
    b:SetScript("OnLeave", function(self) self:SetSelected(self.selected) end)
    return b
end

local function headerBand(parent, height)
    local band = parent:CreateTexture(nil, "BORDER")
    band:SetTexture(ES.WHITE)
    band:SetGradientAlpha("VERTICAL", 0.55, 0.40, 0.12, 0, 0.55, 0.40, 0.12, 0.22)
    band:SetPoint("TOPLEFT", 1, -1); band:SetPoint("TOPRIGHT", -1, -1); band:SetHeight(height)
    return band
end

local function panel(parent)
    local f = CreateFrame("Frame", nil, parent)
    ES.Solid(f, "BACKGROUND", { 0.05, 0.06, 0.08 }, 0.9):SetAllPoints(); ES.Border(f, ES.GOLD_DIM, 0.6)
    return f
end

-- A labelled bar: fraction filled, text on top.
local function bar(parent, width, color)
    local b = CreateFrame("Frame", nil, parent)
    b:SetSize(width, 14)
    ES.Solid(b, "BACKGROUND", { 0, 0, 0 }, 0.6):SetAllPoints(); ES.Border(b, ES.GOLD_DIM, 0.5)
    b.fill = ES.Solid(b, "ARTWORK", color, 0.85); b.fill:SetPoint("TOPLEFT", 1, -1); b.fill:SetPoint("BOTTOMLEFT", 1, 1)
    b.text = ES.Text(b, 10, ES.TEXT); b.text:SetPoint("CENTER", 0, 0)
    b.Set = function(self, fraction, text)
        fraction = math.max(0, math.min(1, fraction or 0))
        self.fill:SetWidth(math.max(1, (self:GetWidth() - 2) * fraction)); shown(self.fill, fraction > 0)
        self.text:SetText(text or "")
    end
    return b
end

-- Direct M2 paths from CreatureModelData and stage_ships. No creature query or
-- embedded portrait camera. Both windows fit the mesh after asynchronous load.
local hullModels = {
    "Creature/Rowboat_vehicle/RowBoat01_vehicle.m2",
    "Creature/Rowboat_vehicle/BE_Rowboat_vehicle.m2",
    "Creature/Rowboat_vehicle/DarkshoreBoat_vehicle.m2",
    "Creature/VrykulBoat/Transport_Vrykul_MediumLight.m2",
    "Creature/VrykulBoat/Transport_Vrykul_MediumLight.m2",
    "Creature/Tauren_MountedCanoe/Tauren_MountedCanoe.m2",
    "World/EXPANSION02/Doodads/Ships/ND_Icebreaker_ship_BG_Flip.m2",
    "World/EXPANSION02/Doodads/Ships/ND_Ship_UD_BG_Flip.m2",
    "retail/1542607.m2", "retail/1452787.m2", "retail/1496557.m2", "retail/1521101.m2",
    [60] = "retail/1659375.m2",
    [61] = "retail/1260850.m2",
    [62] = "retail/1100086.m2",
    [63] = "retail/3036177.m2",
    [64] = "retail/3950886.m2",
    [65] = "retail/6129712.m2",
    [66] = "retail/1130223.m2",
    [67] = "retail/1867821.m2",
    [68] = "retail/347782.m2",
    [69] = "retail/531278.m2",
    [70] = "retail/531274.m2",
    [71] = "retail/1447830.m2",
    [72] = "retail/1126116.m2",
    [73] = "retail/627477.m2",
    [74] = "retail/333243.m2",
    [75] = "retail/804510.m2",
}
local worldShips = { [9610076] = 1699814, [9610077] = 1699695 }
local function preview(parent)
    local m = CreateFrame("Model", nil, parent)
    m.facing, m.zoom = 0.75, 1
    m:EnableMouse(true); m:EnableMouseWheel(true)
    local function load(self)
        self:ClearModel()
        self.fitted, self.dragX = false, nil
        local world = worldShips[self.entry]
        if world then
            RetailWorldShip(self, world)
        elseif self.path then
            self:SetModel(self.path)
        end
    end
    m:SetScript("OnShow", load)
    m:SetScript("OnMouseDown", function(self) self.dragX = GetCursorPosition(); self.turned = true end)
    m:SetScript("OnMouseUp", function(self) self.dragX = nil end)
    m:SetScript("OnMouseWheel", function(self, delta)
        self.zoom = math.max(0.4, math.min(4, self.zoom * (delta > 0 and 1.15 or 1/1.15)))
        self.fitted = false
    end)
    m:SetScript("OnUpdate", function(self, elapsed)
        if not self.path and not worldShips[self.entry] then return end
        if not self.fitted then
            self.fitted = RetailModelFit and RetailModelFit(self,self.zoom)
            if not self.fitted then return end
        end
        if self.dragX then
            local x = GetCursorPosition()
            self.facing = self.facing + (x-self.dragX)*0.012; self.dragX = x
        elseif not self.turned then
            self.facing = self.facing + elapsed*0.18
        end
        self:SetFacing(self.facing)
    end)
    m.Show2 = function(self, entry)
        if self.entry == entry then return end
        self.entry, self.path = entry, entry and hullModels[entry-9610000]
        self.zoom, self.facing, self.turned = 1, 0.75, false
        load(self)
    end
    return m
end

local function itemButton(parent, size)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(size, size)
    ES.Solid(b, "BACKGROUND", { 0, 0, 0 }, 0.6):SetAllPoints()
    b.lines = ES.Border(b, ES.GOLD_DIM, 0.6)
    b.icon = b:CreateTexture(nil, "ARTWORK"); b.icon:SetPoint("TOPLEFT", 2, -2); b.icon:SetPoint("BOTTOMRIGHT", -2, 2)
    b.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    b.count = ES.Text(b, 11, ES.TEXT); b.count:SetPoint("BOTTOMRIGHT", -3, 3)
    b:SetScript("OnEnter", function(self)
        ES.Tint(self.lines, ES.GOLD, 1)
        if self.entry then
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
            if self.bag then GameTooltip:SetBagItem(self.bag, self.slot) else GameTooltip:SetHyperlink("item:" .. self.entry) end
            if self.hint then GameTooltip:AddLine(self.hint, 0.6, 0.59, 0.55) end
            GameTooltip:Show()
        end
    end)
    b:SetScript("OnLeave", function(self) GameTooltip:Hide(); ES.Tint(self.lines, ES.GOLD_DIM, 0.6) end)
    b.Set = function(self, entry, count, texture)
        self.entry = entry
        self.icon:SetTexture(entry and (texture or GetItemIcon(entry)) or nil)
        self.count:SetText(count and count > 1 and count or "")
        self:SetAlpha(entry and 1 or 0.45)
    end
    return b
end

local function window(name, w, h, title)
    local f = CreateFrame("Frame", name, UIParent)
    f:SetSize(w, h); f:SetPoint("CENTER"); f:SetFrameStrata("HIGH"); f:SetToplevel(true)
    f:EnableMouse(true); f:SetMovable(true); f:SetClampedToScreen(true)
    f:RegisterForDrag("LeftButton"); f:SetScript("OnDragStart", f.StartMoving); f:SetScript("OnDragStop", f.StopMovingOrSizing)
    f:Hide(); tinsert(UISpecialFrames, name)
    EsteriaStyle.ScaleGrip(f, name)
    ES.Solid(f, "BACKGROUND", ES.INK, 0.98):SetAllPoints(); headerBand(f, 42); ES.Border(f, ES.GOLD)
    local divider = ES.Solid(f, "ARTWORK", ES.GOLD_DIM, 0.6); divider:SetPoint("TOPLEFT", 1, -41); divider:SetPoint("TOPRIGHT", -1, -41); divider:SetHeight(1)
    f.title = ES.Text(f, 18, ES.GOLD); f.title:SetPoint("TOPLEFT", 20, -12); f.title:SetText(title)
    local close = CreateFrame("Button", nil, f, "UIPanelCloseButton"); close:SetPoint("TOPRIGHT", 2, 2)
    f.wallet = ES.Text(f, 12, ES.TEXT); f.wallet:SetPoint("TOPRIGHT", -36, -15)
    f.tabs, f.pages = {}, {}
    f.Tab = function(self, which)
        self.current = which
        for k, b in pairs(self.tabs) do b:SetSelected(k == which); shown(self.pages[k], k == which) end
    end
    f.AddTab = function(self, key, label, x)
        local b = tabButton(self, 96, label); b:SetPoint("TOPLEFT", x, -6)
        b:SetScript("OnClick", function() PlaySound("igMainMenuOptionCheckBoxOn"); self:Tab(key) end)
        local page = CreateFrame("Frame", nil, self); page:SetPoint("TOPLEFT", 16, -56); page:SetPoint("BOTTOMRIGHT", -16, 16); page:Hide()
        self.tabs[key], self.pages[key] = b, page
        return page
    end
    f:SetScript("OnShow", function() PlaySound("igCharacterInfoOpen") end)
    f:SetScript("OnHide", function() PlaySound("igCharacterInfoClose") end)
    return f
end

local function walletText()
    local me = S.me or {}
    return money(GetMoney()) .. "   |TInterface\\Icons\\INV_TradeskillItem_03:0|t " .. (me.timber or 0)
        .. "   |TInterface\\Icons\\INV_Misc_Coin_09:0|t " .. (me.doubloons or 0)
end

local function hullsOf(tier)
    local out = {}
    for _, h in ipairs(S.hulls or {}) do if h.tier == tier then out[#out + 1] = h end end
    return out
end
local function hullByEntry(entry) for _, h in ipairs(S.hulls or {}) do if h.entry == entry then return h end end end

-- ------------------------------------------------------------------------------------------------ Shipwright
-- Aetheria: the fleet window (dark iron and brass): the five ship sizes along the top, the chosen ship, its measure
-- and its refits below. Every number comes from the server's state lines.
local sw = { tier = nil, hull = nil, track = 1 }

-- shortcut: stock game icons stand in for Shotboom's own drawings, which his repository leaves out; swap the paths when he shares them.
local ART = { Anchor = "INV_Misc_Anchor", Plating = "INV_Chest_Plate16", Rigging = "INV_Fabric_Linen_01", Cargo = "INV_Crate_02",
    Cannons = "Ability_Vehicle_SiegeEngineCannon", Powder = "INV_Misc_Dust_02" }
local BRASS = { 0.91, 0.74, 0.36 }
local IRON = { 0.33, 0.34, 0.38 }
local TEAL = { 0.16, 0.80, 0.76 }
local CRIMSON = { 0.42, 0.07, 0.06 }
local NUMERALS = { "I", "II", "III", "IV", "V" }
local SIZES = { "Rowboats", "Longboats", "Sloops", "Warships", "Flagships" }
local TRACK_ART = { "Plating", "Rigging", "Cargo", "Cannons", "Powder" }

local function picture(parent, name, w, h, layer)
    local t = parent:CreateTexture(nil, layer or "ARTWORK")
    t:SetTexture("Interface\\Icons\\" .. ART[name]); t:SetTexCoord(0.08, 0.92, 0.08, 0.92); t:SetSize(w, h or w)
    return t
end

-- An iron plate: dark metal, a brass line inside a dark iron edge.
local function plate(parent, w, h)
    local f = CreateFrame("Frame", nil, parent)
    if w then f:SetSize(w, h) end
    ES.Solid(f, "BACKGROUND", { 0, 0, 0 }, 1):SetAllPoints()
    local metal = f:CreateTexture(nil, "BORDER"); metal:SetTexture(0.11, 0.11, 0.13, 1)
    metal:SetPoint("TOPLEFT", 3, -3); metal:SetPoint("BOTTOMRIGHT", -3, 3)
    ES.Border(f, IRON)
    local inner = CreateFrame("Frame", nil, f); inner:SetPoint("TOPLEFT", 3, -3); inner:SetPoint("BOTTOMRIGHT", -3, 3)
    ES.Border(inner, ES.GOLD_DIM, 0.8)
    return f
end

local function heading(parent, text, x, y, size)
    local fs = ES.Text(parent, size or 17, BRASS); fs:SetPoint("TOPLEFT", x, y); fs:SetText(text)
    return fs
end

-- The crimson call-to-action.
local function action(parent, width, height)
    local b = button(parent, width, "", true, height)
    b.bg:SetVertexColor(CRIMSON[1], CRIMSON[2], CRIMSON[3], 0.98)
    b.Active = function(self, on)
        if on then self:Enable() else self:Disable(); self.glow:SetAlpha(0) end
        self.label:SetAlpha(on and 1 or 0.4); self.bg:SetAlpha(on and 1 or 0.35)
    end
    return b
end

-- A ship's name in its size's column.
local function chip(parent)
    local c = CreateFrame("Button", nil, parent)
    c.bg = ES.Solid(c, "BACKGROUND", { 0.17, 0.11, 0.07 }, 0.95); c.bg:SetAllPoints()
    c.lines = ES.Border(c, IRON)
    c.anchor = picture(c, "Anchor", 15); c.anchor:SetPoint("LEFT", 4, 0)
    c.label = ES.Text(c, 11, ES.TEXT); c.label:SetPoint("CENTER", 5, 0)
    c.Paint = function(self)
        local chosen = sw.hull and self.hull and sw.hull.entry == self.hull.entry
        local owned = self.hull and self.hull.owned == 1
        self.bg:SetVertexColor(owned and 0.05 or 0.17, owned and 0.18 or 0.11, owned and 0.17 or 0.07, 0.95)
        ES.Tint(self.lines, chosen and BRASS or IRON, 1)
        self.label:SetTextColor(unpack(chosen and BRASS or owned and ES.TEXT or ES.MUTED))
        shown(self.anchor, owned)
    end
    c:SetScript("OnClick", function(self)
        PlaySound("igMainMenuOptionCheckBoxOn"); sw.hull, sw.tier = self.hull, self.hull.tier; refreshShipwright()
    end)
    c:SetScript("OnEnter", function(self)
        ES.Tint(self.lines, BRASS, 1)
        local h = self.hull
        GameTooltip:SetOwner(self, "ANCHOR_RIGHT"); GameTooltip:SetText(h.name, unpack(BRASS))
        GameTooltip:AddLine((h.owned == 1 and "Owned" or "Locked") .. (S.me and S.me.chosen == h.entry and "  -  your current ship" or ""), 1, 1, 1)
        GameTooltip:AddLine(h.shipyard == 1 and "Shipyard available" or "No Shipyard", 0.6, 0.59, 0.55)
        GameTooltip:Show()
    end)
    c:SetScript("OnLeave", function(self) GameTooltip:Hide(); self:Paint() end)
    return c
end

local function buildShipwright()
    local f = window("EsteriaShipwrightFrame", 1040, 682, "Shipwright")
    swFrame = f
    local metal = f:CreateTexture(nil, "BORDER"); metal:SetTexture(0.11, 0.11, 0.13, 1)
    metal:SetPoint("TOPLEFT", 1, -43); metal:SetPoint("BOTTOMRIGHT", -1, 1); metal:SetAlpha(0.7)
    f.title:ClearAllPoints(); f.title:SetPoint("TOPLEFT", 46, -11); f.title:SetFont(ES.FONT, 20)
    picture(f, "Anchor", 28):SetPoint("TOPLEFT", 12, -7)

    local function tab(key, label, x, width)
        local page = f:AddTab(key, label, x); f.tabs[key]:SetWidth(width)
        return page
    end
    local fleet = tab("fleet", "Fleet", 180, 96)
    local svc = tab("services", "Harbor Services", 280, 140)
    local crew = tab("crew", "Crew", 424, 96)

    -- Fleet progression: one column a size.
    local top = plate(fleet, 1008, 290); top:SetPoint("TOPLEFT")
    heading(top, "FLEET PROGRESSION", 16, -9, 14)
    f.columns = {}
    for i = 1, 5 do
        local col = CreateFrame("Frame", nil, top); col:SetSize(196, 262); col:SetPoint("TOPLEFT", 10 + (i - 1) * 199, -24)
        local badge = plate(col, 88, 46); badge:SetPoint("TOP", 0, 0)
        local numeral = ES.Text(badge, 24, BRASS); numeral:SetPoint("CENTER"); numeral:SetText(NUMERALS[i])
        if i < 5 then
            local arrow = ES.Text(col, 18, ES.GOLD_DIM); arrow:SetPoint("TOPRIGHT", 7, -15); arrow:SetText("›")
        end
        col.name = ES.Text(col, 14, BRASS); col.name:SetPoint("TOP", 0, -50); col.name:SetText(SIZES[i])
        col.level = ES.Text(col, 10, ES.MUTED); col.level:SetPoint("TOP", 0, -67)
        col.chips = {}
        f.columns[i] = col
    end

    -- The chosen ship.
    local ship = plate(fleet, 316, 310); ship:SetPoint("TOPLEFT", 0, -298)
    f.dName = heading(ship, "", 14, -11, 18); f.dName:SetWidth(288); f.dName:SetHeight(20)
    f.dClass = ES.Text(ship, 11, ES.MUTED); f.dClass:SetPoint("TOPLEFT", 14, -33)
    local stage = CreateFrame("Frame", nil, ship); stage:SetPoint("TOPLEFT", 10, -50); stage:SetSize(296, 186)
    ES.Solid(stage, "BACKGROUND", { 0.02, 0.05, 0.08 }, 1):SetAllPoints(); ES.Border(stage, ES.GOLD_DIM, 0.8)
    local sea = stage:CreateTexture(nil, "BORDER"); sea:SetTexture(ES.WHITE)
    sea:SetGradientAlpha("VERTICAL", 0.05, 0.25, 0.35, 0.7, 0.05, 0.25, 0.35, 0)
    sea:SetPoint("BOTTOMLEFT", 1, 1); sea:SetPoint("BOTTOMRIGHT", -1, 1); sea:SetHeight(90)
    f.model = preview(stage); f.model:SetPoint("TOPLEFT", 2, -2); f.model:SetPoint("BOTTOMRIGHT", -2, 2)
    f.price = ES.Text(ship, 11, ES.TEXT); f.price:SetPoint("TOPLEFT", 14, -242); f.price:SetWidth(288); f.price:SetHeight(24)
    f.buy = action(ship, 220, 32); f.buy:SetPoint("BOTTOM", 0, 10)

    -- The ship's measure.
    local measure = plate(fleet, 320, 310); measure:SetPoint("TOPLEFT", 324, -298)
    heading(measure, "Ship's measure", 16, -11)
    f.statRows = {}
    for i, label in ipairs({ "Hull", "Speed", "Cargo hold", "Crew aboard", "Cannons", "Aimed shot" }) do
        local y = -44 - (i - 1) * 32
        local l = ES.Text(measure, 12, ES.TEXT); l:SetPoint("TOPLEFT", 16, y); l:SetText(label)
        local b = bar(measure, 130, TEAL); b:SetPoint("TOPLEFT", 98, y + 1)
        b.value = ES.Text(measure, 11, ES.TEXT); b.value:SetPoint("TOPLEFT", 235, y); b.value:SetWidth(78); b.value:SetJustifyH("LEFT")
        f.statRows[i] = b
    end
    local note = ES.Text(measure, 10, ES.MUTED); note:SetPoint("TOPLEFT", 16, -240)
    note:SetText("Bars compare against the best of all ships.")
    f.reason = ES.Text(measure, 11, ES.BAD); f.reason:SetPoint("BOTTOMLEFT", 16, 18); f.reason:SetWidth(288); f.reason:SetJustifyH("LEFT")

    -- Refits for this size of ship.
    local refit = plate(fleet, 356, 310); refit:SetPoint("TOPLEFT", 652, -298)
    heading(refit, "Refits", 14, -11)
    f.refitNote = ES.Text(refit, 10, ES.MUTED); f.refitNote:SetPoint("TOPRIGHT", -14, -15)
    f.refits = {}
    for t = 1, 5 do
        local r = CreateFrame("Button", nil, refit); r:SetSize(340, 42); r:SetPoint("TOPLEFT", 8, -34 - (t - 1) * 43)
        r.bg = ES.Solid(r, "BACKGROUND", { 0, 0, 0 }, 0.35); r.bg:SetAllPoints()
        r.lines = ES.Border(r, IRON, 0.7)
        picture(r, TRACK_ART[t], 34):SetPoint("LEFT", 6, 0)
        r.name = ES.Text(r, 13, ES.TEXT); r.name:SetPoint("TOPLEFT", 48, -6)
        r.effect = ES.Text(r, 10, ES.MUTED); r.effect:SetPoint("TOPLEFT", 48, -23)
        r.count = ES.Text(r, 12, BRASS); r.count:SetPoint("TOPRIGHT", -10, -6)
        r.pips = {}
        for p = 1, 6 do
            local pip = ES.Solid(r, "ARTWORK", TEAL, 0.9); pip:SetSize(10, 9); pip:SetPoint("BOTTOMRIGHT", -10 - (p - 1) * 13, 7)
            r.pips[p] = pip
        end
        r:SetScript("OnClick", function() PlaySound("igMainMenuOptionCheckBoxOn"); sw.track = t; refreshShipwright() end)
        f.refits[t] = r
    end
    f.cost = ES.Text(refit, 11, ES.TEXT); f.cost:SetPoint("TOPLEFT", 14, -252); f.cost:SetWidth(330); f.cost:SetHeight(14)
    f.fit = action(refit, 230, 30); f.fit:SetPoint("BOTTOM", 0, 9)

    -- Harbor services: repair, timber, whistle, colours.
    local function card(x, y, w, h, title)
        local c = plate(svc, w, h); c:SetPoint("TOPLEFT", x, y)
        c.title = heading(c, title, 16, -14, 16)
        c.body = ES.Text(c, 11, ES.MUTED); c.body:SetPoint("TOPLEFT", c.title, "BOTTOMLEFT", 0, -8); c.body:SetWidth(w - 32); c.body:SetJustifyH("LEFT")
        return c
    end
    f.repair = card(20, -20, 476, 250, "Repairs")
    f.repairBar = bar(f.repair, 444, { 0.16, 0.42, 0.18 }); f.repairBar:SetPoint("TOPLEFT", 16, -96)
    f.repairBtn = action(f.repair, 220, 34); f.repairBtn:SetPoint("BOTTOMLEFT", 16, 16)
    f.repairBtn:SetScript("OnClick", function() send("repair") end)
    f.timber = card(512, -20, 476, 250, "Salvaged Timber")
    f.timber.body:SetText("Patch your hull at sea from the Ship's Hold (a quarter of the hull per plank) and pay for refits. Pirates and sea kills drop it too.")
    f.timber5 = button(f.timber, 210, "Buy 5  (" .. money(5 * TIMBER_PRICE) .. ")", false, 30); f.timber5:SetPoint("BOTTOMLEFT", 16, 16)
    f.timber5:SetScript("OnClick", function() send("timber", 1) end)
    f.timber25 = button(f.timber, 210, "Buy 25  (" .. money(25 * TIMBER_PRICE) .. ")", false, 30); f.timber25:SetPoint("BOTTOMRIGHT", -16, 16)
    f.timber25:SetScript("OnClick", function() send("timber", 5) end)
    f.whistle = card(20, -286, 476, 250, "Ship's Whistle & Ship Hearth")
    f.whistleBtn = button(f.whistle, 220, "Take a whistle", false, 30); f.whistleBtn:SetPoint("BOTTOMLEFT", 16, 16)
    f.whistleBtn:SetScript("OnClick", function() send("whistle") end)
    f.hearthInfo = ES.Text(f.whistle, 11, ES.MUTED)
    f.hearthInfo:SetPoint("TOPLEFT", 16, -104); f.hearthInfo:SetWidth(444); f.hearthInfo:SetJustifyH("LEFT")
    f.hearthInfo:SetText("|TInterface\\Icons\\INV_Misc_Rune_01:16|t Ship Hearth - Return to the deck of your summoned ship from anywhere. Reusable and soulbound.")
    f.hearthBtn = action(f.whistle, 205, 30)
    f.hearthBtn:SetPoint("BOTTOMRIGHT", -16, 16)
    f.hearthBtn:SetScript("OnClick", function() send("hearth") end)
    f.colours = card(512, -286, 476, 250, "Ship's Colours")
    f.coloursBtn = action(f.colours, 260, 34); f.coloursBtn:SetPoint("BOTTOMLEFT", 16, 16)
    f.coloursBtn:SetScript("OnClick", function() send("pvp", S.me and S.me.pvp == 1 and 0 or 1) end)

    local soon = plate(crew, 560, 150); soon:SetPoint("TOP", 0, -150)
    heading(soon, "Crew", 22, -20, 20)
    local words = ES.Text(soon, 12, ES.MUTED); words:SetPoint("TOPLEFT", 22, -58); words:SetWidth(516); words:SetJustifyH("LEFT")
    words:SetText("Hiring and outfitting your crew will live here. It is not built yet.")

    f:SetScript("OnShow", function() PlaySound("igCharacterInfoOpen"); send("state") end)
    f:Tab("fleet")
end

refreshShipwright = function()
    local f = swFrame
    if not f or not f:IsShown() or not S.tiers then return end
    local me = S.me or {}
    f.wallet:SetText(walletText())
    local chosen = hullByEntry(me.chosen)
    if not sw.hull then sw.hull = chosen or (S.hulls and S.hulls[1]) end
    if not sw.hull or not S.tiers[sw.hull.tier] then return end
    sw.tier = sw.hull.tier

    -- Fleet progression.
    for i, col in ipairs(f.columns) do
        local t = S.tiers[i]
        col.level:SetText(t and ("Level " .. t.level) or "")
        local list = hullsOf(i)
        local step = math.min(21, math.floor(176 / math.max(1, #list)))
        for v = 1, math.max(#list, #col.chips) do
            local h, c = list[v], col.chips[v]
            if h then
                if not c then c = chip(col); col.chips[v] = c end
                c:SetSize(192, step - 2); c:SetPoint("TOPLEFT", 2, -84 - (v - 1) * step)
                c.hull = h
                local name = h.entry == 9610074 and "Zandalari Transport" or h.name
                c.label:SetFont(ES.FONT, #name > 22 and 10 or 11); c.label:SetText(name)
                c:Paint(); c:Show()
            elseif c then c:Hide() end
        end
    end

    -- The chosen ship and its measure.
    local t, hull = S.tiers[sw.tier], sw.hull
    local info = TIER_INFO[sw.tier]
    f.dName:SetText(hull.name)
    f.dClass:SetText("Size " .. sw.tier .. (hull.shipClass and ("  ·  " .. hull.shipClass) or ""))
    f.model:Show2(hull.entry)
    local maxHp, maxHold = 1, 1
    for _, x in pairs(S.tiers) do maxHp = math.max(maxHp, x.maxHealth); maxHold = math.max(maxHold, x.hold) end
    local function stat(i, fraction, text) f.statRows[i]:Set(fraction, ""); f.statRows[i].value:SetText(text) end
    stat(1, t.maxHealth / maxHp, commas(t.maxHealth))
    stat(2, info.speed / 28, info.speed .. " yd/s")
    stat(3, t.hold / maxHold, t.hold .. " slots")
    stat(4, info.crew / 15, info.crew)
    stat(5, t.cannons / 6, t.cannons > 0 and (t.cannons .. (hullGuns[hull.entry] and " + hull" or " mounts")) or "None")
    stat(6, t.bow / 1400, t.bow > 0 and commas(t.bow) or "None")

    local reason
    if hull.owned == 1 then
        f.price:SetText("|cff8cd980Owned by your account.|r")
        local isChosen = me.chosen == hull.entry
        f.buy.label:SetText(isChosen and "Your current ship" or "Sail this ship")
        f.buy:Active(not isChosen and me.near == 1)
        f.buy:SetScript("OnClick", function() send("choose", hull.entry) end)
    else
        f.price:SetText("Price: " .. costText(t.cost, t.timber, t.doubloons))
        if me.level and me.level < t.level then reason = "Requires level " .. t.level .. "."
        elseif not affordable(t.cost, t.timber, t.doubloons) then reason = "You can't afford this yet." end
        f.buy.label:SetText(t.cost > 0 and "Buy this ship" or "Claim this ship")
        f.buy:Active(reason == nil and me.near == 1)
        f.buy:SetScript("OnClick", function()
            shipPopup("ESTERIA_SHIPS_BUY", hull.name, costText(t.cost, t.timber, t.doubloons), hull.entry)
        end)
    end
    if me.near ~= 1 then reason = "Stand by a Shipwright to buy, switch or refit." end
    f.reason:SetText(reason or "")

    -- Refits.
    local owned = t.owned == 1
    f.refitNote:SetText("For every size " .. sw.tier .. " ship you own")
    for track, r in ipairs(f.refits) do
        local u = S.ups[sw.tier] and S.ups[sw.tier][track - 1]
        local about = S.tracks[track - 1] or {}
        -- The server sends ranks only for sizes you own; for the others say what this size can take.
        local max = u and u.max or 0
        local fits = max > 0 or (not owned and (track < 4 or (track == 4 and t.cannons > 0) or (track == 5 and t.bow > 0)))
        r.name:SetText(about.name or TRACK_ART[track])
        r.effect:SetText(fits and (about.effect or "") or "Not on this size of ship")
        r.count:SetText(max > 0 and ((owned and u.rank or 0) .. "/" .. max) or "-")
        for p, pip in ipairs(r.pips) do
            shown(pip, p <= max)
            -- Pips are laid from the right; fill them from the left.
            pip:SetVertexColor(unpack(owned and max - p + 1 <= u.rank and TEAL or { 0.22, 0.23, 0.26 }))
        end
        r:SetAlpha(fits and 1 or 0.45)
        ES.Tint(r.lines, sw.track == track and BRASS or IRON, sw.track == track and 1 or 0.7)
    end
    local u = S.ups[sw.tier] and S.ups[sw.tier][sw.track - 1]
    local about = S.tracks[sw.track - 1] or {}
    local what = about.name or TRACK_ART[sw.track]
    local tierId, trackId = sw.tier, sw.track - 1
    if not owned then
        f.cost:SetText("Buy a ship of this size to refit it."); f.fit.label:SetText("Fit " .. what); f.fit:Active(false)
    elseif not u or u.max == 0 then
        f.cost:SetText(""); f.fit.label:SetText("Not available"); f.fit:Active(false)
    elseif u.rank >= u.max then
        f.cost:SetText("|cff8cd980Complete|r"); f.fit.label:SetText(what .. " fitted"); f.fit:Active(false)
    else
        f.cost:SetText("Cost: " .. costText(u.money, u.timber, u.doubloons))
        f.fit.label:SetText("Fit " .. what .. " rank " .. (u.rank + 1))
        f.fit:Active(me.near == 1 and affordable(u.money, u.timber, u.doubloons))
        f.fit:SetScript("OnClick", function() send("upgrade", tierId, trackId) end)
    end

    -- Harbor services.
    local chosenTier = chosen and S.tiers[chosen.tier]
    if chosenTier then
        local hp = chosenTier.maxHealth - chosenTier.damage
        f.repair.body:SetText(chosen.name .. (chosenTier.sunk > 0 and ("\n|cfff26b5cOn the sea floor: " .. math.ceil(chosenTier.sunk / 60) .. " more minutes, or raise it now.|r") or ""))
        f.repairBar:Set(hp / chosenTier.maxHealth, commas(hp) .. " / " .. commas(chosenTier.maxHealth))
    else
        f.repair.body:SetText("You have no ship yet."); f.repairBar:Set(0, "")
    end
    f.repairBtn.label:SetText((S.repair or 0) > 0 and ("Repair  (" .. money(S.repair) .. ")") or "Nothing to repair")
    f.repairBtn:Active((S.repair or 0) > 0 and me.near == 1 and GetMoney() >= (S.repair or 0))
    f.timber5:Active(me.near == 1 and GetMoney() >= 5 * TIMBER_PRICE)
    f.timber25:Active(me.near == 1 and GetMoney() >= 25 * TIMBER_PRICE)
    f.whistle.body:SetText(me.whistle == 1 and "You carry a Ship's Whistle. Blow it in deep water or on a dock to call your ship, and again to send it away."
        or "Your whistle is lost. The Shipwright will give you another.")
    f.hearthBtn:Active(me.hearth ~= 1 and me.near == 1 and GetMoney() >= 100000)
    f.hearthBtn.label:SetText(me.hearth == 1 and "Ship Hearth owned" or "Buy Ship Hearth (10g)")
    f.whistleBtn:Active(me.whistle ~= 1 and me.near == 1)
    f.colours.body:SetText(me.pvp == 1 and "|cfff26b5cYour colours fly.|r Other captains flying theirs may fire on your ship, sink it and salvage unbound cargo from its hold."
        or "Your colours are struck: no other player can fire on your ship. Fly them to join ship combat anywhere on the ocean.")
    f.coloursBtn.label:SetText(me.pvp == 1 and "Strike your colours" or "Fly your colours")
end

-- ------------------------------------------------------------------------------------------------ At the helm
-- Stop, Half and Full on a brass strip while you steer, the sail in use lit. The buttons press the ship's own
-- vehicle-bar actions (121 Full, 122 Half, 123 Furl: the hull's creature_template_spell order).
local helm
local SAILS = { { "Stop", "Furl Sails", "Furl", 123, 962001 }, { "Half", "Half Sail", "Half", 122, 962002 },
    { "Full", "Full Sail", "Full", 121, 962003 } }

local function litSail()
    if not helm then return end
    local set = 3
    for i = 1, 2 do
        local name = GetSpellInfo(SAILS[i][5])
        if name and (UnitBuff("vehicle", name) or UnitDebuff("vehicle", name)) then set = i end
    end
    for i, b in ipairs(helm.sails) do
        ES.Tint(b.lines, i == set and BRASS or IRON, 1)
        b.glow:SetAlpha(i == set and 0.22 or 0)
        b.title:SetTextColor(unpack(i == set and BRASS or ES.TEXT))
    end
end

local function buildHelm()
    helm = CreateFrame("Frame", "EsteriaHelmBar", UIParent, "SecureHandlerStateTemplate")
    helm:SetSize(420, 62); helm:SetFrameStrata("MEDIUM"); helm:SetClampedToScreen(true); helm:Hide()
    local back = plate(helm); back:SetAllPoints(); back:SetFrameLevel(helm:GetFrameLevel())
    helm:SetMovable(true); helm:EnableMouse(true); helm:RegisterForDrag("LeftButton")
    helm:SetScript("OnDragStart", function(self) if not InCombatLockdown() then self:StartMoving() end end)
    helm:SetScript("OnDragStop", function(self)
        self:StopMovingOrSizing()
        EsteriaShipsDB = EsteriaShipsDB or {}
        EsteriaShipsDB.helm = { self:GetLeft(), self:GetBottom() }
    end)
    local pos = EsteriaShipsDB and EsteriaShipsDB.helm
    if pos then helm:SetPoint("BOTTOMLEFT", UIParent, "BOTTOMLEFT", pos[1], pos[2]) else helm:SetPoint("BOTTOM", 0, 180) end
    helm.sails = {}
    for i, s in ipairs(SAILS) do
        local b = CreateFrame("Button", "EsteriaHelmSail" .. i, helm, "SecureActionButtonTemplate")
        b:SetSize(132, 50); b:SetPoint("LEFT", 8 + (i - 1) * 136, 0); b:SetFrameLevel(helm:GetFrameLevel() + 2)
        b:SetAttribute("type", "action"); b:SetAttribute("action", s[4])
        ES.Solid(b, "BACKGROUND", { 0.08, 0.06, 0.05 }, 0.95):SetAllPoints()
        b.lines = ES.Border(b, IRON)
        b.glow = ES.Solid(b, "BORDER", BRASS, 0); b.glow:SetAllPoints()
        local icon = b:CreateTexture(nil, "ARTWORK"); icon:SetSize(40, 40); icon:SetPoint("LEFT", 5, 0)
        icon:SetTexture((select(3, GetSpellInfo(s[5]))) or "Interface\\Icons\\INV_Fabric_Linen_01")
        b.title = ES.Text(b, 14, ES.TEXT); b.title:SetPoint("TOPLEFT", 52, -10); b.title:SetText(s[1])
        local sub = ES.Text(b, 10, ES.MUTED); sub:SetPoint("TOPLEFT", 52, -28); sub:SetText(s[2])
        helm.sails[i] = b
    end
    helm:RegisterEvent("UNIT_AURA")
    helm:SetScript("OnEvent", function(_, _, unit) if unit == "vehicle" then litSail() end end)
    helm:SetScript("OnShow", litSail)
end

-- The strip is secure, so it is only set up or taken down out of combat; the game's vehicle state hides it when
-- you leave the helm, even in a fight.
local helmWanted, helmOn = false, false
local function applyHelm()
    if helmWanted == helmOn or InCombatLockdown() then return end
    if helmWanted then
        if not helm then buildHelm() end
        RegisterStateDriver(helm, "visibility", "[bonusbar:5] show; hide")
    else
        UnregisterStateDriver(helm, "visibility"); helm:Hide()
    end
    helmOn = helmWanted
end
local helmWatch = CreateFrame("Frame")
helmWatch:RegisterEvent("PLAYER_REGEN_ENABLED")
helmWatch:SetScript("OnEvent", applyHelm)
local function refreshHelm()
    helmWanted = S.ship ~= nil and S.ship.driving == 1
    applyHelm(); litSail()
end

StaticPopupDialogs.ESTERIA_SHIPS_BUY = {
    text = "Unlock %s for every character on your account?\n\n%s", button1 = ACCEPT, button2 = CANCEL, timeout = 0, whileDead = 1, hideOnEscape = 1,
    OnAccept = function(self) send("buy", self.data) end,
}
StaticPopupDialogs.ESTERIA_SHIPS_COLOURS = {
    text = "Fly your colours?\n\nOther players whose colours fly may fire on your ship, sink it and salvage unbound cargo from its hold.",
    button1 = ACCEPT, button2 = CANCEL, timeout = 0, whileDead = 1, hideOnEscape = 1,
    OnAccept = function() send("pvp", 1) end,
}

-- ------------------------------------------------------------------------------------------------ Ship window
local BAG_COLS, BAG_ROWS = 20, 7

StaticPopupDialogs.ESTERIA_RENAME_VESSEL = {
    text="Name your vessel (2–24 characters)\nLeave blank to restore the hull name.",
    button1=SAVE or "Save", button2=CANCEL, hasEditBox=true, maxLetters=24,
    timeout=0, whileDead=false, hideOnEscape=true,
    OnShow=function(self)
        local box = self.editBox or _G[self:GetName().."EditBox"]
        box:SetMaxLetters(24); box:SetText(S.vessel or ""); box:HighlightText(); box:SetFocus()
    end,
    OnAccept=function(self, entry)
        local box = self.editBox or _G[self:GetName().."EditBox"]
        local value = box:GetText():match("^%s*(.-)%s*$")
        if S.ship and S.ship.entry == entry then send("rename", entry, value == "" and "~" or value) end
    end,
    EditBoxOnEnterPressed=function(self) local dialog = self:GetParent(); (dialog.button1 or _G[dialog:GetName().."Button1"]):Click() end,
    EditBoxOnEscapePressed=function(self) self:GetParent():Hide() end,
}

local function buildShip()
    local f = window("EsteriaShipFrame", 820, 600, "Your Ship")
    shipFrame = f

    -- Ship: model, health, crew, actions.
    local main = f:AddTab("ship", "Ship", 160)
    local stage = CreateFrame("Frame", nil, main); stage:SetPoint("TOPLEFT"); stage:SetSize(420, 300)
    ES.Solid(stage, "BACKGROUND", { 0.02, 0.05, 0.08 }, 1):SetAllPoints(); ES.Border(stage, ES.GOLD, 0.6)
    f.model = preview(stage); f.model:SetPoint("TOPLEFT", 2, -2); f.model:SetPoint("BOTTOMRIGHT", -2, 2)
    f.status = ES.Text(stage, 12, ES.TEXT); f.status:SetPoint("BOTTOMLEFT", 10, 10)
    local info = CreateFrame("Frame", nil, main); info:SetPoint("TOPLEFT", stage, "TOPRIGHT", 18, 0); info:SetSize(330, 300)
    f.name = ES.Text(info, 20, ES.GOLD); f.name:SetPoint("TOPLEFT", 0, 0)
    f.name:SetWidth(238); f.name:SetJustifyH("LEFT"); f.name:SetHeight(24)
    f.rename = button(info, 86, "Rename", false, 26)
    f.rename:SetPoint("TOPRIGHT", 0, 0)
    f.rename:SetScript("OnClick", function()
        if S.ship then shipPopup("ESTERIA_RENAME_VESSEL", nil, nil, S.ship.entry) end
    end)
    f.tierText = ES.Text(info, 11, ES.MUTED); f.tierText:SetPoint("TOPLEFT", f.name, "BOTTOMLEFT", 0, -4)
    f.rows = {}
    for i, label in ipairs({ "Hull", "Crew aboard", "Cannons mounted", "Cargo hold" }) do
        local l = ES.Text(info, 11, ES.MUTED); l:SetPoint("TOPLEFT", 0, -50 - (i - 1) * 44); l:SetText(label)
        local b = bar(info, 330, i == 1 and ES.GOOD or ES.GOLD_DIM); b:SetPoint("TOPLEFT", l, "BOTTOMLEFT", 0, -4)
        f.rows[i] = b
    end
    f.colourBadge = ES.Text(info, 12, ES.BAD); f.colourBadge:SetPoint("BOTTOMLEFT", 0, 0)

    f.call = button(main, 190, "Call your ship", true, 34, "SecureActionButtonTemplate")
    f.call:SetAttribute("type", "item"); f.call:SetAttribute("item", "item:" .. WHISTLE)
    f.call:SetPoint("TOPLEFT", stage, "BOTTOMLEFT", 0, -16)
    -- Health, crew and reach change under you (boarding, gunfire): ask again every few seconds while open.
    f:SetScript("OnUpdate", function(self, e) self.poll = (self.poll or 0) + e; if self.poll > 3 then self.poll = 0; send("state") end end)
    f.call:HookScript("OnClick", function() f.poll = 2 end)
    f.patch = button(main, 190, "Patch the hull", false, 34); f.patch:SetPoint("LEFT", f.call, "RIGHT", 10, 0)
    f.patch:SetScript("OnClick", function() send("patch") end)
    f.salvage = button(main, 190, "Salvage wreckage", false, 34); f.salvage:SetPoint("LEFT", f.patch, "RIGHT", 10, 0)
    f.salvage:SetScript("OnClick", function() send("salvage") end)
    f.salvage.tip = "Haul aboard what floats in a wreck within 40 yards."
    f.colours = button(main, 190, "", false, 34); f.colours:SetPoint("TOPLEFT", f.call, "BOTTOMLEFT", 0, -10)
    f.colours:SetScript("OnClick", function()
        if S.me and S.me.pvp == 1 then send("pvp", 0) else shipPopup("ESTERIA_SHIPS_COLOURS") end
    end)
    f.helm = button(main, 190, "", false, 34)
    f.helm:SetPoint("LEFT", f.colours, "RIGHT", 10, 0)
    f.helm:SetScript("OnClick", function()
        if S.ship then send(S.ship.driving == 1 and "autopilot" or "helm") end
    end)
    f.yard = button(main, 190, "Shipyard", false, 34)
    f.yard:SetPoint("LEFT", f.helm, "RIGHT", 10, 0)
    f.yard:SetScript("OnClick", function() send("yard","open") end)
    f.hint = ES.Text(main, 11, ES.MUTED); f.hint:SetPoint("TOPLEFT", f.colours, "BOTTOMLEFT", 0, -14); f.hint:SetWidth(760); f.hint:SetJustifyH("LEFT")

    -- Cargo: the hold's slots (click to take) and your bags (click to stow).
    local cargo = f:AddTab("cargo", "Cargo", 258)
    f.holdTitle = ES.Text(cargo, 14, ES.GOLD); f.holdTitle:SetPoint("TOPLEFT", 0, 0)
    f.holdSlots = {}
    for i = 1, 48 do
        local b = itemButton(cargo, 40)
        b:SetPoint("TOPLEFT", ((i - 1) % 12) * 44, -24 - math.floor((i - 1) / 12) * 44)
        b.hint = "Click to unload into your bags."
        b:SetScript("OnClick", function(self) if self.guid then send("take", self.guid) end end)
        f.holdSlots[i] = b
    end
    f.bagTitle = ES.Text(cargo, 14, ES.GOLD); f.bagTitle:SetPoint("TOPLEFT", 0, -214); f.bagTitle:SetText("Your bags")
    f.bagNote = ES.Text(cargo, 11, ES.MUTED); f.bagNote:SetPoint("LEFT", f.bagTitle, "RIGHT", 12, 0)
    -- Bag slots and Esteria Inventory storage together; the wheel scrolls by rows.
    f.bagSlots, f.bagOffset = {}, 0
    for i = 1, BAG_COLS * BAG_ROWS do
        local b = itemButton(cargo, 34)
        b:SetPoint("TOPLEFT", ((i - 1) % BAG_COLS) * 38, -238 - math.floor((i - 1) / BAG_COLS) * 38)
        b.hint = "Click to stow in the hold."
        b:SetScript("OnClick", function(self)
            if self.digital then send("dstow", self.digital) elseif self.bag then send("stow", self.bag, self.slot) end
        end)
        b:EnableMouseWheel(true)
        b:SetScript("OnMouseWheel", function(_, delta) f.bagOffset = math.max(0, f.bagOffset - delta); refreshShip() end)
        f.bagSlots[i] = b
    end
    cargo:SetScript("OnShow", function() send("digital") end)

    -- Logbook: lifetime sailing stats.
    local log = f:AddTab("log", "Logbook", 356)
    f.logRows = {}
    for i, label in ipairs(STATS) do
        local r = panel(log); r:SetSize(376, 44)
        r:SetPoint("TOPLEFT", ((i - 1) % 2) * 392, -math.floor((i - 1) / 2) * 52)
        r.label = ES.Text(r, 12, ES.MUTED); r.label:SetPoint("LEFT", 16, 0); r.label:SetText(label)
        r.value = ES.Text(r, 16, ES.TEXT); r.value:SetPoint("RIGHT", -16, 0)
        f.logRows[i] = r
    end

    f:SetScript("OnShow", function() PlaySound("igCharacterInfoOpen"); send("state") end)
    f:RegisterEvent("BAG_UPDATE")
    f:SetScript("OnEvent", function() if f:IsShown() then refreshShip() end end)
    f:Tab("ship")
end

refreshShip = function()
    local f = shipFrame
    if not f or not f:IsShown() or not S.tiers then return end
    local me, ship = S.me or {}, S.ship
    local chosen = hullByEntry(me.chosen)
    local hull = ship and hullByEntry(ship.entry) or S.deployed and S.deployed > 0 and hullByEntry(S.deployed) or chosen
    local tier = hull and S.tiers[hull.tier]
    f.wallet:SetText(walletText())
    f.rename:Active(ship and ship.reachable == 1)
    local named = S.vessel and S.vessel ~= ""
    f.name:SetFont(ES.FONT, named and #S.vessel > 16 and 14 or 18)
    f.name:SetText(named and S.vessel or hull and hull.name or "No ship")
    f.tierText:SetText(tier and (((named and (hull.name .. "  ·  ") or "") .. (hull.shipClass or tier.name)) .. "  ·  " .. TIER_INFO[hull.tier].speed .. " yd/s") or "Visit a Shipwright to get one.")
    f.model:Show2(hull and hull.entry, hull and hull.tier)

    if ship then
        f.rows[1]:Set(ship.max > 0 and ship.hp / ship.max or 0, commas(ship.hp) .. " / " .. commas(ship.max))
        f.rows[2]:Set(ship.seats > 0 and ship.aboard / ship.seats or 0, ship.aboard .. " aboard, " .. ship.seats .. " seats")
        f.status:SetText(ship.underFire == 1 and "|cfff26b5cUnder fire!|r" or (ship.reachable == 1 and "Afloat" or "Afloat, out of reach"))
        f.call.label:SetText("Pack up ship")
    else
        local hp = tier and (tier.maxHealth - tier.damage) or 0
        f.rows[1]:Set(tier and hp / tier.maxHealth or 0, tier and (commas(hp) .. " / " .. commas(tier.maxHealth)) or "")
        f.rows[2]:Set(0, hull and ("up to " .. TIER_INFO[hull.tier].crew) or "")
        f.status:SetText(tier and tier.sunk > 0 and ("|cfff26b5cSunk: " .. math.ceil(tier.sunk / 60) .. " min, or repair at a Shipwright|r") or "In port")
        if S.deployed and S.deployed > 0 then
            f.status:SetText("Moored on another map")
            f.call.label:SetText("Pack up ship")
        else
            f.call.label:SetText("Call your ship")
        end
    end
    local cannons = ship and ship.cannons or 0
    f.rows[3]:Set(tier and tier.cannons > 0 and cannons / tier.cannons or 0,
        tier and tier.cannons > 0 and (cannons .. " of " .. tier.cannons .. (hull and hullGuns[hull.entry] and " + hull guns" or "")) or "No gun ports")
    local hold = S.hold or { used = 0, size = 0 }
    f.rows[4]:Set(hold.size > 0 and hold.used / hold.size or 0, hold.used .. " of " .. hold.size .. " slots")
    f.colourBadge:SetText(me.pvp == 1 and "Colours flying: open to ship combat" or "")
    f.colours.label:SetText(me.pvp == 1 and "Strike your colours" or "Fly your colours")
    local reach = ship and ship.reachable == 1
    local driving = ship and ship.driving == 1
    f.helm.label:SetText(driving and "Autopilot" or "Take the helm")
    f.helm:Active(reach and (not driving or ship.underFire == 0))
    f.helm.tip = driving and "Sail forward in deep water to set your course and walk the deck."
        or "Return from your deck to the helm and resume steering."
    if ship and ship.autopilot == 1 then f.status:SetText("Autopilot engaged") end
    f.patch:Active(reach and ship.hp < ship.max and (me.timber or 0) > 0)
    f.patch.label:SetText("Patch the hull  (" .. (me.timber or 0) .. " timber)")
    local activeHull = ship and hullByEntry(ship.entry)
    f.yard:Active(reach and activeHull and activeHull.shipyard == 1)
    f.yard.tip = activeHull and activeHull.shipyard == 0 and "This ship has no Shipyard." or "Decorate your ship and fit upgrades."
    f.salvage:Active(reach)
    f.hint:SetText(reach and hull and hullGuns[hull.entry] and "Aimed Cannon uses your built-in guns. Broadside fires hull guns and free mounts at targets off either side within 100 yards."
        or reach and "Fire cannons from your helm bar (Aimed Cannon, Broadside) or sit at a cannon. Patching and the hold need you aboard or beside your ship."
        or "Board your ship or stand beside it to patch the hull, salvage wrecks and reach the cargo hold.")

    -- Cargo.
    f.holdTitle:SetText("Cargo hold  " .. hold.used .. " / " .. hold.size .. (reach and "" or "   |cff999999(board your ship to load or unload)|r"))
    for i, b in ipairs(f.holdSlots) do
        local it = S.items[i]
        shown(b, i <= math.max(hold.size, #S.items))
        b.guid = it and it.guid
        b:Set(it and it.entry, it and it.count)
    end
    local rows = {}
    for bag = 0, 4 do
        for slot = 1, GetContainerNumSlots(bag) or 0 do
            local texture, count = GetContainerItemInfo(bag, slot)
            if texture then rows[#rows + 1] = { bag = bag, slot = slot, entry = GetContainerItemID(bag, slot) or 0, count = count, texture = texture } end
        end
    end
    for _, d in ipairs(Digital) do rows[#rows + 1] = { digital = d.guid, entry = d.entry, count = d.count } end
    local maxOffset = math.max(0, math.ceil(#rows / BAG_COLS) - BAG_ROWS)
    f.bagOffset = math.min(f.bagOffset, maxOffset)
    f.bagNote:SetText("Click an item to stow it" .. (maxOffset > 0 and " (scroll for more)" or "") .. ". Bound quest items and full bags stay with you.")
    for i, b in ipairs(f.bagSlots) do
        local r = rows[i + f.bagOffset * BAG_COLS]
        b.bag, b.slot, b.digital = r and r.bag, r and r.slot, r and r.digital
        shown(b, r ~= nil)
        if r then b:Set(r.entry, r.count, r.texture) end
    end

    -- Logbook.
    local st = S.stats or {}
    for i, r in ipairs(f.logRows) do
        local v = st[i] or 0
        if i == 4 then r.value:SetText(bits(v) .. " of 9")
        elseif i == 5 then r.value:SetText(bits(v) .. " of " .. #(S.hulls or {}))
        else r.value:SetText(commas(v)) end
    end
end

-- ------------------------------------------------------------------------------------------------ minimap pins
-- Outdoor minimap diameter (yards) per zoom level; seas are always outdoors.
local MINIMAP_YARDS = { [0] = 466 + 2 / 3, 400, 333 + 1 / 3, 266 + 2 / 3, 200, 133 + 1 / 3 }
local pins, pinData = {}, {}

local function pin(i)
    if pins[i] then return pins[i] end
    local p = CreateFrame("Frame", nil, Minimap)
    p:SetSize(12, 12); p:SetFrameLevel(Minimap:GetFrameLevel() + 5); p:EnableMouse(true)
    p.ring = ES.Solid(p, "BORDER", { 0, 0, 0 }, 0.9); p.ring:SetAllPoints()
    p.icon = p:CreateTexture(nil, "ARTWORK")
    p.icon:SetPoint("TOPLEFT", 1, -1); p.icon:SetPoint("BOTTOMRIGHT", -1, 1)
    p.icon:SetTexCoord(0.07, 0.93, 0.07, 0.93)
    p:SetScript("OnEnter", function(self)
        GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
        GameTooltip:SetText(PIN[self.kind][1], unpack(PIN[self.kind][2]))
        GameTooltip:AddLine(math.floor(self.dist + 0.5) .. " yards", 1, 1, 1)
        GameTooltip:Show()
    end)
    p:SetScript("OnLeave", function() GameTooltip:Hide() end)
    pins[i] = p
    return p
end

local function placePins()
    local radius = Minimap:GetWidth() / 2
    local scale = radius / (MINIMAP_YARDS[Minimap:GetZoom()] / 2)
    local rotate = GetCVar("rotateMinimap") == "1"
    local facing = rotate and GetPlayerFacing() or 0
    local c, s = math.cos(facing), math.sin(facing)
    for i, d in ipairs(pinData) do
        local p = pin(i)
        -- dx north, dy west -> screen right = -dy, up = dx; a rotating minimap turns the world by the facing.
        local x, y = -d.dy, d.dx
        if rotate then x, y = x * c + y * s, -x * s + y * c end
        x, y = x * scale, y * scale
        local len = math.sqrt(x * x + y * y)
        local edge = radius - 6
        if len > edge then x, y = x / len * edge, y / len * edge end
        p.kind, p.dist = d.kind, math.sqrt(d.dx * d.dx + d.dy * d.dy)
        p:ClearAllPoints(); p:SetPoint("CENTER", Minimap, "CENTER", x, y)
        if p.art ~= d.kind then
            p.art = d.kind
            p.icon:SetTexture("Interface\\Icons\\" .. PIN_ICON[d.kind])
            p.ring:SetVertexColor(unpack(PIN[d.kind][2]))
            local size = (d.kind == "d" or d.kind == "c" or d.kind == "b" or d.kind == "w") and 10 or 12
            p:SetSize(size, size)
        end
        p:SetAlpha(len > edge and 0.55 or 1)
        p:Show()
    end
    for i = #pinData + 1, #pins do pins[i]:Hide() end
end

-- The captain's own marker is independent of the short-range sailing radar.
local beacon, miniShip, mapShip
local function shipPin(parent, size)
    local p = CreateFrame("Frame", nil, parent)
    p:SetSize(size,size); p:SetFrameLevel(parent:GetFrameLevel()+6); p:EnableMouse(true)
    local icon = p:CreateTexture(nil,"ARTWORK")
    icon:SetTexture("Interface\\Icons\\INV_Misc_Anchor")
    icon:SetTexCoord(0.08,0.92,0.08,0.92); icon:SetAllPoints()
    ES.Border(p,ES.GOLD)
    p:SetScript("OnEnter",function(self)
        if not beacon then return end
        GameTooltip:SetOwner(self,"ANCHOR_RIGHT")
        GameTooltip:SetText(beacon.name,unpack(ES.GOLD))
        GameTooltip:AddLine(beacon.nearMap and (math.floor(beacon.dist+0.5).." yards") or "Your vessel",1,1,1)
        GameTooltip:Show()
    end)
    p:SetScript("OnLeave",function() GameTooltip:Hide() end)
    return p
end

local function placeBeacon()
    local d = beacon
    if d and d.nearMap then
        miniShip = miniShip or shipPin(Minimap,13)
        local x,y = -d.dy,d.dx
        local f = GetCVar("rotateMinimap")=="1" and GetPlayerFacing() or 0
        local radius = Minimap:GetWidth()/2
        local scale = math.min(radius/(MINIMAP_YARDS[Minimap:GetZoom()]/2),(radius-10)/math.max(1,d.dist))
        miniShip:ClearAllPoints()
        miniShip:SetPoint("CENTER",Minimap,"CENTER",scale*(x*math.cos(f)+y*math.sin(f)),scale*(y*math.cos(f)-x*math.sin(f)))
        miniShip:Show()
    elseif miniShip then miniShip:Hide() end
    if d and WorldMapButton and WorldMapButton:IsVisible() and EsteriaShips_MapPoint then
        local x,y = EsteriaShips_MapPoint(d.map,d.x,d.y,d.z)
        if x and y then
            mapShip = mapShip or shipPin(WorldMapButton,23)
            mapShip:ClearAllPoints()
            mapShip:SetPoint("CENTER",WorldMapButton,"TOPLEFT",x*WorldMapButton:GetWidth(),-y*WorldMapButton:GetHeight())
            mapShip:Show()
            return
        end
    end
    if mapShip then mapShip:Hide() end
end

local radarDriver = CreateFrame("Frame")
radarDriver:SetScript("OnUpdate", function(self, e)
    self.t = (self.t or 0) + e
    if self.t > 0.1 then self.t = 0; if beacon then placeBeacon() end; if #pinData > 0 or #pins > 0 then placePins() end end
end)

local function radar(body)
    wipe(pinData)
    for kind, dx, dy in (body or ""):gmatch("(%a),(-?%d+),(-?%d+)") do
        if PIN[kind] then pinData[#pinData + 1] = { kind = kind, dx = tonumber(dx), dy = tonumber(dy) } end
    end
    placePins()
end

-- ------------------------------------------------------------------------------------------------ Ship button
-- Shown while you are aboard (or beside) your ship: opens the Ship window. Drag to move; the spot is saved.
local shipButton
local function positionPilot(b)
    -- Keep both labels outside the icons, even for a saved position at the edge.
    local left = b:GetLeft()
    if left and (left < 109 or left + 188 > UIParent:GetWidth()) then
        local x = math.max(109, math.min(left, UIParent:GetWidth()-188))
        local y = b:GetBottom()
        b:ClearAllPoints(); b:SetPoint("BOTTOMLEFT",UIParent,"BOTTOMLEFT",x,y)
        EsteriaShipsDB.button = {"BOTTOMLEFT",x,y}
    end
    b.pilot:ClearAllPoints(); b.pilot:SetPoint("RIGHT",b,"LEFT",-5,0)
    b.yard:ClearAllPoints(); b.yard:SetPoint("LEFT",b,"RIGHT",5,0)
    b.salvage:ClearAllPoints(); b.salvage:SetPoint("LEFT",b.yard:IsShown() and b.yard or b,"RIGHT",5,0)
end

local function refreshPilot()
    if not shipButton then return end
    local pilot, ship = shipButton.pilot, S.ship
    local active = ship and ship.autopilot == 1
    local driving = ship and ship.driving == 1
    shown(pilot, ship and ship.reachable == 1)
    pilot.label:SetText(active and "Autopilot\n|cff8cda80ON|r" or driving and "Autopilot\nOFF" or "Take the helm")
    pilot.tip = active and "Turn off autopilot and return to the helm."
        or driving and "Sail forward in deep water to engage autopilot and walk the deck."
        or "Return to the helm to resume steering."
    pilot:Active(ship and (not driving or ship.underFire == 0))
end

SetSailing = function(on)
    if not shipButton then
        EsteriaShipsDB = EsteriaShipsDB or {}
        local b = CreateFrame("Button", "EsteriaShipsButton", UIParent)
        b:SetSize(44, 44); b:SetFrameStrata("MEDIUM"); b:SetClampedToScreen(true)
        b:SetMovable(true); b:RegisterForDrag("LeftButton")
        local pos = EsteriaShipsDB.button
        if pos then b:SetPoint(pos[1], UIParent, pos[1], pos[2], pos[3]) else b:SetPoint("TOPRIGHT", Minimap, "BOTTOMLEFT", -4, 0) end
        ES.Solid(b, "BACKGROUND", ES.INK, 0.9):SetAllPoints()
        b.lines = ES.Border(b, ES.GOLD)
        b.icon = b:CreateTexture(nil, "ARTWORK"); b.icon:SetPoint("TOPLEFT", 3, -3); b.icon:SetPoint("BOTTOMRIGHT", -3, 3)
        b.icon:SetTexture("Interface\\Icons\\INV_Misc_Spyglass_03"); b.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
        b.pilot = button(b, 104, "Autopilot", true, 44)
        b.pilot:Hide()
        b.salvage = button(b, 90, "Salvage", false, 44)
        b.yard = button(b, 44, "", false, 44)
        b.yard.icon = b.yard:CreateTexture(nil,"ARTWORK")
        b.yard.icon:SetPoint("TOPLEFT",3,-3); b.yard.icon:SetPoint("BOTTOMRIGHT",-3,3)
        b.yard.icon:SetTexture("Interface\\Icons\\Trade_Engineering")
        b.yard.icon:SetTexCoord(0.08,0.92,0.08,0.92)
        b.yard.tip = "Shipyard  •  Decorate your vessel (/shipyard)"
        b.yard:SetScript("OnClick",function()
            if EsteriaShipyard and EsteriaShipyard:IsShown() then EsteriaShipyard:Hide()
            else send("yard","open") end
        end)
        b.salvage:Active(false)
        b.salvage.tip = "Salvage eligible wreckage within 40 yards of your ship."
        b.salvage:SetScript("OnUpdate", function(self)
            if self.ready then self.glow:SetAlpha(0.29 + 0.16 * math.sin(GetTime()*5)) end
        end)
        b.salvage:SetScript("OnClick", function(self)
            if not self.ready then return end
            self.ready = false; self:Active(false); self.glow:SetAlpha(0)
            send("salvage")
        end)
        b.pilot:SetScript("OnClick", function(self)
            if not S.ship then return end
            self:Disable()
            b.poll = 1.5
            send(S.ship.autopilot == 1 and "helm" or S.ship.driving == 1 and "autopilot" or "helm")
        end)
        -- The existing sail event reports visibility only. Read the captain's actual state even
        -- when the Ship window is closed, including automatic stops and changes of seat.
        b:SetScript("OnUpdate", function(self, elapsed)
            if shipFrame and shipFrame:IsShown() then return end
            self.poll = (self.poll or 0) + elapsed
            if self.poll >= 3 then self.poll = 0; send("state") end
        end)
        b:SetScript("OnDragStart", b.StartMoving)
        b:SetScript("OnDragStop", function(self)
            self:StopMovingOrSizing()
            local left, bottom = self:GetLeft(), self:GetBottom()
            EsteriaShipsDB.button = { "BOTTOMLEFT", left, bottom }
            self:ClearAllPoints(); self:SetPoint("BOTTOMLEFT", UIParent, "BOTTOMLEFT", left, bottom)
            positionPilot(self)
        end)
        b:SetScript("OnClick", function() SlashCmdList.ESTERIASHIPS() end)
        b:SetScript("OnEnter", function(self)
            ES.Tint(self.lines, { 1, 0.92, 0.7 }, 1)
            GameTooltip:SetOwner(self, "ANCHOR_LEFT"); GameTooltip:SetText("Your Ship", unpack(ES.GOLD))
            GameTooltip:AddLine("Status, cargo hold and logbook (/ship). Drag to move.", 1, 1, 1, true); GameTooltip:Show()
        end)
        b:SetScript("OnLeave", function(self) ES.Tint(self.lines, ES.GOLD, 1); GameTooltip:Hide() end)
        b:Hide()
        shipButton = b
    end
    local entering = on and not shipButton:IsShown()
    shown(shipButton, on)
    if entering then
        positionPilot(shipButton)
        refreshPilot()
        shipButton.poll = 0
        if not S.ship then send("state") end
    end
end

-- ------------------------------------------------------------------------------------------------ protocol
local function fields(body) local out = {}; for v in (body .. "\t"):gmatch("([^\t]*)\t") do out[#out + 1] = v end; return out end
local function num(v) return tonumber(v) or 0 end

-- Shipyard. A draft stays local until Save. Positions are centimetres in the hull frame.
local yard, incoming, editor, pendingPiece
local stances = { {-1,"Seat default"}, {0,"Standing"}, {25,"Ready"}, {62,"Working"}, {136,"Working, armed"},
    {97,"Seated"}, {102,"Low stool"}, {103,"Chair"}, {104,"High stool"}, {115,"Kneeling"} }

local function rig(y, enabled, v)
    if EsteriaShips_SetRig then EsteriaShips_SetRig(y.entry, enabled, v[1], v[2], v[3], v[4], v[9]) end
end

local function clearDraft()
    if not yard then return end
    if EsteriaShips_SetPiece then EsteriaShips_SetPiece(yard.hi, yard.lo, 0, 0) end
    rig(yard, yard.custom, yard.fit)
    if editor then editor.picker:Hide() end
end

local function updateDraft()
    local y, f = yard, editor
    if not y or not f or not f:IsShown() then return end
    local v = y.values
    if y.mode == "gun" then
        f.item.label:SetText("Cannon " .. y.gun .. " of " .. y.mounts.rank .. "  -  Next cannon")
        f.item:Active(y.mounts.rank > 1)
        f.slot.label:SetText(y.positions[y.gun] and "Custom mount" or "Default mount")
        f.slot:Active(false)
        for i, row in ipairs(f.rows) do
            if i == 5 then
                row.name:SetText("Cannon")
                row.value:SetText(y.gun .. " / " .. y.mounts.rank)
            else
                row.value:SetText(i == 4 and (v[i] .. " deg") or string.format("%.2f yd", v[i] / 100))
            end
        end
        f.chest:Hide()
        f.save.label:SetText("Save mount")
        f.save:Active(y.picked)
        f.remove.label:SetText("Reset mount")
        f.remove:Active(y.positions[y.gun] ~= nil)
        f.hint:SetText("Pick a deck position and rotate with the wheel. Changes apply next summon.")
        EsteriaShips_SetPiece(y.hi, y.lo, 0, y.picked and 99999999 or 0, v[1], v[2], v[3], v[4], 100)
        return
    end
    local fit = y.mode ~= "decor"
    local base = y.mode == "exit" and 4 or 0
    local a = y.art[y.index]
    f.item.label:SetText(fit and (base == 0 and "Helm position" or "Dismount position") or (a and a.name or "No decor"))
    f.slot.label:SetText(fit and "All players on this hull" or y.slot and ("Placed piece  "..y.slot) or "New piece")
    f.slot:Active(not fit)
    f.item:Active(fit or a ~= nil)
    for i, r in ipairs(f.rows) do
        local val = v[base+i]
        if i == 5 then
            r.name:SetText(fit and "Stance" or "Scale")
            if fit then
                r.value:SetText("Anim "..v[9])
                for _, s in ipairs(stances) do if s[1] == v[9] then r.value:SetText(s[2]) end end
            else r.value:SetText(v[5].."%") end
        elseif i == 4 then r.value:SetText(val.." deg")
        else r.value:SetText(string.format("%.2f yd", val / 100)) end
    end
    if fit then rig(y, 1, v) end
    local file = fit and (base == 4 and 6431407 or 0) or (a and a.file or 0)
    if not fit and not y.picked then file = 0 end
    EsteriaShips_SetPiece(y.hi, y.lo, 0, file, v[base+1], v[base+2], v[base+3], v[base+4], fit and 50 or v[5])
    f.save.label:SetText(fit and "Save globally" or y.slot and "Save changes" or "Place piece")
    f.save:Active(fit or (a and y.picked))
    f.remove.label:SetText(fit and "Reset hull" or "Remove")
    f.remove:Active(fit or y.slot)
    if f.chest then
        shown(f.chest, not fit and not f.picker:IsShown())
        if not fit and f.chest:IsShown() then f.redraw() end
    end
    f.hint:SetText(fit and (base == 4 and "The lantern marks the exit. Pick a clear deck surface. Stance applies at the helm."
        or "Preview at the helm. Saving changes this hull for all captains. Shift adjusts in larger steps.")
        or "Select a design or a piece on deck. Shift-click + or - for larger adjustments.")
end

local function selectDraft(mode, slot)
    clearDraft()
    local y = yard
    y.mode, y.slot, y.index = mode, slot, 1
    y.picked = slot ~= nil
    if mode == "gun" then
        y.gun = slot or 1
        y.slot = nil
        local saved = y.positions[y.gun]
        y.picked = saved ~= nil
        y.values = saved and {unpack(saved)} or {0,0,0,0}
    elseif mode ~= "decor" then y.values = {unpack(y.fit)}
    elseif slot then
        local p = y.placed[slot]
        for i, a in ipairs(y.art) do if a.id == p[1] then y.index = i end end
        y.values = {unpack(p, 2, 6)}
    else y.values = {y.fit[5], y.fit[6], y.fit[7]-35, 0, 100} end
    updateDraft()
end

local function adjustDraft(i, dir)
    local y = yard
    local v, fit = y.values, y.mode ~= "decor"
    if i == 5 and y.mode == "gun" then
        selectDraft("gun", (y.gun-1+dir) % y.mounts.rank + 1)
        return
    end
    if i == 5 and fit then
        local n = 1
        for j, s in ipairs(stances) do if s[1] == v[9] then n = j end end
        v[9] = stances[(n-1+dir) % #stances + 1][1]
    else
        local k = i + (y.mode == "exit" and 4 or 0)
        local delta = dir * (IsShiftKeyDown() and (i < 4 and 50 or 15) or (i < 4 and 5 or 5))
        v[k] = v[k]+delta
        if i == 4 then v[k] = v[k] % 360 end
        if i == 5 then v[k] = math.max(50, math.min(200, v[k])) end
    end
    updateDraft()
end

local function saveDraft()
    local y = yard
    if y.mode == "gun" then
        if y.picked then send("yard","mount",y.entry,y.gun,unpack(y.values)) end
        return
    end
    if y.mode ~= "decor" then send("yard", "fit", y.entry, unpack(y.values)); return end
    local slot = y.slot
    if not slot then
        for i = 1, y.limit do if not y.placed[i] then slot = i; break end end
    end
    if not slot then editor.hint:SetText("Deck full. Remove a piece to make room."); return end
    send("yard", "put", y.entry, slot, y.art[y.index].id, unpack(y.values))
end

-- Keep the centre of the screen clear for aiming at the deck.
local function buildChest(f)
    local H = EsteriaHousingUI
    local chest = CreateFrame("Frame", nil, f)
    f.chest = chest
    chest:SetSize(332, 470); chest:SetPoint("LEFT", UIParent, "LEFT", 18, 0)
    chest:EnableMouse(true); chest:SetClampedToScreen(true)
    chest:SetMovable(true); chest:RegisterForDrag("LeftButton")
    chest:SetScript("OnDragStart", chest.StartMoving); chest:SetScript("OnDragStop", chest.StopMovingOrSizing)
    ES.Solid(chest, "BACKGROUND", ES.INK, 0.98):SetAllPoints(); ES.Border(chest, ES.GOLD)
    if H and H.Atlas then
        local bg = H.Atlas(chest:CreateTexture(nil, "BACKGROUND", nil, 1), "housing-basic-panel-background")
        bg:SetAllPoints(); bg:SetAlpha(0.65)
        local head = H.Atlas(chest:CreateTexture(nil, "BORDER"), "house-chest-header-bg")
        head:SetPoint("TOPLEFT"); head:SetPoint("TOPRIGHT"); head:SetHeight(44)
        H.Atlas(chest:CreateTexture(nil,"ARTWORK"),"house-chest-corbel-topright",44,29):SetPoint("TOPRIGHT",1,1)
    end
    local title = ES.Text(chest, 17, ES.GOLD); title:SetPoint("TOPLEFT", 16, -13); title:SetText("Deck furnishings")
    local budget = ES.Text(chest, 12, ES.TEXT); budget:SetPoint("TOPRIGHT", -24, -15)
    local catalog, placed = tabButton(chest, 148, "Catalog"), tabButton(chest, 148, "On deck")
    catalog:SetPoint("TOPLEFT", 15, -49); placed:SetPoint("TOPRIGHT", -15, -49)
    local search = CreateFrame("EditBox", "EsteriaDeckSearch", chest, "InputBoxTemplate")
    search:SetSize(281, 22); search:SetPoint("TOPLEFT", 26, -86); search:SetAutoFocus(false)
    local hint = ES.Text(search, 12, ES.MUTED); hint:SetPoint("LEFT",4,0); hint:SetText("Search furnishings")
    local tiles, query, page, onboard = {}, "", 0, false
    f.tiles, f.placedTab, f.catalogTab = tiles, placed, catalog
    local prev, nextPage = button(chest,48,"<"), button(chest,48,">")
    prev:SetPoint("BOTTOMLEFT",16,12); nextPage:SetPoint("BOTTOMRIGHT",-16,12)
    local count = ES.Text(chest,12,ES.TEXT); count:SetPoint("BOTTOM",0,21)
    local empty = ES.Text(chest,13,ES.MUTED); empty:SetPoint("CENTER")
    for i = 1, 12 do
        local t = CreateFrame("Button",nil,chest)
        tiles[i] = t
        t:SetSize(72,72); t:SetPoint("TOPLEFT",16+((i-1)%4)*76,-119-math.floor((i-1)/4)*98)
        if H and H.StyleDecorTile then H.StyleDecorTile(t)
        else
            ES.Border(t,ES.GOLD_DIM); t.icon = t:CreateTexture(nil,"ARTWORK"); t.icon:SetAllPoints()
            t.icon:SetTexture("Interface\\Icons\\INV_Crate_03")
            t.count = ES.Text(t,11,ES.GOLD); t.count:SetPoint("BOTTOMRIGHT",-4,4)
        end
        t.caption = ES.Text(t,10,ES.TEXT); t.caption:SetPoint("TOP",t,"BOTTOM",0,0)
        t.caption:SetWidth(74); t.caption:SetHeight(23)
        t:SetScript("OnEnter",function(self)
            GameTooltip:SetOwner(self,"ANCHOR_RIGHT"); GameTooltip:AddLine(self.art.name)
            GameTooltip:AddLine(self.slot and ("Edit piece "..self.slot) or "Click to place on deck",1,1,1)
            GameTooltip:Show()
        end)
        t:SetScript("OnLeave",function() GameTooltip:Hide() end)
        t:SetScript("OnClick",function(self)
            local slot,index = self.slot,self.index
            search:ClearFocus()
            selectDraft("decor",slot)
            if not slot then yard.index = index; updateDraft(); f.pick:Click() end
        end)
    end
    f.showPlaced = function(slot)
        onboard = true
        search:SetText("")
        query = ""
        local n = 0
        for i=1,slot-1 do if yard.placed[i] then n=n+1 end end
        page = math.floor(n/12)
        selectDraft("decor",slot)
    end
    f.redraw = function()
        local list, used, byId, totals = {}, 0, {}, {}
        for i,a in ipairs(yard.art) do byId[a.id] = i end
        local function add(i,slot)
            local a = yard.art[i]
            if a and a.name:lower():find(query,1,true) then list[#list+1] = {index=i,slot=slot} end
        end
        for slot=1,yard.limit do
            local piece = yard.placed[slot]
            if piece then
                used = used+1; totals[piece[1]] = (totals[piece[1]] or 0)+1
                if onboard then add(byId[piece[1]],slot) end
            end
        end
        if not onboard then for i in ipairs(yard.art) do add(i) end end
        local pages = math.max(1,math.ceil(#list/12))
        page = math.max(0,math.min(page,pages-1))
        budget:SetText(used.." / "..yard.limit.." placed")
        catalog:SetSelected(not onboard); placed:SetSelected(onboard)
        count:SetText("Page "..(page+1).." / "..pages)
        prev:Active(page>0); nextPage:Active(page+1<pages)
        shown(empty,#list==0); empty:SetText(query~="" and "No matching pieces" or "No furnishings on deck")
        for i,t in ipairs(tiles) do
            local entry = list[page*12+i]
            shown(t,entry)
            if entry then
                local a = yard.art[entry.index]
                t.art,t.index,t.slot = a,entry.index,entry.slot
                if H and H.PaintDecorTile then H.PaintDecorTile(t,a.id,a.file) end
                t.count:SetText(entry.slot and ("#"..entry.slot) or totals[a.id] or "")
                local active = entry.slot and entry.slot == yard.slot or not onboard and not yard.slot and yard.index == entry.index
                t.caption:SetText((active and "|cffffce70" or "")..a.name..(active and "|r" or ""))
                if active then t:LockHighlight() else t:UnlockHighlight() end
            end
        end
    end
    search:SetScript("OnTextChanged",function(self)
        query = self:GetText():lower(); page=0; shown(hint,query==""); if yard then f.redraw() end
    end)
    search:SetScript("OnEscapePressed",search.ClearFocus); search:SetScript("OnEnterPressed",search.ClearFocus)
    catalog:SetScript("OnClick",function() onboard=false; page=0; f.redraw() end)
    placed:SetScript("OnClick",function() onboard=true; page=0; f.redraw() end)
    prev:SetScript("OnClick",function() page=page-1; f.redraw() end)
    nextPage:SetScript("OnClick",function() page=page+1; f.redraw() end)
end

local function buildYard()
    local f = window("EsteriaShipyard", 348, 470, "Shipyard")
    editor = f
    f:ClearAllPoints(); f:SetPoint("RIGHT", UIParent, "RIGHT", -18, 0)
    buildChest(f)
    local function action(x, y, width, text, click, gold)
        local b = button(f, width, text, gold)
        b:SetPoint("TOPLEFT", x, -y); b:SetScript("OnClick", click)
        return b
    end
    f.decor = action(16, 53, 152, "Nautical decor", function() selectDraft("decor") end)
    f.admin = action(180, 53, 152, "Global fittings", function() selectDraft("helm") end)
    f.item = action(16, 90, 316, "", function()
        if yard.mode == "gun" then
            adjustDraft(5, IsShiftKeyDown() and -1 or 1)
            return
        elseif yard.mode ~= "decor" then
            yard.mode = yard.mode == "helm" and "exit" or "helm"
        else
            yard.index = (yard.index - 1 + (IsShiftKeyDown() and -1 or 1)) % #yard.art + 1
        end
        updateDraft()
    end, true)
    f.slot = action(16, 122, 316, "", function()
        local s = yard.slot or 0
        repeat s = (s + (IsShiftKeyDown() and -1 or 1)) % (yard.limit+1) until s == 0 or yard.placed[s]
        selectDraft("decor", s ~= 0 and s or nil)
    end)
    f.rows = {}
    for i, name in ipairs({"Forward", "Left", "Height", "Heading", "Scale"}) do
        local top = 160 + (i-1)*32
        local r = {name=ES.Text(f,12,ES.MUTED), value=ES.Text(f,12,ES.TEXT)}
        f.rows[i] = r
        r.name:SetPoint("TOPLEFT", 18, -top-7); r.name:SetText(name)
        r.value:SetPoint("TOP", f, "TOPLEFT", 165, -top-7)
        action(251, top, 37, "-", function() adjustDraft(i,-1) end)
        action(295, top, 37, "+", function() adjustDraft(i,1) end)
    end
    local picker = CreateFrame("Frame", nil, UIParent)
    f.picker = picker
    picker:Hide(); picker:SetAllPoints(); picker:SetFrameStrata("DIALOG"); picker:EnableMouse(true); picker:EnableMouseWheel(true)
    local tip = ES.Text(picker, 15, ES.GOLD)
    tip:SetPoint("TOP", 0, -80); tip:SetText("Left click to set position  /  Wheel to rotate  /  Right click to cancel")
    picker:SetScript("OnMouseWheel", function(_, dir) adjustDraft(4, dir) end)
    picker:SetScript("OnUpdate", function(self)
        local x,y,z = EsteriaShips_PickDeck(yard.hi, yard.lo)
        self.valid = x ~= nil
        if not x then EsteriaShips_SetPiece(yard.hi, yard.lo, 0, 0); return end
        local k = yard.mode == "exit" and 4 or 0
        local v = yard.values
        v[k+1], v[k+2], v[k+3] = x, y, z + (k == 4 and 35 or 0)
        yard.picked = true
        updateDraft()
    end)
    picker:SetScript("OnMouseDown", function(self, key)
        if key == "RightButton" then yard.values, yard.picked = self.before, self.picked
        elseif key ~= "LeftButton" or not self.valid then return end
        self:Hide(); updateDraft()
    end)
    f.pick = action(16, 326, 316, "Pick position on deck", function()
        f.chest:Hide()
        picker.before, picker.picked, picker.valid = {unpack(yard.values)}, yard.picked, false
        picker:Show()
    end)
    f.save = action(16, 363, 152, "", saveDraft, true)
    f.remove = action(180, 363, 152, "", function()
        if yard.mode == "gun" then send("yard","unmount",yard.entry,yard.gun)
        elseif yard.mode == "decor" then send("yard","remove",yard.entry,yard.slot)
        else shipPopup("ESTERIA_RESET_RIG",nil,nil,yard.entry) end
    end)
    f.hint = ES.Text(f, 12, ES.MUTED); f.hint:SetPoint("TOPLEFT", 18, -404); f.hint:SetWidth(312); f.hint:SetJustifyH("LEFT")
    f.reposition = action(180, 455, 152, "Move cannons", function() selectDraft("gun", 1) end)
    f.mount = action(16, 455, 152, "", function()
        local g = yard.mounts
        if g and g.rank < g.max then
            shipPopup("ESTERIA_FIT_CANNON", g.tier, g.price, g)
        end
    end, true)
    f:HookScript("OnHide", clearDraft)
end

StaticPopupDialogs.ESTERIA_FIT_CANNON = {
    text="Fit another cannon to your account's %s hulls? Takes effect on next summon.\n\n%s",
    button1=ACCEPT, button2=CANCEL, timeout=0, hideOnEscape=true,
    OnAccept=function(self)
        if yard and yard.mounts and yard.mounts == self.data then send("yard","cannon",yard.entry,self.data.rank+1) end
    end,
}

StaticPopupDialogs.ESTERIA_RESET_RIG = {
    text="Restore the default helm, stance and exit for everyone on this hull?",
    button1=YES, button2=NO, timeout=0, hideOnEscape=true,
    OnAccept=function(_, entry) if yard and yard.entry == entry then send("yard","reset",entry) end end,
}

local function yardLine(a)
    local k = a[1]
    if k == "rig" then
        if EsteriaShips_SetPiece then EsteriaShips_SetPiece(num(a[2]),num(a[3]),-1) end
        rig({entry=num(a[4])},num(a[5]),{num(a[6]),num(a[7]),num(a[8]),num(a[9]),[9]=num(a[14])})
    elseif k == "prop" then
        if EsteriaShips_SetPiece then
            EsteriaShips_SetPiece(num(a[2]),num(a[3]),num(a[4]),num(a[5]),num(a[7]),num(a[8]),num(a[9]),num(a[10]),num(a[11]))
        end
    elseif k == "yard" then
        incoming = {entry=num(a[2]),hi=num(a[3]),lo=num(a[4]),admin=a[5]=="1",limit=num(a[6]),custom=num(a[7]),fit={},art={},placed={},positions={}}
        for i=1,9 do incoming.fit[i]=num(a[7+i]) end
    elseif k == "gunpos" and incoming then
        incoming.positions[num(a[2])] = {num(a[3]),num(a[4]),num(a[5]),num(a[6])}
    elseif k == "mounts" and incoming then
        incoming.mounts = {tier=a[2],rank=num(a[3]),max=num(a[4]),price=costText(num(a[5]),num(a[6]),num(a[7]))}
    elseif k == "art" and incoming then
        incoming.art[#incoming.art+1] = {id=num(a[2]),file=num(a[3]),name=a[4]}
    elseif k == "placed" and incoming then
        incoming.placed[num(a[2])] = {num(a[3]),num(a[4]),num(a[5]),num(a[6]),num(a[7]),num(a[8])}
    elseif k == "yardend" and incoming then
        if not EsteriaShips_PickDeck then print("Shipyard requires the updated client."); return true end
        local mode = editor and editor:IsShown() and yard.entry == incoming.entry and yard.mode or "decor"
        local gun = yard and yard.gun
        clearDraft()
        yard, incoming = incoming, nil
        if not editor then buildYard() end
        if shipFrame then shipFrame:Hide() end
        shown(editor.admin, yard.admin)
        shown(editor.decor, #yard.art > 0)
        if #yard.art == 0 then mode = "helm" end
        local g = yard.mounts
        shown(editor.mount, g ~= nil)
        shown(editor.reposition, g ~= nil)
        editor.reposition:Active(g and g.rank > 0)
        editor:SetHeight(g and 505 or 470)
        if g then
            editor.mount.label:SetText((g.rank < g.max and "Fit cannon" or "Full") .. "  (" .. g.rank .. "/" .. g.max .. ")")
            editor.mount:Active(g.rank < g.max)
            editor.mount.tip = g.rank < g.max and ("Next mount: " .. g.price .. ". Applies on next summon.") or nil
        end
        editor.wallet:SetText((hullByEntry(yard.entry) or {}).name or "")
        editor:Show()
        local request = pendingPiece
        pendingPiece = nil
        if request and request.hi == yard.hi and request.lo == yard.lo and request.untilTime >= GetTime()
            and yard.placed[request.slot] then
            if yard.placed[request.slot][1] == 9140 and not request.edit then
                editor:Hide()
                if not shipFrame then buildShip() end
                shipFrame:Show(); shipFrame:Tab("cargo"); send("state")
            else editor.showPlaced(request.slot) end
        elseif mode == "gun" and g and gun and gun <= g.rank then selectDraft("gun", gun)
        else selectDraft(yard.admin and mode or "decor") end
    else return false end
    return true
end

SLASH_ESTERIAYARD1 = "/shipyard"
SlashCmdList.ESTERIAYARD = function() send("yard","open") end

-- Consume a native world click only once, after the input handler has returned.
local deckInput = CreateFrame("Frame")
deckInput:SetScript("OnUpdate",function()
    if not EsteriaShips_DeckAction then return end
    local hi,lo,slot = EsteriaShips_DeckAction()
    if not hi then return end
    if slot == -1 then
        send("board",string.format("%.0f",hi),string.format("%.0f",lo))
    elseif editor and editor:IsShown() and yard.hi==hi and yard.lo==lo and yard.placed[slot] then
        editor.showPlaced(slot)
    else
        pendingPiece = {hi=hi,lo=lo,slot=slot,edit=IsShiftKeyDown(),untilTime=GetTime()+3}
        send("yard","open")
    end
end)

-- Slots stay stable as rows disappear. The server owns every reward and
-- reserves the wreck until the final row, explicit release or timeout.
local salvageFrame, salvageBatch, releasedToken
local function buildSalvage()
    local f = window("EsteriaSalvageLoot",364,314,"Shipwreck")
    salvageFrame = f
    f:SetFrameStrata("DIALOG")
    f.rows = {}
    for i=1,3 do
        local row = button(f,332,"",false,52)
        row:SetPoint("TOPLEFT",16,-52-(i-1)*56)
        row.label:ClearAllPoints(); row.label:SetPoint("LEFT",55,0)
        row.label:SetWidth(222); row.label:SetJustifyH("LEFT")
        row.icon = row:CreateTexture(nil,"ARTWORK")
        row.icon:SetSize(40,40); row.icon:SetPoint("LEFT",6,0)
        row.icon:SetTexCoord(.08,.92,.08,.92)
        row.amount = ES.Text(row,13,ES.GOLD)
        row.amount:SetPoint("RIGHT",-12,0)
        row:SetScript("OnEnter",function(self)
            self.glow:SetAlpha(.18)
            if self.item and self.item>0 then
                GameTooltip:SetOwner(self,"ANCHOR_RIGHT")
                GameTooltip:SetHyperlink("item:"..self.item)
                GameTooltip:Show()
            end
        end)
        row:SetScript("OnClick",function(self)
            if not f.token or not self.slot then return end
            self:Active(false)
            send("wreck",f.token,self.slot)
        end)
        f.rows[i]=row
    end
    local hint = ES.Text(f,12,ES.MUTED)
    hint:SetPoint("TOPLEFT",16,-222); hint:SetWidth(332); hint:SetJustifyH("LEFT")
    hint:SetText("Click a reward to take it. Anything left when you close this window sinks into the ocean.")
    local close = button(f,156,"Leave wreck",false,32)
    close:SetPoint("BOTTOMLEFT",16,13)
    close:SetScript("OnClick",function() f:Hide() end)
    f.all = button(f,166,"Loot all",true,32)
    f.all:SetPoint("BOTTOMRIGHT",-16,13)
    f.all:SetScript("OnClick",function(self)
        self:Active(false)
        for _,row in ipairs(f.rows) do
            if row.slot and row:IsEnabled()==1 then row:Click() end
        end
    end)
    f:HookScript("OnHide",function(self)
        if not self.token then return end
        releasedToken = self.token
        self.token = nil
        send("wreck",releasedToken,0)
    end)
    f:SetScript("OnUpdate",function(self)
        local left = math.max(0,math.ceil(self.expires-GetTime()))
        self.wallet:SetText(string.format("%d:%02d remaining", math.floor(left/60), left%60))
    end)
end

local function salvageLine(a)
    if a[1]=="wreckbegin" then
        salvageBatch = {token=a[2],expires=GetTime()+num(a[3])}
    elseif a[1]=="wreckrow" and salvageBatch then
        salvageBatch[#salvageBatch+1] = {slot=num(a[2]),item=num(a[3]),count=num(a[4]),name=a[5]}
    elseif a[1]=="wreckend" and salvageBatch then
        local batch = salvageBatch
        salvageBatch = nil
        if batch.token==releasedToken then return true end
        if not salvageFrame then buildSalvage() end
        local f = salvageFrame
        f.token,f.expires = batch.token,batch.expires
        for i,row in ipairs(f.rows) do
            local value = batch[i]
            row.slot = value and value.slot
            shown(row,value)
            if value then
                row.item = value.item
                local gold = value.item==0
                row.icon:SetTexture(gold and "Interface\\Icons\\INV_Misc_Coin_01" or GetItemIcon(value.item) or "Interface\\Icons\\INV_Misc_QuestionMark")
                row.label:SetText(gold and money(value.count) or value.name)
                row.amount:SetText(not gold and value.count>1 and ("x"..value.count) or "")
                row:Active(true)
            end
        end
        f.all:Active(true)
        f:Show()
    elseif a[1]=="wreckclose" then
        if salvageFrame and salvageFrame.token==a[2] then
            salvageFrame.token=nil
            salvageFrame:Hide()
        end
        send("state")
    else return false end
    return true
end

local function onLine(line)
    local a = fields(line)
    local k = a[1]
    if salvageLine(a) then return end
    if k == "beacon" then
        beacon = nil
        if a[9] then
            local dx,dy = num(a[7]),num(a[8])
            beacon = {map=num(a[2]),x=num(a[3]),y=num(a[4]),z=num(a[5]),nearMap=a[6]=="1",
                dx=dx,dy=dy,dist=math.sqrt(dx*dx+dy*dy),name=a[9]}
        end
        placeBeacon()
        return
    end
    if k == "radar" then radar(a[2]); return end
    if k == "sail" then
        SetSailing(a[2] == "1")
        if a[3] or a[2] == "0" then
            if shipButton.yard:IsShown() ~= (a[7]=="1") then
                shown(shipButton.yard, a[7]=="1")
                positionPilot(shipButton)
            end
            shipButton.yard:Active(a[4]=="1")
            shipButton.yard.icon:SetAlpha(a[4]=="1" and 1 or 0.4)
            local b = shipButton.salvage
            b.ready = a[3] == "1"
            b:Active(b.ready)
            b.glow:SetAlpha(0)
            ES.Tint(b.lines, b.ready and ES.GOLD or ES.GOLD_DIM, 1)
            if S.ship and a[4] then
                S.ship.reachable, S.ship.autopilot, S.ship.driving = num(a[4]), num(a[5]), num(a[6])
                refreshPilot()
            end
            if editor and (a[2] == "0" or a[4] == "0") then editor:Hide() end
        end
        return
    end
    if yardLine(a) then return end
    if k == "dbegin" then digitalBuilding = {}; return end
    if k == "ditem" and digitalBuilding then digitalBuilding[#digitalBuilding + 1] = { guid = num(a[2]), entry = num(a[3]), count = num(a[4]) }; return end
    if k == "dend" then Digital, digitalBuilding = digitalBuilding or {}, nil; if refreshShip then refreshShip() end; return end
    if k == "open" then
        if GossipFrame and GossipFrame:IsShown() then CloseGossip() end
        if a[2] == "shipwright" then if not swFrame then buildShipwright() end; swFrame:Show(); swFrame:Tab(swFrame.current or "fleet")
        elseif a[2] == "ship" then if not shipFrame then buildShip() end; shipFrame:Show() end
        if refreshShipwright then refreshShipwright() end; if refreshShip then refreshShip() end
        return
    end
    if k == "begin" then building = { tiers = {}, ups = {}, hulls = {}, tracks = {}, items = {} }; return end
    local b = building
    if not b then return end
    if k == "vessel" then b.vessel, b.deployed = a[2], num(a[3])
    elseif k == "me" then
        b.me = { chosen = num(a[2]), pvp = num(a[3]), level = num(a[4]), timber = num(a[5]), doubloons = num(a[6]), near = num(a[7]), whistle = num(a[8]), hearth = num(a[9]) }
    elseif k == "track" then b.tracks[num(a[2])] = { name = a[3], effect = a[4] }
    elseif k == "tier" then
        b.tiers[num(a[2])] = { tier = num(a[2]), name = a[3], level = num(a[4]), cost = num(a[5]), timber = num(a[6]), doubloons = num(a[7]),
            maxHealth = math.max(1, num(a[8])), baseHold = num(a[9]), cannons = num(a[10]), bow = num(a[11]), owned = num(a[12]),
            damage = num(a[13]), sunk = num(a[14]), hold = num(a[15]) }
    elseif k == "up" then
        local t = num(a[2]); b.ups[t] = b.ups[t] or {}
        b.ups[t][num(a[3])] = { rank = num(a[4]), max = num(a[5]), money = num(a[6]), timber = num(a[7]), doubloons = num(a[8]) }
    elseif k == "hull" then b.hulls[num(a[2]) + 1] = { entry = num(a[3]), tier = num(a[4]), name = a[5], shipClass = a[6], owned = num(a[7]), shipyard = num(a[8]) }
    elseif k == "repair" then b.repair = num(a[2])
    elseif k == "ship" then
        b.ship = { entry = num(a[2]), hp = num(a[3]), max = num(a[4]), aboard = num(a[5]), seats = num(a[6]), cannons = num(a[7]), underFire = num(a[8]), reachable = num(a[9]), autopilot = num(a[10]), driving = num(a[11]) }
    elseif k == "hold" then b.hold = { used = num(a[2]), size = num(a[3]) }
    elseif k == "item" then b.items[#b.items + 1] = { guid = num(a[2]), entry = num(a[3]), count = num(a[4]) }
    elseif k == "stats" then b.stats = {}; for i = 2, #a do b.stats[i - 1] = num(a[i]) end
    elseif k == "end" then
        S, building = b, nil
        -- A purchase or state refresh replaces every hull table. Retain the preview by entry.
        if sw.hull then sw.hull = hullByEntry(sw.hull.entry) end
        refreshPilot()
        refreshHelm()
        if refreshShipwright then refreshShipwright() end
        if refreshShip then refreshShip() end
    end
end

local events = CreateFrame("Frame")
events:RegisterEvent("CHAT_MSG_ADDON")
events:RegisterEvent("PLAYER_MONEY")
events:RegisterEvent("PLAYER_ENTERING_WORLD")
events:RegisterEvent("UNIT_ENTERED_VEHICLE")
events:SetScript("OnEvent", function(_, event, prefix, message, _, sender)
    if event == "PLAYER_ENTERING_WORLD" then
        beacon, pendingPiece = nil,nil; placeBeacon()
        send("deckhello")
        if editor then editor:Hide() end
        -- Ask once the world is up, so a /reload at sea brings the Ship button back.
        local t = 0
        events:SetScript("OnUpdate", function(self, e) t = t + e; if t > 3 then self:SetScript("OnUpdate", nil); send("state") end end)
    elseif event == "UNIT_ENTERED_VEHICLE" then
        if prefix == "player" then send("state") end
    elseif event == "PLAYER_MONEY" then
        if refreshShipwright then refreshShipwright() end; if refreshShip then refreshShip() end
    elseif prefix == PREFIX_IN and sender == UnitName("player") then
        onLine(message)
    end
end)

SLASH_ESTERIASHIPS1, SLASH_ESTERIASHIPS2 = "/ship", "/ships"
SlashCmdList.ESTERIASHIPS = function()
    if not shipFrame then buildShip() end
    if shipFrame:IsShown() then shipFrame:Hide() else shipFrame:Show() end
end
EsteriaShips_Toggle = SlashCmdList.ESTERIASHIPS

-- DragonUI creates the strip during addon loading. Supply a stock button only when it did not.
local stock = CreateFrame("Frame")
stock:RegisterEvent("PLAYER_LOGIN")
stock:SetScript("OnEvent", function()
    if ShipMicroButton or not HelpMicroButton then return end
    local b = CreateFrame("Button", "ShipMicroButton", MainMenuBarArtFrame, "MainMenuBarMicroButton")
    b:SetPoint("BOTTOMLEFT", NeighborhoodMicroButton or HelpMicroButton, "BOTTOMRIGHT", -3, 0)
    local sheet = "Interface\\AddOns\\DragonUI\\Textures\\Micromenu\\esteria-ship"
    for i, state in ipairs({"Normal", "Highlight", "Pushed", "Disabled"}) do
        b["Set"..state.."Texture"](b, sheet)
        local tex = b["Get"..state.."Texture"](b)
        tex:SetTexCoord((i-1)/4, i/4, 0, 82/128)
    end
    b:SetScript("OnClick", EsteriaShips_Toggle)
    b:SetScript("OnEnter", function(self)
        GameTooltip:SetOwner(self, "ANCHOR_LEFT")
        GameTooltip:SetText("Ship")
        GameTooltip:Show()
    end)
    b:SetScript("OnLeave", function() GameTooltip:Hide() end)
    hooksecurefunc("VehicleMenuBar_MoveMicroButtons", function() b:SetParent(HelpMicroButton:GetParent()) end)
end)
