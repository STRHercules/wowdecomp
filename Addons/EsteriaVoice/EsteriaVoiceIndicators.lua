-- Speaking icons above talking players, and your own talking bar with a live microphone level.
-- Positions come from the client's GetProximityVoiceSpeakers() (0..1 of the screen, bottom-left origin).
EsteriaVoiceDB = EsteriaVoiceDB or {}
EsteriaVoice = EsteriaVoice or {}

-- The client reports the level as about 0..100 (square root of the mean amplitude); speech sits around 15-40.
function EsteriaVoice.MicLevel()
    if GetCVar("EnableVoiceChat") ~= "1" or GetCVar("EnableMicrophone") ~= "1" then return 0 end
    return math.min(1, (VoiceChat_GetCurrentMicrophoneSignalLevel() or 0) / 60)
end

function EsteriaVoice.LevelColor(texture, level)
    if level > 0.85 then texture:SetVertexColor(0.95, 0.42, 0.36)
    elseif level > 0.08 then texture:SetVertexColor(0.55, 0.85, 0.50)
    else texture:SetVertexColor(0.5, 0.5, 0.5) end
end

local function setting(key)
    return EsteriaVoiceDB[key] ~= false -- both default on
end

-- Above-head icons, one per talking player, reused frame to frame.
local icons = {}
local function icon(i)
    if icons[i] then return icons[i] end
    local f = CreateFrame("Frame", nil, UIParent)
    f:SetSize(28, 28)
    f:SetFrameStrata("BACKGROUND")
    f.speaker = f:CreateTexture(nil, "ARTWORK")
    f.speaker:SetAllPoints()
    f.speaker:SetTexture("Interface\\Common\\VoiceChat-Speaker")
    f.waves = f:CreateTexture(nil, "OVERLAY")
    f.waves:SetAllPoints()
    f.waves:SetTexture("Interface\\Common\\VoiceChat-On")
    icons[i] = f
    return f
end

-- Your own talking bar.
local bar = CreateFrame("Frame", "EsteriaVoiceTalkingBar", UIParent)
bar:SetSize(180, 26)
bar:SetPoint("BOTTOM", UIParent, "BOTTOM", 0, 190)
bar:Hide()
local back = bar:CreateTexture(nil, "BACKGROUND")
back:SetAllPoints()
back:SetTexture("Interface\\Buttons\\WHITE8X8")
back:SetVertexColor(0, 0, 0, 0.55)
local mic = bar:CreateTexture(nil, "ARTWORK")
mic:SetSize(22, 22)
mic:SetPoint("LEFT", 3, 0)
mic:SetTexture("Interface\\Common\\VoiceChat-Speaker")
local label = bar:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
label:SetPoint("TOPLEFT", mic, "TOPRIGHT", 4, 0)
label:SetText("Talking")
local levelBack = bar:CreateTexture(nil, "ARTWORK")
levelBack:SetTexture("Interface\\Buttons\\WHITE8X8")
levelBack:SetVertexColor(0.15, 0.15, 0.15, 1)
levelBack:SetPoint("BOTTOMLEFT", mic, "BOTTOMRIGHT", 4, 1)
levelBack:SetSize(146, 6)
local level = bar:CreateTexture(nil, "OVERLAY")
level:SetTexture("Interface\\Buttons\\WHITE8X8")
level:SetPoint("LEFT", levelBack)
level:SetHeight(6)

local driver = CreateFrame("Frame")
local clock = 0
driver:SetScript("OnUpdate", function(_, dt)
    clock = clock + dt
    local speakers = GetProximityVoiceSpeakers and GetProximityVoiceSpeakers() or {}
    local talking = UnitIsTalking("player")
    local scaleX, scaleY = UIParent:GetWidth(), UIParent:GetHeight()
    local shown = 0
    for _, s in ipairs(speakers) do
        if s.self then talking = true end
        if setting("heads") then
            shown = shown + 1
            local f = icon(shown)
            f:ClearAllPoints()
            f:SetPoint("BOTTOM", UIParent, "BOTTOMLEFT", s.x * scaleX, s.y * scaleY + 6)
            f.waves:SetAlpha(0.55 + 0.45 * math.sin(clock * 9 + shown))
            f:Show()
        end
    end
    for i = shown + 1, #icons do icons[i]:Hide() end

    if talking and setting("bar") then
        local l = EsteriaVoice.MicLevel()
        level:SetWidth(math.max(1, l * 146))
        EsteriaVoice.LevelColor(level, l)
        bar:Show()
    else
        bar:Hide()
    end
end)
