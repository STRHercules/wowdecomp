if not AzerothPlex_Start then return end

AzerothPlexDB = type(AzerothPlexDB) == "table" and AzerothPlexDB or {}
local db = AzerothPlexDB
local LOGIN, SERVERS, HOME, LIBRARY, DETAILS, PLAYER, PARTY = 0, 1, 2, 3, 5, 6, 7
local W, H, SIDE, TOP, BAR = 960, 600, 208, 56, 88
local CW, CH = W - SIDE, H - TOP - BAR
local FONT = STANDARD_TEXT_FONT or "Fonts\\FRIZQT__.TTF"
local WHITE = "Interface\\Buttons\\WHITE8X8"
local ICONS = "Interface\\AzerothPlex\\" -- crisp glyphs from Tools/make_icons.py, embedded in the client
local C = {
    bg = { .035, .039, .055 }, side = { .052, .058, .080 }, raised = { .078, .087, .115 },
    line = { .15, .16, .21 }, accent = { .898, .627, .051 }, text = { .94, .94, .96 },
    muted = { .56, .60, .68 }, danger = { .96, .43, .38 }, good = { .42, .82, .54 }, ink = { .07, .05, .01 },
}
local TILE = { { .36, .25, .55 }, { .20, .40, .55 }, { .55, .30, .25 }, { .25, .45, .35 },
    { .50, .40, .20 }, { .30, .30, .50 }, { .45, .25, .40 }, { .22, .38, .42 } }
local ICON = {
    library = "Interface\\Icons\\INV_Misc_Book_09", music = "Interface\\Icons\\INV_Misc_Drum_01",
    queue = "Interface\\Icons\\INV_Misc_Note_01", watch = "Interface\\Icons\\INV_Misc_PocketWatch_01",
    deck = "Interface\\Icons\\INV_Misc_Book_11", recent = "Interface\\Icons\\INV_Misc_Map_01",
    watched = "Interface\\Icons\\Ability_Hunter_EagleEye", watchlist = "Interface\\Icons\\INV_Scroll_03",
    party = "Interface\\Icons\\Spell_Holy_PrayerOfSpirit", nearby = "Interface\\Icons\\Spell_Nature_Lightning",
    screen = "Interface\\Icons\\INV_Misc_Spyglass_03", server = "Interface\\Icons\\INV_Misc_Gear_01",
}

local music, restore, restoreServer, restoreLibrary = true, false, nil, nil
local state, localPage, screenTab, navKey, ready = nil, nil, 1, nil, false
local draggingSeek, draggingVolume, applying, volumeRestored = false, false, false, false
local empty = { title = "", id = "", type = "", artist = "", parent = "", duration = 0, resume = 0,
    year = 0, index = 0, season = 0, viewed = 0 }
local ui = {}

-- Widget kit -------------------------------------------------------------------------------------

local function Plain(value) return (tostring(value or ""):gsub("|", "||"):gsub("%c", " ")) end
local function Clamp(value, low, high) return math.max(low, math.min(value, math.max(low, high))) end
local function Show(widget, on) if on then widget:Show() else widget:Hide() end end
local function Act(name, index, value, text) return AzerothPlex_Action(name, index or 0, value or 0, text) end

local function Time(ms)
    local s = math.floor(math.max(ms or 0, 0) / 1000)
    if s >= 3600 then return string.format("%d:%02d:%02d", math.floor(s / 3600), math.floor(s / 60) % 60, s % 60) end
    return string.format("%d:%02d", math.floor(s / 60), s % 60)
end

local function Fill(parent, layer, color, alpha)
    local texture = parent:CreateTexture(nil, layer or "BACKGROUND")
    texture:SetTexture(color[1], color[2], color[3], alpha or 1)
    return texture
end

local function Label(parent, size, color, justify)
    local label = parent:CreateFontString(nil, "OVERLAY", "GameFontHighlight")
    label:SetFont(FONT, size or 12)
    label:SetShadowOffset(0, 0)
    label:SetTextColor(unpack(color or C.text))
    label:SetJustifyH(justify or "LEFT")
    label:SetWordWrap(false)
    return label
end

local function At(widget, parent, x, y)
    widget:SetPoint("TOPLEFT", parent, "TOPLEFT", x, -y)
    return widget
end

local STYLES = {
    primary = { C.accent, 1, C.ink, .18 }, subtle = { C.raised, 1, C.text, .07 },
    ghost = { C.raised, 0, C.muted, .07 }, danger = { { .32, .11, .10 }, 1, { 1, .78, .74 }, .10 },
    tab = { C.raised, 0, C.text, .07 },
}
local function Style(button, name)
    local style = STYLES[name] or STYLES.subtle
    button.style = name
    -- a round button keeps its circle texture and is tinted instead of filled
    if button.round then
        button.bg:SetVertexColor(style[1][1], style[1][2], style[1][3], style[2])
        button.hl:SetVertexColor(1, 1, 1, style[4])
    else
        button.bg:SetTexture(style[1][1], style[1][2], style[1][3], style[2])
        button.hl:SetTexture(1, 1, 1, style[4])
    end
    button.label:SetTextColor(unpack(style[3]))
    if button.ink then for _, part in ipairs(button.ink) do part:SetVertexColor(unpack(style[3])) end end
end

local function Btn(parent, text, w, h, style, fn, size)
    local button = CreateFrame("Button", nil, parent)
    button:SetSize(w, h or 26)
    button.bg = button:CreateTexture(nil, "BACKGROUND")
    button.bg:SetAllPoints()
    button.hl = button:CreateTexture(nil, "BORDER")
    button.hl:SetAllPoints()
    button.hl:Hide()
    button.label = Label(button, size or 12, C.text, "CENTER")
    button.label:SetPoint("LEFT", 6, 0)
    button.label:SetPoint("RIGHT", -6, 0)
    button.label:SetText(text or "")
    button:SetScript("OnEnter", function(self) if self:IsEnabled() then self.hl:Show() end end)
    button:SetScript("OnLeave", function(self) self.hl:Hide() end)
    if fn then button:SetScript("OnClick", fn) end
    Style(button, style)
    return button
end

local function Enable(button, on)
    if on then button:Enable(); button:SetAlpha(1) else button:Disable(); button:SetAlpha(.35); button.hl:Hide() end
end

-- Icon buttons. kind is a glyph (play, pause, next, prev, stop) or an icon file name (Close, ViewGrid, ...).
local GLYPHS = { play = "Play", pause = "Pause", next = "Next", prev = "Prev", stop = "Stop" }
local function SetGlyph(button, kind)
    local icon = button.ink[1]
    icon:SetTexture(ICONS .. (GLYPHS[kind] or kind))
    local size = math.floor(button:GetHeight() * button.glyphScale + .5)
    icon:SetSize(size, size)
end

local function GlyphBtn(parent, kind, size, style, fn, scale)
    local button = Btn(parent, "", size, size, style, fn)
    if style == "primary" then
        button.round = true
        button.bg:SetTexture(ICONS .. "Circle")
        button.hl:SetTexture(ICONS .. "Circle")
    end
    local icon = button:CreateTexture(nil, "ARTWORK")
    icon:SetPoint("CENTER")
    button.ink = { icon }
    button.glyphScale = scale or (button.round and .5 or .6)
    Style(button, style)
    SetGlyph(button, kind)
    return button
end

-- Fills a button's background with a colour, keeping a round button round.
local function Tone(button, r, g, b)
    if button.round then button.bg:SetVertexColor(r, g, b, 1) else button.bg:SetTexture(r, g, b, 1) end
end

local function Bar(parent, w, low, high, step, onChange)
    local slider = CreateFrame("Slider", nil, parent)
    slider:SetOrientation("HORIZONTAL")
    slider:SetSize(w, 16)
    slider:SetMinMaxValues(low, high)
    slider:SetValueStep(step)
    slider:EnableMouse(true)
    local track = Fill(slider, "BACKGROUND", C.line)
    track:SetPoint("LEFT")
    track:SetPoint("RIGHT")
    track:SetHeight(4)
    slider.fill = Fill(slider, "BORDER", C.accent)
    slider.fill:SetPoint("LEFT", track, "LEFT")
    slider.fill:SetHeight(4)
    slider.fill:SetWidth(1)
    slider:SetThumbTexture(WHITE)
    local thumb = slider:GetThumbTexture()
    thumb:SetSize(8, 14)
    thumb:SetVertexColor(.95, .95, .97)
    slider:SetScript("OnValueChanged", function(self, value)
        local lo, hi = self:GetMinMaxValues()
        self.fill:SetWidth(math.max(1, (hi > lo and (value - lo) / (hi - lo) or 0) * w))
        if onChange then onChange(self, value) end
    end)
    return slider
end

local function Switch(parent, text, w, get, set)
    local button = Btn(parent, text, w, 26, "ghost")
    button.label:ClearAllPoints()
    button.label:SetPoint("LEFT", 8, 0)
    button.label:SetPoint("RIGHT", -44, 0)
    button.label:SetJustifyH("LEFT")
    button.label:SetTextColor(unpack(C.text))
    button.pill = button:CreateTexture(nil, "ARTWORK")
    button.pill:SetSize(28, 14)
    button.pill:SetPoint("RIGHT", -8, 0)
    button.knob = Fill(button, "OVERLAY", { 1, 1, 1 })
    button.knob:SetSize(10, 10)
    button.Update = function(self)
        local on = get()
        if on then self.pill:SetTexture(C.accent[1], C.accent[2], C.accent[3], 1)
        else self.pill:SetTexture(C.line[1], C.line[2], C.line[3], 1) end
        self.knob:ClearAllPoints()
        self.knob:SetPoint("RIGHT", self.pill, "RIGHT", on and -2 or -16, 0)
    end
    button:SetScript("OnClick", function(self) set(not get()); self:Update() end)
    return button
end

local function Cycle(parent, text, w, options, get, set)
    local button = Btn(parent, text, w, 26, "subtle")
    button:RegisterForClicks("LeftButtonUp", "RightButtonUp")
    button.label:ClearAllPoints()
    button.label:SetPoint("LEFT", 10, 0)
    button.value = Label(button, 12, C.accent, "RIGHT")
    button.value:SetPoint("RIGHT", -10, 0)
    button.Update = function(self) self.value:SetText(options[get() + 1] or "") end
    button:SetScript("OnClick", function(self, mouse)
        set((get() + (mouse == "RightButton" and -1 or 1)) % #options)
        self:Update()
    end)
    return button
end

local function Input(parent, w, letters, hint)
    local edit = CreateFrame("EditBox", nil, parent)
    edit:SetSize(w, 28)
    edit:SetAutoFocus(false)
    edit:SetMaxLetters(letters)
    edit:SetFontObject(ChatFontNormal)
    edit:SetShadowOffset(0, 0)
    edit:SetTextInsets(10, 10, 0, 0)
    Fill(edit, "BACKGROUND", { .02, .024, .035 }):SetAllPoints()
    local edge = Fill(edit, "BORDER", C.line)
    edge:SetPoint("BOTTOMLEFT")
    edge:SetPoint("BOTTOMRIGHT")
    edge:SetHeight(1)
    edit.hint = Label(edit, 12, C.muted)
    edit.hint:SetPoint("LEFT", 10, 0)
    edit.hint:SetText(hint or "")
    local function Hint() Show(edit.hint, edit:GetText() == "" and not edit.focus) end
    edit:SetScript("OnEditFocusGained", function() edit.focus = true; edge:SetTexture(C.accent[1], C.accent[2], C.accent[3], 1); Hint() end)
    edit:SetScript("OnEditFocusLost", function() edit.focus = false; edge:SetTexture(C.line[1], C.line[2], C.line[3], 1); Hint() end)
    edit:SetScript("OnTextChanged", Hint)
    edit:SetScript("OnEscapePressed", edit.ClearFocus)
    return edit
end

local function Heading(parent, text, x, y)
    local label = At(Label(parent, 10, C.muted), parent, x, y)
    label:SetText(text)
    return label
end

local function TileColor(text)
    local sum = 0
    for i = 1, math.min(#text, 12) do sum = sum + text:byte(i) end
    return TILE[sum % #TILE + 1]
end

local function Initial(text) return (text:match("%w") or "?"):upper() end

local function MakeRow(parent, w, h)
    local row = CreateFrame("Button", nil, parent)
    row:SetSize(w, h)
    row.bg = Fill(row, "BACKGROUND", C.raised)
    row.bg:SetAllPoints()
    row.hl = Fill(row, "BORDER", { 1, 1, 1 }, .05)
    row.hl:SetAllPoints()
    row.hl:Hide()
    row.mark = Fill(row, "ARTWORK", C.accent)
    row.mark:SetPoint("TOPLEFT")
    row.mark:SetPoint("BOTTOMLEFT")
    row.mark:SetWidth(3)
    local size = h - 12
    row.tile = Fill(row, "ARTWORK", C.raised)
    row.tile:SetSize(size, size)
    row.tile:SetPoint("LEFT", 10, 0)
    row.letter = Label(row, math.floor(size * .5), { 1, 1, 1 }, "CENTER")
    row.letter:SetPoint("CENTER", row.tile)
    row.icon = row:CreateTexture(nil, "ARTWORK")
    row.icon:SetSize(size, size)
    row.icon:SetPoint("LEFT", 10, 0)
    row.icon:SetTexCoord(.08, .92, .08, .92)
    row.poster = row:CreateTexture(nil, "ARTWORK")
    row.num = Label(row, 12, C.muted, "CENTER")
    row.num:SetWidth(size)
    row.num:SetPoint("LEFT", 10, 0)
    row.title = Label(row, h >= 36 and 13 or 12, C.text)
    row.sub = Label(row, 11, C.muted)
    row.meta = Label(row, 11, C.muted, "RIGHT")
    row.check = row:CreateTexture(nil, "OVERLAY")
    row.check:SetTexture("Interface\\Buttons\\UI-CheckBox-Check")
    row.check:SetSize(18, 18)
    row.check:SetVertexColor(unpack(C.good))
    row.progress = Fill(row, "OVERLAY", C.accent)
    row.progress:SetPoint("BOTTOMLEFT")
    row.progress:SetHeight(2)
    row.actions = {}
    for i = 1, 3 do
        row.actions[i] = Btn(row, "", 30, math.min(24, h - 8), "subtle", function()
            local action = row.model and row.model.actions and row.model.actions[i]
            if action then action[2]() end
        end)
    end
    row:SetScript("OnEnter", function(self) self.hl:Show() end)
    row:SetScript("OnLeave", function(self) self.hl:Hide() end)
    row:SetScript("OnClick", function(self) if self.model and self.model.click then self.model.click() end end)
    return row
end

local function RenderRow(row, model)
    row.model = model
    Show(row, model ~= nil)
    if not model then return end
    local w, h = row:GetWidth(), row:GetHeight()
    Show(row.mark, model.active)
    row.bg:SetAlpha(model.active and 1 or (model.click and .6 or .3))
    -- A media row keeps a slot of its media's shape so titles line up; the thumbnail fits inside it.
    local slot = h - 8
    local slotWidth = model.shape == "wide" and slot * 1.6 or model.shape == "poster" and slot * .68 or slot
    local thumb, tw, th = false
    if model.thumb then thumb, tw, th = AzerothPlex_Thumb(row.poster, model.thumb[1], model.thumb[2]) end
    if thumb then
        local scale = math.min(slotWidth / tw, slot / th)
        row.poster:SetSize(tw * scale, th * scale)
        row.poster:ClearAllPoints()
        row.poster:SetPoint("CENTER", row, "LEFT", 10 + slotWidth / 2, 0)
    end
    Show(row.poster, thumb)
    Show(row.tile, model.tile ~= nil and not thumb)
    Show(row.letter, model.tile ~= nil and not thumb)
    if model.shape then
        row.tile:SetSize(slotWidth, slot)
        row.tile:ClearAllPoints()
        row.tile:SetPoint("LEFT", 10, 0)
    else
        row.tile:SetSize(h - 12, h - 12)
        row.tile:ClearAllPoints()
        row.tile:SetPoint("LEFT", 10, 0)
    end
    Show(row.icon, model.icon ~= nil)
    Show(row.num, model.num ~= nil)
    if model.tile then
        local color = TileColor(model.tile)
        row.tile:SetTexture(color[1], color[2], color[3], 1)
        row.letter:SetText(Initial(model.tile))
    end
    if model.icon then row.icon:SetTexture(model.icon) end
    if model.num then row.num:SetText(model.num) end
    local lead = model.shape and slotWidth + 20 or ((model.tile or model.icon or model.num) and h + 8 or 14)
    local right = 8
    local actions = model.actions or {}
    for i = 3, 1, -1 do
        local button, action = row.actions[i], actions[i]
        Show(button, action ~= nil)
        if action then
            button:SetWidth(action[3] or 30)
            button.label:SetText(action[1])
            Style(button, action[4] or "subtle")
            button:ClearAllPoints()
            button:SetPoint("RIGHT", -right, 0)
            right = right + (action[3] or 30) + 4
        end
    end
    Show(row.check, model.viewed)
    if model.viewed then
        row.check:ClearAllPoints()
        row.check:SetPoint("RIGHT", -right, 0)
        right = right + 22
    end
    -- compact rows have no second line: the subtitle moves beside the duration
    local meta = model.meta or ""
    if h < 34 and model.sub and model.sub ~= "" then meta = Plain(model.sub) .. (meta ~= "" and ("   " .. meta) or "") end
    row.meta:SetText(meta)
    row.meta:ClearAllPoints()
    row.meta:SetPoint("RIGHT", -right, 0)
    if meta ~= "" then right = right + row.meta:GetStringWidth() + 14 end
    row.title:ClearAllPoints()
    row.sub:ClearAllPoints()
    row.title:SetText(Plain(model.title))
    row.title:SetTextColor(unpack(model.color or (model.click and C.text or C.muted)))
    row.title:SetWidth(w - lead - right)
    row.sub:SetWidth(w - lead - right)
    local sub = model.sub and model.sub ~= "" and h >= 34
    Show(row.sub, sub)
    if sub then
        row.title:SetPoint("TOPLEFT", lead, -(h / 2 - 14))
        row.sub:SetPoint("TOPLEFT", lead, -(h / 2 + 2))
        row.sub:SetText(Plain(model.sub))
    else
        row.title:SetPoint("LEFT", lead, 0)
    end
    local progress = model.progress and Clamp(model.progress, 0, 1) or 0
    Show(row.progress, progress > 0)
    row.progress:SetWidth(math.max(1, w * progress))
end

local function List(parent, w, count, rowH)
    local list = CreateFrame("Frame", nil, parent)
    list:SetSize(w, count * rowH)
    list:EnableMouseWheel(true)
    list.rows, list.models, list.offset = {}, {}, 0
    for i = 1, count do
        list.rows[i] = MakeRow(list, w - 8, rowH - 3)
        list.rows[i]:SetPoint("TOPLEFT", 0, -(i - 1) * rowH)
    end
    list.track = Fill(list, "BACKGROUND", C.line, .5)
    list.track:SetPoint("TOPRIGHT")
    list.track:SetPoint("BOTTOMRIGHT")
    list.track:SetWidth(3)
    list.thumb = Fill(list, "ARTWORK", C.muted)
    list.thumb:SetWidth(3)
    list.Render = function(self)
        local total = #self.models
        self.offset = Clamp(self.offset, 0, total - count)
        for i, row in ipairs(self.rows) do RenderRow(row, self.models[self.offset + i]) end
        local scroll = total > count
        Show(self.track, scroll)
        Show(self.thumb, scroll)
        if scroll then
            local height = count * rowH
            self.thumb:SetHeight(math.max(12, height * count / total))
            self.thumb:ClearAllPoints()
            self.thumb:SetPoint("TOPRIGHT", 0, -(height - self.thumb:GetHeight()) * self.offset / (total - count))
        end
    end
    list.Set = function(self, models, key)
        if key ~= self.key then self.key, self.offset = key, 0 end
        self.models = models
        self:Render()
    end
    list:SetScript("OnMouseWheel", function(self, delta) self.offset = self.offset - delta; self:Render() end)
    return list
end

-- Poster / cover grid. The cell shape follows the media: posters 2:3, covers square, episodes wide.
local GRID = { poster = { 7, 88, 132, 168 }, square = { 7, 88, 88, 122 }, wide = { 4, 160, 90, 124 } }
local function Grid(parent, w, h)
    local grid = CreateFrame("Frame", nil, parent)
    grid:SetSize(w, h)
    grid:EnableMouseWheel(true)
    grid.cells, grid.models, grid.offset, grid.shape = {}, {}, 0, "poster"
    for i = 1, 21 do
        local cell = CreateFrame("Button", nil, grid)
        cell:RegisterForClicks("LeftButtonUp", "RightButtonUp")
        cell.tile = Fill(cell, "BACKGROUND", C.raised)
        cell.letter = Label(cell, 30, { 1, 1, 1 }, "CENTER")
        cell.letter:SetAlpha(.85)
        cell.image = cell:CreateTexture(nil, "ARTWORK")
        cell.ring = CreateFrame("Frame", nil, cell)
        cell.ring:SetBackdrop({ edgeFile = WHITE, edgeSize = 2 })
        cell.ring:SetBackdropBorderColor(C.accent[1], C.accent[2], C.accent[3], 1)
        cell.hover = Fill(cell, "OVERLAY", { 1, 1, 1 }, .08)
        cell.hover:Hide()
        cell.progress = Fill(cell, "OVERLAY", C.accent)
        cell.progress:SetHeight(3)
        cell.check = cell:CreateTexture(nil, "OVERLAY")
        cell.check:SetTexture("Interface\\Buttons\\UI-CheckBox-Check")
        cell.check:SetSize(18, 18)
        cell.check:SetVertexColor(unpack(C.good))
        cell.title = Label(cell, 11, C.text)
        cell.sub = Label(cell, 10, C.muted)
        cell:SetScript("OnEnter", function(self) self.hover:Show() end)
        cell:SetScript("OnLeave", function(self) self.hover:Hide() end)
        cell:SetScript("OnClick", function(self, mouse)
            local model = self.model
            if not model then return end
            if mouse == "RightButton" and model.actions and model.actions[1] then model.actions[1][2]()
            elseif model.click then model.click() end
        end)
        grid.cells[i] = cell
    end
    grid.Render = function(self)
        local spec = GRID[self.shape] or GRID.poster
        local columns, imageW, imageH, rowH = spec[1], spec[2], spec[3], spec[4]
        local rows = math.max(1, math.floor((h + 8) / rowH))
        local cellW = w / columns
        local totalRows = math.ceil(#self.models / columns)
        self.offset = Clamp(self.offset, 0, totalRows - rows)
        for i, cell in ipairs(self.cells) do
            local model = i <= rows * columns and self.models[self.offset * columns + i]
            cell.model = model or nil
            Show(cell, model)
            if model then
                local column, row = (i - 1) % columns, math.floor((i - 1) / columns)
                cell:ClearAllPoints()
                cell:SetPoint("TOPLEFT", column * cellW + (cellW - imageW) / 2, -row * rowH)
                cell:SetSize(imageW, rowH - 6)
                for _, part in ipairs({ cell.tile, cell.hover, cell.ring }) do
                    part:ClearAllPoints()
                    part:SetPoint("TOPLEFT")
                    part:SetSize(imageW, imageH)
                end
                local ok, tw, th = false
                if model.thumb then ok, tw, th = AzerothPlex_Thumb(cell.image, model.thumb[1], model.thumb[2]) end
                Show(cell.image, ok)
                Show(cell.letter, not ok)
                if ok then
                    local scale = math.min(imageW / tw, imageH / th)
                    cell.image:SetSize(tw * scale, th * scale)
                    cell.image:ClearAllPoints()
                    cell.image:SetPoint("BOTTOM", cell, "TOPLEFT", imageW / 2, -imageH)
                end
                local color = TileColor(model.tile or model.title or "?")
                cell.tile:SetTexture(color[1] * (ok and .25 or 1), color[2] * (ok and .25 or 1), color[3] * (ok and .25 or 1), 1)
                cell.letter:ClearAllPoints()
                cell.letter:SetPoint("CENTER", cell, "TOPLEFT", imageW / 2, -imageH / 2)
                cell.letter:SetText(Initial(model.tile or model.title or "?"))
                Show(cell.ring, model.active)
                local progress = model.progress and Clamp(model.progress, 0, 1) or 0
                Show(cell.progress, progress > 0)
                cell.progress:ClearAllPoints()
                cell.progress:SetPoint("BOTTOMLEFT", cell, "TOPLEFT", 0, -imageH)
                cell.progress:SetWidth(math.max(1, imageW * progress))
                Show(cell.check, model.viewed)
                cell.check:ClearAllPoints()
                cell.check:SetPoint("TOPRIGHT", cell, "TOPLEFT", imageW - 2, -2)
                cell.title:ClearAllPoints()
                cell.title:SetPoint("TOPLEFT", 0, -imageH - 5)
                cell.title:SetWidth(imageW)
                cell.title:SetText(Plain(model.title))
                cell.sub:ClearAllPoints()
                cell.sub:SetPoint("TOPLEFT", 0, -imageH - 19)
                cell.sub:SetWidth(imageW)
                cell.sub:SetText(Plain(model.sub or ""))
            end
        end
    end
    grid.Set = function(self, models, key, shape)
        if key ~= self.key then self.key, self.offset = key, 0 end
        self.models, self.shape = models, shape
        self:Render()
    end
    grid:SetScript("OnMouseWheel", function(self, delta) self.offset = self.offset - delta; self:Render() end)
    return grid
end

-- Screen layout (kept from the original cinema settings) -------------------------------------------

local defaults = {
    width = 8, distance = 10, height = 0.5, rotation = 0, bias = -0.010,
    fullVolume = 6, silent = 60, aspect = 0, fit = 0, frameStyle = 0,
    visible = 1, depth = 1, outline = 0, glow = 0, spatial = 1, pinned = 0,
    pinX = 0.64, pinY = 0.04, pinWidth = 0.32, compact = 0, mini = 1,
}
db.screen = type(db.screen) == "table" and db.screen or {}
db.screenPresets = type(db.screenPresets) == "table" and db.screenPresets or {}
local layout = db.screen
for key, value in pairs(defaults) do
    if type(layout[key]) ~= "number" then layout[key] = value end
end
local aspects = { "Original", "16:9", "16:10", "4:3", "21:9" }
local ratios = { 0, 16 / 9, 16 / 10, 4 / 3, 21 / 9 }
local fitNames = { "Fit", "Fill", "Stretch", "Crop" }
local frameNames = { "None", "TV", "Goblin", "Gnome", "Orc", "Blood Elf", "Titan", "Tavern", "Outdoor" }
local frameColors = {
    { 0, 0, 0 }, { .26, .27, .30 }, { .75, .56, .21 }, { .35, .58, .70 }, { .60, .28, .23 },
    { .67, .45, .31 }, { .43, .66, .69 }, { .46, .30, .21 }, { .33, .36, .38 },
}
local presets = {
    { "Cozy", 6, 0, .32, 35, 7 }, { "Movie Theater", 14, 0, .32, 90, 8 },
    { "Raid Night", 10, 0, .32, 70, 2 }, { "Outdoor Screen", 22, 0, .32, 120, 0 },
    { "Picture in Picture", 8, 1, .28, 60, 0 }, { "Desktop", 8, 1, .45, 60, 1 },
    { "Tavern TV", 5, 0, .32, 30, 1 },
}

local function DisplayAspect()
    return ratios[layout.aspect + 1] and layout.aspect ~= 0 and ratios[layout.aspect + 1]
        or Clamp(state and state.aspect or 16 / 9, 0.5, 4)
end

local function ClampPinned()
    local width, height = UIParent:GetWidth(), UIParent:GetHeight()
    local screenRatio = height > 0 and width / height or 16 / 9
    local maxWidth = math.min(.8, .88 * DisplayAspect() / screenRatio)
    layout.pinWidth = Clamp(layout.pinWidth, math.min(.15, maxWidth), maxWidth)
    layout.pinX = Clamp(layout.pinX, 0, 1 - layout.pinWidth)
    layout.pinY = Clamp(layout.pinY, 0, 1 - layout.pinWidth * screenRatio / DisplayAspect())
end

local function SetLayout()
    layout.aspect = math.floor(Clamp(layout.aspect, 0, 4))
    layout.fit = math.floor(Clamp(layout.fit, 0, 3))
    layout.frameStyle = math.floor(Clamp(layout.frameStyle, 0, 8))
    layout.rotation = (layout.rotation + 180) % 360 - 180
    layout.silent = math.max(layout.silent, layout.fullVolume + 1)
    ClampPinned()
    AzerothPlex_Screen("settings", layout)
end
SetLayout()
if type(db.screenPosition) == "table" then AzerothPlex_Screen("restore", db.screenPosition) end

local function PlaceOrMove(command, x, y, z)
    if command == "place" then layout.visible = 1; SetLayout() end
    local position = AzerothPlex_Screen(command, x, y, z)
    if position and position.placed == 1 then db.screenPosition = position end
    if command ~= "place" then return end
    if position and position.placed == 1 then
        DEFAULT_CHAT_FRAME:AddMessage(string.format("|cffe5a00dAzeroth Plex:|r screen placed on map %d at %.1f, %.1f, %.1f.",
            position.map, position.x, position.y, position.z))
    else
        ui.flash = "Enter the world before placing the screen."
        DEFAULT_CHAT_FRAME:AddMessage("|cffe5a00dAzeroth Plex:|r could not place the screen here.")
    end
end

local function ApplyPreset(values)
    for key in pairs(defaults) do
        if type(values[key]) == "number" then layout[key] = values[key] end
    end
    SetLayout()
end

local function ShareLayout(name)
    Act("shareScreen", nil, nil, string.format("%s|%.3f|%.3f|%.3f|%d|%.4f|%.4f|%.4f|%d|%.5f|%d|%.3f|%d|%d|%d|%d",
        name, layout.width, layout.height, layout.rotation, layout.pinned, layout.pinX, layout.pinY,
        layout.pinWidth, layout.depth, layout.bias, layout.spatial, layout.silent,
        layout.aspect, layout.fit, layout.frameStyle, layout.glow))
end

local sharedSignature
local function ReceiveShared()
    if not (state and state.sharedScreen and state.room ~= "") then sharedSignature = nil; return end
    local incoming = state.sharedScreen
    local signature = state.room
    for _, key in ipairs({ "name", "width", "height", "rotation", "pinned", "pinX", "pinY", "pinWidth",
        "depth", "bias", "spatial", "silent", "aspect", "fit", "frameStyle", "glow" }) do
        signature = signature .. ":" .. tostring(incoming[key])
    end
    if signature ~= sharedSignature then
        sharedSignature = signature
        ApplyPreset(incoming)
    end
end

-- Main panel -------------------------------------------------------------------------------------

local frame = CreateFrame("Frame", "AzerothPlexPanel", UIParent)
frame:SetSize(W, H)
frame:SetPoint("CENTER")
frame:SetFrameStrata("DIALOG")
frame:SetToplevel(true)
frame:SetClampedToScreen(true)
frame:SetMovable(true)
frame:EnableMouse(true)
frame:SetBackdrop({ bgFile = WHITE, edgeFile = WHITE, edgeSize = 1, insets = { left = 1, right = 1, top = 1, bottom = 1 } })
frame:SetBackdropColor(C.bg[1], C.bg[2], C.bg[3], .985)
frame:SetBackdropBorderColor(.24, .2, .13, 1)
frame:Hide()
table.insert(UISpecialFrames, frame:GetName())

local function SetMode(value)
    if music == value then return end
    if state and state.busy == 1 then return end
    music, restore, localPage, navKey = value, true, nil, nil
    restoreServer, restoreLibrary = nil, nil
    if state and state.view >= HOME then Act("view", nil, HOME) end
end

local function Nav(fn)
    return function(...)
        localPage = nil
        return fn(...)
    end
end

-- Top bar
local top = CreateFrame("Frame", nil, frame)
top:SetPoint("TOPLEFT", 1, -1)
top:SetPoint("TOPRIGHT", -1, -1)
top:SetHeight(TOP - 1)
top:EnableMouse(true)
top:RegisterForDrag("LeftButton")
top:SetScript("OnDragStart", function() frame:StartMoving() end)
top:SetScript("OnDragStop", function() frame:StopMovingOrSizing() end)
Fill(top, "BACKGROUND", { .045, .05, .07 }):SetAllPoints()
local topLine = Fill(top, "BORDER", C.line)
topLine:SetPoint("BOTTOMLEFT")
topLine:SetPoint("BOTTOMRIGHT")
topLine:SetHeight(1)
local logo = top:CreateTexture(nil, "ARTWORK")
logo:SetTexture(ICONS .. "Logo")
logo:SetSize(32, 32)
logo:SetPoint("LEFT", 16, 0)
local brand = Label(top, 15, C.text)
brand:SetPoint("LEFT", logo, "RIGHT", 10, 7)
brand:SetText("AZEROTH PLEX")
ui.brandSub = Label(top, 10, C.accent)
ui.brandSub:SetPoint("LEFT", logo, "RIGHT", 10, -9)

ui.musicTab = Btn(top, "Music", 86, 30, "ghost", function() SetMode(true) end, 13)
ui.musicTab:SetPoint("LEFT", SIDE + 16, 0)
ui.cinemaTab = Btn(top, "Cinema", 86, 30, "ghost", function() SetMode(false) end, 13)
ui.cinemaTab:SetPoint("LEFT", ui.musicTab, "RIGHT", 4, 0)

ui.search = Input(top, 250, 120, "Search this library")
ui.search:SetPoint("LEFT", ui.cinemaTab, "RIGHT", 24, 0)
local function Search()
    local query = ui.search:GetText():match("^%s*(.-)%s*$")
    if Act("search", nil, 2, query) then localPage = nil end
    ui.search:ClearFocus()
end
ui.search:SetScript("OnEnterPressed", Search)

local close = GlyphBtn(top, "Close", 32, "ghost", function() frame:Hide() end, .42)
close:SetPoint("RIGHT", -10, 0)
ui.server = Btn(top, "", 190, 30, "ghost", Nav(function()
    restore = false
    Act("view", nil, SERVERS)
end), 11)
ui.server:SetPoint("RIGHT", close, "LEFT", -8, 0)
ui.server.label:SetJustifyH("RIGHT")

-- Sidebar
local side = CreateFrame("Frame", nil, frame)
side:SetPoint("TOPLEFT", 1, -TOP)
side:SetSize(SIDE - 1, CH)
side:EnableMouseWheel(true)
Fill(side, "BACKGROUND", C.side):SetAllPoints()
local sideLine = Fill(side, "BORDER", C.line)
sideLine:SetPoint("TOPRIGHT")
sideLine:SetPoint("BOTTOMRIGHT")
sideLine:SetWidth(1)
ui.nav, ui.navEntries, ui.navOffset = {}, {}, 0
local NAV_ROWS = math.floor((CH - 16) / 26)
for i = 1, NAV_ROWS do
    local item = CreateFrame("Button", nil, side)
    item:SetSize(SIDE - 1, 26)
    item:SetPoint("TOPLEFT", 0, -8 - (i - 1) * 26)
    item.sel = Fill(item, "BACKGROUND", { 1, 1, 1 }, .06)
    item.sel:SetAllPoints()
    item.hl = Fill(item, "BORDER", { 1, 1, 1 }, .04)
    item.hl:SetAllPoints()
    item.hl:Hide()
    item.mark = Fill(item, "ARTWORK", C.accent)
    item.mark:SetPoint("TOPLEFT")
    item.mark:SetPoint("BOTTOMLEFT")
    item.mark:SetWidth(3)
    item.icon = item:CreateTexture(nil, "ARTWORK")
    item.icon:SetSize(16, 16)
    item.icon:SetTexCoord(.08, .92, .08, .92)
    item.label = Label(item, 12, C.text)
    item.count = Label(item, 10, C.muted, "RIGHT")
    item.count:SetPoint("RIGHT", -12, 0)
    item:SetScript("OnEnter", function(self) if self.entry and self.entry.click then self.hl:Show() end end)
    item:SetScript("OnLeave", function(self) self.hl:Hide() end)
    item:SetScript("OnClick", function(self) if self.entry and self.entry.click then self.entry.click() end end)
    ui.nav[i] = item
end
local function RenderNav()
    local entries = ui.navEntries
    ui.navOffset = Clamp(ui.navOffset, 0, #entries - NAV_ROWS)
    for i, item in ipairs(ui.nav) do
        local entry = entries[ui.navOffset + i]
        item.entry = entry
        Show(item, entry ~= nil)
        if entry then
            local header = entry.header ~= nil
            Show(item.sel, entry.active)
            Show(item.mark, entry.active)
            Show(item.icon, entry.icon ~= nil)
            if entry.icon then
                item.icon:SetTexture(entry.icon)
                item.icon:ClearAllPoints()
                item.icon:SetPoint("LEFT", 16, 0)
            end
            item.label:ClearAllPoints()
            item.label:SetPoint("LEFT", header and 16 or (entry.icon and 40 or 40 + (entry.indent or 0)), header and -4 or 0)
            item.label:SetWidth(SIDE - 70)
            item.label:SetFont(FONT, header and 9 or (entry.indent and 11 or 12))
            item.label:SetText(Plain(header and entry.header or entry.label))
            item.label:SetTextColor(unpack(header and C.muted or (entry.active and C.accent or (entry.click and C.text or C.muted))))
            item.count:SetText(entry.count or "")
        end
    end
end
side:SetScript("OnMouseWheel", function(_, delta) ui.navOffset = ui.navOffset - delta; RenderNav() end)

-- Content area
local content = CreateFrame("Frame", nil, frame)
content:SetPoint("TOPLEFT", SIDE, -TOP)
content:SetSize(CW, CH)
ui.notice = Label(content, 11, C.muted)
ui.notice:SetPoint("BOTTOMLEFT", 20, 10)
ui.notice:SetWidth(CW - 40)

local pages = {}
local function Page(name)
    local page = CreateFrame("Frame", nil, content)
    page:SetAllPoints(content)
    page:Hide()
    pages[name] = page
    return page
end

-- List page: libraries, browsing, search, queue
local listPage = Page("list")
ui.back = Btn(listPage, "Back", 64, 26, "subtle", nil, 11)
At(ui.back, listPage, 20, 18)
ui.title = Label(listPage, 20, C.text)
ui.sub = Label(listPage, 11, C.muted)
ui.pageLabel = Label(listPage, 11, C.muted, "RIGHT")
ui.prevPage = GlyphBtn(listPage, "prev", 26, "subtle", function() Act("prevPage") end)
ui.nextPage = GlyphBtn(listPage, "next", 26, "subtle", function() Act("nextPage") end)
db.view = db.view == "compact" and "compact" or db.view == "grid" and "grid" or "list"
ui.views = {}
for i, view in ipairs({ { "list", "ViewList" }, { "compact", "ViewCompact" }, { "grid", "ViewGrid" } }) do
    local button = GlyphBtn(listPage, view[2], 26, "ghost", function() db.view = view[1] end, .55)
    button:SetPoint("TOPRIGHT", -20 - (3 - i) * 28, -18)
    button.view = view[1]
    ui.views[i] = button
end
ui.nextPage:SetPoint("RIGHT", ui.views[1], "LEFT", -18, 0)
ui.prevPage:SetPoint("RIGHT", ui.nextPage, "LEFT", -4, 0)
ui.pageLabel:SetPoint("RIGHT", ui.prevPage, "LEFT", -10, 0)
ui.list = List(listPage, CW - 32, 8, 46)
At(ui.list, listPage, 16, 62)
ui.compactList = At(List(listPage, CW - 32, 12, 30), listPage, 16, 62)
ui.grid = At(Grid(listPage, CW - 32, CH - 96), listPage, 16, 64)

-- Card page: start, sign-in and empty states
local cardPage = Page("card")
local card = CreateFrame("Frame", nil, cardPage)
card:SetSize(420, 230)
card:SetPoint("CENTER", 0, 16)
local cardMark = card:CreateTexture(nil, "ARTWORK")
cardMark:SetTexture(ICONS .. "Logo")
cardMark:SetSize(56, 56)
cardMark:SetPoint("TOP", 0, 0)
ui.cardTitle = Label(card, 22, C.text, "CENTER")
ui.cardTitle:SetPoint("TOP", 0, -72)
ui.cardText = Label(card, 12, C.muted, "CENTER")
ui.cardText:SetPoint("TOP", 0, -104)
ui.cardText:SetWidth(400)
ui.cardText:SetWordWrap(true)
ui.cardButton = Btn(card, "", 220, 34, "primary", function() if ui.cardAction then ui.cardAction() end end, 13)
ui.cardButton:SetPoint("TOP", 0, -150)

-- Details page: one movie, show, season or episode
local detailPage = Page("details")
local hero = CreateFrame("Frame", nil, detailPage)
hero:SetSize(400, 225)
At(hero, detailPage, 20, 20)
ui.heroBg = Fill(hero, "BACKGROUND", C.raised)
ui.heroBg:SetAllPoints()
local heroShade = hero:CreateTexture(nil, "BORDER")
heroShade:SetAllPoints()
heroShade:SetTexture(WHITE)
heroShade:SetGradientAlpha("VERTICAL", 0, 0, 0, .65, 0, 0, 0, 0)
ui.heroLetter = Label(hero, 84, { 1, 1, 1 }, "CENTER")
ui.heroLetter:SetPoint("CENTER", 0, 6)
ui.heroLetter:SetAlpha(.85)
ui.heroPoster = hero:CreateTexture(nil, "ARTWORK")
ui.heroPoster:Hide()
ui.heroVideo = hero:CreateTexture(nil, "ARTWORK")
ui.heroVideo:SetPoint("CENTER")
ui.heroVideo:Hide()
ui.tag = At(Label(detailPage, 10, C.accent), detailPage, 440, 24)
ui.detailTitle = At(Label(detailPage, 20, C.text), detailPage, 440, 42)
ui.detailTitle:SetWidth(CW - 460)
ui.detailTitle:SetWordWrap(true)
ui.detailTitle:SetHeight(52)
ui.detailTitle:SetJustifyV("TOP")
ui.detailMeta = At(Label(detailPage, 12, C.muted), detailPage, 440, 100)
ui.detailMeta:SetWidth(CW - 460)
ui.resumeTrack = At(Fill(detailPage, "BORDER", C.line), detailPage, 440, 126)
ui.resumeTrack:SetSize(CW - 460, 4)
ui.resumeFill = Fill(detailPage, "ARTWORK", C.accent)
ui.resumeFill:SetPoint("LEFT", ui.resumeTrack, "LEFT")
ui.resumeFill:SetHeight(4)
ui.resumeText = At(Label(detailPage, 11, C.muted), detailPage, 440, 136)
ui.playItem = At(Btn(detailPage, "Play", 140, 34, "primary", function() Act("playItem") end, 13), detailPage, 440, 166)
ui.partyAdd = Btn(detailPage, "Add to room queue", 150, 34, "subtle", function() Act("partyAdd") end)
ui.partyAdd:SetPoint("LEFT", ui.playItem, "RIGHT", 8, 0)
ui.toResults = At(Btn(detailPage, "Back to results", 140, 26, "ghost", Nav(function() Act("view", nil, LIBRARY) end), 11), detailPage, 440, 216)
ui.audioHead = Heading(detailPage, "AUDIO", 20, 262)
ui.subHead = Heading(detailPage, "SUBTITLES", 20 + (CW - 40) / 2 + 8, 262)
ui.audioList = At(List(detailPage, (CW - 40) / 2 - 8, 4, 32), detailPage, 20, 280)
ui.subList = At(List(detailPage, (CW - 40) / 2 - 8, 4, 32), detailPage, 20 + (CW - 40) / 2 + 8, 280)
ui.streamHint = At(Label(detailPage, 11, C.muted), detailPage, 20, 284)
ui.streamHint:SetText("Audio and subtitle choices appear once playback starts.")

-- Watch Together page
local partyPage = Page("party")
ui.lobby = CreateFrame("Frame", nil, partyPage)
ui.lobby:SetAllPoints(partyPage)
Heading(ui.lobby, "JOIN A ROOM", 20, 22)
ui.code = At(Input(ui.lobby, 220, 15, "Room code, e.g. AZ-1234"), ui.lobby, 20, 40)
ui.code:SetScript("OnEnterPressed", function(self) Act("join", nil, nil, self:GetText()); self:ClearFocus() end)
ui.join = Btn(ui.lobby, "Join", 90, 28, "subtle", function() Act("join", nil, nil, ui.code:GetText()); ui.code:ClearFocus() end)
ui.join:SetPoint("LEFT", ui.code, "RIGHT", 8, 0)
Heading(ui.lobby, "HOST A ROOM", 20, 92)
At(Btn(ui.lobby, "Create private room", 200, 32, "primary", function() Act("create") end), ui.lobby, 20, 110)
ui.createPublic = At(Btn(ui.lobby, "Create public room", 200, 32, "subtle", function() Act("createPublic") end), ui.lobby, 20, 148)
local lobbyText = At(Label(ui.lobby, 11, C.muted), ui.lobby, 20, 196)
lobbyText:SetWidth(320)
lobbyText:SetWordWrap(true)
lobbyText:SetText("Everyone streams from their own Plex server; the relay only keeps playback in sync. Share the room code with the people you invite.")
Heading(ui.lobby, "PUBLIC ROOMS", 372, 22)
ui.refreshRooms = Btn(ui.lobby, "Refresh", 76, 22, "ghost", function() Act("refreshRooms") end, 11)
ui.refreshRooms:SetPoint("TOPRIGHT", -20, -16)
ui.roomList = At(List(ui.lobby, CW - 392, 8, 40), ui.lobby, 372, 44)
ui.roomHint = At(Label(ui.lobby, 11, C.muted), ui.lobby, 372, 48)
ui.roomHint:SetText("Public rooms are turned off on this relay.")

ui.room = CreateFrame("Frame", nil, partyPage)
ui.room:SetAllPoints(partyPage)
local roomCard = At(CreateFrame("Frame", nil, ui.room), ui.room, 16, 14)
roomCard:SetSize(CW - 32, 64)
Fill(roomCard, "BACKGROUND", C.raised):SetAllPoints()
ui.roomCode = At(Label(roomCard, 22, C.accent), roomCard, 16, 12)
ui.roomInfo = At(Label(roomCard, 11, C.muted), roomCard, 16, 42)
ui.roomInfo:SetWidth(CW - 180)
ui.leave = Btn(roomCard, "Leave room", 110, 30, "danger", function() Act("leave") end)
ui.leave:SetPoint("RIGHT", -16, 0)
ui.request = At(CreateFrame("Frame", nil, ui.room), ui.room, 16, 84)
ui.request:SetSize(CW - 32, 32)
Fill(ui.request, "BACKGROUND", { .22, .16, .04 }):SetAllPoints()
ui.requestText = Label(ui.request, 12, C.text)
ui.requestText:SetPoint("LEFT", 12, 0)
local deny = Btn(ui.request, "Deny", 70, 24, "subtle", function() Act("control", nil, 0) end)
deny:SetPoint("RIGHT", -6, 0)
local allow = Btn(ui.request, "Allow", 70, 24, "primary", function() Act("control", nil, 1) end)
allow:SetPoint("RIGHT", deny, "LEFT", -6, 0)
ui.membersHead = Heading(ui.room, "MEMBERS", 16, 128)
ui.members = At(List(ui.room, 236, 7, 34), ui.room, 16, 144)
ui.queueHead = Heading(ui.room, "SHARED QUEUE", 264, 128)
ui.partyQueue = At(List(ui.room, 252, 6, 34), ui.room, 264, 144)
ui.addCurrent = At(Btn(ui.room, "Add current title", 244, 26, "subtle", function() Act("partyAdd") end, 11), ui.room, 264, 352)
Heading(ui.room, "ROOM", 528, 128)
local roomCol, roomY = 528, 144
local function RoomControl(widget) At(widget, ui.room, roomCol, roomY); roomY = roomY + 29; return widget end
ui.ready = RoomControl(Btn(ui.room, "I'm ready", 208, 26, "subtle", function()
    if Act("ready", nil, ready and 0 or 1) then ready = not ready end
end))
ui.readyCheck = RoomControl(Btn(ui.room, "Start ready check", 208, 26, "subtle", function() Act("readyCheck") end))
ui.live = RoomControl(Btn(ui.room, "Go live", 208, 26, "subtle", function()
    if not state then return end
    if state.partyRole == 1 then Act(state.liveBroadcasting == 1 and "stopLive" or "goLive")
    else Act(state.liveWatching == 1 and "stopWatchLive" or "watchLive") end
end))
ui.shareLayout = RoomControl(Btn(ui.room, "Share my screen layout", 208, 26, "subtle", function() ShareLayout("Shared Cinema") end))
ui.roomSettings = {
    RoomControl(Cycle(ui.room, "Control", 208, { "Host only", "Shared", "On request" },
        function() return state and state.partyPermission or 0 end, function(v) Act("permission", nil, v) end)),
    RoomControl(Cycle(ui.room, "Queue", 208, { "Host managed", "Everyone adds" },
        function() return state and state.partyQueueMode or 0 end, function(v) Act("queueMode", nil, v) end)),
    RoomControl(Switch(ui.room, "Match audio track", 208,
        function() return state and state.partySyncAudio == 1 end, function(on) Act("syncAudio", nil, on and 1 or 0) end)),
    RoomControl(Switch(ui.room, "Match subtitles", 208,
        function() return state and state.partySyncSubtitles == 1 end, function(on) Act("syncSubtitles", nil, on and 1 or 0) end)),
}
ui.disconnect = RoomControl(Cycle(ui.room, "If I drop", 208, { "Keep playing", "Pause 60s", "Pause until back", "Ask host" },
    function() return state and state.partyDisconnect or 0 end, function(v) Act("disconnect", nil, v) end))
ui.liveInfo = At(Label(ui.room, 11, C.muted), ui.room, 16, 392)
ui.liveInfo:SetWidth(CW - 32)

-- Screen controls popout: small and movable, so the screen itself stays in view while adjusting ---
local pop = CreateFrame("Frame", "AzerothPlexScreenControls", UIParent)
local subPages, subTabs, updates, PresetName, OpenScreen = {}, {}, {}
do
local PW, PH, PI = 360, 520, 328
pop:SetSize(PW, PH)
pop:SetFrameStrata("DIALOG")
pop:SetToplevel(true)
pop:SetClampedToScreen(true)
pop:SetMovable(true)
pop:EnableMouse(true)
pop:SetBackdrop({ bgFile = WHITE, edgeFile = WHITE, edgeSize = 1, insets = { left = 1, right = 1, top = 1, bottom = 1 } })
pop:SetBackdropColor(C.bg[1], C.bg[2], C.bg[3], .96)
pop:SetBackdropBorderColor(.24, .2, .13, 1)
pop:Hide()
table.insert(UISpecialFrames, pop:GetName())
db.popout = type(db.popout) == "table" and db.popout or {}
local function PlacePopout()
    pop:ClearAllPoints()
    if db.popout.x then pop:SetPoint("TOPLEFT", UIParent, "BOTTOMLEFT", db.popout.x, db.popout.y)
    else pop:SetPoint("RIGHT", UIParent, "RIGHT", -40, 20) end
end
PlacePopout()
local popHead = CreateFrame("Frame", nil, pop)
popHead:SetPoint("TOPLEFT", 1, -1)
popHead:SetPoint("TOPRIGHT", -1, -1)
popHead:SetHeight(42)
popHead:EnableMouse(true)
popHead:RegisterForDrag("LeftButton")
popHead:SetScript("OnDragStart", function() pop:StartMoving() end)
popHead:SetScript("OnDragStop", function()
    pop:StopMovingOrSizing()
    db.popout.x, db.popout.y = pop:GetLeft(), pop:GetTop()
end)
Fill(popHead, "BACKGROUND", { .045, .05, .07 }):SetAllPoints()
local popMark = Fill(popHead, "ARTWORK", C.accent)
popMark:SetSize(4, 18)
popMark:SetPoint("LEFT", 14, 0)
local popTitle = Label(popHead, 14, C.text)
popTitle:SetPoint("LEFT", 26, 6)
popTitle:SetText("Cinema Screen")
ui.screenStatus = Label(popHead, 10, C.muted)
ui.screenStatus:SetPoint("LEFT", 26, -9)
ui.screenStatus:SetWidth(200)
local popClose = GlyphBtn(popHead, "Close", 30, "ghost", function() pop:Hide() end, .42)
popClose:SetPoint("RIGHT", -6, 0)
local popOpen = Btn(popHead, "Player", 64, 24, "subtle", function() pop:Hide(); frame:Show() end, 11)
popOpen:SetPoint("RIGHT", popClose, "LEFT", -4, 0)

for i, name in ipairs({ "Place", "Picture", "Audio", "Presets", "Nearby" }) do
    local sub = CreateFrame("Frame", nil, pop)
    sub:SetPoint("TOPLEFT", 16, -92)
    sub:SetSize(PI, PH - 120)
    sub:Hide()
    subPages[i] = sub
    subTabs[i] = At(Btn(pop, name, 64, 28, "tab", function() screenTab = i end, 11), pop, 16 + (i - 1) * 66, 52)
    subTabs[i].under = Fill(subTabs[i], "ARTWORK", C.accent)
    subTabs[i].under:SetPoint("BOTTOMLEFT")
    subTabs[i].under:SetPoint("BOTTOMRIGHT")
    subTabs[i].under:SetHeight(2)
end
local tabLine = At(Fill(pop, "BORDER", C.line), pop, 16, 80)
tabLine:SetSize(PI, 1)
ui.popNotice = Label(pop, 10, C.muted)
ui.popNotice:SetPoint("BOTTOMLEFT", 16, 10)
ui.popNotice:SetWidth(PI)

local function Track(widget)
    updates[#updates + 1] = function() widget:Update() end
    return widget
end
local function LayoutSlider(parent, key, text, y, low, high, step, format)
    local caption = At(Label(parent, 12, C.text), parent, 0, y)
    local value = Label(parent, 12, C.accent, "RIGHT")
    value:SetPoint("TOPRIGHT", parent, "TOPLEFT", PI, -y)
    local slider = At(Bar(parent, PI, low, high, step, function(_, v)
        if not applying then layout[key] = v; SetLayout() end
    end), parent, 0, y + 18)
    caption:SetText(text)
    updates[#updates + 1] = function()
        value:SetText(string.format(format, layout[key]))
        slider:SetValue(layout[key])
    end
end
local function LayoutSwitch(parent, key, text, y)
    return Track(At(Switch(parent, text, PI, function() return layout[key] == 1 end, function(on)
        layout[key] = on and 1 or 0
        if key == "compact" and on then layout.outline = 0 end
        SetLayout()
    end), parent, 0, y))
end
local function LayoutCycle(parent, key, text, options, y)
    return Track(At(Cycle(parent, text, PI, options, function() return layout[key] end,
        function(v) layout[key] = v; SetLayout() end), parent, 0, y))
end

local placement = subPages[1]
At(Btn(placement, "Place in front of me", PI, 34, "primary", function() PlaceOrMove("place") end, 13), placement, 0, 0)
LayoutSwitch(placement, "visible", "Show the world screen", 42)
LayoutSwitch(placement, "pinned", "Pin to my viewport instead", 70)
Heading(placement, "NUDGE", 0, 106)
for i, move in ipairs({ { "Left", -0.5, 0, 0 }, { "Right", 0.5, 0, 0 }, { "Nearer", 0, -0.5, 0 },
    { "Farther", 0, 0.5, 0 }, { "Raise", 0, 0, 0.5 }, { "Lower", 0, 0, -0.5 } }) do
    At(Btn(placement, move[1], 106, 26, "subtle", function() PlaceOrMove("move", unpack(move, 2)) end, 11),
        placement, ((i - 1) % 3) * 111, 122 + math.floor((i - 1) / 3) * 30)
end
At(Btn(placement, "Rotate -5°", 162, 26, "subtle", function() layout.rotation = layout.rotation - 5; SetLayout() end, 11), placement, 0, 184)
At(Btn(placement, "Rotate +5°", 162, 26, "subtle", function() layout.rotation = layout.rotation + 5; SetLayout() end, 11), placement, 166, 184)
-- The world sliders and the viewport sliders share one spot; only the active mode's set shows.
ui.worldSliders = At(CreateFrame("Frame", nil, placement), placement, 0, 224)
ui.worldSliders:SetSize(PI, 170)
LayoutSlider(ui.worldSliders, "width", "Width (yards)", 0, 2, 30, .5, "%.1f")
LayoutSlider(ui.worldSliders, "distance", "Placement distance (yards)", 42, 4, 30, .5, "%.1f")
LayoutSlider(ui.worldSliders, "height", "Bottom height (yards)", 84, -3, 10, .25, "%.2f")
LayoutSlider(ui.worldSliders, "rotation", "Rotation (degrees)", 126, -180, 180, 5, "%.0f")
ui.pinSliders = At(CreateFrame("Frame", nil, placement), placement, 0, 224)
ui.pinSliders:SetSize(PI, 170)
LayoutSlider(ui.pinSliders, "pinWidth", "Pinned width", 0, .15, .8, .01, "%.2f")
LayoutSlider(ui.pinSliders, "pinX", "Pinned X", 42, 0, 1, .01, "%.2f")
LayoutSlider(ui.pinSliders, "pinY", "Pinned Y", 84, 0, 1, .01, "%.2f")
ui.position = At(Label(placement, 11, C.muted), placement, 0, 384)
ui.position:SetWidth(PI)

local picture = subPages[2]
LayoutCycle(picture, "aspect", "Aspect ratio", aspects, 0)
LayoutCycle(picture, "fit", "Video fit", fitNames, 30)
LayoutCycle(picture, "frameStyle", "Frame", frameNames, 60)
LayoutSlider(picture, "bias", "Depth offset", 100, -.030, .005, .001, "%.3f")
LayoutSwitch(picture, "depth", "Hide behind world geometry", 150)
LayoutSwitch(picture, "outline", "Placement outline", 178)
LayoutSwitch(picture, "glow", "Ambient glow", 206)
LayoutSwitch(picture, "compact", "Cinema mode (hide panel preview)", 234)
LayoutSwitch(picture, "mini", "Mini player when panel is closed", 262)

local audio = subPages[3]
LayoutSwitch(audio, "spatial", "Fade with distance from the screen", 0)
LayoutSlider(audio, "fullVolume", "Full volume within (yards)", 40, 1, 30, .5, "%.1f")
LayoutSlider(audio, "silent", "Silent beyond (yards)", 82, 10, 120, 1, "%.0f")
ui.audioLevel = At(Label(audio, 12, C.text), audio, 0, 132)
local audioNote = At(Label(audio, 11, C.muted), audio, 0, 154)
audioNote:SetWidth(PI)
audioNote:SetWordWrap(true)
audioNote:SetText("Distance fading is independent of the game's sound mixer. The master volume is on the player bar.")
At(Btn(audio, "Close Plex worker", 180, 28, "danger", function() Act("closeWorker") end), audio, 0, 200)

local presetPage = subPages[4]
Heading(presetPage, "BUILT-IN", 0, 0)
for i, p in ipairs(presets) do
    At(Btn(presetPage, p[1], 162, 28, "subtle", function()
        ApplyPreset(defaults)
        ApplyPreset({ width = p[2], pinned = p[3], pinWidth = p[4], silent = p[5], frameStyle = p[6] })
    end, 11), presetPage, ((i - 1) % 2) * 166, 16 + math.floor((i - 1) / 2) * 32)
end
Heading(presetPage, "MY LAYOUTS", 0, 152)
ui.presetName = At(Input(presetPage, 240, 36, "Layout name"), presetPage, 0, 168)
function PresetName()
    local name = ui.presetName:GetText():gsub("[|%c]", ""):match("^%s*(.-)%s*$")
    return name ~= "" and name or "Custom Cinema"
end
local savePreset = Btn(presetPage, "Save", 82, 28, "primary", function()
    if #db.screenPresets >= 24 then ui.flash = "You can keep up to 24 layouts."; return end
    local entry = { name = PresetName() }
    for key in pairs(defaults) do entry[key] = layout[key] end
    table.insert(db.screenPresets, entry)
    ui.presetName:ClearFocus()
end)
savePreset:SetPoint("LEFT", ui.presetName, "RIGHT", 6, 0)
ui.presetList = At(List(presetPage, PI, 5, 34), presetPage, 0, 204)
ui.share = At(Btn(presetPage, "Share layout with the room", PI, 26, "subtle", function() ShareLayout(PresetName()) end, 11), presetPage, 0, 378)

local nearbyPage = subPages[5]
ui.broadcast = At(Btn(nearbyPage, "Broadcast this screen", PI, 32, "primary", function()
    if state then Act(state.worldPublishing == 1 and "worldStop" or "worldStart") end
end), nearbyPage, 0, 0)
ui.autoWatch = Track(At(Switch(nearbyPage, "Watch broadcasts in my zone", PI,
    function() return state and state.worldAutoWatch == 1 end, function(on) Act("worldAuto", nil, on and 1 or 0) end), nearbyPage, 0, 40))
ui.nearest = At(Btn(nearbyPage, "Watch nearest", 120, 26, "subtle", function()
    if state then Act(state.worldWatching == 1 and "worldUnwatch" or "worldNearest") end
end, 11), nearbyPage, 0, 74)
ui.worldStatus = At(Label(nearbyPage, 11, C.muted), nearbyPage, 130, 81)
ui.worldStatus:SetWidth(PI - 130)
Heading(nearbyPage, "ON THIS MAP", 0, 116)
ui.broadcasters = At(List(nearbyPage, PI, 6, 36), nearbyPage, 0, 132)
ui.nearbyHint = At(Label(nearbyPage, 11, C.muted), nearbyPage, 0, 136)
ui.nearbyHint:SetWidth(PI)
ui.nearbyHint:SetWordWrap(true)
ui.nearbyHint:SetText("No one nearby is broadcasting. Nearby screens need the AzerothPlex media listener on the realm.")

-- Opening the controls closes the big panel, so the world screen is in view while it is adjusted.
function OpenScreen(tab)
    if tab then screenTab = tab end
    localPage = nil
    frame:Hide()
    pop:Show()
end
end

-- Player bar -------------------------------------------------------------------------------------

local bar = CreateFrame("Frame", nil, frame)
bar:SetPoint("BOTTOMLEFT", 1, 1)
bar:SetPoint("BOTTOMRIGHT", -1, 1)
bar:SetHeight(BAR - 1)
Fill(bar, "BACKGROUND", { .05, .056, .078 }):SetAllPoints()
local barLine = Fill(bar, "BORDER", C.line)
barLine:SetPoint("TOPLEFT")
barLine:SetPoint("TOPRIGHT")
barLine:SetHeight(1)
ui.art = Fill(bar, "BACKGROUND", C.raised)
ui.art:SetDrawLayer("ARTWORK")
ui.art:SetSize(56, 56)
ui.art:SetPoint("LEFT", 16, 0)
ui.artIcon = bar:CreateTexture(nil, "OVERLAY")
ui.artIcon:SetSize(56, 56)
ui.artIcon:SetPoint("LEFT", 16, 0)
ui.artIcon:SetTexCoord(.08, .92, .08, .92)
ui.barCover = bar:CreateTexture(nil, "OVERLAY")
ui.barCover:SetSize(56, 56)
ui.barCover:SetPoint("LEFT", 16, 0)
ui.barCover:Hide()
ui.artLetter = Label(bar, 26, { 1, 1, 1 }, "CENTER")
ui.artLetter:SetPoint("CENTER", ui.art)
ui.barVideo = bar:CreateTexture(nil, "OVERLAY")
ui.barVideo:Hide()
ui.state = Label(bar, 9, C.accent)
ui.nowTitle = Label(bar, 13, C.text)
ui.nowSub = Label(bar, 11, C.muted)

local function Jump(ms)
    if state and state.duration > 0 then Act("seek", nil, Clamp(state.position + ms, 0, state.duration)) end
end
ui.play = GlyphBtn(bar, "play", 38, "primary", function()
    if state and state.stopped == 0 and state.paused == 0 then Act("pause")
    else Act("play", nil, music and 1 or 0) end
end)
ui.play:SetPoint("TOP", bar, "TOPLEFT", 480, -9)
ui.back10 = Btn(bar, "-10", 34, 28, "ghost", function() Jump(-10000) end, 11)
ui.back10:SetPoint("RIGHT", ui.play, "LEFT", -8, 0)
ui.prev = GlyphBtn(bar, "prev", 30, "ghost", function() Act("prev") end)
ui.prev:SetPoint("RIGHT", ui.back10, "LEFT", -4, 0)
ui.fwd10 = Btn(bar, "+10", 34, 28, "ghost", function() Jump(10000) end, 11)
ui.fwd10:SetPoint("LEFT", ui.play, "RIGHT", 8, 0)
ui.next = GlyphBtn(bar, "next", 30, "ghost", function() Act(music and "next" or "episode") end)
ui.next:SetPoint("LEFT", ui.fwd10, "RIGHT", 4, 0)
ui.stop = GlyphBtn(bar, "stop", 30, "ghost", function() Act("stop") end)
ui.stop:SetPoint("LEFT", ui.next, "RIGHT", 4, 0)
ui.seek = Bar(bar, 320, 0, 1, 1)
ui.seek:SetPoint("TOP", bar, "TOPLEFT", 480, -56)
ui.seek:SetScript("OnMouseDown", function() draggingSeek = true end)
ui.seek:SetScript("OnMouseUp", function(self)
    if draggingSeek and state and state.stopped == 0 and state.duration > 0 then
        Act("seek", nil, math.floor(self:GetValue()))
    end
    draggingSeek = false
end)
ui.elapsed = Label(bar, 10, C.muted, "RIGHT")
ui.elapsed:SetPoint("RIGHT", ui.seek, "LEFT", -8, 0)
ui.length = Label(bar, 10, C.muted)
ui.length:SetPoint("LEFT", ui.seek, "RIGHT", 8, 0)

local speaker = bar:CreateTexture(nil, "ARTWORK")
speaker:SetTexture(ICONS .. "Speaker")
speaker:SetSize(18, 18)
speaker:SetVertexColor(unpack(C.muted))
speaker:SetPoint("TOPRIGHT", -170, -18)
ui.volume = Bar(bar, 110, 0, 100, 1, function(_, value)
    if draggingVolume and Act("volume", nil, value) then db.volume = value end
end)
ui.volume:SetPoint("LEFT", speaker, "RIGHT", 6, 0)
ui.volume:SetScript("OnMouseDown", function() draggingVolume = true end)
ui.volume:SetScript("OnMouseUp", function() draggingVolume = false end)
ui.volumeLabel = Label(bar, 10, C.muted)
ui.volumeLabel:SetPoint("LEFT", ui.volume, "RIGHT", 8, 0)
local speeds = { 500, 750, 1000, 1250, 1500, 2000 }
ui.speed = Btn(bar, "1.0x", 54, 24, "subtle", nil, 11)
ui.speed:RegisterForClicks("LeftButtonUp", "RightButtonUp")
ui.speed:SetPoint("TOPRIGHT", -112, -50)
ui.speed:SetScript("OnClick", function(_, mouse)
    local current = state and state.speed or 1000
    local index = 3
    for i, value in ipairs(speeds) do if value == current then index = i end end
    index = Clamp(index + (mouse == "RightButton" and -1 or 1), 1, #speeds)
    Act("speed", nil, speeds[index])
end)
ui.barQueue = Btn(bar, "Queue", 94, 24, "subtle", function()
    localPage = localPage ~= "queue" and "queue" or nil
end, 11)
ui.barQueue:SetPoint("TOPRIGHT", -16, -50)
ui.barScreen = Btn(bar, "Screen", 90, 24, "subtle", function()
    if pop:IsShown() then pop:Hide() else OpenScreen() end
end, 11)
ui.barScreen:SetPoint("TOPRIGHT", -16, -50)

-- Floating prompts above the player bar
ui.skip = Btn(frame, "Skip intro", 130, 30, "primary", function() if ui.skipIndex then Act("skip", ui.skipIndex) end end, 12)
ui.skip:SetPoint("BOTTOMRIGHT", -20, BAR + 34)
ui.skip:SetFrameLevel(frame:GetFrameLevel() + 20)
ui.upNext = CreateFrame("Frame", nil, frame)
ui.upNext:SetSize(420, 40)
ui.upNext:SetPoint("BOTTOMRIGHT", -20, BAR + 34)
ui.upNext:SetFrameLevel(frame:GetFrameLevel() + 20)
Fill(ui.upNext, "BACKGROUND", { .09, .1, .14 }):SetAllPoints()
local upMark = Fill(ui.upNext, "ARTWORK", C.accent)
upMark:SetPoint("TOPLEFT")
upMark:SetPoint("BOTTOMLEFT")
upMark:SetWidth(3)
ui.upText = Label(ui.upNext, 12, C.text)
ui.upText:SetPoint("LEFT", 14, 0)
ui.upText:SetWidth(230)
local upCancel = Btn(ui.upNext, "Cancel", 64, 26, "subtle", function() Act("cancelAutoplay") end, 11)
upCancel:SetPoint("RIGHT", -7, 0)
local upPlay = Btn(ui.upNext, "Play now", 84, 26, "primary", function() Act("episode") end, 11)
upPlay:SetPoint("RIGHT", upCancel, "LEFT", -6, 0)

-- Pinned viewport screen -------------------------------------------------------------------------

local pip = CreateFrame("Frame", "AzerothPlexPinnedScreen", UIParent)
pip:SetFrameStrata("HIGH")
pip:EnableMouse(true)
pip:Hide()
local pipGlow = Fill(pip, "BACKGROUND", { 1, 1, 1 })
pipGlow:SetPoint("TOPLEFT", -10, 10)
pipGlow:SetPoint("BOTTOMRIGHT", 10, -10)
local pipFrame = Fill(pip, "BACKGROUND", { 1, 1, 1 })
pipFrame:SetPoint("TOPLEFT", -3, 3)
pipFrame:SetPoint("BOTTOMRIGHT", 3, -3)
Fill(pip, "BACKGROUND", { 0, 0, 0 }):SetAllPoints(pip)
local pipImage = pip:CreateTexture(nil, "ARTWORK")
pipImage:SetPoint("CENTER")
local pipHeader = CreateFrame("Button", nil, pip)
pipHeader:SetPoint("TOPLEFT")
pipHeader:SetPoint("TOPRIGHT", -24, 0)
pipHeader:SetHeight(22)
local pipShade = pipHeader:CreateTexture(nil, "OVERLAY")
pipShade:SetAllPoints()
pipShade:SetTexture(WHITE)
pipShade:SetGradientAlpha("VERTICAL", 0, 0, 0, 0, 0, 0, 0, .7)
local pipLabel = Label(pipHeader, 10, C.text)
pipLabel:SetPoint("LEFT", 8, 0)
pipLabel:SetText("Drag to move")
pipLabel:SetAlpha(.8)
local unpin = GlyphBtn(pip, "Close", 24, "ghost", function() layout.pinned = 0; SetLayout() end, .45)
unpin:SetPoint("TOPRIGHT")
local resize = CreateFrame("Button", nil, pip)
resize:SetSize(20, 20)
resize:SetPoint("BOTTOMRIGHT")
resize:SetNormalTexture("Interface\\ChatFrame\\UI-ChatIM-SizeGrabber-Up")
resize:SetHighlightTexture("Interface\\ChatFrame\\UI-ChatIM-SizeGrabber-Highlight", "ADD")
local pipDrag, pipAspect, pipFit
local function Drag(kind)
    local x, y = GetCursorPosition()
    pipDrag = { kind, x, y, layout.pinX, layout.pinY, layout.pinWidth }
end
local function PlacePip()
    pip:ClearAllPoints()
    pip:SetPoint("TOPLEFT", UIParent, "TOPLEFT", layout.pinX * UIParent:GetWidth(), -layout.pinY * UIParent:GetHeight())
    local width = layout.pinWidth * UIParent:GetWidth()
    pip:SetSize(width, width / DisplayAspect())
end
pipHeader:SetScript("OnMouseDown", function(_, button) if button == "LeftButton" then Drag("move") end end)
resize:SetScript("OnMouseDown", function(_, button) if button == "LeftButton" then Drag("size") end end)
pipHeader:SetScript("OnMouseUp", function() pipDrag = nil end)
resize:SetScript("OnMouseUp", function() pipDrag = nil end)
pip:SetScript("OnHide", function() pipDrag = nil; pipAspect, pipFit = nil, nil end)
pip:SetScript("OnUpdate", function()
    if not pipDrag then return end
    if IsMouseButtonDown and not IsMouseButtonDown("LeftButton") then pipDrag = nil; return end
    local x, y = GetCursorPosition()
    local scale = UIParent:GetEffectiveScale()
    local dx, dy = (x - pipDrag[2]) / scale / UIParent:GetWidth(), (y - pipDrag[3]) / scale / UIParent:GetHeight()
    if pipDrag[1] == "move" then layout.pinX, layout.pinY = pipDrag[4] + dx, pipDrag[5] - dy
    else layout.pinWidth = pipDrag[6] + dx end
    ClampPinned()
    PlacePip()
end)

-- Mini player ------------------------------------------------------------------------------------

local mini = CreateFrame("Frame", "AzerothPlexMiniPlayer", UIParent)
mini:SetPoint("BOTTOM", 0, 145)
mini:SetSize(380, 62)
mini:SetFrameStrata("DIALOG")
mini:SetMovable(true)
mini:EnableMouse(true)
mini:RegisterForDrag("LeftButton")
mini:SetScript("OnDragStart", mini.StartMoving)
mini:SetScript("OnDragStop", mini.StopMovingOrSizing)
mini:SetBackdrop({ bgFile = WHITE, edgeFile = WHITE, edgeSize = 1, insets = { left = 1, right = 1, top = 1, bottom = 1 } })
mini:SetBackdropColor(.05, .056, .078, .97)
mini:SetBackdropBorderColor(.24, .2, .13, 1)
mini:Hide()
ui.miniProgress = Fill(mini, "ARTWORK", C.accent)
ui.miniProgress:SetPoint("TOPLEFT", 1, -1)
ui.miniProgress:SetHeight(2)
ui.miniTitle = Label(mini, 12, C.text)
ui.miniTitle:SetPoint("TOPLEFT", 12, -10)
ui.miniTitle:SetWidth(270)
ui.miniTime = Label(mini, 10, C.muted, "RIGHT")
ui.miniTime:SetPoint("TOPRIGHT", -12, -11)
local miniBack = Btn(mini, "-10", 36, 24, "ghost", function() Jump(-10000) end, 11)
miniBack:SetPoint("BOTTOMLEFT", 8, 7)
ui.miniPlay = GlyphBtn(mini, "pause", 26, "primary", function()
    if state then Act(state.paused == 1 and "play" or "pause") end
end)
ui.miniPlay:SetPoint("LEFT", miniBack, "RIGHT", 4, 0)
local miniFwd = Btn(mini, "+10", 36, 24, "ghost", function() Jump(10000) end, 11)
miniFwd:SetPoint("LEFT", ui.miniPlay, "RIGHT", 4, 0)
local miniStop = GlyphBtn(mini, "stop", 26, "ghost", function() Act("stop") end)
miniStop:SetPoint("LEFT", miniFwd, "RIGHT", 4, 0)
local miniOpen = Btn(mini, "Open Azeroth Plex", 140, 24, "subtle", function()
    if state and state.playing.type ~= "track" then SetMode(false) end
    frame:Show()
end, 11)
miniOpen:SetPoint("BOTTOMRIGHT", -8, 7)

-- Always-on music player -------------------------------------------------------------------------
-- Replaces the mini player while a track plays: the Plex cover (generated from the album's colour
-- until it arrives), the cover's average colour as the card's accent, a waveform seek bar and controls.

db.music = type(db.music) == "table" and db.music or {}
if db.music.enabled == nil then db.music.enabled = true end
-- Three sizes: the full card, a compact bar, and a slim strip that docks along the top of the screen.
if db.music.mode ~= "compact" and db.music.mode ~= "strip" then db.music.mode = db.music.compact and "compact" or "full" end
db.music.compact = nil
local RenderNowPlaying
do
local NW, NH, CPW, CPH, SW, SH, PAD, WAVE = 300, 552, 340, 72, 600, 30, 20, 52
local INNER = NW - 2 * PAD
local np = CreateFrame("Frame", "AzerothPlexNowPlaying", UIParent)
np:SetFrameStrata("MEDIUM")
np:SetClampedToScreen(true)
np:SetMovable(true)
np:EnableMouse(true)
np:RegisterForDrag("LeftButton")
np:SetSize(NW, NH)
np:Hide()
-- The strip keeps its own spot (top centre by default); the card and the compact bar share one.
local function PlaceCard()
    np:ClearAllPoints()
    if db.music.mode == "strip" then
        if db.music.sx then np:SetPoint("TOPLEFT", UIParent, "BOTTOMLEFT", db.music.sx, db.music.sy)
        else np:SetPoint("TOP", UIParent, "TOP", 0, -4) end
    elseif db.music.x then np:SetPoint("TOPLEFT", UIParent, "BOTTOMLEFT", db.music.x, db.music.y)
    else np:SetPoint("TOPRIGHT", UIParent, "TOPRIGHT", -40, -230) end
end
PlaceCard()
np:SetScript("OnDragStart", np.StartMoving)
np:SetScript("OnDragStop", function(self)
    self:StopMovingOrSizing()
    if db.music.mode == "strip" then db.music.sx, db.music.sy = self:GetLeft(), self:GetTop()
    else db.music.x, db.music.y = self:GetLeft(), self:GetTop() end
end)
local function SetMusicMode(mode)
    db.music.mode = mode
    PlaceCard()
end
np:SetBackdrop({ bgFile = WHITE, edgeFile = WHITE, edgeSize = 1, insets = { left = 1, right = 1, top = 1, bottom = 1 } })
np:SetBackdropColor(.035, .038, .05, .97)
np:SetBackdropBorderColor(1, 1, 1, .08)
-- The cover's colour washes in from the top and is gone by the middle of the card.
local wash = np:CreateTexture(nil, "BORDER")
wash:SetTexture(WHITE)
wash:SetPoint("TOPLEFT", 1, -1)
wash:SetPoint("TOPRIGHT", -1, -1)

-- Cover: the real image when it has arrived, otherwise a tile in the album's colour.
local art = CreateFrame("Button", nil, np)
art.bg = art:CreateTexture(nil, "BACKGROUND")
art.bg:SetTexture(WHITE)
art.bg:SetAllPoints()
art.letter = Label(art, 110, { 1, 1, 1 }, "CENTER")
art.letter:SetAlpha(.85)
art.image = art:CreateTexture(nil, "ARTWORK")
art.image:SetAllPoints()
art.image:Hide()
art.frame = CreateFrame("Frame", nil, art)
art.frame:SetAllPoints()
art.frame:SetBackdrop({ edgeFile = WHITE, edgeSize = 1 })
art.frame:SetBackdropBorderColor(1, 1, 1, .10)
art:SetScript("OnClick", function()
    SetMode(true)
    localPage = "queue"
    if not frame:IsShown() then SlashCmdList.AZEROTHPLEX("music") end
end)

local stateDot = Fill(np, "ARTWORK", { 1, 1, 1 })
stateDot:SetSize(6, 6)
local stateText = Label(np, 9, C.muted)
local queueButton = Btn(np, "Queue", 54, 20, "ghost", function()
    SetMode(true)
    localPage = "queue"
    if not frame:IsShown() then SlashCmdList.AZEROTHPLEX("music") end
end, 10)
local compactButton = GlyphBtn(np, "Minimize", 22, "ghost", function()
    SetMusicMode(db.music.mode == "full" and "compact" or "full")
end, .62)
local stripButton = GlyphBtn(np, "Strip", 22, "ghost", function() SetMusicMode("strip") end, .62)
local closeButton = GlyphBtn(np, "Close", 22, "ghost", function() ui.npDismissed = state and state.playing.id end, .55)

local titleText = Label(np, 16, C.text, "CENTER")
local artistText = Label(np, 12, { .84, .85, .9 }, "CENTER")
local albumText = Label(np, 11, C.muted, "CENTER")

-- Waveform seek bar: a fixed per-track shape, filled up to the playhead; click to seek.
local wave = CreateFrame("Button", nil, np)
wave:SetSize(INNER, 28)
wave.bars = {}
local step = INNER / WAVE
for i = 1, WAVE do
    local bar = wave:CreateTexture(nil, "ARTWORK")
    bar:SetTexture(WHITE)
    bar:SetWidth(step - 2)
    bar:SetPoint("LEFT", (i - 1) * step + 1, 0)
    wave.bars[i] = bar
end
wave:SetScript("OnClick", function(self)
    if not (state and state.duration > 0) then return end
    local x = GetCursorPosition() / self:GetEffectiveScale() - self:GetLeft()
    Act("seek", nil, math.floor(Clamp(x / INNER, 0, 1) * state.duration))
end)
local elapsedText = Label(np, 10, C.muted)
local remainText = Label(np, 10, C.muted, "RIGHT")

local play = GlyphBtn(np, "pause", 46, "primary", function()
    if state then Act(state.paused == 1 and "play" or "pause", nil, 1) end
end)
local prev = GlyphBtn(np, "prev", 34, "ghost", function() Act("prev") end)
local nextButton = GlyphBtn(np, "next", 34, "ghost", function() Act("next") end)
local seekBack = Btn(np, "-10", 32, 26, "ghost", function() Jump(-10000) end, 10)
local seekFwd = Btn(np, "+10", 32, 26, "ghost", function() Jump(10000) end, 10)

local speaker = np:CreateTexture(nil, "ARTWORK")
speaker:SetTexture(ICONS .. "Speaker")
speaker:SetSize(14, 14)
speaker:SetVertexColor(.7, .72, .78)
local draggingCardVolume = false
local volume = Bar(np, INNER - 60, 0, 100, 1, function(_, value)
    if draggingCardVolume and Act("volume", nil, value) then db.volume = value end
end)
volume:SetScript("OnMouseDown", function() draggingCardVolume = true end)
volume:SetScript("OnMouseUp", function() draggingCardVolume = false end)
local volumeText = Label(np, 10, C.muted, "RIGHT")
local divider = Fill(np, "ARTWORK", { 1, 1, 1 }, .06)
divider:SetHeight(1)
local metaText = Label(np, 10, C.muted, "CENTER")
local miniProgress = np:CreateTexture(nil, "OVERLAY")
miniProgress:SetTexture(WHITE)
miniProgress:SetHeight(2)

local layoutMode
local function Layout()
    local mode = db.music.mode
    if layoutMode == mode then return end
    layoutMode = mode
    local full, compact, strip = mode == "full", mode == "compact", mode == "strip"
    local all = { art, art.letter, stateDot, stateText, queueButton, compactButton, stripButton, closeButton, titleText,
        artistText, albumText, wave, elapsedText, remainText, play, prev, nextButton, seekBack, seekFwd, speaker, volume,
        volumeText, divider, metaText, miniProgress, wash }
    for _, widget in ipairs(all) do widget:ClearAllPoints() end
    for _, widget in ipairs({ stateDot, stateText, queueButton, albumText, wave, remainText, seekBack, seekFwd, speaker,
        volume, volumeText, divider, metaText }) do
        Show(widget, full)
    end
    Show(artistText, not strip)
    Show(elapsedText, not compact)
    Show(prev, not compact)
    Show(nextButton, not compact)
    Show(stripButton, not strip)
    Show(miniProgress, not full)
    Show(wash, not strip)
    SetGlyph(compactButton, full and "Minimize" or "Expand")
    wash:SetPoint("TOPLEFT", 1, -1)
    wash:SetPoint("TOPRIGHT", -1, -1)
    art.letter:SetPoint("CENTER", 0, 2)
    titleText:SetJustifyH(full and "CENTER" or "LEFT")
    if strip then
        np:SetSize(SW, SH)
        art:SetSize(SH - 6, SH - 6)
        art:SetPoint("LEFT", 3, 0)
        art.letter:SetFont(FONT, 13)
        titleText:SetFont(FONT, 12)
        titleText:SetPoint("LEFT", SH + 6, 1)
        titleText:SetWidth(SW - SH - 6 - 240)
        elapsedText:SetJustifyH("RIGHT")
        elapsedText:SetWidth(76)
        elapsedText:SetPoint("RIGHT", -156, 1)
        closeButton:SetPoint("RIGHT", -4, 0)
        compactButton:SetPoint("RIGHT", closeButton, "LEFT", -2, 0)
        nextButton:SetSize(24, 24)
        nextButton:SetPoint("RIGHT", compactButton, "LEFT", -10, 0)
        play:SetSize(24, 24)
        play:SetPoint("RIGHT", nextButton, "LEFT", -4, 0)
        prev:SetSize(24, 24)
        prev:SetPoint("RIGHT", play, "LEFT", -4, 0)
        miniProgress:SetPoint("BOTTOMLEFT", 1, 1)
    elseif compact then
        np:SetSize(CPW, CPH)
        wash:SetHeight(CPH - 2)
        art:SetSize(52, 52)
        art:SetPoint("LEFT", 10, 0)
        art.letter:SetFont(FONT, 24)
        titleText:SetFont(FONT, 13)
        titleText:SetPoint("TOPLEFT", 74, -17)
        titleText:SetWidth(CPW - 74 - 120)
        artistText:SetJustifyH("LEFT")
        artistText:SetFont(FONT, 11)
        artistText:SetPoint("TOPLEFT", 74, -36)
        artistText:SetWidth(CPW - 74 - 120)
        play:SetSize(34, 34)
        play:SetPoint("RIGHT", -76, 0)
        closeButton:SetPoint("RIGHT", -6, 0)
        compactButton:SetPoint("RIGHT", closeButton, "LEFT", -2, 0)
        stripButton:SetPoint("RIGHT", compactButton, "LEFT", -2, 0)
        miniProgress:SetPoint("BOTTOMLEFT", 1, 1)
    else
        np:SetSize(NW, NH)
        wash:SetHeight(NH * .55)
        stateDot:SetPoint("TOPLEFT", PAD, -17)
        stateText:SetPoint("LEFT", stateDot, "RIGHT", 7, 0)
        closeButton:SetPoint("TOPRIGHT", -10, -9)
        compactButton:SetPoint("RIGHT", closeButton, "LEFT", -2, 0)
        stripButton:SetPoint("RIGHT", compactButton, "LEFT", -2, 0)
        queueButton:SetPoint("RIGHT", stripButton, "LEFT", -4, 0)
        art:SetSize(INNER, INNER)
        art:SetPoint("TOPLEFT", PAD, -40)
        art.letter:SetFont(FONT, 110)
        titleText:SetFont(FONT, 16)
        titleText:SetPoint("TOP", 0, -318)
        titleText:SetWidth(INNER)
        artistText:SetJustifyH("CENTER")
        artistText:SetFont(FONT, 12)
        artistText:SetPoint("TOP", 0, -340)
        artistText:SetWidth(INNER)
        albumText:SetPoint("TOP", 0, -358)
        albumText:SetWidth(INNER)
        wave:SetPoint("TOPLEFT", PAD, -384)
        elapsedText:SetJustifyH("LEFT")
        elapsedText:SetWidth(100)
        elapsedText:SetPoint("TOPLEFT", PAD, -416)
        remainText:SetPoint("TOPRIGHT", -PAD, -416)
        play:SetSize(46, 46)
        play:SetPoint("TOP", 0, -436)
        prev:SetSize(34, 34)
        prev:SetPoint("RIGHT", play, "LEFT", -14, 0)
        nextButton:SetSize(34, 34)
        nextButton:SetPoint("LEFT", play, "RIGHT", 14, 0)
        seekBack:SetPoint("RIGHT", prev, "LEFT", -8, 0)
        seekFwd:SetPoint("LEFT", nextButton, "RIGHT", 8, 0)
        speaker:SetPoint("TOPLEFT", PAD, -500)
        volume:SetPoint("LEFT", speaker, "RIGHT", 10, 0)
        volumeText:SetPoint("TOPRIGHT", -PAD, -501)
        divider:SetPoint("TOPLEFT", PAD, -524)
        divider:SetWidth(INNER)
        metaText:SetPoint("TOP", 0, -532)
        metaText:SetWidth(INNER)
    end
    SetGlyph(play, ui.npGlyph or "pause")
    SetGlyph(prev, "prev")
    SetGlyph(nextButton, "next")
end

-- An accent that stays readable on the dark card whatever the cover's colour is.
local function Accent(r, g, b)
    local peak = math.max(r, g, b, .01)
    local scale = Clamp(.92 / peak, 1, 4)
    r, g, b = math.min(1, r * scale), math.min(1, g * scale), math.min(1, b * scale)
    local grey = (r + g + b) / 3
    if peak - math.min(r, g, b) < .08 then return .9, .9, .92 end -- a grey cover gets a neutral accent
    return r * .85 + grey * .15, g * .85 + grey * .15, b * .85 + grey * .15
end

local hue, themeKey = { 1, 1, 1 }, nil
local function Theme(r, g, b, base)
    local ar, ag, ab = Accent(r, g, b)
    hue[1], hue[2], hue[3] = ar, ag, ab
    wash:SetGradientAlpha("VERTICAL", ar, ag, ab, 0, ar, ag, ab, .20)
    art.bg:SetGradientAlpha("VERTICAL", base[1] * .45, base[2] * .45, base[3] * .45, 1, ar * .8, ag * .8, ab * .8, 1)
    Tone(play, ar, ag, ab)
    miniProgress:SetVertexColor(ar, ag, ab, 1)
    stateDot:SetVertexColor(ar, ag, ab, 1)
    volume.fill:SetTexture(ar, ag, ab, 1)
end

local shapeKey, shape = nil, {}
-- A deterministic waveform per track (Park-Miller steps stay exact in doubles), smoothed and enveloped.
local function Shape(key)
    if key == shapeKey then return end
    shapeKey = key
    local seed = 7
    for i = 1, #key do seed = (seed * 31 + key:byte(i)) % 2147483647 end
    local raw = {}
    for i = 1, WAVE do
        seed = (seed * 16807) % 2147483647
        raw[i] = seed % 1000 / 1000
    end
    for i = 1, WAVE do
        local smooth = (raw[math.max(1, i - 1)] + raw[i] * 2 + raw[math.min(WAVE, i + 1)]) / 4
        shape[i] = math.max(.14, smooth * (.5 + .5 * math.sin(math.pi * (i - .5) / WAVE)))
    end
end

local position, stamp, clock, fade, boundArt = 0, 0, 0, 1, nil
np:SetScript("OnShow", function(self) fade = 0; self:SetAlpha(0) end)
np:SetScript("OnUpdate", function(self, elapsed)
    clock = clock + elapsed
    if fade < 1 then fade = math.min(1, fade + elapsed * 4); self:SetAlpha(fade) end
    if not state then return end
    local playing = state.stopped == 0 and state.paused == 0
    local duration = state.duration or 0
    local now = Clamp(position + (playing and (GetTime() - stamp) * (state.speed or 1000) or 0), 0, duration)
    local done = duration > 0 and now / duration or 0
    stateDot:SetAlpha(playing and (.4 + .6 * math.abs(math.sin(clock * 2.5))) or .35)
    if db.music.mode ~= "full" then
        miniProgress:SetWidth(math.max(1, (self:GetWidth() - 2) * done))
        if db.music.mode == "strip" then elapsedText:SetText(Time(now) .. " / " .. Time(duration)) end
        return
    end
    elapsedText:SetText(Time(now))
    remainText:SetText("-" .. Time(duration - now))
    local head = done * WAVE
    for i, bar in ipairs(wave.bars) do
        local lift = playing and math.max(0, 1 - math.abs(i - head) / 3) * .22 * math.abs(math.sin(clock * 5 + i)) or 0
        bar:SetHeight(math.max(2, (shape[i] + lift) * 28))
        if i <= head then bar:SetVertexColor(hue[1], hue[2], hue[3], 1)
        else bar:SetVertexColor(1, 1, 1, .18) end
    end
end)

function RenderNowPlaying()
    local current = state and state.playing
    local show = db.music.enabled and current ~= nil and current.type == "track" and current.id ~= "" and
        state.stopped == 0 and current.id ~= ui.npDismissed
    Show(np, show)
    if not show then return false end
    Layout()
    local album = current.parent ~= "" and current.parent or current.title
    local hasArt = state.artKey == current.id
    if hasArt and boundArt ~= current.id then boundArt = AzerothPlex_Art(art.image) and current.id or nil end
    hasArt = hasArt and boundArt == current.id
    Show(art.image, hasArt)
    Show(art.letter, not hasArt)
    local key = hasArt and ("art:" .. current.id) or ("tile:" .. album)
    if key ~= themeKey then
        themeKey = key
        local base = TileColor(album)
        if hasArt then
            local rgb = state.artColor or 0
            local r, g, b = math.floor(rgb / 65536) / 255, math.floor(rgb / 256) % 256 / 255, rgb % 256 / 255
            Theme(r, g, b, { r, g, b })
        else
            Theme(base[1], base[2], base[3], base)
        end
    end
    Shape(current.id)
    position, stamp = state.position, GetTime()
    art.letter:SetText(Initial(album))
    stateText:SetText(state.paused == 1 and "PAUSED" or "NOW PLAYING")
    local artistName = Plain(current.artist ~= "" and current.artist or "Unknown artist")
    titleText:SetText(db.music.mode == "strip" and (Plain(current.title) .. "  ·  " .. artistName) or Plain(current.title))
    artistText:SetText(Plain(current.artist ~= "" and current.artist or "Unknown artist"))
    albumText:SetText(current.parent ~= "" and (Plain(current.parent) .. (current.year > 0 and ("  ·  " .. current.year) or "")) or "")
    local queue = state.queue or {}
    local meta = {}
    if current.index > 0 then meta[#meta + 1] = "Track " .. current.index end
    if #queue > 1 then meta[#meta + 1] = string.format("%d of %d", state.queueIndex, #queue) end
    local upcoming = queue[state.queueIndex + 1]
    if upcoming then meta[#meta + 1] = "Next: " .. Plain(upcoming.title) end
    metaText:SetText(table.concat(meta, "   ·   "))
    ui.npGlyph = state.paused == 1 and "play" or "pause"
    SetGlyph(play, ui.npGlyph)
    Enable(prev, state.queueIndex > 1)
    Enable(nextButton, state.queueIndex < #queue)
    if not draggingCardVolume then volume:SetValue(state.volume or tonumber(db.volume) or 80) end
    volumeText:SetText(math.floor(volume:GetValue()) .. "%")
    return true
end
end

-- Refresh ----------------------------------------------------------------------------------------

local function LibraryAllowed(kind)
    if music then return kind == "artist" end
    return kind == "movie" or kind == "show"
end

local musicCategories = { { "Artists", 8 }, { "Albums", 9 }, { "Songs", 10 }, { "Playlists", 15 } }
local movieCategories = { { "Movies", 1 }, { "Recently added", 16 } }
local tvCategories = { { "Shows", 2 }, { "Seasons", 3 }, { "Episodes", 4 }, { "Recently added", 16 } }

local function Categories(library)
    if not library then return nil end
    if music and library.type == "artist" then return musicCategories end
    if not music and library.type == "show" then return tvCategories end
    if not music and library.type == "movie" then return movieCategories end
end

local function SelectedLibrary()
    for _, library in ipairs(state.libraries) do
        if library.id == state.library and LibraryAllowed(library.type) then return library end
    end
end

local function OpenLibrary(index, library)
    if Act("library", index) then
        ui.search:SetText("")
        navKey = nil
        if music then db.server, db.library = state.server, library.id end
    end
end

local function Home() Act("view", nil, HOME) end

local function SignOut()
    restore, restoreServer, restoreLibrary = false, nil, nil
    db.server, db.library = nil, nil
    Act("logout")
end

local function RememberedSelection()
    if not restore or not music or state.busy == 1 then return end
    if state.view == SERVERS and db.server and not restoreServer then
        for i, server in ipairs(state.servers) do
            if server.id == db.server then
                if Act("server", i) then restoreServer = true end
                return
            end
        end
    elseif state.view == HOME and state.server == db.server and db.library and not restoreLibrary then
        for i, library in ipairs(state.libraries) do
            if library.type == "artist" and library.id == db.library then
                if Act("library", i) then restoreLibrary = true end
                return
            end
        end
    end
end

local function ServerName()
    for _, server in ipairs(state.servers) do
        if server.id == state.server then return Plain(server.title) end
    end
end

local function BuildNav()
    local entries = {}
    local function Add(entry) entries[#entries + 1] = entry end
    if not state then
        Add({ header = "AZEROTH PLEX" })
        Add({ label = "Start Plex", icon = ICON.server, click = function() AzerothPlex_Start() end })
    elseif state.view == LOGIN then
        Add({ header = "ACCOUNT" })
        Add({ label = "Sign in to Plex", icon = ICON.server, active = true, click = function() Act("login") end })
    elseif state.server == "" or state.view == SERVERS then
        Add({ header = "SERVERS" })
        for index, server in ipairs(state.servers) do
            Add({ label = server.title, icon = ICON.server, active = server.id == state.server,
                click = function() Act("server", index) end })
        end
        if state.server ~= "" then Add({ label = "Back to libraries", click = Nav(Home) }) end
    else
        local browsing = not localPage and (state.view == LIBRARY or state.view == DETAILS or state.view == PLAYER)
        Add({ header = music and "MUSIC LIBRARIES" or "VIDEO LIBRARIES" })
        local any
        for index, library in ipairs(state.libraries) do
            if LibraryAllowed(library.type) then
                any = true
                local selected = library.id == state.library
                local categories = selected and Categories(library)
                Add({ label = library.title, icon = music and ICON.music or ICON.library,
                    active = selected and not categories and browsing and not navKey,
                    click = Nav(function() OpenLibrary(index, library) end) })
                if categories then
                    for _, category in ipairs(categories) do
                        Add({ label = category[1], indent = 8,
                            active = browsing and not navKey and state.root == 0 and state.category == category[2],
                            click = state.busy ~= 1 and Nav(function()
                                if Act("category", nil, category[2]) then navKey = nil; ui.search:SetText("") end
                            end) or nil })
                    end
                end
            end
        end
        if not any then Add({ label = "No " .. (music and "music" or "video") .. " libraries" }) end
        if music then
            Add({ header = "LISTENING" })
            Add({ label = "Up next", icon = ICON.queue, count = #state.queue > 0 and tostring(#state.queue) or nil,
                active = localPage == "queue", click = function() localPage = "queue" end })
            Add({ label = "Now playing card", icon = ICON.music, count = db.music.enabled and "On" or "Off",
                click = function() db.music.enabled = not db.music.enabled; ui.npDismissed = nil end })
        else
            Add({ header = "DISCOVER" })
            for _, entry in ipairs({ { "Continue watching", 0, ICON.watch }, { "On deck", 3, ICON.deck },
                { "New movies", 1, ICON.recent }, { "New episodes", 2, ICON.recent }, { "Recently watched", 4, ICON.watched } }) do
                local key = "home" .. entry[2]
                Add({ label = entry[1], icon = entry[3], active = navKey == key and state.view == LIBRARY and not localPage,
                    click = Nav(function() if Act("home", nil, entry[2]) then navKey = key end end) })
            end
            Add({ label = "Watchlist", icon = ICON.watchlist,
                count = state.watchlistLoaded == 1 and tostring(state.watchlistCount) or nil,
                active = navKey == "watchlist" and state.view == LIBRARY and not localPage,
                click = Nav(function() if Act("watchlist") then navKey = "watchlist" end end) })
            Add({ header = "TOGETHER" })
            Add({ label = "Watch Together", icon = ICON.party, count = state.room ~= "" and Plain(state.room) or nil,
                active = state.view == PARTY and not localPage, click = Nav(function() Act("view", nil, PARTY) end) })
            Add({ label = "Nearby screens", icon = ICON.nearby,
                count = state.worldCount > 0 and tostring(state.worldCount) or nil,
                click = function() OpenScreen(5) end })
            Add({ header = "SCREEN" })
            Add({ label = "Cinema screen", icon = ICON.screen, click = function() OpenScreen(screenTab == 5 and 1 or nil) end })
        end
    end
    ui.navEntries = entries
    RenderNav()
end

local function ItemRow(index, item)
    local track = music and item.type == "track"
    local sub = item.artist ~= "" and item.artist or item.parent ~= "" and item.parent or ""
    if item.type == "episode" and item.season > 0 and item.index > 0 then
        sub = string.format("S%02d E%02d", item.season, item.index) .. (sub ~= "" and "  ·  " .. sub or "")
    elseif item.year > 0 then
        sub = (sub ~= "" and sub .. "  ·  " or "") .. item.year
    elseif item.type == "playlist" then sub = "Playlist" end
    local kind = item.type ~= "" and (item.type:sub(1, 1):upper() .. item.type:sub(2)) or ""
    local playing = state.playing.id ~= "" and state.playing.id == item.id
    -- tracks inside an album or playlist show their number; everywhere else media shows its art
    local numbered = track and state.depth > 0
    local shape = (item.type == "episode" or item.type == "clip") and "wide" or
        (item.type == "artist" or item.type == "album" or item.type == "track" or item.type == "playlist") and "square" or "poster"
    return {
        thumb = not numbered and { index, item.id } or nil, shape = not numbered and shape or nil,
        title = item.title, sub = sub ~= "" and sub or kind,
        meta = item.duration > 0 and Time(item.duration) or nil,
        tile = not numbered and item.title or nil, num = numbered and (item.index > 0 and tostring(item.index) or "·") or nil,
        viewed = item.viewed == 1 and not track, active = playing,
        progress = item.resume > 0 and item.duration > 0 and item.resume / item.duration or nil,
        click = function() Act(track and "musicPlay" or "item", index) end,
        actions = track and { { "+", function() Act("enqueue", index) end, 30 } } or nil,
    }
end

local function ListRows()
    local rows, view = {}, state.view
    local function Add(row) rows[#rows + 1] = row end
    if localPage == "queue" then
        for index, entry in ipairs(state.queue) do
            local current = index == state.queueIndex
            Add({ title = entry.title, sub = entry.artist, num = current and "" or tostring(index), active = current,
                icon = current and ICON.music or nil, meta = current and (state.paused == 1 and "Paused" or "Playing") or nil,
                click = function() Act("queuePlay", index) end,
                actions = not current and { { "×", function() Act("remove", index) end, 30 } } or nil })
        end
        if #rows == 0 then Add({ title = "Your queue is empty", sub = "Use + on a song to add it here." }) end
        return rows, "Up next", #state.queue .. " of 48 tracks", "queue"
    end
    if view == SERVERS then
        for index, server in ipairs(state.servers) do
            Add({ title = server.title, sub = server.id == state.server and "Connected" or "Plex Media Server",
                icon = ICON.server, active = server.id == state.server, click = function() Act("server", index) end })
        end
        if #rows == 0 then Add({ title = "No reachable servers", sub = "Check server sharing and network access." }) end
        Add({ title = "Sign out", sub = "Remove this client's stored Plex authorization.", click = SignOut, color = C.danger })
        return rows, "Choose a server", "Your Plex Media Servers", "servers"
    end
    if view == HOME then
        for index, library in ipairs(state.libraries) do
            if LibraryAllowed(library.type) then
                Add({ title = library.title, icon = music and ICON.music or ICON.library,
                    sub = music and "Music library" or (library.type == "show" and "TV library" or "Movie library"),
                    click = function() OpenLibrary(index, library) end })
            end
        end
        if #rows == 0 then Add({ title = "No matching libraries", sub = "Choose a server with this kind of media." }) end
        return rows, music and "Music" or "Movies & TV", ServerName() or "", "home"
    end
    for index, item in ipairs(state.items) do
        if (music and (item.type == "track" or item.type == "artist" or item.type == "album" or item.type == "playlist"))
            or (not music and item.type ~= "track" and item.type ~= "artist" and item.type ~= "album") then
            Add(ItemRow(index, item))
        end
    end
    if #rows == 0 then Add({ title = state.busy == 1 and "Loading..." or "Nothing here", sub = "" }) end
    local heading = state.heading ~= "" and state.heading or (music and "Music" or "Library")
    local count = state.total > 0 and (state.total .. (state.total == 1 and " item" or " items")) or ""
    return rows, heading, count, table.concat({ heading, state.depth, state.category, state.offset, state.root }, ":")
end

local bound = {}
local function Video(region, w, h, want)
    if not want then region:Hide(); return false end
    local source = state.aspect or 16 / 9
    if bound[region] == nil or (bound[region] and bound[region] ~= source) then
        local ok, fw, fh = AzerothPlex_Video(region, w / h, 0)
        bound[region] = ok and source or false
        if ok then region:SetSize(w * fw, h * fh) end
    end
    Show(region, bound[region] and state.frame ~= 0)
    return bound[region] ~= false
end

local function RenderList()
    local rows, title, sub, key = ListRows()
    local media = not localPage and state.view == LIBRARY
    local view = media and db.view or "list"
    Show(ui.list, view == "list")
    Show(ui.compactList, view == "compact")
    Show(ui.grid, view == "grid")
    if view == "grid" then
        -- the grid's cell shape follows what the page mostly holds
        local counts = { poster = 0, square = 0, wide = 0 }
        for _, row in ipairs(rows) do if row.shape then counts[row.shape] = counts[row.shape] + 1 end end
        local shape = counts.wide > counts.poster and counts.wide > counts.square and "wide" or
            counts.square > counts.poster and "square" or "poster"
        ui.grid:Set(rows, key, shape)
    elseif view == "compact" then ui.compactList:Set(rows, key)
    else ui.list:Set(rows, key) end
    for _, button in ipairs(ui.views) do
        Show(button, media)
        button.ink[1]:SetVertexColor(unpack(button.view == db.view and C.accent or C.muted))
    end
    ui.title:ClearAllPoints()
    local back
    if localPage == "queue" then back = nil
    elseif state.view == LIBRARY and state.depth > 0 then back = function() Act("parent") end end
    ui.backAction = back
    Show(ui.back, back ~= nil)
    ui.back:SetScript("OnClick", back)
    ui.title:SetPoint("TOPLEFT", back and 96 or 20, -14)
    ui.title:SetWidth(CW - (back and 96 or 20) - 200)
    ui.title:SetText(Plain(title))
    ui.sub:ClearAllPoints()
    ui.sub:SetPoint("TOPLEFT", ui.title, "BOTTOMLEFT", 0, -3)
    ui.sub:SetText(Plain(sub))
    local paging = not localPage and state.view == LIBRARY and state.total > state.size and state.size > 0
    Show(ui.prevPage, paging)
    Show(ui.nextPage, paging)
    Show(ui.pageLabel, paging)
    if paging then
        ui.pageLabel:SetText(string.format("%d-%d of %d", state.offset + 1, math.min(state.total, state.offset + state.size), state.total))
        Enable(ui.prevPage, state.offset > 0 and state.busy ~= 1)
        Enable(ui.nextPage, state.offset + state.size < state.total and state.busy ~= 1)
    end
end

local function RenderDetails(showVideo)
    local item = state.item
    local playing = state.playing.id ~= "" and state.playing.id == item.id and state.stopped == 0
    local color = TileColor(item.title ~= "" and item.title or "?")
    ui.heroBg:SetTexture(color[1] * .7, color[2] * .7, color[3] * .7, 1)
    ui.heroLetter:SetText(Initial(item.title ~= "" and item.title or "?"))
    local video = Video(ui.heroVideo, 400, 225, showVideo)
    local videoShown = video and ui.heroVideo:IsShown()
    -- the poster comes from the page the title was opened from
    local poster = false
    if not videoShown then
        for index, entry in ipairs(state.items) do
            if entry.id == item.id and item.id ~= "" then
                local ok, tw, th = AzerothPlex_Thumb(ui.heroPoster, index, item.id)
                if ok then
                    local scale = math.min(400 / tw, 225 / th)
                    ui.heroPoster:SetSize(tw * scale, th * scale)
                    ui.heroPoster:ClearAllPoints()
                    ui.heroPoster:SetPoint("CENTER")
                    poster = true
                end
                break
            end
        end
    end
    Show(ui.heroPoster, poster)
    Show(ui.heroLetter, not videoShown and not poster)
    local kind = item.type == "episode" and "EPISODE" or item.type == "show" and "SERIES" or item.type == "season" and "SEASON"
        or item.type == "movie" and "MOVIE" or item.type:upper()
    ui.tag:SetText(playing and (state.paused == 1 and "PAUSED" or "NOW PLAYING") or kind)
    ui.detailTitle:SetText(Plain(item.title ~= "" and item.title or "Nothing selected"))
    local meta = {}
    if item.type == "episode" and item.season > 0 then meta[#meta + 1] = string.format("Season %d, Episode %d", item.season, item.index) end
    if item.artist ~= "" then meta[#meta + 1] = Plain(item.artist) end
    if item.year > 0 then meta[#meta + 1] = item.year end
    if item.duration > 0 then meta[#meta + 1] = Time(item.duration) end
    if item.viewed == 1 then meta[#meta + 1] = "Watched" end
    ui.detailMeta:SetText(table.concat(meta, "  ·  "))
    local resume = item.resume > 0 and item.duration > 0
    Show(ui.resumeTrack, resume)
    Show(ui.resumeFill, resume)
    Show(ui.resumeText, resume)
    if resume then
        ui.resumeFill:SetWidth(math.max(1, (CW - 460) * Clamp(item.resume / item.duration, 0, 1)))
        ui.resumeText:SetText("Resume from " .. Time(item.resume) .. "  ·  " .. Time(item.duration - item.resume) .. " left")
    end
    Show(ui.playItem, item.id ~= "")
    ui.playItem.label:SetText(resume and not playing and "Resume" or "Play")
    local mayAdd = state.room ~= "" and (state.partyRole == 1 or state.partyQueueMode == 1)
    Show(ui.partyAdd, mayAdd and item.id ~= "")
    local audio, subs = {}, {}
    if state.view == PLAYER then
        for index, stream in ipairs(state.streams) do
            local label = stream.title ~= "" and stream.title or stream.language
            local row = { title = label ~= "" and label or "Default", sub = stream.title ~= "" and stream.language or "",
                click = function() Act(stream.type == 2 and "audio" or "subtitle", index) end }
            if stream.type == 2 then audio[#audio + 1] = row elseif stream.type == 3 then subs[#subs + 1] = row end
        end
    end
    local streams = #audio + #subs > 0
    for _, widget in ipairs({ ui.audioHead, ui.subHead, ui.audioList, ui.subList }) do Show(widget, streams) end
    Show(ui.streamHint, not streams and item.id ~= "")
    if streams then
        if #subs == 0 then subs[1] = { title = "No subtitle tracks" } end
        if #audio == 0 then audio[1] = { title = "No audio tracks" } end
        ui.audioList:Set(audio, item.id)
        ui.subList:Set(subs, item.id)
    end
end

local partyStates = { "Disconnected", "Connecting", "Connected", "Reconnecting", "Connection failed" }
local function RenderParty()
    local inRoom = state.room ~= ""
    Show(ui.lobby, not inRoom)
    Show(ui.room, inRoom)
    if not inRoom then
        local public = state.publicRooms == 1
        Show(ui.createPublic, public)
        Show(ui.refreshRooms, public)
        Show(ui.roomList, public)
        Show(ui.roomHint, not public)
        if public then
            local rooms = {}
            for index, room in ipairs(state.rooms) do
                rooms[#rooms + 1] = { title = room.title ~= "" and room.title or room.code, tile = room.code,
                    sub = "Hosted by " .. room.host, meta = room.members .. " watching",
                    click = function() Act("joinPublic", index) end }
            end
            if #rooms == 0 then rooms[1] = { title = "No public rooms right now", sub = "Refresh to check again." } end
            ui.roomList:Set(rooms, "rooms")
        end
        return
    end
    local host = state.partyRole == 1
    ui.roomCode:SetText(Plain(state.room))
    local info = { host and "You are hosting" or ("Hosted by " .. (state.host ~= "" and Plain(state.host) or "someone")),
        partyStates[state.partyState + 1] or "" }
    if state.rtt > 0 then info[#info + 1] = state.rtt .. " ms" end
    if state.drift ~= 0 then info[#info + 1] = "drift " .. state.drift .. " ms" end
    if state.reconnects > 0 then info[#info + 1] = state.reconnects .. " reconnects" end
    if state.correction ~= "" then info[#info + 1] = Plain(state.correction) end
    if state.mediaMatch ~= "" then info[#info + 1] = Plain(state.mediaMatch) end
    ui.roomInfo:SetText(table.concat(info, "  ·  "))
    local asking = host and state.controlRequest ~= ""
    Show(ui.request, asking)
    if asking then ui.requestText:SetText(Plain(state.controlRequest)) end

    local members = {}
    for _, member in ipairs(state.members) do
        members[#members + 1] = { title = member.name ~= "" and member.name or "Viewer", tile = member.name,
            sub = (member.role == 1 and "Host" or "Guest") .. (member.connected == 0 and "  ·  away" or ""),
            viewed = member.ready == 1, color = member.connected == 0 and C.muted or C.text }
    end
    ui.membersHead:SetText("MEMBERS  " .. #members)
    ui.members:Set(members, state.room)

    local queue, count = {}, #state.partyQueue
    for index, entry in ipairs(state.partyQueue) do
        local actions
        if host then
            actions = {
                index > 1 and { "Up", function() Act("partyMove", index, index - 2) end, 32 } or nil,
                index < count and { "Dn", function() Act("partyMove", index, index) end, 32 } or nil,
                { "×", function() Act("partyRemove", index) end, 26 },
            }
            local packed = {}
            for i = 1, 3 do if actions[i] then packed[#packed + 1] = actions[i] end end
            actions = packed
        end
        queue[#queue + 1] = { title = entry.title, num = tostring(index),
            sub = entry.resolved == 1 and entry.type or "Not on your server",
            click = function() Act("partyPlay", index) end, actions = actions }
    end
    if count == 0 then queue[1] = { title = "The queue is empty", sub = "Open a title and add it here." } end
    ui.queueHead:SetText("SHARED QUEUE  " .. count)
    ui.partyQueue:Set(queue, state.room)
    Enable(ui.addCurrent, host or state.partyQueueMode == 1)

    ui.ready.label:SetText(ready and "Ready  ·  click to unready" or "I'm ready")
    Style(ui.ready, ready and "primary" or "subtle")
    Enable(ui.readyCheck, host)
    ui.readyCheck.label:SetText(state.readyCheck == 1 and "Ready check running" or "Start ready check")
    if host then
        ui.live.label:SetText(state.liveBroadcasting == 1 and "Stop live broadcast" or "Go live")
        Enable(ui.live, true)
    else
        ui.live.label:SetText(state.liveWatching == 1 and "Stop watching live" or "Watch live")
        Enable(ui.live, state.liveActive == 1 or state.liveWatching == 1)
    end
    Style(ui.live, (state.liveBroadcasting == 1 or state.liveWatching == 1) and "danger" or "subtle")
    Enable(ui.shareLayout, host)
    for _, control in ipairs(ui.roomSettings) do control:Update(); Enable(control, host) end
    ui.disconnect:Update()
    if state.liveActive == 1 then
        ui.liveInfo:SetText(string.format("Live broadcast  ·  %d viewers  ·  %.1f fps%s", state.liveViewers, state.liveFps,
            state.liveAudio == 1 and "  ·  audio" or ""))
    else
        ui.liveInfo:SetText("")
    end
end

local function RenderScreen()
    for i, sub in ipairs(subPages) do
        Show(sub, i == screenTab)
        Show(subTabs[i].under, i == screenTab)
        subTabs[i].label:SetTextColor(unpack(i == screenTab and C.text or C.muted))
    end
    applying = true
    for _, update in ipairs(updates) do update() end
    applying = false
    Show(ui.worldSliders, layout.pinned ~= 1)
    Show(ui.pinSliders, layout.pinned == 1)
    local message = ui.flash or (state and (state.error ~= "" and state.error or state.status)) or ""
    ui.popNotice:SetText(Plain(message))
    ui.popNotice:SetTextColor(unpack(state and state.error ~= "" and C.danger or C.muted))
    local position = AzerothPlex_Screen("position")
    local placed = position and position.placed == 1
    ui.screenStatus:SetText(layout.pinned == 1 and "Pinned to viewport" or (placed and "Screen placed" or "Not placed on this map"))
    ui.screenStatus:SetTextColor(unpack(placed and layout.pinned ~= 1 and C.good or C.muted))
    ui.position:SetText(placed and string.format("Map %d  ·  %.1f, %.1f, %.1f", position.map, position.x, position.y,
        position.z + layout.height) or "Stand where you want the screen and press Place.")
    ui.audioLevel:SetText(string.format("Screen volume now  %d%%", state and state.effectiveVolume or 0))
    local saved = {}
    for index, entry in ipairs(db.screenPresets) do
        saved[#saved + 1] = { title = entry.name, click = function() ApplyPreset(entry) end, actions = {
            { "Rename", function() entry.name = PresetName(); ui.presetName:ClearFocus() end, 58 },
            { "×", function() table.remove(db.screenPresets, index) end, 26 } } }
    end
    if #saved == 0 then saved[1] = { title = "No saved layouts yet", sub = "Name your current setup and press Save." } end
    ui.presetList:Set(saved, "presets")
    Show(ui.share, state and state.room ~= "" and state.partyRole == 1)
    if state then
        ui.broadcast.label:SetText(state.worldPublishing == 1 and "Stop broadcasting" or "Broadcast this screen")
        Style(ui.broadcast, state.worldPublishing == 1 and "danger" or "primary")
        ui.nearest.label:SetText(state.worldWatching == 1 and "Stop watching" or "Watch nearest")
        local status = state.worldStatus ~= "" and state.worldStatus or ""
        if state.worldWatching == 1 and state.worldName ~= "" then status = "Watching " .. state.worldName end
        if state.worldPublishing == 1 then status = string.format("Broadcasting to %d viewers", state.worldViewers) end
        ui.worldStatus:SetText(Plain(status))
        local list = {}
        for index, entry in ipairs(state.broadcasters) do
            list[#list + 1] = { title = entry.name, tile = entry.name, active = entry.watching == 1,
                sub = string.format("%d watching  ·  %.0f yards away", entry.viewers, entry.distance),
                meta = entry.watching == 1 and "Watching" or nil, click = function() Act("worldWatch", index) end }
        end
        Show(ui.nearbyHint, #list == 0)
        ui.broadcasters:Set(list, "nearby")
    end
end

local function RenderBar(videoWanted)
    local active = state and state.stopped == 0 and state.playing.id ~= ""
    local current = state and state.playing.id ~= "" and state.playing or empty
    local isTrack = current.type == "track"
    local inBar = videoWanted and Video(ui.barVideo, 100, 56, true) and ui.barVideo:IsShown()
    if not videoWanted then Video(ui.barVideo, 100, 56, false) end
    if inBar then ui.barVideo:ClearAllPoints(); ui.barVideo:SetPoint("CENTER", bar, "LEFT", 66, 0) end
    Show(ui.art, not inBar)
    local cover = not inBar and isTrack and state.artKey == current.id and AzerothPlex_Art(ui.barCover)
    Show(ui.barCover, cover)
    Show(ui.artIcon, not inBar and not cover and (current.id == "" or isTrack))
    Show(ui.artLetter, not inBar and current.id ~= "" and not isTrack)
    ui.artIcon:SetTexture(music and ICON.music or ICON.screen)
    if current.id ~= "" and not isTrack then
        local color = TileColor(current.title)
        ui.art:SetTexture(color[1], color[2], color[3], 1)
        ui.artLetter:SetText(Initial(current.title))
    else
        ui.art:SetTexture(C.raised[1], C.raised[2], C.raised[3], 1)
    end
    local textLeft = inBar and 128 or 84
    for _, label in ipairs({ ui.state, ui.nowTitle, ui.nowSub }) do label:ClearAllPoints(); label:SetWidth(300 - textLeft) end
    ui.state:SetPoint("TOPLEFT", textLeft, -20)
    ui.nowTitle:SetPoint("TOPLEFT", textLeft, -33)
    ui.nowSub:SetPoint("TOPLEFT", textLeft, -51)
    ui.state:SetText(active and (state.paused == 1 and "PAUSED" or "NOW PLAYING") or (state and state.worldWatching == 1 and "NEARBY SCREEN")
        or (state and state.liveWatching == 1 and "LIVE") or "")
    ui.nowTitle:SetText(current.id ~= "" and Plain(current.title) or (music and "Nothing playing" or "Nothing on screen"))
    local sub = current.artist ~= "" and current.artist or current.parent
    if current.type == "episode" and current.season > 0 then sub = string.format("S%02d E%02d  ·  %s", current.season, current.index, sub) end
    ui.nowSub:SetText(Plain(sub))

    SetGlyph(ui.play, active and state.paused == 0 and "pause" or "play")
    Show(ui.prev, music)
    local queue = state and state.queue or {}
    Enable(ui.prev, music and state and state.queueIndex > 1)
    Enable(ui.next, state and ((music and state.queueIndex < #queue) or (not music and state.nextEpisode == 1)))
    Enable(ui.stop, active)
    Enable(ui.back10, active and state.duration > 0)
    Enable(ui.fwd10, active and state.duration > 0)
    local length = state and state.duration or 0
    if not draggingSeek then
        ui.seek:SetMinMaxValues(0, math.max(1, length))
        ui.seek:SetValue(state and state.position or 0)
    end
    ui.elapsed:SetText(Time(draggingSeek and ui.seek:GetValue() or (state and state.position)))
    ui.length:SetText(Time(length))
    if not draggingVolume then ui.volume:SetValue(state and state.volume or tonumber(db.volume) or 80) end
    ui.volumeLabel:SetText(math.floor(ui.volume:GetValue()) .. "%")
    Show(ui.speed, not music)
    ui.speed.label:SetText(string.format("%gx", (state and state.speed or 1000) / 1000))
    Show(ui.barQueue, music)
    ui.barQueue.label:SetText("Queue  " .. #queue)
    Style(ui.barQueue, localPage == "queue" and "primary" or "subtle")
    Show(ui.barScreen, not music)
    Style(ui.barScreen, pop:IsShown() and "primary" or "subtle")

    ui.skipIndex = nil
    if active and state.markers then
        for index, marker in ipairs(state.markers) do
            if state.position >= marker.start and state.position < marker.stop - 1000 then
                ui.skipIndex = index
                local name = marker.type == "intro" and "intro" or marker.type == "credits" and "credits" or Plain(marker.type)
                ui.skip.label:SetText("Skip " .. name)
            end
        end
    end
    local upNext = state and state.autoplay > 0 and state.next and state.next.id ~= ""
    Show(ui.upNext, upNext)
    Show(ui.skip, ui.skipIndex ~= nil and not upNext)
    if upNext then
        local nextItem = state.next
        local label = nextItem.season > 0 and string.format("S%02d E%02d  ", nextItem.season, nextItem.index) or ""
        ui.upText:SetText(string.format("Up next in %ds  ·  %s%s", math.ceil(state.autoplay / 1000), label, Plain(nextItem.title)))
    end
end

local function AuxiliaryRefresh()
    ReceiveShared()
    local active = state and state.stopped == 0 and state.playing.id ~= ""
    local screenActive = state and (active and state.playing.type ~= "track" or state.worldWatching == 1 or state.liveWatching == 1)
    local showPin = screenActive and layout.pinned == 1
    Show(pip, showPin)
    if showPin then
        if not pipDrag then ClampPinned(); PlacePip() end
        local aspect = DisplayAspect()
        local key = aspect .. ":" .. (state.aspect or 0)
        if pipAspect ~= key or pipFit ~= layout.fit then
            local ok, width, height = AzerothPlex_Video(pipImage, aspect, layout.fit)
            if ok then
                pipImage:SetSize(pip:GetWidth() * width, pip:GetHeight() * height)
                pipAspect, pipFit = key, layout.fit
            end
        else
            local source = Clamp(state.aspect or 16 / 9, .5, 4)
            local w = layout.fit == 0 and math.min(1, source / aspect) or 1
            local h = layout.fit == 0 and math.min(1, aspect / source) or 1
            pipImage:SetSize(pip:GetWidth() * w, pip:GetHeight() * h)
        end
        Show(pipImage, pipAspect and state.frame ~= 0)
        pipFrame:SetVertexColor(unpack(frameColors[layout.frameStyle + 1]))
        Show(pipFrame, layout.frameStyle ~= 0)
        local rgb = state.ambient or 0
        pipGlow:SetVertexColor(math.floor(rgb / 65536) / 255, math.floor(rgb / 256) % 256 / 255, rgb % 256 / 255)
        Show(pipGlow, layout.glow == 1)
    end
    local musicShown = RenderNowPlaying()
    local showMini = active and not frame:IsShown() and layout.mini == 1 and not musicShown
    Show(mini, showMini)
    if showMini then
        ui.miniTitle:SetText(Plain(state.playing.title))
        ui.miniTime:SetText(Time(state.position) .. " / " .. Time(state.duration))
        ui.miniProgress:SetWidth(math.max(1, 378 * (state.duration > 0 and Clamp(state.position / state.duration, 0, 1) or 0)))
        SetGlyph(ui.miniPlay, state.paused == 1 and "play" or "pause")
    end
end

local function SetPage(name)
    for key, page in pairs(pages) do Show(page, key == name) end
end

local function Refresh()
    local hint
    state, hint = AzerothPlex_State()
    ui.brandSub:SetText(music and "MUSIC" or "CINEMA")
    Style(ui.musicTab, music and "primary" or "ghost")
    Style(ui.cinemaTab, music and "ghost" or "primary")
    if not state then
        SetPage("card")
        ui.cardTitle:SetText("Azeroth Plex")
        ui.cardText:SetText(Plain(hint ~= "" and hint or "Stream your Plex music and movies inside the game."))
        ui.cardButton.label:SetText("Start Plex")
        ui.cardAction = function() AzerothPlex_Start() end
        Show(ui.search, false)
        Show(ui.server, false)
        ui.notice:SetText("")
        BuildNav()
        RenderBar(false)
        AuxiliaryRefresh()
        return
    end

    RememberedSelection()
    if not volumeRestored and Act("volume", nil, tonumber(db.volume) or 80) then volumeRestored = true end
    if state.view ~= LIBRARY then navKey = nil end
    local library = SelectedLibrary()
    Show(ui.search, Categories(library) ~= nil and state.server ~= "")
    Show(ui.server, state.view ~= LOGIN)
    local server = ServerName()
    ui.server.label:SetText(server and (server .. (library and ("  /  " .. Plain(library.title)) or "")) or "Choose a server")
    BuildNav()

    local active = state.stopped == 0 and state.playing.id ~= ""
    local hasVideo = not music and ((active and state.playing.type ~= "track") or state.worldWatching == 1 or state.liveWatching == 1)
    if hasVideo then hasVideo = layout.compact ~= 1 or not (layout.pinned == 1 or state.localPlaced == 1) end

    local page
    if localPage == "queue" then page = "list"
    elseif state.view == LOGIN then page = "card"
    elseif state.view == DETAILS or state.view == PLAYER then page = "details"
    elseif state.view == PARTY then page = "party"
    else page = "list" end
    if music and page == "details" and state.item.type == "track" then page = "list" end
    SetPage(page)

    local heroVideo = page == "details" and hasVideo and state.playing.id == state.item.id
    if page == "card" then
        ui.cardTitle:SetText("Connect your Plex account")
        ui.cardText:SetText("Sign in through your browser to authorize this client. Your password never enters the game.")
        ui.cardButton.label:SetText("Open Plex sign-in")
        ui.cardAction = function() Act("login") end
    elseif page == "list" then RenderList()
    elseif page == "details" then RenderDetails(heroVideo)
    elseif page == "party" then RenderParty() end
    if pop:IsShown() then RenderScreen() end
    if page ~= "details" then Video(ui.heroVideo, 400, 225, false) end
    RenderBar(hasVideo and not heroVideo)
    if not hasVideo and next(bound) then AzerothPlex_HideVideo(); bound = {} end
    if hasVideo and (bound[ui.heroVideo] == false or bound[ui.barVideo] == false) and state.error == "" then
        ui.flash = "Could not allocate the cinema display. Close and reopen the panel to retry."
    end

    local message = state.error ~= "" and state.error or (state.partyError ~= "" and state.partyError) or ui.flash or state.status
    ui.notice:SetText(Plain(message))
    ui.notice:SetTextColor(unpack((state.error ~= "" or state.partyError ~= "") and C.danger or C.muted))
    AuxiliaryRefresh()
end

local elapsed, flashAge = 0, 0
local ticker = CreateFrame("Frame", nil, UIParent)
ticker:SetScript("OnUpdate", function(_, delta)
    elapsed = elapsed + delta
    if elapsed < 0.2 then return end
    if ui.flash then
        flashAge = flashAge + elapsed
        if flashAge > 6 then ui.flash, flashAge = nil, 0 end
    end
    elapsed = 0
    if frame:IsShown() then Refresh()
    elseif pop:IsShown() or layout.pinned == 1 or layout.mini == 1 or db.music.enabled or (state and state.room ~= "") then
        state = AzerothPlex_State()
        if pop:IsShown() then RenderScreen() end
        AuxiliaryRefresh()
    end
end)

pop:SetScript("OnHide", function() ui.presetName:ClearFocus() end)

frame:SetScript("OnHide", function(self)
    self:StopMovingOrSizing()
    ui.search:ClearFocus()
    ui.code:ClearFocus()
    ui.presetName:ClearFocus()
    AzerothPlex_HideVideo()
    draggingSeek, draggingVolume, bound = false, false, {}
    ui.heroVideo:Hide()
    ui.barVideo:Hide()
end)

local function Toggle(cinema)
    if frame:IsShown() and cinema == nil then frame:Hide(); return end
    if cinema ~= nil then SetMode(not cinema) end
    if not frame:IsShown() then
        frame:SetScale(math.min(1, (UIParent:GetWidth() - 24) / W, (UIParent:GetHeight() - 24) / H))
        volumeRestored = false
        restore = not state or state.view == SERVERS or state.view == HOME
        AzerothPlex_Start()
        frame:Show()
    end
    Refresh()
end

SLASH_AZEROTHPLEX1 = "/plex"
SLASH_AZEROTHPLEX2 = "/azerothplex"
SlashCmdList.AZEROTHPLEX = function(msg)
    msg = msg:lower():match("^%s*(.-)%s*$")
    if msg == "music" then Toggle(false)
    elseif msg == "cinema" then Toggle(true)
    elseif msg == "screen" then
        if music then SetMode(false) end
        AzerothPlex_Start()
        OpenScreen()
    elseif msg == "place" then PlaceOrMove("place")
    elseif msg == "np" then
        db.music.enabled = not db.music.enabled
        ui.npDismissed = nil
    else Toggle() end
end
