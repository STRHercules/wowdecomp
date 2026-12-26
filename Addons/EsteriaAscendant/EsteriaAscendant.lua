-- Esteria Ascendant (/ascendant): endless levels and a specialization tree for every skill at its final cap.
-- The realm owns everything (EsteriaWoW modules/mod-esteria-ascendant): levels, points, trees and every purchase are
-- checked there; this window only draws them and sends requests. The messages are listed in AscendantMgr.cpp: addon
-- whispers to yourself, client -> realm "EASC", realm -> client "EASS".
local ES = EsteriaStyle
local OUT, IN, VERSION = "EASC", "EASS", 1
local W, H, MARGIN, HEADER, FOOTER, GUTTER = 1240, 700, 14, 64, 46, 12
local LIST_W, DETAIL_W = 236, 292
local MID_W = W - 2 * MARGIN - LIST_W - DETAIL_W - 2 * GUTTER
local BODY_H = H - HEADER - FOOTER
local ROW_H, NODE, ANSWER_TIME = 27, 46, 5
local ROWS = math.floor((BODY_H - 60) / ROW_H)
local ICONS = "Interface\\Icons\\"
local GLOW, STAR = "Interface\\Buttons\\UI-ActionButton-Border", "Interface\\Cooldown\\star4"
local ORANGE = { 0.88, 0.62, 0.36 }
local STAR_TEXT = "|TInterface\\COMMON\\ReputationStar:12:12:0:0:32:32:0:16:0:16|t"
-- Rank names (the same as in ascendant_milestone) and the color of the frame around the skill's icon, best first.
-- glow: how bright the light around it is; it moves from 250 on. crown: the turning star only level 1000 has.
local RANKS = {
    { level = 1000, name = "Ascendant", color = { 1, 0.55, 0.95 }, glow = 0.9, moves = true, crown = true },
    { level = 500, name = "Legend", color = { 1, 0.62, 0.2 }, glow = 0.8, moves = true },
    { level = 250, name = "Grandmaster", color = { 1, 0.9, 0.5 }, glow = 0.6, moves = true },
    { level = 100, name = "Master", color = { 0.95, 0.78, 0.3 }, glow = 0.35 },
    { level = 50, name = "Expert", color = { 0.78, 0.8, 0.85 }, glow = 0 },
    { level = 25, name = "Adept", color = { 0.72, 0.45, 0.24 }, glow = 0 },
}
local CACHE_AFTER, CACHE_EVERY, CACHE = 100, 25, "Ascendant Cache"     -- Ascendant::Rewards
local VISUALS_LEVEL = 500

local KINDS = {
    [0] = { "WEAPONS", "Works against creatures. Off in battlegrounds, arenas and duels, and while you are flagged for PvP. All trees together lower the damage you take by at most 4%." },
    [1] = { "GATHERING", "Off in battlegrounds, arenas and duels. Extra items have a daily limit and never roll again. Movement speed also stops while you are flagged for PvP." },
    [2] = { "CRAFTING", "Off in battlegrounds, arenas and duels. Extra items have a daily limit and never roll again." },
    [3] = { "TRAVEL", "Off in battlegrounds, arenas and duels. Your flying mounts fly at 310% from level 10, 380% from level 50 and 420% from level 100." },
}
local SOURCES = {
    [0] = "Kill creatures that give experience. The XP is split by the damage each of your weapons did.",
    [1] = "Gather anything close to your skill. Harder nodes and waters give more.",
    [2] = "Craft. Harder recipes give more, and repeating one recipe gives less each time until tomorrow.",
    [3] = "Ride a mount you own. Standing still, circling one spot and flight paths give nothing.",
}
local STAVES, SHIELD, LOCKPICKING = 136, 433, 633     -- skill ids that earn XP in their own way; Shield opens by character level
SOURCES[STAVES] = "Kill creatures that give experience. Damage from your spells counts half while you hold a staff."
SOURCES[LOCKPICKING] = "Pick locks that need 300 or more. Chests and doors give more than lockboxes, and each pays once until it locks again."
SOURCES[SHIELD] = "Block creatures' attacks before they die. Three blocks on a creature pay in full."
-- slot -> column (share of the width), row; the same nine places in every tree
local SLOTS = {
    { 0.50, 1, "Signature" }, { 0.18, 1, "Fundamental" }, { 0.82, 1, "Fundamental" },
    { 0.30, 2, "Technique" }, { 0.70, 2, "Utility" },
    { 0.30, 3, "Specialization" }, { 0.70, 3, "Specialization" },
    { 0.30, 4, "Capstone" }, { 0.70, 4, "Capstone" },
}
local ROW_Y = { -152, -248, -344, -440 }
local ERRORS = {   -- Ascendant::Result
    [1] = "Ascendant Skills are not available right now.",
    [2] = "That specialization no longer exists.",
    [3] = "That skill has not reached its final cap.",
    [4] = "That rank is already learned.",
    [5] = "That is already at its highest rank.",
    [6] = "Your Ascendant level is too low.",
    [7] = "Fill the specialization it builds on first.",
    [8] = "You already have the other capstone.",
    [9] = "Not enough Expertise Points.",
    [10] = "Not while dead, in combat, or in a battleground, arena or duel.",
    [11] = "That tree has nothing to reset.",
    [12] = "You don't have enough gold.",
    [13] = "Too many requests. Try again in a moment.",
}

local settings = {}            -- on (nil until the realm answers), cap, over, catchup
local skills = {}              -- id -> definition and progress
local milestones, nodes = {}, {}   -- nodes: skill id -> slot -> node
local ranks = {}               -- node id -> rank
local byId = {}                -- node id -> node
local selected, selectedSlot = nil, 1
local onlyReady, offset = false, 0
local asked, waiting = nil, nil    -- when the window's data, or a purchase, was requested
local held = {}                -- level-ups that happened in combat
local frame, list, mid, detail, footer, toast, banner
local refresh, handle

-- helpers ------------------------------------------------------------------------------------------------------------
local function send(body) SendAddonMessage(OUT, body, "WHISPER", UnitName("player")) end
local function shown(region, on) if on then region:Show() else region:Hide() end end
local function commas(n)
    local s = ("%.0f"):format(n or 0):reverse():gsub("(%d%d%d)", "%1,"):reverse()
    return (s:gsub("^,", ""))
end
local function plain(n) return (("%.2f"):format(n):gsub("%.?0+$", "")) end
local function plural(n, word) return ("%d %s%s"):format(n, word, n == 1 and "" or "s") end
local function rankOf(id) return ranks[id] or 0 end
local function title(level)     -- the row of RANKS a level has reached, or nil
    for _, r in ipairs(RANKS) do if level >= r.level then return r end end
end
local function stars(level) return math.max(0, math.floor((level - CACHE_AFTER) / CACHE_EVERY)) end
local function levelText(level)
    local r, n = title(level), stars(level)
    return level .. (r and ("  ·  " .. r.name) or "") .. (n > 0 and ("  " .. STAR_TEXT .. " " .. n) or "")
end

-- A skill's icon in the frame its level has earned
local function emblem(parent, size)
    local e = CreateFrame("Frame", nil, parent); e:SetSize(size, size)
    e.glow = e:CreateTexture(nil, "BACKGROUND"); e.glow:SetTexture(GLOW); e.glow:SetBlendMode("ADD")
    e.glow:SetPoint("CENTER"); e.glow:SetSize(size * 1.9, size * 1.9)
    e.edge = ES.Solid(e, "BORDER", ES.GOLD_DIM, 1); e.edge:SetAllPoints()
    e.icon = e:CreateTexture(nil, "ARTWORK"); e.icon:SetPoint("TOPLEFT", 2, -2); e.icon:SetPoint("BOTTOMRIGHT", -2, 2)
    e.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    e.crown = e:CreateTexture(nil, "OVERLAY"); e.crown:SetTexture(STAR); e.crown:SetBlendMode("ADD")
    e.crown:SetPoint("CENTER"); e.crown:SetSize(size * 2.2, size * 2.2); e.crown:SetAlpha(0.35)
    e.Paint = function(self, icon, level)
        local r = title(level)
        local color = r and r.color or ES.GOLD_DIM
        self.icon:SetTexture(ICONS .. icon)
        self.edge:SetVertexColor(color[1], color[2], color[3])
        self.glow:SetVertexColor(color[1], color[2], color[3]); self.glow:SetAlpha(r and r.glow or 0)
        self.crown:SetVertexColor(color[1], color[2], color[3]); shown(self.crown, r and r.crown or false)
        self.moves = r and r.moves and r.glow
    end
    e:SetScript("OnUpdate", function(self)
        if self.moves and not ES.reduceMotion then
            self.glow:SetAlpha(self.moves * (0.7 + 0.3 * math.sin(GetTime() * 2)))
        end
    end)
    return e
end

local function busy()
    if UnitIsDeadOrGhost and UnitIsDeadOrGhost("player") then return "You are dead: view only." end
    if InCombatLockdown and InCombatLockdown() then return "In combat: view only." end
end

local function describe(node, rank)
    local amount = plain(node.base + node.perRank * rank)
    return (node.desc:gsub("{(%a)}", { a = amount, p = plain(node.param) }))
end

-- Mirrors Ascendant::CanBuy so the window can say why; the realm still decides. Returns can-learn, { met, text } lines,
-- and the other capstone when that one is taken.
local function requirements(node)
    local s, lines, ok, rival = skills[node.skill], {}, true, nil
    local function need(met, text) lines[#lines + 1] = { met, text }; ok = ok and met end
    if not s.active then need(false, ("%s %d / %d"):format(s.name, s.value, s.cap)) end
    need(s.level >= node.level, "Ascendant level " .. node.level)
    if node.req ~= 0 and byId[node.req] then
        local parent = byId[node.req]
        need(rankOf(parent.id) >= parent.max, ("%s %d / %d"):format(parent.name, rankOf(parent.id), parent.max))
    end
    if node.group ~= 0 then
        for _, other in pairs(nodes[node.skill]) do
            if other.id ~= node.id and other.group == node.group and rankOf(other.id) > 0 then rival = other end
        end
        need(not rival, rival and ("You chose " .. rival.name) or "Only one capstone per skill")
    end
    local rank = rankOf(node.id)
    if rank < node.max then
        need(s.points >= node.cost, ("%s (you have %d)"):format(plural(node.cost, "Expertise Point"), s.points))
    end
    return ok and rank < node.max, lines, rival
end

-- The cheapest thing the skill's free points could buy; without its tree yet, any free point counts.
local function ready(s)
    if not s.active or s.points <= 0 then return false end
    if not nodes[s.id] then return true end
    for _, node in pairs(nodes[s.id]) do if requirements(node) then return true end end
    return false
end

local function button(parent, width, height, text, primary)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(width, height)
    b.bg = ES.Solid(b, "BACKGROUND", primary and { 0.36, 0.25, 0.06 } or ES.INK, 0.95); b.bg:SetAllPoints()
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0); b.glow:SetAllPoints()
    b.lines = ES.Border(b, primary and ES.GOLD or ES.GOLD_DIM)
    b.label = ES.Text(b, primary and 13 or 11, primary and { 1, 0.92, 0.7 } or ES.TEXT)
    b.label:SetPoint("CENTER", 0, 1); b.label:SetText(text)
    b:SetScript("OnEnter", function(self) if self:IsEnabled() == 1 then self.glow:SetAlpha(0.12) end end)
    b:SetScript("OnLeave", function(self) self.glow:SetAlpha(0) end)
    b.Active = function(self, on)
        if on then self:Enable() else self:Disable(); self.glow:SetAlpha(0) end
        self.label:SetAlpha(on and 1 or 0.4)
    end
    return b
end

local function panel(width)
    local p = CreateFrame("Frame", nil, frame)
    p:SetSize(width, BODY_H)
    ES.Solid(p, "BACKGROUND", { 0.045, 0.05, 0.068 }, 1):SetAllPoints()
    ES.Border(p, ES.GOLD_DIM, 0.6)
    return p
end

local function bar(parent, width, height)
    local bg = ES.Solid(parent, "BORDER", { 0, 0, 0 }, 0.7); bg:SetSize(width, height)
    local fill = ES.Solid(parent, "ARTWORK", ES.GOLD, 1); fill:SetPoint("TOPLEFT", bg, "TOPLEFT"); fill:SetHeight(height)
    fill.Set = function(self, share) self:SetWidth(math.max(1, width * math.max(0, math.min(1, share)))) end
    return bg, fill
end

local function tip(owner, title, text)
    GameTooltip:SetOwner(owner, "ANCHOR_RIGHT")
    GameTooltip:SetText(title, ES.GOLD[1], ES.GOLD[2], ES.GOLD[3])
    if text and text ~= "" then GameTooltip:AddLine(text, 1, 1, 1, true) end
    GameTooltip:Show()
end

local function load()
    asked = GetTime()
    send("HI\t" .. VERSION)
end

local function select(id)
    selected, selectedSlot = id, 1
    if id and settings.on then send("T\t" .. id) end
    refresh()
end

local function learn(node)
    if waiting or busy() or not requirements(node) then return end
    local rank = rankOf(node.id) + 1
    if node.group ~= 0 then
        local popup = StaticPopup_Show("ESTERIA_ASCENDANT_CAPSTONE", node.name, plural(node.cost, "Expertise Point"))
        if popup then popup.data = { node.id, rank } end
        return
    end
    waiting = GetTime()
    send(("B\t%d\t%d"):format(node.id, rank))
    refresh()
end

-- left: the skills ---------------------------------------------------------------------------------------------------
local function listRows()
    local query, order, rows, kind = list.search:GetText() or "", {}, {}, nil
    for _, s in pairs(skills) do
        if s.name and (not onlyReady or ready(s)) and s.name:lower():find(query:lower(), 1, true) then order[#order + 1] = s end
    end
    table.sort(order, function(a, b) if a.kind ~= b.kind then return a.kind < b.kind end return a.sort < b.sort end)
    for _, s in ipairs(order) do
        if s.kind ~= kind then kind = s.kind; rows[#rows + 1] = { head = KINDS[kind][1] } end
        rows[#rows + 1] = s
    end
    return rows
end

local function buildList()
    list = panel(LIST_W)
    list:SetPoint("TOPLEFT", MARGIN, -HEADER)
    list.all = button(list, 50, 22, "All"); list.all:SetPoint("TOPLEFT", 8, -10)
    list.ready = button(list, 58, 22, "Ready"); list.ready:SetPoint("LEFT", list.all, "RIGHT", 4, 0)
    list.all:SetScript("OnClick", function() onlyReady, offset = false, 0; refresh() end)
    list.ready:SetScript("OnClick", function() onlyReady, offset = true, 0; refresh() end)
    local box = CreateFrame("EditBox", nil, list)
    box:SetSize(LIST_W - 132, 22); box:SetPoint("TOPRIGHT", -8, -10)
    box:SetAutoFocus(false); box:SetFont(ES.FONT, 11); box:SetTextColor(unpack(ES.TEXT)); box:SetTextInsets(6, 6, 0, 0)
    box:SetMaxLetters(24); box:SetText("")
    ES.Solid(box, "BACKGROUND", ES.INK, 1):SetAllPoints(); ES.Border(box, ES.GOLD_DIM, 0.8)
    box.hint = ES.Text(box, 10, ES.MUTED); box.hint:SetPoint("LEFT", 6, 0); box.hint:SetText("Search")
    box:SetScript("OnTextChanged", function(self) offset = 0; shown(self.hint, (self:GetText() or "") == ""); refresh() end)
    box:SetScript("OnEscapePressed", function(self) self:SetText(""); self:ClearFocus() end)
    box:SetScript("OnEnterPressed", box.ClearFocus)
    list.search = box
    list.empty = ES.Text(list, 11, ES.MUTED); list.empty:SetPoint("TOP", 0, -70); list.empty:SetWidth(LIST_W - 30)
    list.more = ES.Text(list, 10, ES.MUTED); list.more:SetPoint("BOTTOM", 0, 5)
    list:EnableMouseWheel(true)
    list:SetScript("OnMouseWheel", function(_, delta) offset = math.max(0, offset - delta * 3); refresh() end)

    list.rows = {}
    for i = 1, ROWS do
        local r = CreateFrame("Button", nil, list)
        r:SetSize(LIST_W - 12, ROW_H - 2); r:SetPoint("TOPLEFT", 6, -40 - (i - 1) * ROW_H)
        r.wash = ES.Solid(r, "BACKGROUND", ES.GOLD, 0); r.wash:SetAllPoints()
        r.mark = ES.Solid(r, "ARTWORK", ES.GOLD, 1); r.mark:SetSize(3, ROW_H - 2); r.mark:SetPoint("LEFT")
        r.edge = ES.Solid(r, "BORDER", ES.GOLD_DIM, 1); r.edge:SetSize(22, 22); r.edge:SetPoint("LEFT", 7, 0)
        r.icon = r:CreateTexture(nil, "ARTWORK"); r.icon:SetSize(18, 18); r.icon:SetPoint("LEFT", 9, 0)
        r.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
        r.name = ES.Text(r, 12, ES.TEXT); r.name:SetPoint("LEFT", 34, 0)
        r.head = ES.Text(r, 10, ES.GOLD_DIM); r.head:SetPoint("BOTTOMLEFT", 6, 4)
        r.value = ES.Text(r, 11, ES.MUTED); r.value:SetPoint("RIGHT", -8, 0)
        r:SetScript("OnClick", function(self) if self.skill then PlaySound("igMainMenuOptionCheckBoxOn"); select(self.skill) end end)
        r:SetScript("OnEnter", function(self) if self.skill then self.wash:SetAlpha(0.1) end end)
        r:SetScript("OnLeave", function(self) self.wash:SetAlpha(self.skill == selected and 0.07 or 0) end)
        list.rows[i] = r
    end
end

local function paintList()
    ES.Tint(list.all.lines, onlyReady and ES.GOLD_DIM or ES.GOLD, 1)
    ES.Tint(list.ready.lines, onlyReady and ES.GOLD or ES.GOLD_DIM, 1)
    local rows = listRows()
    offset = math.max(0, math.min(offset, #rows - ROWS))
    list.empty:SetText(#rows == 0 and (onlyReady and "Nothing to spend points on right now." or "No skills match.") or "")
    local below = #rows - ROWS - offset
    list.more:SetText(below > 0 and ("Scroll for %d more"):format(below) or offset > 0 and "Scroll up for more" or "")
    for i, r in ipairs(list.rows) do
        local s = rows[i + offset]
        shown(r, s ~= nil)
        if s then
            r.skill = s.id
            r.head:SetText(s.head or "")
            for _, region in ipairs({ r.icon, r.name, r.value }) do shown(region, s.id ~= nil) end
            shown(r.mark, s.id ~= nil and s.id == selected)
            local frameRank = s.id and title(s.level)
            shown(r.edge, frameRank and true or false)
            if frameRank then r.edge:SetVertexColor(unpack(frameRank.color)) end
            r.wash:SetAlpha(s.id and s.id == selected and 0.07 or 0)
            if s.id then
                r.icon:SetTexture(ICONS .. s.icon); r.icon:SetDesaturated(not s.active); r.icon:SetAlpha(s.active and 1 or 0.5)
                r.name:SetText(s.name); r.name:SetTextColor(unpack(s.active and ES.TEXT or ES.MUTED))
                r.value:SetText(s.active and ((ready(s) and "|cff8cd97f*|r " or "") .. s.level) or (s.value .. "/" .. s.cap))
            end
        end
    end
end

-- middle: level, tree, milestones ------------------------------------------------------------------------------------
local function nodeButton(slot)
    local place = SLOTS[slot]
    local b = CreateFrame("Button", nil, mid)
    b:SetSize(NODE, NODE); b:SetPoint("CENTER", mid, "TOPLEFT", MID_W * place[1], ROW_Y[place[2]])
    b.slot = slot
    b.glow = b:CreateTexture(nil, "BACKGROUND"); b.glow:SetTexture(GLOW); b.glow:SetBlendMode("ADD")
    b.glow:SetPoint("CENTER"); b.glow:SetSize(NODE * 1.9, NODE * 1.9); b.glow:SetAlpha(0)
    ES.Solid(b, "BORDER", ES.INK, 1):SetAllPoints()
    b.icon = b:CreateTexture(nil, "ARTWORK"); b.icon:SetPoint("TOPLEFT", 2, -2); b.icon:SetPoint("BOTTOMRIGHT", -2, 2)
    b.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    b.lines = ES.Border(b, ES.GOLD_DIM)
    b.name = ES.Text(b, 11, ES.TEXT); b.name:SetPoint("TOP", b, "BOTTOM", 0, -4); b.name:SetWidth(190)
    b.state = ES.Text(b, 10, ES.MUTED); b.state:SetPoint("TOP", b.name, "BOTTOM", 0, -2); b.state:SetWidth(190)
    b:SetScript("OnClick", function(self)
        PlaySound("igMainMenuOptionCheckBoxOn"); selectedSlot = self.slot; refresh()
    end)
    b:SetScript("OnEnter", function(self)
        local n = self.node
        if n then tip(self, n.name, SLOTS[n.slot][3] .. "\n" .. describe(n, math.max(1, rankOf(n.id)))) end
    end)
    b:SetScript("OnLeave", function() GameTooltip:Hide() end)
    return b
end

local function buildMid()
    mid = panel(MID_W)
    mid:SetPoint("TOPLEFT", list, "TOPRIGHT", GUTTER, 0)
    mid.content = CreateFrame("Frame", nil, mid); mid.content:SetAllPoints()
    local c = mid.content
    mid.emblem = emblem(c, 30); mid.emblem:SetPoint("TOPLEFT", 18, -9)
    mid.name = ES.Text(c, 20, ES.GOLD); mid.name:SetPoint("TOPLEFT", 60, -14)
    mid.level = ES.Text(c, 14, ES.TEXT); mid.level:SetPoint("LEFT", mid.name, "RIGHT", 14, -1)
    mid.points = ES.Text(c, 13, ES.GOOD); mid.points:SetPoint("TOPRIGHT", -18, -18)
    mid.barBg, mid.fill = bar(c, MID_W - 36, 9); mid.barBg:SetPoint("TOPLEFT", 18, -46)
    mid.xp = ES.Text(c, 10, ES.MUTED); mid.xp:SetPoint("TOPLEFT", mid.barBg, "BOTTOMLEFT", 0, -6)
    mid.today = ES.Text(c, 10, ES.MUTED); mid.today:SetPoint("TOPRIGHT", mid.barBg, "BOTTOMRIGHT", 0, -6)
    mid.gain = ES.Text(c, 12, ES.GOOD); mid.gain:Hide()

    mid.links = {}
    for i, share in ipairs({ 0.30, 0.70 }) do
        local link = ES.Solid(mid, "BORDER", ES.GOLD_DIM, 0.4)
        link:SetSize(2, ROW_Y[3] - ROW_Y[4] - NODE - 34)
        link:SetPoint("BOTTOM", mid, "TOPLEFT", MID_W * share, ROW_Y[4] + NODE / 2)
        mid.links[i] = link
    end
    mid.either = ES.Text(mid, 11, ES.MUTED); mid.either:SetPoint("CENTER", mid, "TOPLEFT", MID_W / 2, ROW_Y[4])
    mid.either:SetText("one or the other")
    mid.nodes = {}
    for slot = 1, #SLOTS do mid.nodes[slot] = nodeButton(slot) end

    mid.steps = {}
    mid.next = ES.Text(c, 11, ES.TEXT); mid.next:SetPoint("BOTTOM", 0, 10)

    -- shown instead of all that while there is nothing to draw
    mid.note = ES.Text(mid, 14, ES.MUTED); mid.note:SetPoint("CENTER", 0, 30); mid.note:SetWidth(MID_W - 120)
    mid.retry = button(mid, 120, 28, "Try again", true); mid.retry:SetPoint("TOP", mid.note, "BOTTOM", 0, -16)
    mid.retry:SetScript("OnClick", function() load(); refresh() end)
end

local function paintSteps(s)
    local upcoming
    local width = (MID_W - 40) / math.max(1, #milestones)
    for i, m in ipairs(milestones) do
        local step = mid.steps[i]
        if not step then
            step = CreateFrame("Frame", nil, mid.content)
            step:SetSize(width, 24); step:SetPoint("BOTTOMLEFT", 20 + (i - 1) * width, 30)
            step.line = ES.Solid(step, "ARTWORK", ES.GOLD, 1)
            step.line:SetPoint("BOTTOMLEFT", 1, 0); step.line:SetPoint("BOTTOMRIGHT", -1, 0); step.line:SetHeight(3)
            step.text = ES.Text(step, 10, ES.MUTED); step.text:SetPoint("BOTTOM", 0, 7)
            step:EnableMouse(true)
            step:SetScript("OnEnter", function(self)
                local m = self.milestone
                local lines = {}
                if m.points > 0 then lines[1] = plural(m.points, "Expertise Point") end
                if m.text ~= "" then lines[#lines + 1] = m.text end
                if m.reward ~= "" then lines[#lines + 1] = m.reward end
                tip(self, "Ascendant " .. m.level, table.concat(lines, "\n"))
            end)
            step:SetScript("OnLeave", function() GameTooltip:Hide() end)
            mid.steps[i] = step
        end
        step.milestone = m
        local reached = s.active and s.level >= m.level
        if not reached and not upcoming then upcoming = m end
        step.text:SetText(m == upcoming and ("(" .. m.level .. ")") or m.level)
        step.text:SetTextColor(unpack(reached and ES.GOLD or m == upcoming and ES.TEXT or ES.MUTED))
        step.line:SetAlpha(reached and 1 or 0.18)
    end
    if s.active and s.level >= CACHE_AFTER then        -- past the points, a cache comes before most milestones
        local cache = CACHE_AFTER + (stars(s.level) + 1) * CACHE_EVERY
        if not upcoming or cache < upcoming.level then
            mid.next:SetText(("Next: level %d  ·  %s and a star"):format(cache, CACHE))
            return
        end
    end
    if not upcoming then mid.next:SetText("") return end
    mid.next:SetText(("Next: level %d%s%s%s"):format(upcoming.level,
        upcoming.points > 0 and (", " .. plural(upcoming.points, "point")) or "", upcoming.text ~= "" and ("  ·  " .. upcoming.text) or "",
        upcoming.reward ~= "" and ("  ·  " .. upcoming.reward) or ""))
end

local function paintMid()
    local s = skills[selected or 0]
    local late = asked and GetTime() - asked > ANSWER_TIME
    local note, retry
    if settings.on == nil then note, retry = late and "The realm did not answer." or "Loading...", late
    elseif not settings.on then note = "Ascendant Skills are not available on this realm right now."
    elseif not s or not s.name then note = "Select a skill." end
    mid.note:SetText(note or ""); shown(mid.retry, note and retry or false)
    shown(mid.content, note == nil); shown(mid.either, note == nil)
    for _, l in ipairs(mid.links) do shown(l, note == nil) end
    for _, b in ipairs(mid.nodes) do
        b.node = not note and nodes[selected] and nodes[selected][b.slot] or nil
        shown(b, b.node ~= nil)
    end
    if note then return end

    mid.name:SetText(s.name:upper()); mid.emblem:Paint(s.icon, s.level)
    local span = math.max(1, s.nextXp - s.fromXp)
    if s.active then
        mid.level:SetText("Ascendant " .. levelText(s.level))
        mid.points:SetText(plural(s.points, "Expertise Point") .. " available")
        mid.points:SetTextColor(unpack(s.points > 0 and ES.GOOD or ES.MUTED))
        mid.fill:Set((s.xp - s.fromXp) / span); mid.fill:SetVertexColor(unpack(ES.GOLD))
        mid.xp:SetText(("%s / %s XP to level %d"):format(commas(s.xp - s.fromXp), commas(span), s.level + 1))
        local parts = {}
        if s.best > s.level then parts[1] = ("Catch-up x%s to level %d"):format(plain(settings.catchup), s.best) end
        if settings.cap > 0 then
            parts[#parts + 1] = ("Today %s / %s"):format(commas(s.today), commas(settings.cap))
                .. (s.today >= settings.cap and (" (now %d%% XP)"):format(settings.over) or "")
        end
        mid.today:SetText(table.concat(parts, "   "))
        mid.today:SetTextColor(unpack(settings.cap > 0 and s.today >= settings.cap and ORANGE or ES.MUTED))
    else
        mid.level:SetText("Locked")
        mid.points:SetText("")
        mid.fill:Set(s.value / s.cap); mid.fill:SetVertexColor(unpack(ES.MUTED))
        mid.xp:SetText(s.id == SHIELD and ("Opens at character level %d for classes that can use shields."):format(s.cap)
            or ("%s %d / %d. Your Ascendant path opens at %d."):format(s.name, s.value, s.cap, s.cap))
        mid.today:SetText("")
    end

    for _, b in ipairs(mid.nodes) do
        local n = b.node
        if n then
            local rank = rankOf(n.id)
            local can, _, rival = requirements(n)
            local full = rank >= n.max
            b.can, b.chosen = can and not busy(), n.slot == selectedSlot
            b.icon:SetTexture(ICONS .. n.icon); b.icon:SetDesaturated(rank == 0 and not can)
            b.icon:SetAlpha((rank > 0 or can) and 1 or 0.45)
            ES.Tint(b.lines, b.chosen and { 1, 1, 1 } or rank > 0 and ES.GOLD or can and ES.GOOD or ES.GOLD_DIM, 1)
            b.glow:SetVertexColor(unpack(can and ES.GOOD or ES.GOLD))
            b.glow:SetAlpha(can and 0.5 or full and 0.35 or 0)
            b.name:SetText(n.name); b.name:SetTextColor(unpack((rank > 0 or can) and ES.TEXT or ES.MUTED))
            local text, color = ("%d / %d"):format(rank, n.max), rank > 0 and ES.GOLD or ES.MUTED
            if full then text, color = "Full", ES.GOOD
            elseif rival then text = "Excluded"
            elseif can then text, color = text .. "  ·  Ready", ES.GOOD
            elseif rank == 0 and s.level < n.level then text = "Level " .. n.level end
            b.state:SetText(text); b.state:SetTextColor(unpack(color))
        end
    end
    for i, l in ipairs(mid.links) do
        local spec = nodes[selected] and nodes[selected][5 + i]
        local lit = spec and rankOf(spec.id) >= spec.max
        l:SetVertexColor(unpack(lit and ES.GOLD or ES.GOLD_DIM)); l:SetAlpha(lit and 0.9 or 0.4)
    end
    paintSteps(s)
end

-- right: the selected specialization ---------------------------------------------------------------------------------
local function buildDetail()
    detail = panel(DETAIL_W)
    detail:SetPoint("TOPRIGHT", -MARGIN, -HEADER)
    local box = CreateFrame("Frame", nil, detail); box:SetSize(52, 52); box:SetPoint("TOPLEFT", 18, -18)
    detail.icon = box:CreateTexture(nil, "ARTWORK"); detail.icon:SetPoint("TOPLEFT", 2, -2); detail.icon:SetPoint("BOTTOMRIGHT", -2, 2)
    detail.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    ES.Border(box, ES.GOLD)
    detail.box = box
    local function text(size, color, anchor, gap)
        local t = ES.Text(detail, size, color)
        t:SetWidth(DETAIL_W - 36); t:SetJustifyH("LEFT")
        if anchor then t:SetPoint("TOPLEFT", anchor, "BOTTOMLEFT", 0, -gap) end
        return t
    end
    detail.name = text(16, ES.GOLD); detail.name:SetWidth(DETAIL_W - 100); detail.name:SetPoint("TOPLEFT", 82, -20)
    detail.kind = text(10, ES.MUTED, detail.name, 5); detail.kind:SetWidth(DETAIL_W - 100)
    detail.now = text(12, ES.TEXT); detail.now:SetPoint("TOPLEFT", 18, -92)
    detail.after = text(12, ES.MUTED, detail.now, 12)
    detail.reqs = text(12, ES.TEXT, detail.after, 18)
    detail.where = text(10, ES.MUTED, detail.reqs, 18)
    for _, t in ipairs({ detail.now, detail.after, detail.reqs, detail.where }) do t:SetSpacing(3) end
    detail.learn = button(detail, DETAIL_W - 36, 34, "Learn", true); detail.learn:SetPoint("BOTTOM", 0, 18)
    detail.learn:SetScript("OnClick", function() if detail.node then learn(detail.node) end end)
    detail.hint = ES.Text(detail, 11, ES.BAD); detail.hint:SetPoint("BOTTOM", detail.learn, "TOP", 0, 9)
    detail.hint:SetWidth(DETAIL_W - 36)
end

local function paintDetail()
    local n = settings.on and nodes[selected or 0] and nodes[selected][selectedSlot]
    detail.node = n
    for _, region in ipairs({ detail.box, detail.name, detail.kind, detail.now, detail.after, detail.reqs, detail.where,
                              detail.learn }) do shown(region, n and true or false) end
    if not n then detail.hint:SetText("") return end
    local rank = rankOf(n.id)
    local can, lines = requirements(n)
    detail.icon:SetTexture(ICONS .. n.icon)
    detail.name:SetText(n.name)
    detail.kind:SetText(("%s  ·  Rank %d / %d"):format(SLOTS[n.slot][3], rank, n.max))
    local full = rank >= n.max
    detail.now:SetText(rank > 0 and ("|cffe8c46bNow|r  " .. describe(n, rank)) or "|cffe8c46bNow|r  Not learned")
    detail.after:SetText(full and "" or ("|cffe8c46b" .. (rank > 0 and "Next" or "Rank 1") .. "|r  " .. describe(n, rank + 1)))
    local out = {}
    for i, l in ipairs(lines) do
        out[i] = (l[1] and "|cff8cd97fMet|r  " or "|cfff26b5cMissing|r  ") .. l[2]
    end
    detail.reqs:SetText(full and "|cff8cd97fFully learned|r" or table.concat(out, "\n"))
    detail.where:SetText(KINDS[skills[selected].kind][2])
    local stop = busy()
    detail.learn.label:SetText(full and "Fully learned" or waiting and "Learning..."
        or ("Learn%s  ·  %s"):format(n.max > 1 and (" rank " .. rank + 1) or "", plural(n.cost, "point")))
    detail.learn:Active(can and not stop and not waiting)
    if not (detail.hintUntil and GetTime() < detail.hintUntil) then detail.hint:SetText(stop or "") end
end

local function complain(text)
    if frame and frame:IsShown() then
        detail.hint:SetText(text); detail.hintUntil = GetTime() + 4
    end
    if UIErrorsFrame then UIErrorsFrame:AddMessage(text, 1, 0.1, 0.1) end
end

-- level-ups ----------------------------------------------------------------------------------------------------------
local function buildToast()
    toast = CreateFrame("Button", "EsteriaAscendantToast", UIParent)
    toast:SetSize(340, 60); toast:SetPoint("TOP", 0, -150); toast:SetFrameStrata("HIGH")
    ES.Solid(toast, "BACKGROUND", ES.INK, 0.95):SetAllPoints(); ES.Border(toast, ES.GOLD)
    toast.emblem = emblem(toast, 40); toast.emblem:SetPoint("LEFT", 10, 0)
    toast.title = ES.Text(toast, 15, ES.GOLD); toast.title:SetPoint("TOPLEFT", 60, -12)
    toast.sub = ES.Text(toast, 10, ES.TEXT); toast.sub:SetPoint("TOPLEFT", toast.title, "BOTTOMLEFT", 0, -5)
    toast:SetScript("OnClick", function(self) self:Hide(); EsteriaAscendant_Open(self.skill) end)
    toast:Hide()
end

-- Its own timer: with reduced motion a tween would end, and hide the message, at once.
local function fade(region, seconds)
    local from = GetTime()
    region:SetAlpha(ES.reduceMotion and 1 or 0); region:Show()
    region:SetScript("OnUpdate", function(self)
        local t = GetTime() - from
        if t >= seconds then self:Hide()
        elseif not ES.reduceMotion then self:SetAlpha(math.min(1, t / 0.25, (seconds - t) / 0.5)) end
    end)
end

local function celebrate(up)
    local s = skills[up.skill]
    if not s or not s.name then return end
    local title = ("%s: Ascendant %d"):format(s.name, up.level)
    local sub = up.points > 0 and ("+" .. plural(up.points, "Expertise Point")) or "Your mastery grows."
    if up.text ~= "" then sub = up.text .. "  ·  " .. sub end
    if up.text ~= "" then PlaySoundFile("Sound\\Interface\\LevelUp.wav") else PlaySound("igQuestListComplete") end
    if up.text ~= "" and frame and frame:IsShown() then
        banner.title:SetText(title); banner.sub:SetText(sub)
        fade(banner, 3.5)
        return
    end
    if not toast then buildToast() end
    toast.skill = up.skill
    toast.emblem:Paint(s.icon, up.level); toast.title:SetText(title); toast.sub:SetText(sub)
    fade(toast, 5)
end

-- One message per skill: the last level, with the points of all of them.
local function levelUp(up)
    if not (InCombatLockdown and InCombatLockdown()) then celebrate(up) return end
    local earlier = held[up.skill]
    if earlier then
        up.points = up.points + earlier.points
        if up.text == "" then up.text = earlier.text end
    end
    held[up.skill] = up
end

local function gained(skill, amount)
    if skill ~= selected or not frame or not frame:IsShown() or ES.reduceMotion then return end
    mid.gain:SetText("+" .. commas(amount) .. " XP"); mid.gain:Show()
    ES.Tween(mid.gain, 1.4, 0, function(p)
        mid.gain:ClearAllPoints(); mid.gain:SetPoint("BOTTOM", mid.barBg, "TOP", 0, 2 + 14 * p)
        mid.gain:SetAlpha(1 - p * p)
        if p >= 1 then mid.gain:Hide() end
    end)
end

local function learned(id)
    local n = byId[id]
    if not n or n.skill ~= selected or not frame or not frame:IsShown() or ES.reduceMotion then return end
    local b = mid.nodes[n.slot]
    b.star = b.star or b:CreateTexture(nil, "OVERLAY")
    b.star:SetTexture(STAR); b.star:SetBlendMode("ADD"); b.star:SetPoint("CENTER"); b.star:SetVertexColor(unpack(ES.GOLD))
    b.star:Show()
    ES.Tween(b.star, 0.6, 0, function(p)
        b.star:SetSize(36 + 130 * p, 36 + 130 * p); b.star:SetAlpha(1 - p)
        if p >= 1 then b.star:Hide() end
    end)
end

-- window -------------------------------------------------------------------------------------------------------------
local function build()
    frame = CreateFrame("Frame", "EsteriaAscendantFrame", UIParent)
    frame:SetSize(W, H); frame:SetPoint("CENTER"); frame:SetFrameStrata("HIGH"); frame:SetToplevel(true)
    frame:EnableMouse(true); frame:SetMovable(true); frame:SetClampedToScreen(true); frame:RegisterForDrag("LeftButton")
    frame:SetScript("OnDragStart", frame.StartMoving); frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
    ES.ScaleGrip(frame, "ascendant")
    frame:Hide()
    tinsert(UISpecialFrames, "EsteriaAscendantFrame")
    ES.Solid(frame, "BACKGROUND", ES.INK, 0.97):SetAllPoints(); ES.Border(frame, ES.GOLD)
    local title = ES.Text(frame, 22, ES.GOLD); title:SetPoint("TOPLEFT", 20, -12); title:SetText("Ascendant Skills")
    local sub = ES.Text(frame, 11, ES.MUTED); sub:SetPoint("TOPLEFT", title, "BOTTOMLEFT", 1, -4)
    sub:SetText("Skills at their final cap keep growing. Spend Expertise Points to specialize them.")
    frame.count = ES.Text(frame, 12, ES.MUTED); frame.count:SetPoint("TOPRIGHT", -50, -24)
    CreateFrame("Button", nil, frame, "UIPanelCloseButton"):SetPoint("TOPRIGHT", 2, 2)

    buildList(); buildMid(); buildDetail()

    footer = CreateFrame("Frame", nil, frame)
    footer:SetPoint("BOTTOMLEFT", MARGIN, 0); footer:SetPoint("BOTTOMRIGHT", -MARGIN, 0); footer:SetHeight(FOOTER)
    footer.text = ES.Text(footer, 11, ES.MUTED); footer.text:SetPoint("LEFT", 4, 0)
    footer.reset = button(footer, 200, 26, "Reset"); footer.reset:SetPoint("RIGHT", -16, 0)
    footer.reset:SetScript("OnClick", function() if selected then send("R\t" .. selected) end end)

    footer.visuals = button(footer, 150, 26, ""); footer.visuals:SetPoint("RIGHT", footer.reset, "LEFT", -8, 0)
    footer.visuals:SetScript("OnClick", function() send("V\t" .. (settings.visuals and 0 or 1)) end)
    footer.visuals:SetScript("OnEnter", function(self)
        tip(self, "Legend effects", "At Ascendant 500 a weapon glows gold unless an enchantment already glows, and earning XP "
            .. "sometimes surrounds you with light. Other players see it too.")
    end)
    footer.visuals:SetScript("OnLeave", function() GameTooltip:Hide() end)

    banner = CreateFrame("Frame", nil, frame)
    banner:SetPoint("LEFT", 1, 40); banner:SetPoint("RIGHT", -1, 40); banner:SetHeight(100)
    banner:SetFrameLevel(frame:GetFrameLevel() + 40)
    ES.Solid(banner, "BACKGROUND", ES.INK, 0.94):SetAllPoints(); ES.Border(banner, ES.GOLD_DIM)
    banner.title = ES.Text(banner, 28, ES.GOLD); banner.title:SetPoint("CENTER", 0, 10)
    banner.sub = ES.Text(banner, 12, ES.TEXT); banner.sub:SetPoint("CENTER", 0, -22)
    banner:Hide()

    frame:SetScript("OnShow", function() PlaySound("igCharacterInfoOpen"); load(); refresh() end)
    frame:SetScript("OnHide", function() PlaySound("igCharacterInfoClose"); GameTooltip:Hide() end)
    local since = 0
    frame:SetScript("OnUpdate", function(_, elapsed)
        if not ES.reduceMotion then
            local a = 0.45 + 0.3 * math.sin(GetTime() * 2.6)
            for _, b in ipairs(mid.nodes) do if b.can and b:IsShown() then b.glow:SetAlpha(a) end end
        end
        since = since + elapsed
        if since < 0.5 then return end      -- late answers, expired hints, death: nothing sends an event for all of them
        since = 0
        if waiting and GetTime() - waiting > ANSWER_TIME then waiting = nil; complain("The realm did not answer. Try again.") end
        refresh()
    end)
end

refresh = function()
    if not frame or not frame:IsShown() then return end
    local open, legend = 0, false
    for _, s in pairs(skills) do
        if s.active then open = open + 1; legend = legend or s.level >= VISUALS_LEVEL end
    end
    shown(footer.visuals, settings.on and legend or false)
    footer.visuals.label:SetText("Legend effects: " .. (settings.visuals and "on" or "off"))
    frame.count:SetText(open > 0 and (open .. " unlocked") or "")
    paintList(); paintMid(); paintDetail()
    local s = skills[selected or 0]
    footer.text:SetText(settings.on and s and s.kind and ("Earn XP:  " .. (SOURCES[s.id] or SOURCES[s.kind])) or "")
    shown(footer.reset, settings.on and s ~= nil and s.name ~= nil)
    if s and s.name then
        footer.reset.label:SetText(("Reset %s: %s"):format(s.name, s.price > 0 and GetCoinTextureString(s.price) or "free"))
        footer.reset:Active(s.spent > 0 and not busy())
    end
end

StaticPopupDialogs["ESTERIA_ASCENDANT_CAPSTONE"] = {
    text = "Learn %s for %s?\n\nIt excludes the other capstone until you reset this tree.",
    button1 = ACCEPT, button2 = CANCEL,
    OnAccept = function(_, data) waiting = GetTime(); send(("B\t%d\t%d"):format(data[1], data[2])); refresh() end,
    timeout = 0, hideOnEscape = 1,
}
StaticPopupDialogs["ESTERIA_ASCENDANT_RESET"] = {
    text = "Reset your %s tree?\n\nAll its Expertise Points come back. Your level stays.\nCost: %s",
    button1 = ACCEPT, button2 = CANCEL,
    OnAccept = function(_, data) send("R\t" .. data .. "\t1") end,
    timeout = 0, hideOnEscape = 1,
}

-- the realm's messages -----------------------------------------------------------------------------------------------
-- The first look: a skill with points to spend, else any open one, else the one closest to its cap.
local function firstSkill()
    local best, score
    for id, s in pairs(skills) do
        local v = s.active and (s.points > 0 and 3 or 2) or s.value / s.cap
        if not score or v > score or v == score and s.sort < skills[best].sort then best, score = id, v end
    end
    return best
end

-- Inspecting another player: their best skills beside the game's own inspect window. The realm answers only for
-- someone near enough to inspect.
local INSPECT_ROWS, INSPECT_ROW_H = 12, 30
local inspect, inspected      -- the panel; the guid (its low half, all the realm needs) it is waiting for or showing

local function inspectUnit()
    local guid = InspectFrame and InspectFrame:IsShown() and InspectFrame.unit and UnitGUID(InspectFrame.unit)
    local low = guid and UnitIsPlayer(InspectFrame.unit) and tonumber(guid:sub(-8), 16)
    if low == inspected then return end
    inspected = low
    if inspect then inspect:Hide() end
    if low and settings.on then send("I\t" .. low) end
end

local function buildInspect()
    inspect = CreateFrame("Frame", "EsteriaAscendantInspect", InspectFrame)
    inspect:SetWidth(230); inspect:SetPoint("TOPLEFT", InspectFrame, "TOPRIGHT", -28, -14)
    ES.Solid(inspect, "BACKGROUND", ES.INK, 0.95):SetAllPoints(); ES.Border(inspect, ES.GOLD_DIM)
    local head = ES.Text(inspect, 13, ES.GOLD); head:SetPoint("TOPLEFT", 12, -10); head:SetText("Ascendant Skills")
    inspect.more = ES.Text(inspect, 10, ES.MUTED); inspect.more:SetPoint("BOTTOM", 0, 8)
    inspect.rows = {}
    for i = 1, INSPECT_ROWS do
        local r = CreateFrame("Frame", nil, inspect)
        r:SetSize(206, INSPECT_ROW_H - 4); r:SetPoint("TOPLEFT", 12, -32 - (i - 1) * INSPECT_ROW_H)
        r.emblem = emblem(r, 24); r.emblem:SetPoint("LEFT", 0, 0)
        r.name = ES.Text(r, 11, ES.TEXT); r.name:SetPoint("TOPLEFT", 32, -1)
        r.level = ES.Text(r, 10, ES.MUTED); r.level:SetPoint("TOPLEFT", r.name, "BOTTOMLEFT", 0, -2)
        inspect.rows[i] = r
    end
end

local function inspection(guid, count, list)
    if guid ~= inspected or count == 0 or not InspectFrame or not InspectFrame:IsShown() then return end
    if not inspect then buildInspect() end
    local used = 0
    for skill, level in list:gmatch("(%d+):(%d+)") do
        local s, r = skills[tonumber(skill)], inspect.rows[used + 1]
        if s and s.name and r then
            used = used + 1
            r.emblem:Paint(s.icon, tonumber(level)); r.name:SetText(s.name)
            r.level:SetText("Ascendant " .. levelText(tonumber(level)))
        end
    end
    for i, r in ipairs(inspect.rows) do shown(r, i <= used) end
    inspect.more:SetText(count > used and ("and %d more"):format(count - used) or "")
    inspect:SetHeight(42 + used * INSPECT_ROW_H + (count > used and 16 or 0))
    shown(inspect, used > 0)
end

handle = function(message)
    local f = { strsplit("\t", message) }
    local kind, id = f[1], tonumber(f[2])
    local function n(i) return tonumber(f[i]) or 0 end
    if kind == "H" then
        settings.on, settings.cap, settings.over, settings.catchup = f[3] == "1", n(4), n(5), n(6)
        settings.visuals = f[7] ~= "0"
        milestones, asked = {}, nil
    elseif kind == "S" and id then
        local s = skills[id] or { id = id, value = 0, active = false, level = 0, xp = 0, fromXp = 0, nextXp = 1, points = 0,
                                  spent = 0, best = 0, today = 0, price = 0 }
        s.kind, s.cap, s.sort, s.name, s.icon = n(3), math.max(1, n(4)), n(5), f[6] or "?", f[7] or ""
        skills[id] = s
        return
    elseif kind == "M" then
        milestones[#milestones + 1] = { level = n(2), points = n(3), text = f[4] or "", reward = f[5] or "" }
        return
    elseif kind == "V" then settings.visuals = f[2] == "1"
    elseif kind == "I" then
        inspection(id, n(3), f[4] or "")
        return
    elseif kind == "K" and id then
        local s = skills[id]
        if not s then return end        -- before the first HI; its answer repeats this
        s.value, s.active, s.level, s.xp, s.fromXp, s.nextXp = n(3), f[4] == "1", n(5), n(6), n(7), n(8)
        s.points, s.spent, s.best, s.today, s.price = n(9), n(10), n(11), n(12), n(13)
    elseif kind == "E" then
        if frame and frame:IsShown() then select(selected and skills[selected] and selected or firstSkill()) end
        return
    elseif kind == "N" and id then
        local node = { id = id, skill = n(3), slot = n(4), level = n(5), req = n(6), max = n(7), cost = n(8), group = n(9),
                       perRank = n(10), base = n(11), param = n(12), icon = f[13] or "", name = f[14] or "?", desc = "" }
        if not SLOTS[node.slot] then return end
        nodes[node.skill] = nodes[node.skill] or {}
        nodes[node.skill][node.slot], byId[id] = node, node
        return
    elseif kind == "D" then
        if byId[id] then byId[id].desc = f[3] or "" end
        return
    elseif kind == "O" and id then
        for _, node in pairs(nodes[id] or {}) do ranks[node.id] = nil end
        for node, rank in (f[3] or ""):gmatch("(%d+):(%d+)") do ranks[tonumber(node)] = tonumber(rank) end
    elseif kind == "X" then gained(id, n(3))
    elseif kind == "L" then levelUp({ skill = id, level = n(3), points = n(4), text = f[5] or "" })
    elseif kind == "B" then
        waiting = nil
        PlaySound("igQuestListComplete"); learned(id)
    elseif kind == "RC" then
        local s = skills[id]
        if not s then return end
        local popup = StaticPopup_Show("ESTERIA_ASCENDANT_RESET", s.name, n(3) > 0 and GetCoinTextureString(n(3)) or "free")
        if popup then popup.data = id end
    elseif kind == "P" then PlaySound("igAbilityIconDrop")
    elseif kind == "F" then
        waiting = nil
        complain(ERRORS[id] or "That didn't work.")
    end
    refresh()
end

local events = CreateFrame("Frame")
for _, event in ipairs({ "PLAYER_LOGIN", "CHAT_MSG_ADDON", "PLAYER_REGEN_ENABLED", "PLAYER_REGEN_DISABLED", "ADDON_LOADED" }) do
    events:RegisterEvent(event)
end
local hooked
events:SetScript("OnEvent", function(_, event, prefix, message, _, sender)
    if event == "ADDON_LOADED" then      -- the game's inspect window loads on its first use
        if hooked or not InspectFrame then return end
        hooked = true
        local since = 0
        local watch = CreateFrame("Frame", nil, InspectFrame)      -- shown, hidden and updated with the window
        watch:SetScript("OnShow", inspectUnit)
        watch:SetScript("OnHide", function() inspected = nil; if inspect then inspect:Hide() end end)
        -- the window changes to another player without closing, and says so to nobody
        watch:SetScript("OnUpdate", function(_, elapsed)
            since = since + elapsed
            if since > 0.5 then since = 0; inspectUnit() end
        end)
    elseif event == "CHAT_MSG_ADDON" then
        if prefix == IN and sender == UnitName("player") then handle(message) end
    elseif event == "PLAYER_LOGIN" then load()
    else
        if event == "PLAYER_REGEN_ENABLED" then
            for skill, up in pairs(held) do held[skill] = nil; celebrate(up) end
        end
        refresh()
    end
end)

-- For the slash command and the Character and Professions windows ----------------------------------------------------
function EsteriaAscendant_Toggle()
    if not frame then build() end
    shown(frame, not frame:IsShown())
end

function EsteriaAscendant_Open(skill)     -- a skill id or name; opens, never closes
    for id, s in pairs(skills) do if id == skill or s.name == skill then selected, selectedSlot = id, 1 end end
    if not frame then build() end
    if frame:IsShown() then select(selected) else frame:Show() end
end

-- "Ascendant 24", points to spend, rank name or nil; nil when the skill has no open track
function EsteriaAscendant_Info(name)
    for _, s in pairs(skills) do
        if s.name == name and s.active and settings.on then
            local r = title(s.level)
            return "Ascendant " .. s.level, s.points, r and r.name
        end
    end
end

SLASH_ESTERIAASCENDANT1 = "/ascendant"
SlashCmdList.ESTERIAASCENDANT = EsteriaAscendant_Toggle
