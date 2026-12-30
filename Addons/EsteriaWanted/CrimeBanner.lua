-- The top-of-screen banners: a gold-framed plate with a crest, a title and one line of text. Crime events use one
-- here; WildernessBanner.lua holds its own. The plates come from Tools/EsteriaShell/build_banner_plates.py.
local ES = EsteriaStyle
EsteriaBanner = {}

-- A hidden banner whose top edge rests y below the top of the screen.
function EsteriaBanner.New(y, scale)
    local f = CreateFrame("Frame", nil, UIParent)
    f:SetSize(384 * scale, 96 * scale)
    f:SetFrameStrata("HIGH")
    f:SetAlpha(0)
    f:Hide()
    local plate = f:CreateTexture(nil, "BACKGROUND")
    plate:SetAllPoints()
    local title = ES.Text(f, 19 * scale, ES.GOLD)
    title:SetPoint("CENTER", f, "TOP", 0, -50 * scale)
    local subtitle = ES.Text(f, 11 * scale, ES.TEXT)
    subtitle:SetPoint("CENTER", f, "TOP", 0, -68 * scale)

    function f:SetContent(art, titleText, subtitleText)
        plate:SetTexture("Interface\\AddOns\\EsteriaWanted\\" .. art)
        title:SetText(titleText:upper())
        subtitle:SetText(subtitleText)
    end

    -- Fades in from just above its place, or back out; onDone runs once it is hidden.
    function f:Fade(on, onDone)
        local from = self:GetAlpha()
        self:Show()
        ES.Tween(self, on and 0.5 or 0.8, 0, function(p)
            local alpha = from + ((on and 1 or 0) - from) * p
            self:SetAlpha(alpha)
            self:SetPoint("TOP", UIParent, "TOP", 0, y + 10 * (1 - alpha))
            if p >= 1 and not on then
                self:Hide()
                if onDone then onDone() end
            end
        end)
    end
    return f
end

-- Crime events queue so two triggers in one moment play one after the other.
local event = EsteriaBanner.New(-118, 1.2)
local queue, playing = {}, false
local function nextEvent()
    local spec = table.remove(queue, 1)
    playing = spec ~= nil
    if not spec then return end
    PlaySound("RaidWarning")
    event:SetContent(spec.art, spec.title, spec.subtitle)
    event:Fade(true)
    local left = 3.8
    event:SetScript("OnUpdate", function(self, elapsed)
        left = left - elapsed
        if left <= 0 then
            self:SetScript("OnUpdate", nil)
            self:Fade(false, nextEvent)
        end
    end)
end

function EsteriaBanner.Play(spec)
    queue[#queue + 1] = spec
    if not playing then nextEvent() end
end

-- Crime triggers: the server keeps a debuff on the player for each state, and whispers the bounty total.
local WANTED, THIEF = 955080, 955083
local THEMES = {
    wanted = { title = "Wanted", art = "WantedPlate", subtitle = "You committed murder. Killing you is now lawful." },
    thief = { title = "Thief", art = "ThiefPlate", subtitle = "You were seen stealing. Your PvP flag is locked on." },
    bounty = { title = "Bounty", art = "BountyPlate" },
}

local function theme(name, extra)
    local spec = {}
    for k, v in pairs(THEMES[name]) do spec[k] = v end
    for k, v in pairs(extra or {}) do spec[k] = v end
    return spec
end

local function auras()
    local found = {}
    for i = 1, 40 do
        local name, _, _, _, _, _, _, _, _, _, spell = UnitDebuff("player", i)
        if not name then break end
        found[spell] = true
    end
    return found
end

local function copper(text)
    local g, s, c = text:match("^(%d+)g (%d+)s (%d+)c$")
    return g and (tonumber(g) * 10000 + tonumber(s) * 100 + tonumber(c))
end

local state, bounty, quietUntil = {}, 0, 0
local watcher = CreateFrame("Frame")
watcher:RegisterEvent("PLAYER_ENTERING_WORLD")
watcher:RegisterEvent("UNIT_AURA")
watcher:RegisterEvent("CHAT_MSG_ADDON")
watcher:SetScript("OnEvent", function(_, ev, a1, a2, a3, a4)
    if ev == "PLAYER_ENTERING_WORLD" then
        -- States already present after a login or loading screen are not news.
        state, bounty, quietUntil = auras(), 0, GetTime() + 3
    elseif ev == "UNIT_AURA" and a1 == "player" then
        local now = auras()
        if GetTime() > quietUntil then
            if now[WANTED] and not state[WANTED] then EsteriaBanner.Play(theme("wanted")) end
            if now[THIEF] and not state[THIEF] then EsteriaBanner.Play(theme("thief")) end
        end
        if not now[955081] then bounty = 0 end
        state = now
    elseif ev == "CHAT_MSG_ADDON" and a1 == "EsteriaBounty" and a3 == "WHISPER" and a4 == UnitName("player") then
        local value = copper(a2)
        if not value then return end
        if value > bounty and GetTime() > quietUntil then
            local text = GetCoinTextureString(value)
            EsteriaBanner.Play(theme("bounty", bounty == 0 and
                { title = "Bounty Placed", subtitle = "A price of " .. text .. " is on your head." } or
                { title = "Bounty Raised", subtitle = "The price on your head is now " .. text .. "." }))
        end
        bounty = value
    end
end)
