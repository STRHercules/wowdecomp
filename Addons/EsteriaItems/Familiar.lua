-- Familiar gear (/familiar, or the button in Bespoke Items): how well you know each carried item with a history, and the
-- titles, engravings and glows that opened up. The server (mod-esteria-items, ItemFamiliarity.cpp) sends the lists with
-- their texts and decides what may be picked.
local ES, UI = EsteriaStyle, EsteriaItemsUI
local W, H = 660, 430
local LIST_W = 230
local ROWS, ROW_H = 10, 34
local LINES, LINE_H = 14, 20
local ACTION_CHOOSE, ACTION_HIDE = 7, 8
local ENGRAVING = 2
local LOCKED, OPEN, CHOSEN = 0, 1, 2
local KINDS = { "TITLES", "ENGRAVINGS", "GLOWS" }

-- In step with Result in mod-esteria-items.
local RESULTS = {
    [6] = "You don't have enough Relic Dust.",
    [7] = "You can't do that right now. Close any trade and try again.",
}

local frame, details, progress, deeds, hide, message
local rows, lines = {}, {}
local items, offset = {}, 0
local choices, lineOffset = nil, 0
local selected
local retry = 0        -- seconds left to redraw for items the client doesn't know yet

local function shown(region, on) if on then region:Show() else region:Hide() end end

local function itemName(item)
    local name, _, quality = GetItemInfo(item)
    if not name then
        UI.loader:SetOwner(UIParent, "ANCHOR_NONE")
        UI.loader:SetHyperlink("item:" .. item)
        retry = 3
    end
    return name or "...", quality
end

local function entryOf(id)
    for _, entry in ipairs(items) do if entry.id == id then return entry end end
end

-- The choices with a heading before each kind.
local function flatten()
    local out, kind = {}, nil
    for _, choice in ipairs(choices or {}) do
        if choice.kind ~= kind then
            kind = choice.kind
            out[#out + 1] = { heading = KINDS[kind] }
        end
        out[#out + 1] = choice
    end
    return out
end

local function paint()
    offset = math.max(0, math.min(offset, #items - ROWS))
    for i, row in ipairs(rows) do
        local entry = items[i + offset]
        row.entry = entry
        shown(row, entry ~= nil)
        if entry then
            local name, quality = itemName(entry.item)
            row.icon:SetTexture(GetItemIcon(entry.item))
            row.name:SetText(name)
            row.name:SetTextColor(UI.qualityColor(quality))
            row.tier:SetText(entry.tier)
            row.wash:SetAlpha(selected == entry.id and 0.14 or 0)
        end
    end
    shown(frame.empty, #items == 0)

    local entry = entryOf(selected)
    local ready = entry and choices and choices.id == selected
    shown(details, ready)
    if not ready then return end
    progress:SetText(entry.next > 0 and ("%s  -  %d of %d familiarity"):format(entry.tier, entry.points, entry.next)
        or ("%s  -  %d familiarity"):format(entry.tier, entry.points))
    deeds:SetText(("Kills %d     Bosses %d     Ranked Blood Duel wins %d"):format(choices.kills, choices.bosses, choices.duels))
    hide.label:SetText(choices.hidden and "Show my name" or "Hide my name")
    local all = flatten()
    lineOffset = math.max(0, math.min(lineOffset, #all - LINES))
    for i, line in ipairs(lines) do
        local choice = all[i + lineOffset]
        line.choice = choice and not choice.heading and choice or nil
        shown(line, choice ~= nil)
        if choice then
            line.label:SetText(choice.heading or choice.text)
            line.note:SetText(choice.heading == KINDS[ENGRAVING] and choices.dust > 0 and choices.dust .. " Relic Dust each"
                or choice.state == CHOSEN and "Chosen" or choice.state == LOCKED and choice.needs or "")
            line.label:SetTextColor(unpack(choice.heading and ES.GOLD_DIM or choice.state == CHOSEN and ES.GOLD
                or choice.state == OPEN and ES.TEXT or ES.MUTED))
        end
    end
end

local function select(entry)
    selected, choices, lineOffset = entry and entry.id, nil, 0
    message:SetText("")
    if entry then EsteriaItems_RequestChoices(entry.id) end
    paint()
end

StaticPopupDialogs.ESTERIA_ITEMS_ENGRAVE = {
    text = "Engrave this for %d Relic Dust?\n\n%s\n\nIt replaces the engraving the item has now.",
    button1 = YES, button2 = NO, timeout = 0, whileDead = 1, hideOnEscape = 1,
    OnAccept = function(_, data) EsteriaItems_Choose(data.item, ENGRAVING, data.choice) end,
}

local function pick(choice)
    if not choice or choice.state == LOCKED then return end
    PlaySound("igMainMenuOptionCheckBoxOn")
    if choice.state == CHOSEN then return EsteriaItems_Choose(selected, choice.kind, 0) end     -- a second click takes it off
    if choice.kind == ENGRAVING and choices.dust > 0 then
        local popup = StaticPopup_Show("ESTERIA_ITEMS_ENGRAVE", choices.dust, choice.text)
        if popup then popup.data = { item = selected, choice = choice.id } end
        return
    end
    EsteriaItems_Choose(selected, choice.kind, choice.id)
end

local function build()
    frame = CreateFrame("Frame", "EsteriaFamiliarFrame", UIParent)
    frame:SetSize(W, H); frame:SetPoint("CENTER")
    frame:SetFrameStrata("DIALOG"); frame:SetToplevel(true); frame:EnableMouse(true); frame:SetMovable(true)
    frame:RegisterForDrag("LeftButton")
    frame:SetScript("OnDragStart", frame.StartMoving)
    frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
    ES.ScaleGrip(frame, "familiar")
    frame:Hide()
    tinsert(UISpecialFrames, "EsteriaFamiliarFrame")
    ES.Solid(frame, "BACKGROUND", ES.INK, 0.98):SetAllPoints(); ES.Border(frame, ES.GOLD)
    local title = ES.Text(frame, 18, ES.GOLD); title:SetPoint("TOPLEFT", 18, -12); title:SetText("Familiar Gear")
    local sub = ES.Text(frame, 10, ES.MUTED); sub:SetPoint("TOPLEFT", 18, -34)
    sub:SetText("Fight with an item to get to know it. What it did stays with it when you sell it. Your familiarity stays with you.")
    CreateFrame("Button", nil, frame, "UIPanelCloseButton"):SetPoint("TOPRIGHT", 2, 2)

    local list = CreateFrame("Frame", nil, frame)
    list:SetPoint("TOPLEFT", 14, -56); list:SetSize(LIST_W, ROWS * ROW_H)
    ES.Solid(list, "BACKGROUND", { 0.06, 0.07, 0.10 }, 0.95):SetAllPoints(); ES.Border(list, ES.GOLD_DIM, 0.7)
    list:EnableMouseWheel(true)
    list:SetScript("OnMouseWheel", function(_, delta) offset = offset - delta; paint() end)
    for i = 1, ROWS do
        local row = CreateFrame("Button", nil, list)
        row:SetSize(LIST_W, ROW_H); row:SetPoint("TOPLEFT", 0, -(i - 1) * ROW_H)
        row.wash = ES.Solid(row, "BORDER", ES.GOLD, 0); row.wash:SetAllPoints()
        row.icon = row:CreateTexture(nil, "ARTWORK"); row.icon:SetSize(26, 26); row.icon:SetPoint("LEFT", 4, 0)
        row.name = ES.Text(row, 11, ES.TEXT); row.name:SetPoint("TOPLEFT", 36, -5); row.name:SetPoint("RIGHT", -4, 0)
        row.name:SetJustifyH("LEFT"); row.name:SetHeight(12)
        row.tier = ES.Text(row, 9, ES.MUTED); row.tier:SetPoint("BOTTOMLEFT", 36, 5)
        row:SetScript("OnClick", function(self) PlaySound("igMainMenuOptionCheckBoxOn"); select(self.entry) end)
        rows[i] = row
    end
    frame.empty = ES.Text(list, 11, ES.MUTED); frame.empty:SetPoint("CENTER"); frame.empty:SetWidth(LIST_W - 24)
    frame.empty:SetText("No gear with a history yet. Craft rare gear, or beat a boss or win a ranked Blood Duel in epic gear.")

    details = CreateFrame("Frame", nil, frame)
    details:SetPoint("TOPLEFT", list, "TOPRIGHT", 14, 0); details:SetSize(W - LIST_W - 42, ROWS * ROW_H)
    details:EnableMouseWheel(true)
    details:SetScript("OnMouseWheel", function(_, delta) lineOffset = lineOffset - delta; paint() end)
    progress = ES.Text(details, 13, ES.GOLD); progress:SetPoint("TOPLEFT", 0, -2)
    deeds = ES.Text(details, 11, ES.TEXT); deeds:SetPoint("TOPLEFT", 0, -22)
    for i = 1, LINES do
        local line = CreateFrame("Button", nil, details)
        line:SetSize(W - LIST_W - 42, LINE_H); line:SetPoint("TOPLEFT", 0, -46 - (i - 1) * LINE_H)
        line.wash = ES.Solid(line, "BORDER", ES.GOLD, 0); line.wash:SetAllPoints()
        line.label = ES.Text(line, 11, ES.TEXT); line.label:SetPoint("LEFT", 4, 0)
        line.note = ES.Text(line, 10, ES.MUTED); line.note:SetPoint("RIGHT", -4, 0)
        line:SetScript("OnEnter", function(self)
            if self.choice and self.choice.state ~= LOCKED then self.wash:SetAlpha(0.12) end
        end)
        line:SetScript("OnLeave", function(self) self.wash:SetAlpha(0) end)
        line:SetScript("OnClick", function(self) pick(self.choice) end)
        lines[i] = line
    end
    hide = UI.flat(details, 110, 22, "Hide my name"); hide:SetPoint("TOPRIGHT", details, "BOTTOMRIGHT", 0, -6)
    hide:SetScript("OnClick", function() EsteriaItems_Hide(selected, not choices.hidden) end)

    message = ES.Text(frame, 11, ES.BAD); message:SetPoint("BOTTOMLEFT", 18, 14); message:SetWidth(W - 200)
    message:SetJustifyH("LEFT")

    frame:SetScript("OnShow", function() select(nil); EsteriaItems_RequestFamiliar() end)
    frame:SetScript("OnUpdate", function(_, elapsed)
        if retry <= 0 then return end
        local before = math.ceil(retry * 2)
        retry = retry - elapsed
        if math.ceil(retry * 2) < before then
            local left = retry
            paint()
            retry = left        -- items that never load don't keep this going
        end
    end)
end

function EsteriaItems_OpenFamiliar()
    if not EsteriaItems_RequestFamiliar then return end     -- an older client
    if not frame then build() end
    if frame:IsShown() then frame:Hide() else frame:Show() end
end

local events = CreateFrame("Frame")
for _, event in ipairs({ "ESTERIA_ITEMS_FAMILIAR", "ESTERIA_ITEMS_CHOICES", "ESTERIA_ITEMS_RESULT" }) do
    events:RegisterEvent(event)
end
events:SetScript("OnEvent", function(_, event, action, id, result)
    if not frame then return end
    if event == "ESTERIA_ITEMS_FAMILIAR" then
        items = EsteriaItems_GetFamiliar()
        paint()
    elseif event == "ESTERIA_ITEMS_CHOICES" then
        choices = EsteriaItems_GetChoices()
        paint()
    elseif action == ACTION_CHOOSE or action == ACTION_HIDE then
        message:SetText(result == 0 and "" or RESULTS[result] or "You can't choose that for this item.")
        if id == selected then EsteriaItems_RequestChoices(id) end
    end
end)

SLASH_ESTERIAFAMILIAR1 = "/familiar"
SlashCmdList.ESTERIAFAMILIAR = EsteriaItems_OpenFamiliar
