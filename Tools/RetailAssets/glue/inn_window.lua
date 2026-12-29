-- Living Inn window (wowdecomp)
-- Character select: who lives in the inn, how many of them, and where the camera starts. The client keeps the choices
-- in WTF/InnPlayer.cfg (natives InnGetSetting / InnSetSetting / InnCamera); nothing here reaches the realm.
-- Appended to CharacterSelect.lua by patch_character_select.py, after the style kit, in its own function.
local ES = EsteriaStyle;
local W, H, LEFT_W, PAD, MAX = 760, 520, 262, 18, 24;
local COLS, ROWS, ROW_H = 2, 14, 27;
local SPEEDS = { { "Slow", "1.5" }, { "Normal", nil }, { "Fast", "6" } };
local FOV_MIN, FOV_MAX, FOV_STEP, FOV_USUAL = 40, 120, 5, 65;
local VIEW = { "X", "Y", "Z", "TX", "TY", "TZ" };
local frame, button, page, note = nil, nil, 0, nil;
local rows, paint = {}, nil;

local function setting(key) return InnGetSetting("WOW_INN_" .. key); end
local function save(key, value)
    local ok = InnSetSetting("WOW_INN_" .. key, value);
    note = not ok and "Your choice could not be saved. Is the game folder write-protected?" or nil;
    return ok;
end

-- Names are compared without spaces and case, as the client does (a character can have a surname).
local function plain(name) return (string.gsub(string.lower(name or ""), "%s", "")); end

-- Picked names, in the order picked. Characters of another account or realm keep their place in the list.
local function picked()
    local list, has = {}, {};
    for name in string.gmatch(setting("STAY_NAMES") or "", "[^,]+") do
        if plain(name) ~= "" then list[#list + 1] = name; has[plain(name)] = #list; end
    end
    return list, has;
end

local function pickedHere(has)
    local n = 0;
    for i = 1, GetNumCharacters() do if has[plain(GetCharacterInfo(i))] then n = n + 1; end end
    return n;
end

local function limit() return math.max(1, math.min(MAX, tonumber(setting("CAST") or "") or 1)); end

local function fov() return math.max(FOV_MIN, math.min(FOV_MAX, tonumber(setting("FOV") or "") or FOV_USUAL)); end

local function toggle(name)
    local list, has = picked();
    local at = has[plain(name)];
    if at then
        table.remove(list, at);
    else
        local here = pickedHere(has);
        if here >= MAX then note = "The inn holds " .. MAX .. " characters at most."; paint(); return; end
        if here + 1 > limit() and not save("CAST", tostring(here + 1)) then paint(); return; end
        list[#list + 1] = name;
    end
    -- "Only the ones I picked" without a pick would mean nobody.
    if save("STAY_NAMES", #list > 0 and table.concat(list, ",") or nil) and #list == 0 then save("CAST_ONLY", nil); end
    paint();
end

local function flatButton(parent, width, height, text, click)
    local b = CreateFrame("Button", nil, parent);
    b:SetSize(width, height);
    b.bg = ES.Solid(b, "BACKGROUND", ES.INK, 0.9);
    b.bg:SetAllPoints();
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0);
    b.glow:SetAllPoints();
    b.lines = ES.Border(b, ES.GOLD_DIM);
    b.label = ES.Text(b, 12, ES.TEXT);
    b.label:SetPoint("CENTER", 0, 1);
    b.label:SetText(text);
    b:SetScript("OnEnter", function(self) self.glow:SetAlpha(0.12); end);
    b:SetScript("OnLeave", function(self) self.glow:SetAlpha(0); end);
    b:SetScript("OnClick", function() PlaySound("igMainMenuOptionCheckBoxOn"); click(); end);
    b.Active = function(self, on)
        if on then self:Enable(); else self:Disable(); self.glow:SetAlpha(0); end
        self:SetAlpha(on and 1 or 0.4);
    end;
    b.Mark = function(self, on) ES.Tint(self.lines, on and ES.GOLD or ES.GOLD_DIM, 1); self.label:SetTextColor(unpack(on and ES.GOLD or ES.TEXT)); end;
    return b;
end

local function checkRow(parent, width, height, click)
    local b = flatButton(parent, width, height, "", function() click(); end);
    b.bg:SetAlpha(0);
    for _, line in ipairs(b.lines) do line:Hide(); end
    b.box = CreateFrame("Frame", nil, b);
    b.box:SetSize(13, 13);
    b.box:SetPoint("LEFT", 6, 0);
    b.boxLines = ES.Border(b.box, ES.GOLD_DIM);
    b.tick = ES.Solid(b.box, "ARTWORK", ES.GOLD, 1);
    b.tick:SetPoint("TOPLEFT", 3, -3);
    b.tick:SetPoint("BOTTOMRIGHT", -3, 3);
    b.label:ClearAllPoints();
    b.label:SetPoint("LEFT", b.box, "RIGHT", 8, 0);
    b.Check = function(self, on)
        if on then self.tick:Show(); else self.tick:Hide(); end
        ES.Tint(self.boxLines, on and ES.GOLD or ES.GOLD_DIM, 1);
    end;
    return b;
end

local function pages() return math.max(1, math.ceil(GetNumCharacters() / (COLS * ROWS))); end

function paint()
    local list, has = picked();
    local here, count = pickedHere(has), limit();
    frame.count:SetText(count);
    frame.less:Active(count > math.max(1, here));
    frame.more:Active(count < MAX);
    frame.only:Check(tonumber(setting("CAST_ONLY") or "0") == 1);
    frame.only:Active(#list > 0);
    frame.rotate:Check((tonumber(setting("ROTATE") or "1") or 1) ~= 0);
    frame.rotate:Active(not (tonumber(setting("CAST_ONLY") or "0") == 1 and #list > 0));
    local speed = tonumber(setting("EXPLORE_SPEED") or "3") or 3;
    frame.speeds[1]:Mark(speed < 2.5);
    frame.speeds[2]:Mark(speed >= 2.5 and speed < 5);
    frame.speeds[3]:Mark(speed >= 5);
    frame.fov:SetText(fov() .. "\194\176");
    frame.narrower:Active(fov() > FOV_MIN);
    frame.wider:Active(fov() < FOV_MAX);
    frame.forget:Active(setting("VIEW_X") ~= nil);
    frame.picked:SetText(here == 0 and "Nobody picked yet"
        or here .. " picked");
    page = math.max(0, math.min(page, pages() - 1));
    for i, row in ipairs(rows) do
        local name, _, class, level = GetCharacterInfo(page * COLS * ROWS + i);
        row.name = name;
        if name then
            row.label:SetText(name .. "  |cff8f8c82" .. (level or "") .. " " .. (class or "") .. "|r");
            row:Check(has[plain(name)] ~= nil);
            row:Show();
        else
            row:Hide();
        end
    end
    frame.pageText:SetText((page + 1) .. " / " .. pages());
    frame.prev:Active(page > 0);
    frame.next:Active(page < pages() - 1);
    frame.note:SetText(note or "Changes show at once. The character you select always comes in.");
    frame.note:SetTextColor(unpack(note and ES.BAD or ES.MUTED));
end

local function build()
    frame = CreateFrame("Frame", "EsteriaInnFrame", GlueParent);
    frame:SetSize(W, H);
    frame:SetPoint("CENTER", 0, 10);
    frame:SetFrameStrata("DIALOG");
    frame:SetToplevel(true);
    frame:EnableMouse(true);
    frame:SetMovable(true);
    frame:SetClampedToScreen(true);
    frame:RegisterForDrag("LeftButton");
    frame:SetScript("OnDragStart", frame.StartMoving);
    frame:SetScript("OnDragStop", frame.StopMovingOrSizing);
    frame:Hide();
    ES.Solid(frame, "BACKGROUND", ES.INK, 0.96):SetAllPoints();
    local glow = frame:CreateTexture(nil, "BORDER");
    glow:SetTexture(ES.WHITE);
    glow:SetGradientAlpha("VERTICAL", ES.GOLD[1], ES.GOLD[2], ES.GOLD[3], 0, ES.GOLD[1], ES.GOLD[2], ES.GOLD[3], 0.22);
    glow:SetPoint("TOPLEFT", 1, -1);
    glow:SetPoint("TOPRIGHT", -1, -1);
    glow:SetHeight(56);
    ES.Border(frame, ES.GOLD);
    local title = ES.Text(frame, 22, ES.GOLD);
    title:SetPoint("TOPLEFT", 20, -12);
    title:SetText("Living Inn");
    local subtitle = ES.Text(frame, 11, ES.MUTED);
    subtitle:SetPoint("TOPLEFT", title, "BOTTOMLEFT", 1, -4);
    subtitle:SetText("Who spends the evening here, and where you watch from.");
    flatButton(frame, 26, 26, "X", function() frame:Hide(); end):SetPoint("TOPRIGHT", -10, -10);

    local function heading(text, x, y)
        local h = ES.Text(frame, 13, ES.GOLD);
        h:SetPoint("TOPLEFT", x, y);
        h:SetText(text);
    end
    local function step(by)
        local _, has = picked();
        save("CAST", tostring(math.max(math.max(1, pickedHere(has)), math.min(MAX, limit() + by))));
        paint();
    end

    -- left: how many, how they behave, the camera
    heading("CHARACTERS AT ONCE", PAD, -74);
    frame.less = flatButton(frame, 30, 28, "-", function() step(-1); end);
    frame.less:SetPoint("TOPLEFT", PAD, -96);
    frame.count = ES.Text(frame, 20, ES.TEXT);
    frame.count:SetPoint("CENTER", frame, "TOPLEFT", PAD + 62, -110);
    frame.more = flatButton(frame, 30, 28, "+", function() step(1); end);
    frame.more:SetPoint("TOPLEFT", PAD + 94, -96);
    local slow = ES.Text(frame, 11, ES.MUTED);
    slow:SetPoint("TOPLEFT", PAD, -130);
    slow:SetText("Fewer load sooner and run smoother.");
    frame.only = checkRow(frame, LEFT_W, 24, function()
        save("CAST_ONLY", tonumber(setting("CAST_ONLY") or "0") ~= 1 and "1" or nil); paint();
    end);
    frame.only:SetPoint("TOPLEFT", PAD - 6, -154);
    frame.only.label:SetText("Only the characters I picked");
    frame.rotate = checkRow(frame, LEFT_W, 24, function()
        save("ROTATE", (tonumber(setting("ROTATE") or "1") or 1) ~= 0 and "0" or nil); paint();
    end);
    frame.rotate:SetPoint("TOPLEFT", PAD - 6, -180);
    frame.rotate.label:SetText("The others come and go");

    heading("CAMERA", PAD, -224);
    local keys = ES.Text(frame, 11, ES.MUTED);
    keys:SetPoint("TOPLEFT", PAD, -244);
    keys:SetWidth(LEFT_W - 10);
    keys:SetJustifyH("LEFT");
    keys:SetText("W A S D to move, Q / E down and up, Shift faster. Right-drag to look around, Z for the start.");
    frame.speeds = {};
    for i, speed in ipairs(SPEEDS) do
        local b = flatButton(frame, 78, 26, speed[1], function() save("EXPLORE_SPEED", speed[2]); paint(); end);
        b:SetPoint("TOPLEFT", PAD + (i - 1) * 84, -300);
        frame.speeds[i] = b;
    end
    local function turnFov(by)
        local to = math.max(FOV_MIN, math.min(FOV_MAX, fov() + by));
        save("FOV", to ~= FOV_USUAL and tostring(to) or nil); paint();
    end
    local view = ES.Text(frame, 12, ES.TEXT);
    view:SetPoint("LEFT", frame, "TOPLEFT", PAD, -349);
    view:SetText("Field of view");
    frame.narrower = flatButton(frame, 30, 26, "-", function() turnFov(-FOV_STEP); end);
    frame.narrower:SetPoint("TOPLEFT", PAD + 122, -336);
    frame.fov = ES.Text(frame, 14, ES.TEXT);
    frame.fov:SetPoint("CENTER", frame, "TOPLEFT", PAD + 184, -349);
    frame.wider = flatButton(frame, 30, 26, "+", function() turnFov(FOV_STEP); end);
    frame.wider:SetPoint("TOPLEFT", PAD + 216, -336);
    flatButton(frame, 246, 28, "Start from this view", function()
        note = not InnCamera("save") and "This view could not be saved." or nil; paint();
    end):SetPoint("TOPLEFT", PAD, -372);
    frame.forget = flatButton(frame, 246, 28, "Use the usual start again", function()
        for _, part in ipairs(VIEW) do save("VIEW_" .. part, nil); end
        InnCamera("home"); paint();
    end);
    frame.forget:SetPoint("TOPLEFT", PAD, -406);
    flatButton(frame, 246, 28, "Go to the start", function() InnCamera("home"); end):SetPoint("TOPLEFT", PAD, -440);

    local line = ES.Solid(frame, "BORDER", ES.GOLD_DIM, 0.6);
    line:SetSize(1, H - 130);
    line:SetPoint("TOPLEFT", PAD + LEFT_W, -76);

    -- right: who
    local x = PAD + LEFT_W + 18;
    local width = (W - x - PAD) / COLS;
    heading("ALWAYS IN THE INN", x, -74);
    frame.picked = ES.Text(frame, 11, ES.MUTED);
    frame.picked:SetPoint("TOPRIGHT", -PAD, -76);
    for i = 1, COLS * ROWS do
        local row;
        row = checkRow(frame, width - 4, ROW_H - 2, function() if row.name then toggle(row.name); end end);
        row:SetPoint("TOPLEFT", x - 6 + math.floor((i - 1) / ROWS) * width, -94 - ((i - 1) % ROWS) * ROW_H);
        rows[i] = row;
    end
    local function turn(by) page = page + by; paint(); end
    frame.prev = flatButton(frame, 30, 24, "<", function() turn(-1); end);
    frame.prev:SetPoint("BOTTOMRIGHT", -PAD - 92, 14);
    frame.pageText = ES.Text(frame, 12, ES.TEXT);
    frame.pageText:SetPoint("CENTER", frame, "BOTTOMRIGHT", -PAD - 61, 26);
    frame.next = flatButton(frame, 30, 24, ">", function() turn(1); end);
    frame.next:SetPoint("BOTTOMRIGHT", -PAD, 14);
    frame:EnableMouseWheel(true);
    frame:SetScript("OnMouseWheel", function(_, delta) turn(-delta); end);
    frame.note = ES.Text(frame, 11, ES.MUTED);
    frame.note:SetPoint("BOTTOMLEFT", PAD, 20);

    frame:SetScript("OnShow", function(self)
        PlaySound("igCharacterInfoOpen");
        note = nil;
        paint();
        ES.Tween("inn-open", 0.25, 0, function(p) self:SetAlpha(p); end);
    end);
    frame:SetScript("OnHide", function() PlaySound("igCharacterInfoClose"); end);
    frame:RegisterEvent("CHARACTER_LIST_UPDATE");
    frame:SetScript("OnEvent", function(self) if self:IsShown() then paint(); end end);
end

function EsteriaInn_Toggle()
    if not frame then build(); end
    if frame:IsShown() then frame:Hide(); else frame:Show(); end
end

-- Escape closes the window before it leaves the screen.
local stockKey = CharacterSelect_OnKeyDown;
function CharacterSelect_OnKeyDown(self, key, ...)
    if key == "ESCAPE" and frame and frame:IsShown() then frame:Hide(); return; end
    return stockKey(self, key, ...);
end

-- A click on the portrait of the character already selected shows it again. ECS leaves such a click without effect.
local function again(index)
    if index == CharacterSelect.selectedIndex then InnCamera("focus"); end
end
local stockClick = CharacterSelectButton_OnClick;
function CharacterSelectButton_OnClick(self, ...)
    local same = self:GetID() == CharacterSelect.selectedIndex;
    stockClick(self, ...);
    if same then again(self:GetID()); end
end

-- Over the 3D view, under every control, until the whole inn is there; then it fades away.
local function buildCover()
    local cover = CreateFrame("Frame", "EsteriaInnCover", CharacterSelect);
    cover:SetAllPoints(CharacterSelect);
    cover:SetFrameLevel(CharacterSelectUI:GetFrameLevel());
    ES.Solid(cover, "BACKGROUND", { 0, 0, 0 }, 1):SetAllPoints();
    local text = ES.Text(cover, 15, ES.MUTED);
    text:SetPoint("CENTER", 0, 20);
    text:SetText("The inn is opening its doors...");
    local listed, lift;
    local function close() listed, lift = false, nil; cover:SetAlpha(1); end
    close();
    cover:RegisterEvent("CHARACTER_LIST_UPDATE");
    cover:SetScript("OnEvent", function() listed = true; end);
    cover:SetScript("OnShow", close);
    cover:SetScript("OnUpdate", function(_, elapsed)
        if not lift and (InnReady() or (listed and GetNumCharacters() == 0)) then lift = 0; end
        if not lift or lift >= 1 then return; end
        lift = math.min(1, lift + math.min(elapsed, 0.05) / 0.6);
        cover:SetAlpha(1 - lift);
    end);
    return cover;
end

local cover;
local waiter = CreateFrame("Frame");
waiter:SetScript("OnUpdate", function(self)
    if InnReady and CharacterSelectUI and not cover then cover = buildCover(); end
    local create = CharSelectCreateCharacterButton;
    if not (create and CharacterSelectUI and ECS and ECS.UI and ECS.UI.favorites) then return; end
    self:SetScript("OnUpdate", nil);
    for _, favorite in ipairs(ECS.UI.favorites.rows or {}) do
        local stock = favorite:GetScript("OnClick");
        favorite:SetScript("OnClick", function(row, mouseButton, ...)
            local character = ECS.Row.GetCharacter(row);
            local same = mouseButton ~= "RightButton" and character and character.realIndex == CharacterSelect.selectedIndex;
            stock(row, mouseButton, ...);
            if same then again(character.realIndex); end
        end);
    end
    if not setting("WMO") then return; end   -- the inn is off
    button = CreateFrame("Button", "CharacterSelectInnButton", CharacterSelectUI, "GlueButtonTemplateBlue");
    button:SetSize(create:GetWidth() * 0.6, create:GetHeight());   -- clear of the divider on its left
    button:SetPoint("RIGHT", create, "LEFT", 6, 0);
    button:SetText("Inn");
    button:SetScript("OnClick", function() PlaySound("gsTitleOptionOK"); EsteriaInn_Toggle(); end);
end);
