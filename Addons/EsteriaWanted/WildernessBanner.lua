-- The server whispers EsteriaWild 1 every half second inside an active Wilderness zone and 0 on leaving.
local banner = EsteriaBanner.New(-22, 1)   -- just under the Renown bar
local active, expiresAt = false, 0

local function show(on)
    if active == on then return end
    active = on
    banner:Fade(on)
end

local frame = CreateFrame("Frame")
frame:RegisterEvent("CHAT_MSG_ADDON")
frame:RegisterEvent("PLAYER_LEAVING_WORLD")
frame:SetScript("OnEvent", function(_, event, prefix, message, channel, sender)
    if event == "PLAYER_LEAVING_WORLD" then
        expiresAt = 0
        show(false)
    elseif prefix == "EsteriaWild" and channel == "WHISPER" and sender == UnitName("player") then
        if message == "1" then
            -- Set every time: right after a teleport the client still names the zone the player left.
            banner:SetContent("WildernessPlate", "Wilderness", (GetZoneText() or "") .. "  \194\183  Free-for-all PvP, lawful kills")
            if not active then PlaySound("RaidWarning") end
            show(true)
            expiresAt = GetTime() + 1.5
        elseif message == "0" then
            expiresAt = 0
            show(false)
        end
    end
end)
-- A missed refresh (lag, a lost whisper) also ends the banner instead of leaving it stuck.
frame:SetScript("OnUpdate", function()
    if expiresAt > 0 and GetTime() >= expiresAt then
        expiresAt = 0
        show(false)
    end
end)
