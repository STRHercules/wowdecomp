-- Friendly, Gold and Blood Duels: the challenge and rules windows, the result with a rematch, and the Duels tab of the
-- PvP window. The portrait menu entries are in our UnitPopup.lua (Tools/EsteriaShell/build_shell_mpq.py).
-- The realm holds the stakes and decides everything (EsteriaWoW mod-esteria-duels, which documents the messages).
local ES, Kit = EsteriaStyle, EsteriaCrimeKit
local panel, heading, band, button, money = Kit.panel, Kit.heading, Kit.band, Kit.button, Kit.money
local PREFIX = "EsteriaDuel"
local FRIENDLY, GOLD, BLOOD = 0, 1, 2
local MAX_GOLD = 100000

local TYPES = {
    [FRIENDLY] = { name = "Friendly Duel", color = { 0.55, 0.85, 0.5 }, rules = {
        "Nobody dies and nothing is at stake.",
        "It ends at 1 health, when someone types /forfeit, or after 10 seconds too far from the flag.",
    } },
    [GOLD] = { name = "Gold Duel", color = { 1, 0.78, 0.25 }, rules = {
        "You both put in the same stake before the countdown. The winner takes it all. There is no fee.",
        "Nobody dies. You lose at 1 health, by typing /forfeit, by staying too far from the flag for 10 seconds, " ..
            "or by leaving the game.",
        "Both stakes go back if another player hurts or heals either of you, or if a monster kills one of you.",
        "After a server restart, both stakes come back by mail.",
    } },
    [BLOOD] = { name = "Blood Duel", color = { 0.77, 0.12, 0.12 }, rules = {
        "This duel is to the death. You resurrect as usual.",
        "The kill is not murder: no Wanted status, no bounty, no ear and nothing dropped.",
        "Typing /forfeit, staying too far from the flag for 10 seconds, or leaving the game is a loss.",
        "Nobody wins if another player hurts or heals either of you, or if a monster kills one of you.",
        "Wins rank once per opponent per day. The season's leader is |cffc41f1fthe Bloody|r.",
    } },
}

local function send(body) SendAddonMessage(PREFIX, body, "WHISPER", UnitName("player")) end
local function shown(region, on) if on then region:Show() else region:Hide() end end
local function tell(text)
    UIErrorsFrame:AddMessage(text, 1, 0.82, 0)
    DEFAULT_CHAT_FRAME:AddMessage(text, 1, 0.82, 0)
end

-- Terms ------------------------------------------------------------------------------------------------------------
-- One window for every step before the fight. mode: "challenge" (choosing the terms), "waiting" (for the other side),
-- "offer" (a Gold or Blood challenge to answer), "friendly" (a stock duel request to answer).
local terms, typedStart

local function stakeCopper()
    return math.min(tonumber(terms.stake:GetText()) or 0, MAX_GOLD) * 10000
end

local function paintStake()
    local copper = terms.mode == "challenge" and stakeCopper() or terms.copper
    terms.pot:SetText("Each side  " .. money(copper) .. "\nWinner takes  " .. money(copper * 2))
    local affordable = terms.kind ~= GOLD or terms.mode == "waiting" or (copper > 0 and GetMoney() >= copper)
    terms.yes:Active(affordable)
end

-- Closes the window without sending an answer.
local function closeTerms()
    if not terms then return end
    terms.mode = nil
    terms:Hide()
end

local function refuse()
    local mode = terms.mode
    terms.mode = nil
    if mode == "waiting" then send("cancel")
    elseif mode == "offer" then send("decline\t" .. terms.id)
    elseif mode == "friendly" then CancelDuel() end
    terms:Hide()
end

local function agree()
    local mode = terms.mode
    if mode == "challenge" then
        send(("offer\t%d\t%d\t%s"):format(terms.kind, terms.kind == GOLD and stakeCopper() or 0, terms.name))
    elseif mode == "offer" then
        send("accept\t" .. terms.id)
    elseif mode == "friendly" then
        AcceptDuel()
    end
    closeTerms()
end

local function buildTerms()
    terms = panel(UIParent, 420, 300)
    terms:SetPoint("CENTER", UIParent, "CENTER", 0, 110)
    terms:SetFrameStrata("DIALOG"); terms:EnableMouse(true); terms:Hide()
    terms.band = band(terms, 64, 1, 1, 1)
    terms.title = heading(terms, "", 16); terms.title:SetPoint("TOP", 0, -16)
    terms.who = ES.Text(terms, 13, ES.TEXT); terms.who:SetPoint("TOP", 0, -42); terms.who:SetWidth(380)
    terms.stake = Kit.editBox(terms, 110, true); terms.stake:SetPoint("TOPLEFT", 24, -78); terms.stake:SetMaxLetters(6)
    terms.stake:SetScript("OnTextChanged", function() if terms.mode then paintStake() end end)
    terms.stake:SetScript("OnEnterPressed", function() if terms.yes:IsEnabled() == 1 then agree() end end)
    terms.unit = ES.Text(terms, 12, ES.GOLD); terms.unit:SetPoint("LEFT", terms.stake, "RIGHT", 8, 0)
    terms.unit:SetText("gold")
    terms.pot = ES.Text(terms, 13, ES.GOLD); terms.pot:SetJustifyH("LEFT")
    terms.rules = ES.Text(terms, 12, ES.TEXT); terms.rules:SetWidth(372); terms.rules:SetJustifyH("LEFT")
    terms.timer = ES.Text(terms, 11, ES.MUTED); terms.timer:SetPoint("BOTTOM", 0, 58)
    terms.yes = button(terms, 180, "", true, 34); terms.yes:SetPoint("BOTTOMLEFT", 22, 16)
    terms.yes:SetScript("OnClick", agree)
    terms.no = button(terms, 180, "", false, 34); terms.no:SetPoint("BOTTOMRIGHT", -22, 16)
    terms.no:SetScript("OnClick", refuse)
    terms:SetScript("OnUpdate", function(self)
        if not self.expires then return end
        local left = math.max(0, math.ceil(self.expires - GetTime()))
        if left == self.left then return end
        self.left = left
        self.timer:SetText(left .. " seconds left")
        if left == 0 then refuse() end
    end)
    -- Escape answers no; hiding the whole interface does not.
    terms:SetScript("OnHide", function(self) if self.mode and UIParent:IsShown() then refuse() end end)
    terms:SetScript("OnEvent", function(self) if self.mode then paintStake() end end)
    terms:RegisterEvent("PLAYER_MONEY")
    EsteriaDuelTerms = terms
    tinsert(UISpecialFrames, "EsteriaDuelTerms")
end

local LABELS = {
    challenge = { "Challenge %s to a duel", "Send Challenge", "Cancel" },
    waiting = { "Waiting for %s to answer", nil, "Withdraw" },
    offer = { "%s challenges you", "Accept", "Decline" },
    friendly = { "%s challenges you", "Accept", "Decline" },
}

local function showTerms(mode, kind, name, copper, id, seconds)
    if not terms then buildTerms() end
    if terms.mode then refuse() end
    local look, label = TYPES[kind], LABELS[mode]
    terms.mode, terms.kind, terms.name, terms.copper, terms.id = mode, kind, name, copper or 0, id
    terms.expires, terms.left = seconds and GetTime() + seconds, nil
    terms.band:SetGradientAlpha("VERTICAL", look.color[1], look.color[2], look.color[3], 0,
                                look.color[1], look.color[2], look.color[3], 0.4)
    terms.title:SetText(look.name:upper()); terms.title:SetTextColor(unpack(look.color))
    terms.who:SetText(label[1]:format("|cffffffff" .. name .. "|r"))
    terms.timer:SetText("")

    local choosing, wager = mode == "challenge" and kind == GOLD, kind == GOLD
    shown(terms.stake, choosing); shown(terms.unit, choosing); shown(terms.pot, wager)
    terms.pot:ClearAllPoints()
    terms.pot:SetPoint("TOPLEFT", choosing and 200 or 24, -76)
    terms.rules:SetText("- " .. table.concat(look.rules, "\n- "))
    terms.rules:ClearAllPoints()
    terms.rules:SetPoint("TOPLEFT", 24, wager and -122 or -74)
    terms:SetHeight((wager and 122 or 74) + terms.rules:GetStringHeight() + 84)

    shown(terms.yes, label[2] ~= nil)
    if label[2] then terms.yes.label:SetText(label[2]) end
    terms.no.label:SetText(label[3])
    if choosing then terms.stake:SetText("10") end
    paintStake()
    terms:Show()
    if choosing then terms.stake:SetFocus(); terms.stake:HighlightText() end
end

local function challenge(kind, name)
    if kind == FRIENDLY then StartDuel(name, 1) else showTerms("challenge", kind, name) end
end

if hooksecurefunc and UnitPopup_OnClick then
    hooksecurefunc("UnitPopup_OnClick", function(self)
        local kind = self and (self.value == "DUEL_GOLD" and GOLD or self.value == "DUEL_BLOOD" and BLOOD)
        if not kind then return end
        local menu = UIDROPDOWNMENU_INIT_MENU or {}
        local name = menu.name or (menu.unit and UnitName(menu.unit))
        if name then challenge(kind, name) end
    end)
end

-- Result -----------------------------------------------------------------------------------------------------------
local result
local OUTCOMES = {
    W = { "Victory", { 0.55, 0.85, 0.5 } }, L = { "Defeat", { 0.95, 0.3, 0.22 } }, V = { "No winner", { 0.75, 0.75, 0.75 } },
}

local function buildResult()
    result = panel(UIParent, 380, 222)
    result:SetPoint("TOP", UIParent, "TOP", 0, -130)
    result:SetFrameStrata("DIALOG"); result:EnableMouse(true); result:Hide()
    result.band = band(result, 60, 1, 1, 1)
    result.title = heading(result, "", 18); result.title:SetPoint("TOP", 0, -14)
    result.detail = ES.Text(result, 12, ES.TEXT); result.detail:SetPoint("TOP", 0, -40); result.detail:SetWidth(350)
    result.cells = {}
    for r, label in ipairs({ "", "Damage", "Healing" }) do
        local y = -84 - (r - 1) * 24
        local name = ES.Text(result, 12, ES.MUTED); name:SetPoint("TOPLEFT", 26, y); name:SetText(label)
        local mine = ES.Text(result, 13, r == 1 and ES.GOLD_DIM or ES.TEXT); mine:SetPoint("TOPLEFT", 130, y)
        local theirs = ES.Text(result, 13, r == 1 and ES.GOLD_DIM or ES.TEXT); theirs:SetPoint("TOPLEFT", 250, y)
        result.cells[r] = { mine, theirs }
    end
    result.cells[1][1]:SetText("You")
    result.again = button(result, 160, "Rematch", true, 32); result.again:SetPoint("BOTTOMLEFT", 22, 14)
    result.again:SetScript("OnClick", function()
        local r = result.last
        result:Hide()
        if r.kind == FRIENDLY then challenge(FRIENDLY, r.name)
        else send(("offer\t%d\t%d\t%s"):format(r.kind, r.copper, r.name)) end
    end)
    local close = button(result, 160, "Close", false, 32); close:SetPoint("BOTTOMRIGHT", -22, 14)
    close:SetScript("OnClick", function() result:Hide() end)
    EsteriaDuelResult = result
    tinsert(UISpecialFrames, "EsteriaDuelResult")
end

local function showResult(f)
    if not result then buildResult() end
    local kind, outcome, copper, name = tonumber(f[2]), f[3], tonumber(f[4]), f[5]
    local look, fled = OUTCOMES[outcome], f[11] == "1"
    result.last = { kind = kind, name = name, copper = copper }
    result.band:SetGradientAlpha("VERTICAL", look[2][1], look[2][2], look[2][3], 0, look[2][1], look[2][2], look[2][3], 0.35)
    result.title:SetText(look[1]:upper()); result.title:SetTextColor(unpack(look[2]))
    local text = TYPES[kind].name .. " with " .. name
    if fled then text = text .. (outcome == "W" and ". They left the duel." or ". You left the duel.") end
    if kind == GOLD then
        text = text .. "\n" .. (outcome == "W" and "You won " .. money(copper) .. " and got your stake back" or
            outcome == "L" and "You lost " .. money(copper) or "Your " .. money(copper) .. " came back") ..
            (f[10] == "1" and ", by mail" or "")
    end
    result.detail:SetText(text)
    result.cells[1][2]:SetText(name)
    result.cells[2][1]:SetText(f[6]); result.cells[2][2]:SetText(f[8])
    result.cells[3][1]:SetText(f[7]); result.cells[3][2]:SetText(f[9])
    result:Show()
end

-- The Duels tab ----------------------------------------------------------------------------------------------------
local boards, totals, history = { {}, {}, {} }, {}, {}
local pending = { T1 = {}, T2 = {}, T3 = {}, M = {}, H = {} }

local function buildPane(p)
    p.boards = {
        Kit.boardColumn(p, "Blood wins this season", "Interface\\Icons\\Ability_DualWield", TYPES[BLOOD].color),
        Kit.boardColumn(p, "Blood wins, all time", "Interface\\Icons\\INV_Misc_Bone_Skull_01", TYPES[BLOOD].color),
        Kit.boardColumn(p, "Most gold won", "Interface\\Icons\\INV_Misc_Coin_02", TYPES[GOLD].color),
    }
    for i, c in ipairs(p.boards) do c:SetPoint("TOPLEFT", 20 + (i - 1) * 310, -16) end

    local mine = panel(p, 293, 276); mine:SetPoint("TOPLEFT", 20, -306)
    heading(mine, "Your duels"):SetPoint("TOPLEFT", 18, -16)
    p.stats = {}
    for i, label in ipairs({ "Friendly won / lost", "Gold won / lost", "Blood won / lost", "Gold balance" }) do
        local s = Kit.stat(mine, label, 250); s:SetPoint("TOPLEFT", 18, -46 - (i - 1) * 54)
        p.stats[i] = s
    end

    local last = panel(p, 603, 276); last:SetPoint("TOPLEFT", 330, -306)
    heading(last, "Your last duels"):SetPoint("TOPLEFT", 18, -16)
    p.list = Kit.list(last, 583, 28, 8, function(parent, w, h)
        local row = CreateFrame("Frame", nil, parent); row:SetSize(w, h)
        row.what = ES.Text(row, 12, ES.TEXT); row.what:SetPoint("LEFT", 12, 0)
        row.numbers = ES.Text(row, 11, ES.MUTED); row.numbers:SetPoint("LEFT", 300, 0)
        row.when = ES.Text(row, 11, ES.MUTED); row.when:SetPoint("RIGHT", -12, 0)
        return row
    end, function(row, item)
        local verb = item.outcome == "1" and "|cff8ad87fBeat|r " or item.outcome == "0" and "|cfff24d38Lost to|r " or "No winner with "
        row.what:SetText(verb .. item.name .. "  |cff99978c" .. TYPES[item.kind].name .. "|r" ..
            (item.copper > 0 and "  " .. money(item.copper) or ""))
        row.numbers:SetText(item.damage .. " damage, " .. item.healing .. " healing")
        row.when:SetText(date("%b %d  %H:%M", item.time))
    end)
    p.list:SetPoint("TOPLEFT", 10, -42)
    p.list.empty:SetText("Duels you finish are listed here.")

    p:SetScript("OnShow", function() send("top"); send("record") end)
end

local function paintPane(p)
    for i, c in ipairs(p.boards) do
        Kit.fillBoard(c, boards[i], function(value) return i == 3 and money(value) or value end)
    end
    -- The realm sorts ties, so the first name is the title holder.
    local leader = boards[1][1]
    if leader then p.boards[1].rows[1].name:SetText(leader.name .. " |cffc41f1fthe Bloody|r") end
    for kind = FRIENDLY, BLOOD do
        local t = totals[kind] or { 0, 0 }
        p.stats[kind + 1].value:SetText(t[1] .. " / " .. t[2])
    end
    local gold = totals[GOLD] or { 0, 0, 0, 0 }
    local balance = gold[3] - gold[4]
    p.stats[4].value:SetText((balance < 0 and "-" or "") .. money(math.abs(balance)))
    p.list.data = history; p.list:Refresh()
end

tinsert(Kit.panes, { "Duels", buildPane, paintPane })

-- Messages ---------------------------------------------------------------------------------------------------------
-- Our window answers stock duel requests, so the stock popup must not open as well.
UIParent:UnregisterEvent("DUEL_REQUESTED")

local events = CreateFrame("Frame")
events:RegisterEvent("CHAT_MSG_ADDON")
events:RegisterEvent("DUEL_REQUESTED")
events:RegisterEvent("DUEL_FINISHED")
events:SetScript("OnEvent", function(_, event, arg, message, channel, sender)
    if event == "DUEL_REQUESTED" then
        -- A Gold or Blood Duel plants the stock flag too, after both sides have already agreed.
        if typedStart and GetTime() - typedStart < 5 then typedStart = nil; return end
        PlaySound("igPlayerInvite")
        showTerms("friendly", FRIENDLY, arg, 0, nil, 60)
        return
    elseif event == "DUEL_FINISHED" then
        if terms and terms.mode == "friendly" then closeTerms() end
        return
    end
    if arg ~= PREFIX or channel ~= "WHISPER" or sender ~= UnitName("player") then return end

    local f = { strsplit("\t", message) }
    local kind = f[1]
    if kind == "O" or kind == "W" then
        if kind == "O" then PlaySound("igPlayerInvite") end
        showTerms(kind == "O" and "offer" or "waiting", tonumber(f[3]), f[5], tonumber(f[4]), f[2], tonumber(f[6]))
    elseif kind == "X" then
        if terms and (terms.mode == "waiting" or terms.mode == "offer") then closeTerms() end
        typedStart = nil
        tell(f[2])
    elseif kind == "S" then
        typedStart = GetTime()
        closeTerms()
        if result then result:Hide() end
    elseif kind == "R" then
        showResult(f)
    elseif kind == "T1" or kind == "T2" or kind == "T3" then
        table.insert(pending[kind], { name = f[2], value = tonumber(f[3]) or 0 })
    elseif kind == "M" then
        pending.M[tonumber(f[2])] = { tonumber(f[3]), tonumber(f[4]), tonumber(f[5]), tonumber(f[6]) }
    elseif kind == "H" then
        table.insert(pending.H, { kind = tonumber(f[2]), outcome = f[3], copper = tonumber(f[4]), name = f[5],
                                  time = tonumber(f[6]), damage = f[7], healing = f[8] })
    elseif kind == "E" then
        if f[2] == "M" then totals = pending.M
        elseif f[2] == "H" then history = pending.H
        else boards[tonumber(f[2]:sub(2))] = pending[f[2]] end
        pending[f[2]] = {}
        if EsteriaCrimeFrame and EsteriaCrimeFrame:IsShown() then EsteriaCrimeFrame.Refresh() end
    end
end)
