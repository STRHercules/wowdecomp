-- Mount bonds (Collections > Mounts > Bond): the bond level, tree, name and riding rank of an owned mount.
-- The realm owns everything (EsteriaWoW modules/mod-esteria-mounts); this only draws it and sends requests. The messages
-- are listed in MountBondMgr.cpp: addon whispers to yourself, client -> realm "EMBC", realm -> client "EMBS".
local ES = EsteriaStyle
local OUT, IN, VERSION = "EMBC", "EMBS", 1
local ICONS = "Interface\\Icons\\"
local DOT = "  \194\183  "
local NODE = 44
-- slot -> column (share of the width), y of the icon's top
local SLOTS = {
    { 0.18, -132 }, { 0.50, -132 }, { 0.82, -132 },
    { 0.18, -216 }, { 0.50, -216 }, { 0.82, -216 },
    { 0.33, -300 }, { 0.67, -300 },
}
local ERRORS = {   -- Ascendant::Result, and from 20 on the mounts module's own
    [2] = "That trait no longer exists.",
    [4] = "That rank is already learned.",
    [5] = "That is already at its highest rank.",
    [6] = "The bond level is too low.",
    [7] = "Fill the trait it builds on first.",
    [8] = "This mount already has the other capstone.",
    [9] = "Not enough bond points.",
    [10] = "Not while dead, in combat, or in a battleground, arena or duel.",
    [11] = "There is nothing to reset.",
    [12] = "You don't have enough gold.",
    [13] = "Too many requests. Try again in a moment.",
    [20] = "This character does not know that mount.",
    [21] = "Up to 24 letters, digits, single spaces, ' - and . only.",
    [22] = "The bond level is too low for a name.",
}

local asked, on = false, nil                    -- on: nil until the realm answers
local maxLevel, nameLevel = 30, 5
local trees, nodes, bonds, riding = {}, {}, {}, nil     -- nodes: tree id -> slot -> node; bonds: mount spell -> bond
local byId = {}
local panel, row, selected                      -- row: the mount shown

local function send(body) SendAddonMessage(OUT, body, "WHISPER", UnitName("player")) end
local function plain(v) return (("%.1f"):format(v):gsub("%.0$", "")) end
local function describe(node, rank)
    return (node.desc:gsub("{(%a)}", { a = plain(node.base + node.perRank * rank), p = plain(node.param) }))
end
local function shown(region, value) if value then region:Show() else region:Hide() end end

local function load()
    if not asked then asked = true; send("HI") end
end

-- What else Collections shows about a mount: its name and level, nil without a bond.
function EsteriaMountBonds_Name(spell)
    local bond = bonds[spell]
    return bond and bond.name ~= "" and bond.name or nil
end
function EsteriaMountBonds_Level(spell)
    load()
    return on and (bonds[spell] and bonds[spell].level or 1) or nil
end

-- Why the next rank of a node cannot be learned, nil when it can.
local function blocked(bond, node)
    local rank = bond.ranks[node.id] or 0
    if rank >= node.max then return "Highest rank" end
    if bond.level < node.level then return "Needs bond level " .. node.level end
    local need = byId[node.needs]
    if need and (bond.ranks[need.id] or 0) < need.max then return "Needs " .. need.name end
    if node.group > 0 then
        for _, other in pairs(nodes[bond.tree]) do
            if other ~= node and other.group == node.group and (bond.ranks[other.id] or 0) > 0 then
                return "You chose " .. other.name
            end
        end
    end
    if bond.free < node.cost then return ("Needs %d bond point%s"):format(node.cost, node.cost == 1 and "" or "s") end
end

local function flatButton(parent, width, text, onClick)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(width, 26)
    b.bg = ES.Solid(b, "BACKGROUND", ES.INK, 0.95); b.bg:SetAllPoints()
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0); b.glow:SetAllPoints()
    ES.Border(b, ES.GOLD_DIM)
    b.label = ES.Text(b, 12, ES.TEXT); b.label:SetPoint("CENTER", 0, 1); b.label:SetText(text)
    b:SetScript("OnEnter", function(self) if self:IsEnabled() == 1 then self.glow:SetAlpha(0.12) end end)
    b:SetScript("OnLeave", function(self) self.glow:SetAlpha(0) end)
    b:SetScript("OnClick", onClick)
    b.Active = function(self, value)
        if value then self:Enable() else self:Disable(); self.glow:SetAlpha(0) end
        self.label:SetAlpha(value and 1 or 0.35)
    end
    return b
end

local paint
local function build(parent, grid)
    panel = CreateFrame("Frame", "EsteriaMountBondPanel", parent)
    panel:SetAllPoints(grid); panel:SetFrameLevel(grid:GetFrameLevel() + 20); panel:EnableMouse(true); panel:Hide()
    ES.Solid(panel, "BACKGROUND", ES.INK, 1):SetAllPoints(); ES.Border(panel, ES.GOLD, 0.8)
    local W = grid:GetWidth()

    panel.title = ES.Text(panel, 18, ES.GOLD); panel.title:SetPoint("TOPLEFT", 16, -14)
    panel.title:SetWidth(W - 220); panel.title:SetJustifyH("LEFT")
    panel.about = ES.Text(panel, 11, ES.MUTED); panel.about:SetPoint("TOPLEFT", panel.title, "BOTTOMLEFT", 0, -5)
    local close = flatButton(panel, 60, "Back", function() panel:Hide() end); close:SetPoint("TOPRIGHT", -12, -12)
    panel.rename = flatButton(panel, 80, "Name", function()
        if row then StaticPopup_Show("ESTERIA_MOUNT_BOND_NAME", row.name) end
    end)
    panel.rename:SetPoint("RIGHT", close, "LEFT", -8, 0)

    panel.level = ES.Text(panel, 13, ES.TEXT); panel.level:SetPoint("TOPLEFT", 16, -64)
    panel.xp = ES.Text(panel, 11, ES.MUTED); panel.xp:SetPoint("TOPRIGHT", -16, -65)
    panel.barWidth = W - 32
    local back = ES.Solid(panel, "BORDER", { 0.12, 0.12, 0.14 }, 1)
    back:SetPoint("TOPLEFT", 16, -84); back:SetSize(panel.barWidth, 8)
    panel.bar = ES.Solid(panel, "ARTWORK", ES.GOLD, 0.9); panel.bar:SetPoint("TOPLEFT", back); panel.bar:SetHeight(8)
    panel.points = ES.Text(panel, 12, ES.GOLD); panel.points:SetPoint("TOP", back, "BOTTOM", 0, -8)

    panel.nodes = {}
    for slot, place in ipairs(SLOTS) do
        local b = CreateFrame("Button", nil, panel)
        b.bondSlot = slot
        b:SetSize(NODE, NODE); b:SetPoint("TOP", panel, "TOPLEFT", place[1] * W, place[2])
        b.icon = b:CreateTexture(nil, "ARTWORK"); b.icon:SetPoint("TOPLEFT", 1, -1); b.icon:SetPoint("BOTTOMRIGHT", -1, 1)
        b.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
        b.lines = ES.Border(b, ES.GOLD_DIM)
        b.name = ES.Text(b, 10, ES.TEXT); b.name:SetPoint("TOP", b, "BOTTOM", 0, -4)
        b.rank = ES.Text(b, 10, ES.MUTED); b.rank:SetPoint("TOP", b.name, "BOTTOM", 0, -2)
        b:SetScript("OnClick", function() PlaySound("igMainMenuOptionCheckBoxOn"); selected = slot; paint() end)
        panel.nodes[slot] = b
    end

    local box = CreateFrame("Frame", nil, panel)
    box:SetPoint("BOTTOMLEFT", 12, 34); box:SetPoint("BOTTOMRIGHT", -12, 34); box:SetHeight(98)
    ES.Solid(box, "BACKGROUND", { 0.06, 0.07, 0.10 }, 1):SetAllPoints(); ES.Border(box, ES.GOLD_DIM, 0.7)
    panel.nodeName = ES.Text(box, 13, ES.GOLD); panel.nodeName:SetPoint("TOPLEFT", 12, -10)
    panel.now = ES.Text(box, 11, ES.TEXT); panel.now:SetPoint("TOPLEFT", panel.nodeName, "BOTTOMLEFT", 0, -6)
    panel.after = ES.Text(box, 11, ES.MUTED); panel.after:SetPoint("TOPLEFT", panel.now, "BOTTOMLEFT", 0, -4)
    for _, text in ipairs({ panel.now, panel.after }) do text:SetWidth(W - 170); text:SetJustifyH("LEFT") end
    panel.learn = flatButton(box, 116, "Learn", function()
        local bond = row and bonds[row.spell]
        local node = bond and nodes[bond.tree] and nodes[bond.tree][selected]
        if node then send(("B\t%d\t%d\t%d"):format(row.spell, node.id, (bond.ranks[node.id] or 0) + 1)) end
    end)
    panel.learn:SetPoint("TOPRIGHT", -10, -10)
    panel.reset = flatButton(box, 116, "Reset", function()
        local bond = row and bonds[row.spell]
        if bond then
            StaticPopup_Show("ESTERIA_MOUNT_BOND_RESET", bond.price > 0 and GetCoinTextureString(bond.price) or "free")
        end
    end)
    panel.reset:SetPoint("BOTTOMRIGHT", -10, 10)
    panel.riding = ES.Text(panel, 11, ES.MUTED); panel.riding:SetPoint("BOTTOMLEFT", 16, 13)
end

paint = function()
    if not panel or not panel:IsShown() or not row then return end
    local bond = bonds[row.spell]
    local tree = bond and nodes[bond.tree] or {}
    panel.title:SetText(EsteriaMountBonds_Name(row.spell) or row.name)
    if not bond then
        panel.about:SetText(on == false and "Mount bonds are not available right now." or "Asking the realm...")
    else
        panel.about:SetText((bond.name ~= "" and (row.name .. DOT) or "") .. (trees[bond.tree] or "") .. " mount" .. DOT
            .. ("%d place%s visited"):format(bond.places, bond.places == 1 and "" or "s"))
    end
    for _, region in ipairs({ panel.level, panel.xp, panel.points, panel.rename, panel.learn, panel.reset }) do
        shown(region, bond ~= nil)
    end
    if not bond then
        panel.bar:SetWidth(1)
        for _, b in ipairs(panel.nodes) do b:Hide() end
        panel.nodeName:SetText(""); panel.now:SetText(""); panel.after:SetText("")
        return
    end

    local top = bond.level >= maxLevel
    panel.level:SetText("Bond level " .. bond.level)
    panel.xp:SetText(top and "Highest level" or ("%d / %d XP"):format(bond.xp - bond.from, bond.to - bond.from))
    local share = top and 1 or (bond.xp - bond.from) / math.max(1, bond.to - bond.from)
    panel.bar:SetWidth(math.max(1, panel.barWidth * math.min(1, share)))
    panel.points:SetText(bond.free > 0 and ("%d bond point%s to spend"):format(bond.free, bond.free == 1 and "" or "s")
        or top and "" or "Ride this mount to earn bond XP. A new zone gives extra.")
    panel.rename:Active(bond.level >= nameLevel)
    panel.rename.label:SetText(bond.level >= nameLevel and "Name" or "Name: " .. nameLevel)

    for slot, b in ipairs(panel.nodes) do
        local node = tree[slot]
        shown(b, node ~= nil)
        if node then
            local rank, why = bond.ranks[node.id] or 0, blocked(bond, node)
            b.icon:SetTexture(ICONS .. node.icon)
            b.icon:SetDesaturated(rank == 0 and why ~= nil)
            b.name:SetText(node.name); b.rank:SetText(("%d / %d"):format(rank, node.max))
            ES.Tint(b.lines, slot == selected and ES.TEXT or rank > 0 and ES.GOLD or not why and ES.GOOD or ES.GOLD_DIM, 1)
        end
    end
    local node = tree[selected]
    if node then
        local rank, why = bond.ranks[node.id] or 0, blocked(bond, node)
        panel.nodeName:SetText(node.name)
        panel.now:SetText(describe(node, math.max(1, rank)))
        panel.after:SetText(why and (why .. ".") or rank > 0 and node.perRank > 0 and ("Next: " .. describe(node, rank + 1))
            or ("Costs %d bond point%s."):format(node.cost, node.cost == 1 and "" or "s"))
        panel.learn:Active(why == nil)
    end
    panel.reset:Active(bond.spent > 0)
    if riding then
        local text = "Riding rank: " .. riding.name .. (riding.flight > 0 and (DOT .. "flying mounts fly at " .. riding.flight .. "%") or "")
        if riding.nextLevel > 0 then
            text = text .. DOT .. ("%s (%d%%) at Ascendant Riding %d"):format(riding.nextName, riding.nextFlight, riding.nextLevel)
        end
        panel.riding:SetText(text)
    end
end

-- Opens or closes the panel over the card grid.
function EsteriaMountBonds_Toggle(parent, grid, mount)
    load()
    if not panel then build(parent, grid) end
    if panel:IsShown() then panel:Hide() return end
    selected = 1
    panel:Show()
    EsteriaMountBonds_Focus(mount)
end

-- Called with the mount the page has in focus, or nil when it is not an owned mount.
function EsteriaMountBonds_Focus(mount)
    if not panel or not panel:IsShown() then return end
    if not mount then row = nil; panel:Hide() return end
    if row ~= mount then
        row = mount
        if not bonds[row.spell] then send("G\t" .. row.spell) end
    end
    paint()
end

StaticPopupDialogs["ESTERIA_MOUNT_BOND_NAME"] = {
    text = "Name your %s. Leave it empty to take the name away.", button1 = ACCEPT, button2 = CANCEL,
    hasEditBox = 1, maxLetters = 24,
    OnShow = function(self) self.editBox:SetText(row and EsteriaMountBonds_Name(row.spell) or ""); self.editBox:SetFocus() end,
    OnAccept = function(self) if row then send(("N\t%d\t%s"):format(row.spell, strtrim(self.editBox:GetText()))) end end,
    EditBoxOnEnterPressed = function(self)
        local dialog = self:GetParent()
        StaticPopupDialogs["ESTERIA_MOUNT_BOND_NAME"].OnAccept(dialog); dialog:Hide()
    end,
    EditBoxOnEscapePressed = function(self) self:GetParent():Hide() end,
    timeout = 0, whileDead = false, hideOnEscape = true,
}
StaticPopupDialogs["ESTERIA_MOUNT_BOND_RESET"] = {
    text = "Take back every bond point of this mount? Price: %s", button1 = ACCEPT, button2 = CANCEL,
    OnAccept = function() if row then send("R\t" .. row.spell) end end,
    timeout = 0, whileDead = false, hideOnEscape = true,
}

local events = CreateFrame("Frame")
events:RegisterEvent("CHAT_MSG_ADDON")
events:SetScript("OnEvent", function(_, _, prefix, message, _, sender)
    if prefix ~= IN or sender ~= UnitName("player") then return end
    local f = { strsplit("\t", message) }
    local kind = f[1]
    local function n(i) return tonumber(f[i]) or 0 end
    if kind == "H" then
        on = n(2) == VERSION and f[3] == "1"
        if on then maxLevel, nameLevel = n(4), n(5) end
    elseif kind == "T" then trees[n(2)] = f[3]
    elseif kind == "N" then
        local node = { id = n(2), slot = n(4), level = n(5), needs = n(6), max = n(7), cost = n(8), group = n(9),
            perRank = n(10), base = n(11), param = n(12), icon = f[13] or "", name = f[14] or "?", desc = "" }
        nodes[n(3)] = nodes[n(3)] or {}
        nodes[n(3)][node.slot] = node; byId[node.id] = node
    elseif kind == "D" then if byId[n(2)] then byId[n(2)].desc = f[3] or "" end
    elseif kind == "R" then
        riding = { level = n(2), name = f[3] or "", flight = n(4), nextLevel = n(5), nextName = f[6] or "", nextFlight = n(7) }
    elseif kind == "K" then
        local bond = bonds[n(2)] or { ranks = {} }
        bond.tree, bond.level, bond.xp, bond.from, bond.to = n(3), n(4), n(5), n(6), n(7)
        bond.free, bond.spent, bond.places, bond.price, bond.name = n(8), n(9), n(10), n(11), f[12] or ""
        bonds[n(2)] = bond
    elseif kind == "O" and bonds[n(2)] then
        local ranks = {}
        for id, rank in (f[3] or ""):gmatch("(%d+):(%d+)") do ranks[tonumber(id)] = tonumber(rank) end
        bonds[n(2)].ranks = ranks
    elseif kind == "F" then UIErrorsFrame:AddMessage(ERRORS[n(2)] or "That didn't work.", 1, 0.1, 0.1) end
    if kind ~= "N" and kind ~= "D" and kind ~= "T" then
        paint()
        if EsteriaCosmetics_BondChanged then EsteriaCosmetics_BondChanged() end
    end
end)
