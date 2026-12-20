-- Countdown toast for a server shutdown or restart. The server whispers each player, from themselves,
-- ESTSTOP\t<seconds>\t<shutdown|restart|cancel>\t<reason> and repeats it as time runs out (World::ShutdownMsg).
-- Embedded in the client, so it carries its own copy of the Esteria look and needs no other add-on.
local WHITE, FONT = "Interface\\Buttons\\WHITE8X8", "Fonts\\FRIZQT__.TTF"
local GOLD, RED, GREEN = { 0.91, 0.77, 0.42 }, { 0.95, 0.30, 0.22 }, { 0.55, 0.85, 0.50 }
local WIDTH, BAR = 420, 372
local TITLES = { shutdown = "SERVER SHUTTING DOWN", restart = "SERVER RESTARTING", cancel = "SHUTDOWN CANCELLED" }
local LINES = {
    shutdown = "Finish up and find a safe spot. Your character is saved automatically.",
    restart = "Back in a few minutes. Your character is saved automatically.",
    cancel = "Carry on. The server is staying up.",
}

local toast = CreateFrame("Frame", "EsteriaShutdownToast", UIParent)
toast:SetSize(WIDTH, 124); toast:SetPoint("TOP", UIParent, "TOP", 0, -96)
toast:SetFrameStrata("FULLSCREEN_DIALOG"); toast:Hide()

local function solid(layer, color, alpha)
    local t = toast:CreateTexture(nil, layer)
    t:SetTexture(WHITE); t:SetVertexColor(color[1], color[2], color[3], alpha)
    return t
end
local function label(size, flags)
    local s = toast:CreateFontString(nil, "OVERLAY")
    s:SetFont(FONT, size, flags); s:SetShadowOffset(1, -1); s:SetShadowColor(0, 0, 0, 0.9)
    return s
end

local glow = solid("BACKGROUND", GOLD, 0); glow:SetPoint("TOPLEFT", -5, 5); glow:SetPoint("BOTTOMRIGHT", 5, -5)
glow:SetBlendMode("ADD")
local plate = solid("BORDER", { 0.03, 0.04, 0.055 }, 0.94); plate:SetAllPoints()
local tinted = {}
for _, side in ipairs({ { "TOPLEFT", "TOPRIGHT", 2 }, { "BOTTOMLEFT", "BOTTOMRIGHT", 1 } }) do
    local line = solid("ARTWORK", GOLD, 0.9)
    line:SetPoint(side[1]); line:SetPoint(side[2]); line:SetHeight(side[3])
    tinted[#tinted + 1] = line
end
local title = label(15, "OUTLINE"); title:SetPoint("TOPLEFT", 24, -18)
local clock = label(44, "OUTLINE"); clock:SetPoint("TOPRIGHT", -24, -12)
local line = label(12); line:SetPoint("TOPLEFT", title, "BOTTOMLEFT", 0, -9)
line:SetWidth(270); line:SetJustifyH("LEFT"); line:SetTextColor(0.88, 0.86, 0.80)
local track = solid("ARTWORK", { 0.16, 0.17, 0.20 }, 1); track:SetSize(BAR, 6); track:SetPoint("BOTTOMLEFT", 24, 18)
local fill = solid("OVERLAY", GOLD, 1); fill:SetHeight(6); fill:SetPoint("LEFT", track, "LEFT"); fill:SetWidth(BAR)
tinted[#tinted + 1] = fill

local kind, endsAt, total, showUntil, lastSecond, born

local function paint(color)
    for _, t in ipairs(tinted) do t:SetVertexColor(color[1], color[2], color[3]) end
    glow:SetVertexColor(color[1], color[2], color[3])
    title:SetTextColor(unpack(color)); clock:SetTextColor(unpack(color))
end

local function clockText(left)
    if left >= 3600 then return string.format("%d:%02d:%02d", left / 3600, left / 60 % 60, left % 60) end
    if left >= 60 then return string.format("%d:%02d", left / 60, left % 60) end
    return tostring(left)
end

local function tick()
    local now = GetTime()
    local left = endsAt and math.max(0, math.ceil(endsAt - now)) or 0
    -- Far off, the toast only announces itself; the last minute stays on screen until the server goes.
    if now >= showUntil and (not endsAt or left > 60) then
        toast:SetAlpha(math.max(0, 1 - (now - showUntil) / 0.6))
        if now - showUntil >= 0.6 then
            toast:SetAlpha(0)
            if not endsAt then toast:Hide() end
        end
    else
        toast:SetAlpha(math.min(1, (now - born) / 0.25))
    end
    if not endsAt then return end
    fill:SetWidth(math.max(0.01, BAR * math.min(1, math.max(0, endsAt - now) / total)))
    glow:SetAlpha(left <= 10 and 0.10 + 0.10 * math.sin(now * 6) or 0)
    if left == lastSecond then return end
    lastSecond = left
    clock:SetText(clockText(left))
    if left <= 10 then paint(RED) end
    if left == 0 then line:SetText("Saving everyone and closing the realm...")
    elseif left <= 5 or left == 10 or left == 30 then PlaySound("igMainMenuOptionCheckBoxOn") end
end
toast:SetScript("OnUpdate", tick)

local function notice(seconds, newKind, reason)
    local now = GetTime()
    if newKind == "cancel" then
        if not endsAt then return end
        kind, endsAt, lastSecond = "cancel", nil, nil
        paint(GREEN); clock:SetText(""); fill:SetWidth(0.01); glow:SetAlpha(0)
        showUntil = now + 5
    else
        -- Repeats of a running countdown only correct it when it drifted, so the bar never jumps back and forth.
        local running = endsAt and kind == newKind
        if not running or math.abs(endsAt - now - seconds) > 1.5 then
            endsAt, lastSecond = now + seconds, nil
            if not running or seconds > total then total = math.max(1, seconds) end
            paint(GOLD)
        end
        if not running then PlaySound("RaidWarning") end
        kind, showUntil = newKind, now + 8
    end
    title:SetText(TITLES[kind])
    line:SetText(reason ~= "" and kind ~= "cancel" and reason or LINES[kind])
    if not toast:IsShown() or toast:GetAlpha() == 0 then born = now end
    toast:Show()
    tick()
end

local events = CreateFrame("Frame")
events:RegisterEvent("CHAT_MSG_ADDON")
events:SetScript("OnEvent", function(_, _, prefix, message, channel, sender)
    -- Only the server can whisper a player as themselves.
    if prefix ~= "ESTSTOP" or channel ~= "WHISPER" or sender ~= UnitName("player") then return end
    local seconds, newKind, reason = message:match("^(%d+)\t(%a+)\t?(.*)$")
    if seconds and TITLES[newKind] then notice(tonumber(seconds), newKind, (reason:gsub("|", "||"))) end
end)
