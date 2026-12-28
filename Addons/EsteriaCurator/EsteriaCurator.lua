-- The Curator's window: salvage gear, give signed work to the museum, and walk through what others gave.
-- Speaking to him opens all three pages. From the inventory and professions windows (or /salvage) only salvage opens,
-- without his 10% extra Relic Dust. The server (npc_esteria_curator in mod-item-upgrade, which describes the messages)
-- decides what is allowed and what it gives.
local ES = EsteriaStyle
local PFX_OUT, PFX_IN = "ECUC", "ECUS"
local W, H = 720, 470
local LIST_W = 330
local ROWS, ROW_H = 10, 34      -- ROWS is PageSize on the server
local TOP = 88
local PANE_W = W - LIST_W - 42
local BONUS = 110               -- CuratorDustPct on the server
local DUST = 951080

local PAGES = {
    S = { tab = "Salvage", empty = "You carry nothing that can be salvaged.\n\nQuest rewards, vendor goods and gear that binds can't be." },
    D = { tab = "Give to the museum", empty = "The museum only takes signed work and gear with a history. You carry none." },
    M = { tab = "Visit the museum", empty = "Nothing is on display yet. Be the first to give something." },
}
local ORDER = { "S", "D", "M" }

local frame, model, message, action, pager
local rows, tabs = {}, {}
local kind, page, total, entries, incoming = "S", 0, 0, {}, {}
local curator = false           -- opened by speaking to him
local salvageOpen = true
local selected
local busy = false              -- a salvage or gift is on its way
local waiting = 0               -- seconds left to redraw for items the client doesn't know yet

local function shown(region, on) if on then region:Show() else region:Hide() end end
local function send(body) SendAddonMessage(PFX_OUT, body, "WHISPER", UnitName("player")) end
local function say(text) DEFAULT_CHAT_FRAME:AddMessage("|cffe8c46bSalvage:|r " .. text) end

-- Item info -----------------------------------------------------------------------------------------------------------
-- Asking a tooltip for an item makes the client load it.
local loader = CreateFrame("GameTooltip", "EsteriaCuratorLoader", UIParent, "GameTooltipTemplate")
local function info(link)
    local name, _, quality = GetItemInfo(link)
    if not name then
        loader:SetOwner(UIParent, "ANCHOR_NONE")
        loader:SetHyperlink(link)
        waiting = 3
    end
    return name or "...", quality or 1
end

local function qualityColor(quality)
    local c = ITEM_QUALITY_COLORS and ITEM_QUALITY_COLORS[quality]
    if c then return c.r, c.g, c.b end
    return unpack(ES.TEXT)
end

local function yieldText(entry, near)
    if entry.dust == 0 then return "Part of its materials" end
    if not near then return entry.dust .. " Relic Dust" end
    local low, high = math.floor(entry.dust * BONUS / 100), math.ceil(entry.dust * BONUS / 100)
    return (low == high and low or low .. " or " .. high) .. " Relic Dust"
end

-- Messages ------------------------------------------------------------------------------------------------------------
local function parseItem(text)
    local guid, dust, upgraded, link = text:match("^(%d+),(%d+),(%d),(item:[%-%d:]+)$")
    if not guid then return end
    return { id = tonumber(guid), dust = tonumber(dust), upgraded = upgraded == "1", link = link }
end

local function parseExhibit(text)
    local id, item, donor, maker, name = text:match("^(%d+),(%d+),([^,]*),([^,]*),(.*)$")
    if not id then return end
    return { id = tonumber(id), link = ("item:%s:0:0:0:0:0:0:%s:%d"):format(item, id, UnitLevel("player")), donor = donor,
             maker = maker, name = name }
end

local function request(newKind, newPage)
    send(("L:%s:%d"):format(newKind, math.max(0, newPage)))
end

-- Asking first --------------------------------------------------------------------------------------------------------
StaticPopupDialogs.ESTERIA_CURATOR_SALVAGE = {
    text = "Salvage %s?\n\nYou get: %s\n\nThis can't be undone. Any gems in it come back to you. Its upgrades, look and enchants are lost.",
    button1 = YES, button2 = NO, timeout = 0, whileDead = 1, hideOnEscape = 1, showAlert = 1, preferredIndex = 3,
    OnAccept = function(_, data)
        busy = true
        send(("S:%d:%d"):format(data.id, data.near and 1 or 0))
    end,
}
StaticPopupDialogs.ESTERIA_CURATOR_GIVE = {
    text = "Give %s to the museum?\n\nYou lose it for good and get nothing for it. Everyone can see it there, with your name.",
    button1 = YES, button2 = NO, timeout = 0, whileDead = 1, hideOnEscape = 1, showAlert = 1, preferredIndex = 3,
    OnAccept = function(_, data) busy = true; send("G:" .. data.id) end,
}

local function askSalvage(entry, near)
    local name, quality = info(entry.link)
    local _, _, _, color = GetItemQualityColor(quality)
    local popup = StaticPopup_Show("ESTERIA_CURATOR_SALVAGE",
        "|c" .. (color or "ffffffff"):gsub("|c", "") .. name .. "|r" .. (entry.upgraded and " (upgraded)" or ""), yieldText(entry, near))
    if popup then popup.data = { id = entry.id, near = near } end
end

local function askGive(entry)
    local popup = StaticPopup_Show("ESTERIA_CURATOR_GIVE", (info(entry.link)))
    if popup then popup.data = { id = entry.id } end
end

-- Window --------------------------------------------------------------------------------------------------------------
local function flat(parent, width, height, text, primary)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(width, height)
    ES.Solid(b, "BACKGROUND", primary and { 0.36, 0.25, 0.06 } or ES.INK, 0.95):SetAllPoints()
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0); b.glow:SetAllPoints()
    b.lines = ES.Border(b, primary and ES.GOLD or ES.GOLD_DIM)
    b.label = ES.Text(b, 11, primary and { 1, 0.92, 0.7 } or ES.TEXT)
    b.label:SetPoint("CENTER", 0, 1); b.label:SetText(text)
    b:SetScript("OnEnter", function(self) self.glow:SetAlpha(0.12) end)
    b:SetScript("OnLeave", function(self) self.glow:SetAlpha(0) end)
    b.Active = function(self, on)
        if on then self:Enable() else self:Disable(); self.glow:SetAlpha(0) end
        self.label:SetAlpha(on and 1 or 0.35)
    end
    return b
end

local function paint()
    for _, tab in ipairs(tabs) do
        local on = tab.kind == kind
        shown(tab, curator)
        ES.Tint(tab.lines, on and ES.GOLD or ES.GOLD_DIM, on and 1 or 0.6)
        tab.label:SetTextColor(unpack(on and ES.GOLD or ES.TEXT))
    end
    frame.title:SetText(curator and "The Curator" or "Salvage")
    frame.sub:SetText(kind == "S" and (curator and "He gets 10% more Relic Dust out of everything you bring him."
        or "Visit the Curator in Stormwind, Orgrimmar or Dalaran for 10% more Relic Dust, and to see the museum.")
        or kind == "D" and "Signed work and gear with a history. Gifts are for good."
        or "Given by the people of Esteria, newest first.")

    for i, row in ipairs(rows) do
        local entry = entries[i]
        row.entry = entry
        shown(row, entry ~= nil)
        if entry then
            local name, quality = info(entry.link)
            row.icon:SetTexture(GetItemIcon(tonumber(entry.link:match("item:(%d+)"))) or "Interface\\Icons\\INV_Misc_QuestionMark")
            row.name:SetText(kind == "M" and entry.name ~= "" and entry.name or name)
            row.name:SetTextColor(qualityColor(quality))
            row.note:SetText(kind == "S" and yieldText(entry, curator) or kind == "M" and
                (entry.donor ~= "" and "Given by " .. entry.donor or "Given by someone long gone") or "")
            row.wash:SetAlpha(selected == entry and 0.14 or 0)
            row.on = selected == entry
        end
    end
    shown(frame.empty, #entries == 0)
    frame.empty:SetText(kind == "S" and not salvageOpen and "Salvage is closed at the moment." or PAGES[kind].empty)
    local pages = math.max(1, math.ceil(total / ROWS))
    pager.text:SetText(("%d of %d"):format(page + 1, pages))
    pager.back:Active(page > 0); pager.next:Active(page + 1 < pages)
    shown(pager, pages > 1)

    shown(frame.pane, selected ~= nil); shown(action, selected ~= nil and kind ~= "M")
    if not selected then return end
    local name, quality = info(selected.link)
    local pane = frame.pane
    pane.name:SetText(kind == "M" and selected.name ~= "" and selected.name or name)
    pane.name:SetTextColor(qualityColor(quality))
    if kind == "S" then
        pane.big:SetText(yieldText(selected, curator))
        pane.text:SetText((selected.upgraded and "|cfff26b5cThis item is upgraded. The upgrades would be lost.|r\n" or "") ..
            "Any gems in it come back to you.")
    elseif kind == "D" then
        pane.big:SetText("")
        pane.text:SetText("It goes on display with your name. You get nothing for it.")
    else
        pane.big:SetText(selected.name ~= "" and name or "")
        pane.text:SetText((selected.maker ~= "" and "Made by " .. selected.maker .. "\n" or "") ..
            "Given by " .. (selected.donor ~= "" and selected.donor or "someone long gone"))
    end
    action.label:SetText(kind == "S" and "Salvage" or "Give")
    action:Active(not busy)
end

local function dress()
    -- A step back, or heads leave the frame. SetUnit fits the camera to where the model stands, so not before it.
    model:SetPosition(0, 0, 0); model:SetUnit("player"); model:SetPosition(-0.6, 0, 0)
    if selected then model:TryOn(selected.link) end
end

local function select(entry) selected = entry; paint(); dress() end

local function show(newKind)
    StaticPopup_Hide("ESTERIA_CURATOR_SALVAGE"); StaticPopup_Hide("ESTERIA_CURATOR_GIVE")
    kind, page, total, entries, incoming, selected, busy = newKind, 0, 0, {}, {}, nil, false
    message:SetText("")
    paint(); dress()
    request(kind, 0)
end

local function build()
    frame = CreateFrame("Frame", "EsteriaCuratorFrame", UIParent)
    frame:SetSize(W, H); frame:SetPoint("CENTER")
    frame:SetFrameStrata("DIALOG"); frame:SetToplevel(true); frame:EnableMouse(true); frame:SetMovable(true)
    frame:SetClampedToScreen(true); frame:RegisterForDrag("LeftButton")
    frame:SetScript("OnDragStart", frame.StartMoving)
    frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
    ES.ScaleGrip(frame, "curator")
    frame:Hide()
    tinsert(UISpecialFrames, "EsteriaCuratorFrame")
    ES.Solid(frame, "BACKGROUND", ES.INK, 0.98):SetAllPoints(); ES.Border(frame, ES.GOLD)
    frame.title = ES.Text(frame, 18, ES.GOLD); frame.title:SetPoint("TOPLEFT", 18, -12)
    frame.sub = ES.Text(frame, 10, ES.MUTED); frame.sub:SetPoint("TOPLEFT", 18, -34)
    CreateFrame("Button", nil, frame, "UIPanelCloseButton"):SetPoint("TOPRIGHT", 2, 2)
    for i, each in ipairs(ORDER) do
        local tab = flat(frame, 130, 24, PAGES[each].tab)
        tab.kind = each
        tab:SetPoint("TOPLEFT", 14 + (i - 1) * 136, -54)
        tab:SetScript("OnClick", function(self) PlaySound("igMainMenuOptionCheckBoxOn"); show(self.kind) end)
        tabs[i] = tab
    end

    local list = CreateFrame("Frame", nil, frame)
    list:SetPoint("TOPLEFT", 14, -TOP); list:SetSize(LIST_W, ROWS * ROW_H)
    ES.Solid(list, "BACKGROUND", { 0.06, 0.07, 0.10 }, 0.95):SetAllPoints(); ES.Border(list, ES.GOLD_DIM, 0.7)
    local function turn(by)
        local pages = math.ceil(total / ROWS)
        if page + by >= 0 and page + by < pages then request(kind, page + by) end
    end
    list:EnableMouseWheel(true)
    list:SetScript("OnMouseWheel", function(_, delta) turn(-delta) end)
    for i = 1, ROWS do
        local row = CreateFrame("Button", nil, list)
        row:SetSize(LIST_W, ROW_H); row:SetPoint("TOPLEFT", 0, -(i - 1) * ROW_H)
        row.wash = ES.Solid(row, "BORDER", ES.GOLD, 0); row.wash:SetAllPoints()
        row.icon = row:CreateTexture(nil, "ARTWORK"); row.icon:SetSize(28, 28); row.icon:SetPoint("LEFT", 4, 0)
        row.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
        row.name = ES.Text(row, 11, ES.TEXT); row.name:SetPoint("TOPLEFT", 40, -5); row.name:SetPoint("RIGHT", -6, 0)
        row.name:SetJustifyH("LEFT"); row.name:SetHeight(12)
        row.note = ES.Text(row, 10, ES.MUTED); row.note:SetPoint("BOTTOMLEFT", 40, 4)
        row:SetScript("OnClick", function(self)
            if IsModifiedClick("CHATLINK") then
                local _, link = GetItemInfo(self.entry.link)
                if link then ChatEdit_InsertLink(link) end
                return
            end
            PlaySound("igMainMenuOptionCheckBoxOn"); message:SetText(""); select(self.entry)
        end)
        row:SetScript("OnEnter", function(self)
            if not self.on then self.wash:SetAlpha(0.06) end
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT"); GameTooltip:SetHyperlink(self.entry.link); GameTooltip:Show()
        end)
        row:SetScript("OnLeave", function(self) if not self.on then self.wash:SetAlpha(0) end; GameTooltip:Hide() end)
        rows[i] = row
    end
    frame.empty = ES.Text(list, 11, ES.MUTED); frame.empty:SetPoint("CENTER"); frame.empty:SetWidth(LIST_W - 50)

    pager = CreateFrame("Frame", nil, frame); pager:SetSize(LIST_W, 24); pager:SetPoint("TOPLEFT", list, "BOTTOMLEFT", 0, -6)
    pager.back = flat(pager, 60, 22, "Back"); pager.back:SetPoint("LEFT")
    pager.next = flat(pager, 60, 22, "Next"); pager.next:SetPoint("RIGHT")
    pager.text = ES.Text(pager, 11, ES.MUTED); pager.text:SetPoint("CENTER")
    pager.back:SetScript("OnClick", function() turn(-1) end)
    pager.next:SetScript("OnClick", function() turn(1) end)

    model = CreateFrame("DressUpModel", nil, frame)
    model:SetPoint("TOPLEFT", list, "TOPRIGHT", 14, 0); model:SetSize(PANE_W, 220)
    ES.Border(model, ES.GOLD_DIM, 0.7)
    model:EnableMouse(true)
    model:SetScript("OnMouseDown", function(self) self.from = GetCursorPosition() end)
    model:SetScript("OnMouseUp", function(self) self.from = nil end)
    model:SetScript("OnUpdate", function(self)
        if not self.from then return end
        local x = GetCursorPosition()
        self.facing = (self.facing or 0) + (x - self.from) * 0.01
        self.from = x
        self:SetFacing(self.facing)
    end)

    local pane = CreateFrame("Frame", nil, frame)
    pane:SetPoint("TOPLEFT", model, "BOTTOMLEFT", 0, -10); pane:SetSize(PANE_W, 90)
    pane.name = ES.Text(pane, 14, ES.TEXT); pane.name:SetPoint("TOPLEFT"); pane.name:SetWidth(PANE_W); pane.name:SetJustifyH("LEFT")
    pane.big = ES.Text(pane, 13, ES.GOLD); pane.big:SetPoint("TOPLEFT", pane.name, "BOTTOMLEFT", 0, -6)
    pane.text = ES.Text(pane, 11, ES.MUTED); pane.text:SetPoint("TOPLEFT", pane.big, "BOTTOMLEFT", 0, -6)
    pane.text:SetWidth(PANE_W); pane.text:SetJustifyH("LEFT")
    frame.pane = pane

    action = flat(frame, 120, 28, "Salvage", true); action:SetPoint("BOTTOMRIGHT", -24, 12)
    action:SetScript("OnClick", function()
        if not selected or busy then return end
        if kind == "S" then askSalvage(selected, curator) else askGive(selected) end
    end)
    message = ES.Text(frame, 11, ES.GOOD); message:SetPoint("BOTTOMRIGHT", action, "BOTTOMLEFT", -12, 4)
    message:SetWidth(PANE_W - 150); message:SetJustifyH("LEFT")

    frame:SetScript("OnShow", function() PlaySound("igCharacterInfoOpen") end)
    frame:SetScript("OnHide", function() PlaySound("igCharacterInfoClose"); GameTooltip:Hide() end)
    frame:SetScript("OnUpdate", function(_, elapsed)
        if waiting <= 0 then return end
        local before = math.ceil(waiting * 2)
        waiting = waiting - elapsed
        if math.ceil(waiting * 2) < before then
            local left = waiting
            paint()
            waiting = left      -- items that never load don't keep this going
        end
    end)
end

local function open(near)
    if not frame then build() end
    curator = near
    show("S")
    frame:Show()
end

-- Salvage only, away from the Curator.
function EsteriaCurator_Open()
    if frame and frame:IsShown() then frame:Hide() else open(false) end
end

-- Salvage one carried item by its guid; the server answers whether it can be, then the player is asked.
function EsteriaCurator_Ask(guid) send("Q:" .. guid) end

-- What the server says ------------------------------------------------------------------------------------------------
local function tell(text, bad)
    if frame and frame:IsShown() then
        message:SetTextColor(unpack(bad and ES.BAD or ES.GOOD)); message:SetText(text)
    else
        say(text)
    end
end

-- After something left the bags: the page again, wherever it now ends.
local function again()
    busy = false
    if frame and frame:IsShown() then request(kind, page) end
end

local handlers = {}
function handlers.OPEN(body) salvageOpen = body == "1"; open(true) end
function handlers.B(body)
    local k, p, t = body:match("^(%a):(%d+):(%d+)$")
    incoming = { kind = k, page = tonumber(p), total = tonumber(t) }
end
function handlers.R(body)
    local k, list = body:match("^(%a):(.*)$")
    if k ~= incoming.kind then return end
    for text in list:gmatch("[^;]+") do
        incoming[#incoming + 1] = (k == "M" and parseExhibit or parseItem)(text)
    end
end
function handlers.E(k)
    if not frame or k ~= kind or k ~= incoming.kind then return end     -- an answer for the page left behind
    page, total = incoming.page, incoming.total
    local old = selected and selected.id
    entries, selected = incoming, nil
    for _, entry in ipairs(entries) do if entry.id == old then selected = entry end end
    select(selected or entries[1])
end
function handlers.Q(body)
    local entry = parseItem(body)
    if entry then askSalvage(entry, curator and frame:IsShown() and true or false) end
end
function handlers.S(body)
    local got = {}
    for item, count in body:gmatch("(%d+),(%d+)") do
        got[#got + 1] = count .. " " .. (tonumber(item) == DUST and "Relic Dust" or (info("item:" .. item)))
    end
    PlaySound("igQuestListComplete")
    tell(#got > 0 and "You got " .. table.concat(got, ", ") .. "." or "Nothing of it could be saved.")
    again()
end
function handlers.G() PlaySound("igQuestListComplete"); tell("The museum thanks you. Your gift is on display."); again() end
function handlers.X(body) tell(body, true); again() end
function handlers.C()
    busy = false
    if frame then frame:Hide() end
    say("You are too far away from the Curator.")
end

local events = CreateFrame("Frame")
events:RegisterEvent("PLAYER_ENTERING_WORLD")
events:RegisterEvent("CHAT_MSG_ADDON")
events:SetScript("OnEvent", function(_, event, prefix, body, _, sender)
    if event == "PLAYER_ENTERING_WORLD" then send("HI"); return end
    if prefix ~= PFX_IN or sender ~= UnitName("player") then return end
    local head, rest = body:match("^(%u+):?(.*)$")
    if head and handlers[head] then handlers[head](rest) end
end)

SLASH_ESTERIACURATOR1 = "/salvage"
SlashCmdList.ESTERIACURATOR = EsteriaCurator_Open
