-- The Skate extension registers these CVars with empty defaults and reads them on world entry;
-- fill in the launcher-installed paths (relative to the client folder) only where a player has set none.
local defaults = {
    skateHelperPath = "Skate/wrath-skate-bridge.exe",
    skateAssetPath = "Skate/assets",
    skateAudioPath = "Skate/audio",
}
for name, value in pairs(defaults) do
    local current = GetCVar(name)
    if current ~= nil and current == "" then SetCVar(name, value) end
end
