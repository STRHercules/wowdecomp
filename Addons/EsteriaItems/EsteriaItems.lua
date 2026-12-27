-- Esteria bespoke items: the crafter's window (opened from Professions or /bespoke) where a rare or better weapon or
-- armor you made gets a name, a description and another look, once, before anyone else has owned it. Also shows custom
-- names in the trade and auction windows, frames Mastercraft and engraved tooltips, and puts Report on linked items with a text.
-- The client's side is Extensions/BespokeItems; the server (mod-esteria-items) decides what is allowed.
local ES = EsteriaStyle
local W, H = 720, 430
local LIST_W, MODEL_W = 190, 190
local MID_W = W - LIST_W - MODEL_W - 56
local ROWS, ROW_H = 11, 30
local COLS, LOOK_ROWS, CELL = 7, 4, 32
local ACTION_PERSONALIZE, ACTION_REPORT = 3, 4
local MASTERCRAFT = 1

-- In step with Result in mod-esteria-items.
local RESULTS = {
    [1] = "That item can no longer be personalized.",
    [2] = "A name has 3 to 32 letters, spaces, apostrophes or hyphens, and starts with a letter.",
    [3] = "The description can only use plain letters, digits and punctuation.",
    [4] = "That text contains a word that isn't allowed.",
    [5] = "You can't give the item that look.",
    [6] = "You don't have enough Relic Dust.",
    [7] = "You can't do that right now. Close any trade and try again.",
}

local frame, nameBox, textBox, searchBox, costText, message, finish, model
local rows, cells = {}, {}
local items, dust, offset = {}, 0, 0
local looks, looksTotal, looksOffset = {}, 0, 0
local selected, look
local waiting = 0      -- seconds left to redraw for items the client doesn't know yet

local function shown(region, on) if on then region:Show() else region:Hide() end end

-- Item info -----------------------------------------------------------------------------------------------------------
-- Asking a tooltip for an item makes the client load it.
local loader = CreateFrame("GameTooltip", "EsteriaItemsLoader", UIParent, "GameTooltipTemplate")
local function info(item)
    local name, _, quality = GetItemInfo(item)
    if not name then
        loader:SetOwner(UIParent, "ANCHOR_NONE")
        loader:SetHyperlink("item:" .. item)
        waiting = 3
    end
    return name, quality
end

local function qualityColor(quality)
    local c = ITEM_QUALITY_COLORS and ITEM_QUALITY_COLORS[quality or 1]
    if c then return c.r, c.g, c.b end
    return unpack(ES.TEXT)
end

-- What makers wrote ---------------------------------------------------------------------------------------------------
local function identityOf(link)
    if not link then return end
    -- item, enchant, four gems, suffix, identity
    local item, suffix, id = link:match("item:(%d+):[^:]*:[^:]*:[^:]*:[^:]*:[^:]*:(%-?%d+):(%-?%d+)")
    if not id or id == "0" or suffix:sub(1, 1) == "-" then return end
    return EsteriaItems_GetIdentity(tonumber(id), tonumber(item), tonumber(suffix)), tonumber(id)
end

-- The real name always comes first, so a rare sword called "Shadowmourne" can't pass for one.
local function addCustomName(fontString, link)
    local identity = fontString and identityOf(link)
    if identity and identity.name ~= "" then
        fontString:SetText(("%s \"%s\""):format(GetItemInfo(link) or "", identity.name))
    end
end

local function nameBrowseRows()
    local first = FauxScrollFrame_GetOffset(BrowseScrollFrame) or 0
    for i = 1, NUM_BROWSE_TO_DISPLAY or 8 do
        addCustomName(_G["BrowseButton" .. i .. "Name"], GetAuctionItemLink("list", first + i))
    end
end

if TradeFrame_UpdatePlayerItem then
    hooksecurefunc("TradeFrame_UpdatePlayerItem", function(id)
        addCustomName(_G["TradePlayerItem" .. id .. "Name"], GetTradePlayerItemLink(id))
    end)
    hooksecurefunc("TradeFrame_UpdateTargetItem", function(id)
        addCustomName(_G["TradeRecipientItem" .. id .. "Name"], GetTradeTargetItemLink(id))
    end)
end

-- Cosmic, Astral and Vanity frames: Vanity a flat pink border, Cosmic one that drifts between two violets, Astral a white
-- gold one with a star on each corner.
local COSMIC, ASTRAL = 8, 9
local DRIFT = 6     -- seconds from one violet to the other and back
local STAR_CORNERS = { "TOPLEFT", "TOPRIGHT", "BOTTOMLEFT", "BOTTOMRIGHT" }

-- Made on first use: most tooltips never show such an item.
local function qualityArt(tooltip)
    local art = tooltip.esteriaArt
    if art then return art end
    art = CreateFrame("Frame", nil, tooltip)
    art:SetAllPoints()
    art.stars = {}
    for i, corner in ipairs(STAR_CORNERS) do
        local star = art:CreateTexture(nil, "OVERLAY")
        star:SetTexture("Interface\\Cooldown\\star4")
        star:SetBlendMode("ADD"); star:SetVertexColor(1, 0.94, 0.72); star:SetSize(26, 26)
        star:SetPoint("CENTER", tooltip, corner, 0, 0)
        art.stars[i] = star
    end
    art:SetScript("OnUpdate", function(self)
        if self.quality ~= COSMIC or ES.reduceMotion then return end
        local p = 0.5 - 0.5 * math.cos(GetTime() * 2 * math.pi / DRIFT)
        tooltip:SetBackdropBorderColor(0.61 - 0.25 * p, 0.55 - 0.33 * p, 1)
    end)
    tooltip.esteriaArt = art
    return art
end

local function frameByQuality(tooltip, quality)
    if not quality or quality < COSMIC then return end
    tooltip.esteriaFrame = true
    local r, g, b = GetItemQualityColor(quality)
    tooltip:SetBackdropBorderColor(r, g, b)
    local art = qualityArt(tooltip)
    art.quality = quality
    for _, star in ipairs(art.stars) do
        if quality == ASTRAL then star:Show() else star:Hide() end
    end
    art:Show()
end

for _, tooltip in ipairs({ GameTooltip, ItemRefTooltip, ShoppingTooltip1, ShoppingTooltip2 }) do
    tooltip:HookScript("OnTooltipSetItem", function(self)
        local _, link = self:GetItem()
        frameByQuality(self, link and select(3, GetItemInfo(link)))
        local identity = identityOf(link)
        if not identity then return end
        local rgb = identity.frame or 0
        if rgb > 0 then     -- the owner chose it, so it goes before the Mastercraft gold
            self.esteriaFrame = true
            if self.esteriaArt then self.esteriaArt.quality = nil end      -- keeps the stars, stops the drift
            self:SetBackdropBorderColor(math.floor(rgb / 65536) / 255, math.floor(rgb / 256) % 256 / 255, rgb % 256 / 255)
        elseif identity.label == MASTERCRAFT and not self.esteriaFrame then
            self.esteriaFrame = true
            self:SetBackdropBorderColor(unpack(ES.GOLD))
        end
    end)
    tooltip:HookScript("OnTooltipCleared", function(self)
        if not self.esteriaFrame then return end
        self.esteriaFrame = nil
        if self.esteriaArt then self.esteriaArt:Hide() end
        local c = TOOLTIP_DEFAULT_COLOR
        self:SetBackdropBorderColor(c and c.r or 1, c and c.g or 1, c and c.b or 1)
    end)
end

-- Report --------------------------------------------------------------------------------------------------------------
local function flat(parent, width, height, text, primary)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(width, height)
    ES.Solid(b, "BACKGROUND", primary and { 0.36, 0.25, 0.06 } or ES.INK, 0.95):SetAllPoints()
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0); b.glow:SetAllPoints()
    ES.Border(b, primary and ES.GOLD or ES.GOLD_DIM)
    b.label = ES.Text(b, 11, primary and { 1, 0.92, 0.7 } or ES.TEXT)
    b.label:SetPoint("CENTER", 0, 1); b.label:SetText(text)
    b:SetScript("OnEnter", function(self) self.glow:SetAlpha(0.12) end)
    b:SetScript("OnLeave", function(self) self.glow:SetAlpha(0) end)
    return b
end

StaticPopupDialogs.ESTERIA_ITEMS_REPORT = {
    text = "Report the name or description on this item to the game masters?",
    button1 = YES, button2 = NO, timeout = 0, whileDead = 1, hideOnEscape = 1,
    OnAccept = function(_, id) EsteriaItems_Report(id) end,
}

local report = flat(ItemRefTooltip, 80, 20, "Report text")
report:SetPoint("TOPRIGHT", ItemRefTooltip, "BOTTOMRIGHT", 0, -2)
report:Hide()
report:SetScript("OnClick", function(self)
    local popup = StaticPopup_Show("ESTERIA_ITEMS_REPORT")
    if popup then popup.data = self.id end
end)
local function paintReport()
    local identity, id = identityOf(report.link)
    report.id = id
    shown(report, identity ~= nil and (identity.name ~= "" or identity.description ~= ""))
end
hooksecurefunc("SetItemRef", function(link) report.link = link; paintReport() end)

-- Window --------------------------------------------------------------------------------------------------------------
local function trimmed(box) return ((box:GetText() or ""):gsub("%s+", " "):gsub("^ ", ""):gsub(" $", "")) end

local function paintFinish()
    local ready = selected and (look or trimmed(nameBox) ~= "" or trimmed(textBox) ~= "")
    if ready then finish:Enable() else finish:Disable() end
    finish.label:SetAlpha(ready and 1 or 0.35)
end

local function paint()
    offset = math.max(0, math.min(offset, #items - ROWS))
    for i, row in ipairs(rows) do
        local entry = items[i + offset]
        row.entry = entry
        shown(row, entry ~= nil)
        if entry then
            local name, quality = info(entry.item)
            row.icon:SetTexture(GetItemIcon(entry.item))
            row.name:SetText(name or "...")
            row.name:SetTextColor(qualityColor(quality))
            row.serial:SetText("No. " .. entry.serial)
            row.wash:SetAlpha(selected == entry.id and 0.14 or 0)
        end
    end
    shown(frame.empty, #items == 0)
    shown(frame.middle, selected ~= nil)
    shown(model, selected ~= nil)
    costText:SetText(dust > 0 and ("Costs %d Relic Dust"):format(dust) or "No cost")

    looksOffset = math.max(0, math.min(looksOffset, math.ceil(#looks / COLS) - LOOK_ROWS))
    for i, cell in ipairs(cells) do
        local item = looks[i + looksOffset * COLS]
        cell.item = item
        shown(cell, item ~= nil)
        if item then
            info(item)
            cell.icon:SetTexture(GetItemIcon(item))
            ES.Tint(cell.lines, look == item and ES.GOLD or ES.GOLD_DIM, look == item and 1 or 0.4)
        end
    end
    frame.looksHead:SetText(looksTotal > #looks and ("LOOK  -  first %d of %d, search to narrow"):format(#looks, looksTotal)
        or looksTotal == 0 and "LOOK  -  none of your appearances fit" or "LOOK")
    paintFinish()
end

local function dress()
    model:SetUnit("player")
    if not selected then return end
    for _, entry in ipairs(items) do
        if entry.id == selected then model:TryOn("item:" .. (look or entry.item)) end
    end
end

local function select(entry)
    selected, look = entry and entry.id, nil
    looks, looksTotal, looksOffset = {}, 0, 0
    nameBox:SetText(""); textBox:SetText(""); searchBox:SetText("")
    message:SetText("")
    if entry then EsteriaItems_RequestLooks(entry.id, "") end
    paint(); dress()
end

local function editBox(parent, width, height, letters)
    local e = CreateFrame("EditBox", nil, parent)
    e:SetSize(width, height); e:SetAutoFocus(false); e:SetFontObject(ChatFontNormal)
    e:SetTextInsets(8, 8, 4, 4); e:SetMaxLetters(letters)
    ES.Solid(e, "BACKGROUND", ES.INK, 0.95):SetAllPoints()
    ES.Border(e, ES.GOLD_DIM)
    e:SetScript("OnEscapePressed", e.ClearFocus)
    e:SetScript("OnEnterPressed", e.ClearFocus)
    e:SetScript("OnTextChanged", paintFinish)
    return e
end

local function heading(parent, text, y)
    local h = ES.Text(parent, 10, ES.GOLD_DIM); h:SetPoint("TOPLEFT", 0, y); h:SetText(text)
    return h
end

StaticPopupDialogs.ESTERIA_ITEMS_PERSONALIZE = {
    text = "Finish this item?\n\nIt can only be done once, and everyone will see what you wrote.",
    button1 = YES, button2 = NO, timeout = 0, whileDead = 1, hideOnEscape = 1,
    OnAccept = function(_, data) EsteriaItems_Personalize(data.id, data.look, data.name, data.text) end,
}

local function build()
    frame = CreateFrame("Frame", "EsteriaItemsFrame", UIParent)
    frame:SetSize(W, H); frame:SetPoint("CENTER")
    frame:SetFrameStrata("DIALOG"); frame:SetToplevel(true); frame:EnableMouse(true); frame:SetMovable(true)
    frame:RegisterForDrag("LeftButton")
    frame:SetScript("OnDragStart", frame.StartMoving)
    frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
    ES.ScaleGrip(frame, "bespoke")
    frame:Hide()
    tinsert(UISpecialFrames, "EsteriaItemsFrame")
    ES.Solid(frame, "BACKGROUND", ES.INK, 0.98):SetAllPoints(); ES.Border(frame, ES.GOLD)
    local title = ES.Text(frame, 18, ES.GOLD); title:SetPoint("TOPLEFT", 18, -12); title:SetText("Bespoke Items")
    local sub = ES.Text(frame, 10, ES.MUTED); sub:SetPoint("TOPLEFT", 18, -34)
    sub:SetText("Rare or better gear you made and still own. Your signature and its number are already on it.")
    CreateFrame("Button", nil, frame, "UIPanelCloseButton"):SetPoint("TOPRIGHT", 2, 2)
    local familiar = flat(frame, 110, 22, "Familiar gear"); familiar:SetPoint("TOPRIGHT", -36, -14)
    familiar:SetScript("OnClick", function() frame:Hide(); EsteriaItems_OpenFamiliar() end)

    local list = CreateFrame("Frame", nil, frame)
    list:SetPoint("TOPLEFT", 14, -56); list:SetSize(LIST_W, ROWS * ROW_H)
    ES.Solid(list, "BACKGROUND", { 0.06, 0.07, 0.10 }, 0.95):SetAllPoints(); ES.Border(list, ES.GOLD_DIM, 0.7)
    list:EnableMouseWheel(true)
    list:SetScript("OnMouseWheel", function(_, delta) offset = offset - delta; paint() end)
    for i = 1, ROWS do
        local row = CreateFrame("Button", nil, list)
        row:SetSize(LIST_W, ROW_H); row:SetPoint("TOPLEFT", 0, -(i - 1) * ROW_H)
        row.wash = ES.Solid(row, "BORDER", ES.GOLD, 0); row.wash:SetAllPoints()
        row.icon = row:CreateTexture(nil, "ARTWORK"); row.icon:SetSize(24, 24); row.icon:SetPoint("LEFT", 4, 0)
        row.name = ES.Text(row, 11, ES.TEXT); row.name:SetPoint("TOPLEFT", 34, -4); row.name:SetPoint("RIGHT", -4, 0)
        row.name:SetJustifyH("LEFT"); row.name:SetHeight(12)
        row.serial = ES.Text(row, 9, ES.MUTED); row.serial:SetPoint("BOTTOMLEFT", 34, 3)
        row:SetScript("OnClick", function(self) PlaySound("igMainMenuOptionCheckBoxOn"); select(self.entry) end)
        rows[i] = row
    end
    frame.empty = ES.Text(list, 11, ES.MUTED); frame.empty:SetPoint("CENTER"); frame.empty:SetWidth(LIST_W - 24)
    frame.empty:SetText("Nothing to personalize. Craft a rare or better weapon or armor first.")

    local middle = CreateFrame("Frame", nil, frame)
    middle:SetPoint("TOPLEFT", list, "TOPRIGHT", 14, 0); middle:SetSize(MID_W, ROWS * ROW_H)
    frame.middle = middle
    heading(middle, "NAME", 0)
    nameBox = editBox(middle, MID_W, 24, 32); nameBox:SetPoint("TOPLEFT", 0, -14)
    heading(middle, "DESCRIPTION", -46)
    textBox = editBox(middle, MID_W, 48, 120); textBox:SetPoint("TOPLEFT", 0, -60); textBox:SetMultiLine(true)
    frame.looksHead = heading(middle, "LOOK", -118)
    searchBox = editBox(middle, MID_W, 24, 50); searchBox:SetPoint("TOPLEFT", 0, -132)
    searchBox:SetScript("OnTextChanged", function(self) self.sendIn = selected and 0.4 or nil end)
    for i = 1, COLS * LOOK_ROWS do
        local cell = CreateFrame("Button", nil, middle)
        cell:SetSize(CELL, CELL)
        cell:SetPoint("TOPLEFT", ((i - 1) % COLS) * (CELL + 6), -164 - math.floor((i - 1) / COLS) * (CELL + 4))
        cell.icon = cell:CreateTexture(nil, "ARTWORK"); cell.icon:SetPoint("TOPLEFT", 1, -1)
        cell.icon:SetPoint("BOTTOMRIGHT", -1, 1)
        cell.lines = ES.Border(cell, ES.GOLD_DIM)
        cell:EnableMouseWheel(true)
        cell:SetScript("OnMouseWheel", function(_, delta) looksOffset = looksOffset - delta; paint() end)
        cell:SetScript("OnClick", function(self)
            look = look ~= self.item and self.item or nil      -- a second click goes back to its own look
            paint(); dress()
        end)
        cell:SetScript("OnEnter", function(self)
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT"); GameTooltip:SetHyperlink("item:" .. self.item); GameTooltip:Show()
        end)
        cell:SetScript("OnLeave", function() GameTooltip:Hide() end)
        cells[i] = cell
    end

    model = CreateFrame("DressUpModel", nil, frame)
    model:SetPoint("TOPRIGHT", -14, -56); model:SetSize(MODEL_W, ROWS * ROW_H)
    ES.Border(model, ES.GOLD_DIM, 0.7)

    message = ES.Text(frame, 11, ES.BAD); message:SetPoint("BOTTOMLEFT", 18, 16); message:SetWidth(W - 340)
    message:SetJustifyH("LEFT")
    finish = flat(frame, 120, 28, "Finish item", true); finish:SetPoint("BOTTOMRIGHT", -24, 10)
    costText = ES.Text(frame, 11, ES.TEXT); costText:SetPoint("RIGHT", finish, "LEFT", -12, 0)
    finish:SetScript("OnClick", function()
        local data = { id = selected, look = look or 0, name = trimmed(nameBox), text = trimmed(textBox) }
        local popup = StaticPopup_Show("ESTERIA_ITEMS_PERSONALIZE")
        if popup then popup.data = data end
    end)

    frame:SetScript("OnShow", function() select(nil); EsteriaItems_RequestList() end)
    frame:SetScript("OnUpdate", function(_, elapsed)
        if searchBox.sendIn then
            searchBox.sendIn = searchBox.sendIn - elapsed
            if searchBox.sendIn <= 0 then
                searchBox.sendIn = nil
                if selected then EsteriaItems_RequestLooks(selected, trimmed(searchBox)) end
            end
        end
        if waiting > 0 then
            local before = math.ceil(waiting * 2)
            waiting = waiting - elapsed
            if math.ceil(waiting * 2) < before then
                local left = waiting
                paint()
                waiting = left      -- items that never load don't keep this going
            end
        end
    end)
end

function EsteriaItems_Open()
    if not EsteriaItems_RequestList then return end     -- a client without Extensions/BespokeItems
    if not frame then build() end
    if frame:IsShown() then frame:Hide() else frame:Show() end
end

local events = CreateFrame("Frame")
for _, event in ipairs({ "ESTERIA_ITEMS_LIST", "ESTERIA_ITEMS_LOOKS", "ESTERIA_ITEMS_RESULT", "ESTERIA_ITEM_IDENTITY",
                         "ADDON_LOADED" }) do
    events:RegisterEvent(event)
end
events:SetScript("OnEvent", function(_, event, action, _, result)
    if event == "ADDON_LOADED" then
        if action == "Blizzard_AuctionUI" then hooksecurefunc("AuctionFrameBrowse_Update", nameBrowseRows) end
    elseif event == "ESTERIA_ITEM_IDENTITY" then
        paintReport()
        if TradeFrame and TradeFrame:IsShown() then TradeFrame_Update() end
        if AuctionFrameBrowse and AuctionFrameBrowse:IsVisible() then nameBrowseRows() end
    elseif event == "ESTERIA_ITEMS_RESULT" then
        if action == ACTION_REPORT then
            DEFAULT_CHAT_FRAME:AddMessage(result == 0 and "Thank you. The game masters have been told." or
                result == 7 and "Please wait a moment before you report again." or "There is no text to report on that item.")
        elseif action == ACTION_PERSONALIZE and frame then
            if result == 0 then
                PlaySound("igQuestListComplete")
                select(nil); EsteriaItems_RequestList()
            end
            message:SetText(result == 0 and "|cff8cd97fYour item is finished.|r" or RESULTS[result] or RESULTS[1])
        end
    elseif frame and event == "ESTERIA_ITEMS_LIST" then
        dust, items = EsteriaItems_GetList()
        paint()
    elseif frame and event == "ESTERIA_ITEMS_LOOKS" then
        local id, total, found = EsteriaItems_GetLooks()
        if id ~= selected then return end       -- an answer for the item picked before
        looks, looksTotal, looksOffset = found, total, 0
        paint()
    end
end)

EsteriaItemsUI = { flat = flat, qualityColor = qualityColor, loader = loader }     -- for Familiar.lua

SLASH_ESTERIAITEMS1 = "/bespoke"
SlashCmdList.ESTERIAITEMS = EsteriaItems_Open
