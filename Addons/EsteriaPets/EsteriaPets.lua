-- The account pet bank: every tamed pet of the account in one searchable list, with a sheet for the chosen one, its
-- individual values, its training and its past. And the Pet Codex: every species and which ones the account has recorded.
-- The Pet Bank spell opens the window, and it takes the Stable Master window's place. The second pet has its own small
-- frame (pet2.lua), and crate.lua tells what is in a Pet Crate. The server (mod-esteria-pets; its files describe the
-- messages) decides everything; this only shows its lists and sends requests.
local ES = EsteriaStyle
local PREFIX = "ESTPET"
local W, H = 780, 620
local LIST_W = 340
local ROWS, ROW_H = 14, 34
local ICONS = 10
local TREES = { [0] = "Ferocity", [1] = "Tenacity", [2] = "Cunning" }
local MOODS = { "Unhappy", "Content", "Happy" }
local ORDER = { A = 1, P = 2, S = 3, B = 4 }
local PLACES = { A = "With you", P = "Second", S = "Stable" }
local STATS, numbers = EsteriaPetStats, EsteriaPets_Numbers
local GIVES = {
    "Maximum health", "All damage done", "Armor", "Less magic damage taken", "Movement speed", "Healing received",
}
local BEST, MAX_RANK, MAX_RANKS, BAR_W = 31, 10, 25, 110
local PAST_LINES = 16
local KINDS = { "Beast", "Dragon", "Dragonkin", "Elemental", "Undead", "Demon", "Mechanical" }  -- bits 0 to 6

local frame, search, slider, count, model, message, action, pair, box, nameText, speciesText, factsText, skillsText
local petPart, statPart, pastPart, pastButton, codexPart, trainText, resetButton, placesText, trackButton, searchLabel, title, subtitle
local rows, icons, stats, tabs, past = {}, {}, {}, {}, {}
local pets, shown, incoming, sheets = {}, {}, nil, {}
local selected          -- pet number
local genes = {}        -- pet number -> values, ranks, percents, effort, earned, needed, out
local pasts = {}        -- pet number -> lines of EsteriaPets_History
local showPast = false  -- the sheet shows those instead of values and abilities
local mode = "pets"     -- or "codex"
local species           -- the chosen one in the codex
local known, seen = 0, {}   -- kinds this character can tame, as bits; recorded species
local busy = false      -- a move is on its way
local ready = false     -- the server has sent a list, so the bank exists here
local atStable = false  -- the Stable Master window waits for that list

local function send(body) SendAddonMessage(PREFIX, body, "WHISPER", UnitName("player")) end
local function visible(region, on) if on then region:Show() else region:Hide() end end

local function find(id)
    for _, pet in ipairs(pets) do if pet.id == id then return pet end end
end

local function bySpecies(id)
    for _, entry in ipairs(EsteriaPetsCodex) do if entry[1] == id then return entry end end
end

local function has(place)
    for _, pet in ipairs(pets) do if pet.place == place then return true end end
end

local function levelText(pet)
    if pet.reached > pet.level then return "Level " .. pet.level .. " (reached " .. pet.reached .. ")" end
    return "Level " .. pet.level
end

local function move(how)
    local pet = find(selected)
    if not pet or busy then return end
    busy = true
    message:SetText("")
    action:Active(false)
    pair:Active(false)
    box:Active(false)
    PlaySound("igMainMenuOptionCheckBoxOn")
    send((how or pet.place ~= "B" and "store" or "take") .. "\t" .. pet.id)
end

-- Sheet ---------------------------------------------------------------------------------------------------------------
local function paintSkills()
    local spells = sheets[selected] or {}
    local used = 0
    for _, spell in ipairs(spells) do
        local name, _, texture = GetSpellInfo(spell)
        if name and used < ICONS then
            used = used + 1
            icons[used].spell = spell
            icons[used].texture:SetTexture(texture)
        end
    end
    for i, icon in ipairs(icons) do visible(icon, i <= used) end
    visible(skillsText, used > 0)
end

local function show(entry)
    if model.creature == entry then return end
    model.creature = entry
    model:ClearModel()
    model.waiting = entry ~= nil
end

local function paintGenes()
    local g = genes[selected]
    for i, stat in ipairs(stats) do
        visible(stat, g ~= nil)
        if g then
            stat.bar:SetWidth(math.max(1, BAR_W * g.values[i] / BEST))
            stat.bar:SetVertexColor(unpack(g.values[i] == BEST and ES.GOLD or g.values[i] > 20 and ES.GOOD or ES.MUTED))
            stat.value:SetText(g.values[i])
            stat.rank:SetText(g.ranks[i] > 0 and "+" .. g.ranks[i] or "")
            stat.percent:SetText(g.percents[i] .. "%")
            visible(stat.train, g.out and g.used < g.earned and g.ranks[i] < MAX_RANK)
        end
    end
    visible(trainText, g ~= nil)
    visible(resetButton, g ~= nil and g.out and g.used > 0)
    if not g then return end
    local text = "Trained " .. g.used .. " of " .. MAX_RANKS
    if g.earned > g.used then
        text = text .. "  ·  " .. (g.earned - g.used) .. " to spend" .. (g.out and "" or " once it is with you")
    elseif g.needed > 0 then
        text = text .. "  ·  next after " .. (g.needed - g.effort) .. " more effort"
    end
    trainText:SetText(text)
end

local function paintPast()
    local lines = pasts[selected] or {}
    visible(statPart, not showPast)
    visible(pastPart, showPast)
    visible(pastButton, find(selected) ~= nil)
    pastButton.label:SetText(showPast and "Stats" or "History")
    for i, line in ipairs(past) do
        line.label:SetText(lines[i] and lines[i][1] or "")
        line.value:SetText(lines[i] and lines[i][2] or "")
    end
end

local function paintSpecies()
    local entry = bySpecies(species)
    if not entry then
        nameText:SetText("")
        speciesText:SetText(known == 0 and "Learn Tame Beast or another taming ability in My Build first."
            or "Choose a species.")
        placesText:SetText("")
        return show(nil)
    end
    nameText:SetText(entry[4])
    speciesText:SetText(entry[3] .. (entry[2] ~= entry[3] and "  ·  " .. entry[2] or "")
        .. (entry[10] and "  ·  Exotic" or ""))
    placesText:SetText((seen[species] and "|cff8cd980Recorded|r" or "Not recorded yet: tame one or use "
        .. entry[2] .. " Lore on it.") .. "\nLevel " .. entry[6] .. (entry[7] > entry[6] and " to " .. entry[7] or "")
        .. (entry[9] > 1 and ", " .. entry[9] .. " kinds of creature" or "") .. "\nFound in: " .. entry[8])
    show(entry[5])
end

local function paintSheet()
    visible(petPart, mode == "pets")
    visible(codexPart, mode == "codex")
    if mode == "codex" then return paintSpecies() end
    local pet = find(selected)
    visible(action, pet ~= nil)
    visible(pair, pet ~= nil and pet.place == "B" and has("A"))
    visible(box, pet ~= nil)
    paintPast()
    if not pet then
        nameText:SetText("")
        speciesText:SetText(#pets == 0 and "Tame a creature and it will show up here." or "Choose a pet.")
        factsText:SetText("")
        show(nil)
        paintSkills()
        paintGenes()
        return
    end
    nameText:SetText(pet.name)
    speciesText:SetText(pet.species .. "  ·  " .. pet.family .. (pet.exotic and "  ·  Exotic" or ""))
    local facts = { levelText(pet) .. (pet.xp > 0 and ", " .. pet.xp .. "% to the next" or "") }
    if TREES[pet.tree] then facts[#facts + 1] = TREES[pet.tree] end
    facts[#facts + 1] = pet.alive and MOODS[pet.mood] or "Dead: call it and use Revive Pet"
    factsText:SetText(table.concat(facts, "  ·  "))
    action.label:SetText(pet.place == "B" and "Take out" or "Put in the bank")
    action:Active(not busy)
    pair:Active(not busy)
    box:Active(not busy)
    show(pet.entry)
    paintSkills()
    paintGenes()
end

-- List ----------------------------------------------------------------------------------------------------------------
local function chosen(item) return item.id == (mode == "codex" and species or selected) end

local function paintRows()
    local offset = math.floor(slider:GetValue() + 0.5)
    for i, row in ipairs(rows) do
        local item = shown[i + offset]
        row.item = item
        visible(row, item ~= nil)
        if item then
            row.name:SetText(item.name)
            if mode == "codex" then
                row.detail:SetText(item.family .. "  ·  " .. item.zones)
                row.place:SetText(seen[item.id] and "Recorded" or "")
            else
                row.detail:SetText(levelText(item) .. " " .. item.family)
                row.place:SetText(PLACES[item.place] or "")
            end
            row.wash:SetAlpha(chosen(item) and 0.14 or 0)
        end
    end
end

local function choose(id)
    if mode == "codex" then
        species = id
        local entry = bySpecies(id)
        if entry then send("look\t" .. entry[5]) end
    else
        selected = id
        if id and not sheets[id] then send("sheet\t" .. id) end
    end
    paintRows()
    paintSheet()
end

local function filter()
    local text = (search:GetText() or ""):lower()
    local total, recorded = 0, 0
    shown = {}
    local function consider(item, words)
        total = total + 1
        if words:lower():find(text, 1, true) then shown[#shown + 1] = item end
    end
    if mode == "codex" then
        local can = {}
        for i, kind in ipairs(KINDS) do can[kind] = math.floor(known / 2 ^ (i - 1)) % 2 == 1 end
        for _, e in ipairs(EsteriaPetsCodex) do
            if can[e[2]] then
                if seen[e[1]] then recorded = recorded + 1 end
                consider({ id = e[1], name = e[4], family = e[3], zones = e[8] },
                    e[4] .. " " .. e[3] .. " " .. e[2] .. " " .. e[8] .. (seen[e[1]] and " recorded" or " missing"))
            end
        end
        count:SetText(recorded .. " of " .. total)
    else
        for _, pet in ipairs(pets) do consider(pet, pet.name .. " " .. pet.species .. " " .. pet.family) end
        count:SetText(#shown == total and total .. (total == 1 and " pet" or " pets") or #shown .. " of " .. total)
    end
    slider:SetMinMaxValues(0, math.max(0, #shown - ROWS))
    visible(slider, #shown > ROWS)
    paintRows()
end

local function open(which)
    mode, shown = which, {}     -- the other list's rows must not be painted as this one's
    for name, tab in pairs(tabs) do tab.bg:SetAlpha(name == mode and 0.95 or 0.25) end
    local codex = mode == "codex"
    title:SetText(codex and "Pet Codex" or "Pet Bank")
    subtitle:SetText(codex and "Every species you can tame. Taming or using Lore records one for the whole account."
        or "Shared by every character on your account. Room for any number of pets.")
    searchLabel:SetText(codex and "Name, kind, zone or \"missing\"" or "Search name or kind")
    message:SetText("")
    search:SetText("")
    slider:SetValue(0)
    filter()
    paintSheet()
    send(codex and "codex" or "list")
end

-- Window --------------------------------------------------------------------------------------------------------------
local function button(parent, width, height, text)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(width, height)
    b.bg = ES.Solid(b, "BACKGROUND", { 0.36, 0.25, 0.06 }, 0.95)
    b.bg:SetAllPoints()
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0)
    b.glow:SetAllPoints()
    ES.Border(b, ES.GOLD)
    b.label = ES.Text(b, 13, { 1, 0.92, 0.7 })
    b.label:SetPoint("CENTER", 0, 1)
    b.label:SetText(text)
    b:SetScript("OnEnter", function(self) self.glow:SetAlpha(0.12) end)
    b:SetScript("OnLeave", function(self) self.glow:SetAlpha(0) end)
    function b:Active(on)
        if on then self:Enable() else self:Disable() end
        self.label:SetAlpha(on and 1 or 0.35)
        self.bg:SetAlpha(on and 0.95 or 0.5)
    end
    return b
end

local function buildList()
    local side = CreateFrame("Frame", nil, frame)
    side:SetPoint("TOPLEFT", 14, -64)
    side:SetPoint("BOTTOMLEFT", 14, 14)
    side:SetWidth(LIST_W)
    ES.Solid(side, "BACKGROUND", { 0.05, 0.06, 0.08 }, 0.9):SetAllPoints()
    ES.Border(side, ES.GOLD_DIM, 0.6)

    local box = CreateFrame("Frame", nil, side)
    box:SetPoint("TOPLEFT", 10, -10)
    box:SetSize(LIST_W - 110, 24)
    ES.Solid(box, "BACKGROUND", ES.INK, 0.9):SetAllPoints()
    ES.Border(box, ES.GOLD_DIM)
    search = CreateFrame("EditBox", "EsteriaPetsSearch", box)
    search:SetPoint("TOPLEFT", 8, 0)
    search:SetPoint("BOTTOMRIGHT", -8, 0)
    search:SetFont(ES.FONT, 12)
    search:SetAutoFocus(false)
    search:SetMaxLetters(40)
    searchLabel = ES.Text(box, 12, ES.MUTED)
    searchLabel:SetPoint("LEFT", 8, 0)
    search:SetScript("OnTextChanged", function(self)
        visible(searchLabel, (self:GetText() or "") == "")
        slider:SetValue(0)
        filter()
    end)
    search:SetScript("OnEscapePressed", function(self) self:SetText(""); self:ClearFocus() end)
    search:SetScript("OnEnterPressed", function(self) self:ClearFocus() end)
    count = ES.Text(side, 11, ES.MUTED)
    count:SetPoint("TOPRIGHT", -12, -17)

    slider = CreateFrame("Slider", "EsteriaPetsSlider", side)
    slider:SetPoint("TOPRIGHT", -8, -46)
    slider:SetPoint("BOTTOMRIGHT", -8, 10)
    slider:SetWidth(10)
    slider:SetOrientation("VERTICAL")
    ES.Solid(slider, "BACKGROUND", ES.INK, 0.9):SetAllPoints()
    slider:SetThumbTexture(ES.WHITE)
    local thumb = slider:GetThumbTexture()
    if thumb then thumb:SetVertexColor(unpack(ES.GOLD_DIM)); thumb:SetWidth(10); thumb:SetHeight(40) end
    slider:SetValueStep(1)
    slider:SetMinMaxValues(0, 0)
    slider:SetValue(0)
    slider:SetScript("OnValueChanged", paintRows)
    side:EnableMouseWheel(true)
    side:SetScript("OnMouseWheel", function(_, delta) slider:SetValue(slider:GetValue() - delta * 3) end)

    for i = 1, ROWS do
        local row = CreateFrame("Button", nil, side)
        row:SetSize(LIST_W - 36, ROW_H)
        row:SetPoint("TOPLEFT", 10, -46 - (i - 1) * (ROW_H + 1))
        row.wash = ES.Solid(row, "BACKGROUND", ES.GOLD, 0)
        row.wash:SetAllPoints()
        row.name = ES.Text(row, 13, ES.TEXT)
        row.name:SetPoint("TOPLEFT", 8, -4)
        row.detail = ES.Text(row, 10, ES.MUTED)
        row.detail:SetPoint("BOTTOMLEFT", 8, 4)
        row.detail:SetWidth(LIST_W - 120)
        row.detail:SetHeight(11)
        row.detail:SetJustifyH("LEFT")
        row.place = ES.Text(row, 10, ES.GOLD)
        row.place:SetPoint("RIGHT", -8, 0)
        row:SetScript("OnClick", function(self) if self.item then choose(self.item.id) end end)
        row:SetScript("OnDoubleClick", function(self)
            if self.item then choose(self.item.id) end
            if self.item and mode == "pets" then move() end
        end)
        row:SetScript("OnEnter", function(self)
            if self.item and not chosen(self.item) then self.wash:SetAlpha(0.06) end
        end)
        row:SetScript("OnLeave", function(self)
            self.wash:SetAlpha(self.item and chosen(self.item) and 0.14 or 0)
        end)
        rows[i] = row
    end
end

StaticPopupDialogs.ESTERIA_PET_FORGET = {
    text = "Make %s forget all its training for %d gold? You can spend the ranks again.",
    button1 = YES,
    button2 = NO,
    OnAccept = function(_, id) send("untrain\t" .. id) end,
    timeout = 0,
    whileDead = 1,
    hideOnEscape = 1,
}

local function buildStats(sheet)
    trainText = ES.Text(sheet, 10, ES.GOLD_DIM)
    trainText:SetPoint("BOTTOMLEFT", 14, 242)
    resetButton = button(sheet, 60, 16, "Forget")
    resetButton.label:SetFont(ES.FONT, 10)
    resetButton:SetPoint("BOTTOMRIGHT", -14, 240)
    resetButton:SetScript("OnClick", function()
        local pet = find(selected)
        if not pet then return end
        local dialog = StaticPopup_Show("ESTERIA_PET_FORGET", pet.name, pet.level)
        if dialog then dialog.data = pet.id end
    end)
    for i, name in ipairs(STATS) do
        local stat = CreateFrame("Frame", nil, sheet)
        stat:SetSize(372, 18)
        stat:SetPoint("BOTTOMLEFT", 14, 218 - (i - 1) * 19)
        stat:EnableMouse(true)
        local label = ES.Text(stat, 11, ES.TEXT)
        label:SetPoint("LEFT", 0, 0)
        label:SetText(name)
        local back = ES.Solid(stat, "BACKGROUND", ES.INK, 0.9)
        back:SetPoint("LEFT", 84, 0)
        back:SetSize(BAR_W, 8)
        stat.bar = ES.Solid(stat, "ARTWORK", ES.MUTED, 1)
        stat.bar:SetPoint("LEFT", 84, 0)
        stat.bar:SetSize(1, 8)
        stat.value = ES.Text(stat, 11, ES.TEXT)
        stat.value:SetPoint("LEFT", 202, 0)
        stat.rank = ES.Text(stat, 11, ES.GOLD)
        stat.rank:SetPoint("LEFT", 236, 0)
        stat.percent = ES.Text(stat, 11, ES.GOOD)
        stat.percent:SetPoint("RIGHT", -50, 0)
        stat.train = button(stat, 36, 16, "Train")
        stat.train.label:SetFont(ES.FONT, 10)
        stat.train:SetPoint("RIGHT", 0, 0)
        stat.train:SetScript("OnClick", function() send("train\t" .. selected .. "\t" .. i - 1) end)
        stat:SetScript("OnEnter", function(self)
            local g = genes[selected]
            if not g then return end
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
            GameTooltip:SetText(name)
            GameTooltip:AddLine(GIVES[i] .. ": " .. g.percents[i] .. "%", 1, 1, 1)
            GameTooltip:AddLine("Born with " .. g.values[i] .. " of " .. BEST .. ", worth up to 5%.", 0.7, 0.7, 0.7)
            GameTooltip:AddLine("Trained " .. g.ranks[i] .. " of " .. MAX_RANK .. ", 1% each.", 0.7, 0.7, 0.7)
            GameTooltip:Show()
        end)
        stat:SetScript("OnLeave", function() GameTooltip:Hide() end)
        stats[i] = stat
    end
end

local function buildPast(sheet)
    for i = 1, PAST_LINES do
        local x, y = i > PAST_LINES / 2 and 208 or 14, 220 - (i - 1) % (PAST_LINES / 2) * 21
        local line = { label = ES.Text(sheet, 11, ES.MUTED), value = ES.Text(sheet, 11, ES.TEXT) }
        line.label:SetPoint("BOTTOMLEFT", x, y)
        line.value:SetPoint("BOTTOMRIGHT", sheet, "BOTTOMLEFT", x + 178, y)
        past[i] = line
    end
end

local function buildCodexPart(sheet)
    placesText = ES.Text(sheet, 12, ES.TEXT)
    placesText:SetPoint("TOPLEFT", sheet, "BOTTOMLEFT", 14, 262)
    placesText:SetWidth(372)
    placesText:SetJustifyH("LEFT")
    placesText:SetSpacing(6)
    trackButton = button(sheet, 260, 30, "")
    trackButton:SetPoint("BOTTOMRIGHT", -14, 14)
    function trackButton:Paint()
        self.label:SetText("Missing species on the minimap: " .. (EsteriaPetsNoDots and "off" or "on"))
    end
    trackButton:Paint()
    trackButton:SetScript("OnClick", function(self)
        EsteriaPetsNoDots = not EsteriaPetsNoDots or nil
        PlaySound("igMainMenuOptionCheckBoxOn")
        send("track\t" .. (EsteriaPetsNoDots and 0 or 1))
        self:Paint()
    end)
end

local function buildSheet()
    local sheet = CreateFrame("Frame", nil, frame)
    sheet:SetPoint("TOPLEFT", LIST_W + 26, -64)
    sheet:SetPoint("BOTTOMRIGHT", -14, 14)
    ES.Solid(sheet, "BACKGROUND", { 0.05, 0.05, 0.07 }, 1):SetAllPoints()
    ES.Border(sheet, ES.GOLD_DIM, 0.6)
    nameText = ES.Text(sheet, 18, ES.GOLD)
    nameText:SetPoint("TOPLEFT", 14, -12)
    speciesText = ES.Text(sheet, 11, ES.MUTED)
    speciesText:SetPoint("TOPLEFT", 14, -36)

    model = CreateFrame("PlayerModel", nil, sheet)
    model:SetPoint("TOPLEFT", 6, -54)
    model:SetPoint("BOTTOMRIGHT", -6, 286)
    model.facing = 0.6
    model:EnableMouse(true)
    model:SetScript("OnMouseDown", function(self) self.dragX = GetCursorPosition() end)
    model:SetScript("OnMouseUp", function(self) self.dragX = nil end)
    model:SetScript("OnUpdate", function(self)
        if self.waiting and self.creature then
            -- The server describes the creature along with the sheet, so keep trying until the client knows it.
            if type(self:GetModel()) ~= "string" then
                self:SetCreature(self.creature)
            elseif not EsteriaCosmeticsFit or EsteriaCosmeticsFit(self, self.facing, 0.9) then
                self.waiting = nil
                self:SetFacing(self.facing)
            end
        end
        if self.dragX then
            local x = GetCursorPosition()
            self.facing = self.facing + (x - self.dragX) * 0.012
            self.dragX = x
            self:SetFacing(self.facing)
        end
    end)

    petPart = CreateFrame("Frame", nil, sheet)
    petPart:SetAllPoints()
    codexPart = CreateFrame("Frame", nil, sheet)
    codexPart:SetAllPoints()
    statPart = CreateFrame("Frame", nil, petPart)
    statPart:SetAllPoints()
    pastPart = CreateFrame("Frame", nil, petPart)
    pastPart:SetAllPoints()
    buildStats(statPart)
    buildPast(pastPart)
    buildCodexPart(codexPart)
    pastButton = button(petPart, 60, 18, "History")
    pastButton.label:SetFont(ES.FONT, 10)
    pastButton:SetPoint("BOTTOMRIGHT", -14, 262)
    pastButton:SetScript("OnClick", function()
        showPast = not showPast
        PlaySound("igMainMenuOptionCheckBoxOn")
        paintPast()
    end)

    factsText = ES.Text(petPart, 12, ES.TEXT)
    factsText:SetPoint("BOTTOMLEFT", 14, 264)
    skillsText = ES.Text(statPart, 10, ES.GOLD_DIM)
    skillsText:SetPoint("BOTTOMLEFT", 14, 102)
    skillsText:SetText("ABILITIES")
    for i = 1, ICONS do
        local icon = CreateFrame("Button", nil, statPart)
        icon:SetSize(30, 30)
        icon:SetPoint("BOTTOMLEFT", 14 + (i - 1) * 34, 66)
        icon.texture = icon:CreateTexture(nil, "ARTWORK")
        icon.texture:SetAllPoints()
        icon.texture:SetTexCoord(0.08, 0.92, 0.08, 0.92)
        ES.Border(icon, ES.GOLD_DIM)
        icon:SetScript("OnEnter", function(self)
            GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
            GameTooltip:SetHyperlink("spell:" .. self.spell)
            GameTooltip:Show()
        end)
        icon:SetScript("OnLeave", function() GameTooltip:Hide() end)
        icons[i] = icon
    end

    action = button(petPart, 116, 30, "Take out")
    action:SetPoint("BOTTOMRIGHT", -14, 14)
    action:SetScript("OnClick", function() move() end)
    pair = button(petPart, 116, 30, "As second pet")
    pair:SetPoint("RIGHT", action, "LEFT", -6, 0)
    pair:SetScript("OnClick", function() move("pair") end)
    pair:HookScript("OnEnter", function(self)
        GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
        GameTooltip:SetText("Second pet")
        GameTooltip:AddLine("It fights beside your first pet. While both are out, each has 55% of its health and damage. "
            .. "A second pet that is out already goes into the bank.", 1, 1, 1, true)
        GameTooltip:Show()
    end)
    pair:HookScript("OnLeave", function() GameTooltip:Hide() end)
    box = button(petPart, 116, 30, "Box")
    box:SetPoint("BOTTOMLEFT", 14, 14)
    box:SetScript("OnClick", function() move("box") end)
    box:HookScript("OnEnter", function(self)
        GameTooltip:SetOwner(self, "ANCHOR_RIGHT")
        GameTooltip:SetText("Pet Crate")
        GameTooltip:AddLine("Packs this pet into a crate you can trade, mail or sell. Whoever opens the crate owns the "
            .. "pet, with all it has learned and done.", 1, 1, 1, true)
        GameTooltip:Show()
    end)
    box:HookScript("OnLeave", function() GameTooltip:Hide() end)
    message = ES.Text(petPart, 11, ES.BAD)
    message:SetPoint("BOTTOMLEFT", 14, 49)
end

local function build()
    frame = CreateFrame("Frame", "EsteriaPetsFrame", UIParent)
    frame:Hide()
    frame:SetSize(W, H)
    frame:SetPoint("CENTER")
    frame:SetFrameStrata("HIGH")
    frame:SetToplevel(true)
    frame:EnableMouse(true)
    frame:SetMovable(true)
    frame:SetClampedToScreen(true)
    frame:RegisterForDrag("LeftButton")
    frame:SetScript("OnDragStart", frame.StartMoving)
    frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
    tinsert(UISpecialFrames, "EsteriaPetsFrame")
    ES.Solid(frame, "BACKGROUND", ES.INK, 0.97):SetAllPoints()
    local header = frame:CreateTexture(nil, "BORDER")
    header:SetTexture(ES.WHITE)
    header:SetGradientAlpha("VERTICAL", 0.55, 0.40, 0.12, 0, 0.55, 0.40, 0.12, 0.22)
    header:SetPoint("TOPLEFT", 1, -1); header:SetPoint("TOPRIGHT", -1, -1); header:SetHeight(56)
    ES.Border(frame, ES.GOLD)
    title = ES.Text(frame, 22, ES.GOLD)
    title:SetPoint("TOPLEFT", 20, -12)
    subtitle = ES.Text(frame, 11, ES.MUTED)
    subtitle:SetPoint("TOPLEFT", title, "BOTTOMLEFT", 1, -4)
    for i, tab in ipairs({ { "pets", "Pet Bank" }, { "codex", "Pet Codex" } }) do
        local b = button(frame, 96, 24, tab[2])
        b:SetPoint("TOPRIGHT", -40 - (2 - i) * 102, -10)
        b:SetScript("OnClick", function() if mode ~= tab[1] then open(tab[1]) end end)
        tabs[tab[1]] = b
    end
    local close = CreateFrame("Button", nil, frame, "UIPanelCloseButton")
    close:SetPoint("TOPRIGHT", 2, 2)
    buildList()
    buildSheet()
    ES.ScaleGrip(frame, "pets")
end

function EsteriaPets_Open()
    if not frame then build() end
    busy = false
    model.creature = nil    -- a hidden model may have been dropped
    frame:Show()
    open("pets")
end

-- Server --------------------------------------------------------------------------------------------------------------
local handlers = {}

function handlers.list() incoming = {} end

function handlers.pet(rest)
    if not incoming then return end
    local f = { strsplit("\t", rest) }
    incoming[#incoming + 1] = {
        id = tonumber(f[1]), place = f[2], entry = tonumber(f[3]), level = tonumber(f[4]), reached = tonumber(f[5]),
        xp = tonumber(f[6]), mood = tonumber(f[7]), alive = f[8] == "1", exotic = f[9] == "1", tree = tonumber(f[10]),
        family = f[11] or "", species = f[12] or "", name = f[13] or "",
    }
end

function handlers.done()
    if not incoming then return end
    pets, incoming, ready, busy, sheets, genes, pasts = incoming, nil, true, false, {}, {}, {}
    table.sort(pets, function(a, b)
        if a.place ~= b.place then return ORDER[a.place] < ORDER[b.place] end
        if a.reached ~= b.reached then return a.reached > b.reached end
        if a.name ~= b.name then return a.name < b.name end
        return a.id < b.id
    end)
    if atStable then
        atStable = false
        if PetStableFrame:IsShown() then HideUIPanel(PetStableFrame); EsteriaPets_Open() end
        return
    end
    if not frame or not frame:IsShown() or mode ~= "pets" then return end
    filter()
    choose(find(selected) and selected or pets[1] and pets[1].id)
end

function handlers.sheet(rest)
    local id, spells = strsplit("\t", rest)
    sheets[tonumber(id)] = numbers(spells)
    if frame and tonumber(id) == selected then paintSkills() end
end

function handlers.genes(rest)
    local id, values, ranks, percents, effort, earned, needed, out = strsplit("\t", rest)
    local g = { values = numbers(values), ranks = numbers(ranks), percents = numbers(percents),
        effort = tonumber(effort), earned = tonumber(earned), needed = tonumber(needed), out = out == "1", used = 0 }
    for _, rank in ipairs(g.ranks) do g.used = g.used + rank end
    genes[tonumber(id)] = g
    if frame and tonumber(id) == selected then message:SetText(""); paintGenes() end
end

function handlers.history(rest)
    local id, more = rest:match("^(%d+)\t(.*)$")
    pasts[tonumber(id)] = EsteriaPets_History(more)
    if frame and tonumber(id) == selected then paintPast() end
end

function handlers.crate(rest) EsteriaPets_CrateMessage("crate", rest) end
function handlers.past(rest) EsteriaPets_CrateMessage("past", rest) end
function handlers.open() EsteriaPets_Open() end
function handlers.bar(rest) EsteriaPet2_Bar(rest) end

local function codexChanged()
    if not frame or not frame:IsShown() or mode ~= "codex" then return end
    filter()
    if species then paintSheet() else choose(shown[1] and shown[1].id) end
end

function handlers.codex(rest) known, seen = tonumber(rest), {} end

-- The last chunk is the shortest and may be empty; repainting for each is cheap enough.
function handlers.seen(rest)
    for _, id in ipairs(numbers(rest)) do seen[id] = true end
    codexChanged()
end

function handlers.new(rest)
    local id = tonumber(rest)
    local entry = bySpecies(id)
    seen[id] = true
    if entry then
        DEFAULT_CHAT_FRAME:AddMessage("|cffe8c46bPet Codex:|r " .. entry[4] .. " (" .. entry[3] .. ") recorded.")
        PlaySound("igQuestListComplete")
    end
    codexChanged()
end

function handlers.err(rest)
    if frame then message:SetText(rest) end
end

local events = CreateFrame("Frame")
events:RegisterEvent("CHAT_MSG_ADDON")
events:RegisterEvent("UNIT_PET")
events:RegisterEvent("PLAYER_LOGIN")
events:SetScript("OnEvent", function(_, event, prefix, body, _, sender)
    if event == "PLAYER_LOGIN" then
        if EsteriaPetsNoDots then send("track\t0") end
        return
    end
    if event == "UNIT_PET" then     -- prefix is the unit; a pet tamed, called or dismissed while the window is open
        if prefix == "player" and frame and frame:IsShown() and mode == "pets" and not busy then send("list") end
        return
    end
    if prefix ~= PREFIX or sender ~= UnitName("player") then return end
    local head, rest = body:match("^(%l+)\t?(.*)$")
    if head and handlers[head] then handlers[head](rest) end
end)

-- The bank takes the Stable Master window's place, once the server has shown that it has one.
if PetStableFrame then
    PetStableFrame:HookScript("OnShow", function(self)
        if ready then HideUIPanel(self); EsteriaPets_Open() else atStable = true; send("list") end
    end)
end
