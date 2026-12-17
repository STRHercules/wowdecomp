-- Esteria's own buttons on DragonUI's micro strip (Collections, Speedflying talents, Paths of Fate, Legacy, Incarnations, Radio,
-- Neighborhood, Battlemon), and the Talents
-- button turned into Character Advancement. Loaded from modules.xml before micromenu.lua, which captures its
-- button list in a file-scope local, so the buttons have to exist by the time it runs (as Pets & Mounts does).
-- micromenu.lua reads addon.EsteriaMicro to place, skin and size the strip around them.

local addon = select(2, ...)

local SHEETS = 'Interface\\AddOns\\DragonUI\\Textures\\Micromenu\\'

-- Each sheet is four 64x82 cells on a 256x128 texture: up, mouseover, down, disabled.
-- click and tip name global functions so an add-on loaded later (or in a different order) can supply them.
local SPECS = {
    {
        stem = 'Cosmetics', sheet = SHEETS .. 'esteria-flight',
        title = 'Collections', text = 'Mounts, pets, incarnations, transmogrification, hearthstones, weapons, wings, backpacks and emotes.',
        click = 'EsteriaCosmetics_Toggle',
    },
    {
        stem = 'Flight', sheet = SHEETS .. 'esteria-speed',
        title = 'Speedflying Talents', text = 'Spend points on your speedflying talent tree.',
        click = 'EsteriaShell_ToggleFlight',
    },
    {
        stem = 'Fate', sheet = SHEETS .. 'esteria-fate',
        title = 'Paths of Fate', text = 'Spend perk points on the paths your character walks.',
        click = 'EsteriaPerks_MicroClick',
    },
    {
        -- The account-wide Legacy talent trees (Addons/EsteriaLegacy defines EsteriaLegacy_MicroClick).
        stem = 'Legacy', sheet = SHEETS .. 'esteria-legacy',
        title = 'Legacy', text = 'Account-wide talents every character on your account earns and shares.',
        click = 'EsteriaLegacy_MicroClick',
    },
    {
        stem = 'Radio', sheet = 'Interface\\AddOns\\EverlookBroadcasting\\Textures\\radio-micro.blp',
        title = 'Everlook Broadcasting Co.', text = 'Internet radio.',
        click = 'EverlookBroadcasting_MicroClick', tip = 'EverlookBroadcasting_MicroTooltip',
    },
    {
        stem = 'Neighborhood', sheet = SHEETS .. 'esteria-neighborhood',
        title = 'Neighborhood', text = 'Your home, your neighborhood and the way there.',
        click = 'EsteriaHousing_ToggleNeighborhood', tip = 'EsteriaHousing_MicroTooltip',
    },
    {
        stem = 'Ship', sheet = SHEETS .. 'esteria-ship',
        title = 'Ship', text = 'Manage your ship, crew and cargo.',
        click = 'EsteriaShips_Toggle',
    },
    {
        -- The Battlemon window (EsteriaWoW modules/mod-battlemon/addon/Battlemon defines Battlemon_MicroClick).
        stem = 'Battlemon', sheet = SHEETS .. 'esteria-battlemon',
        title = 'Battlemon', text = 'Your Pokemon, the Pokedex, the bag, the shop and battles.',
        click = 'Battlemon_MicroClick',
    },
}

addon.EsteriaMicro = {}

function EsteriaShell_ToggleFlight()
    local f = _G.Manastorm_TalentFrame
    if not f then return end
    if f:IsShown() then f:Hide() else f:Show() end
end

local function call(name, ...)
    local fn = _G[name]
    if type(fn) == 'function' then return fn(...) end
end

for _, spec in ipairs(SPECS) do
    local name = spec.stem .. 'MicroButton'
    if not _G[name] then
        local btn = CreateFrame('Button', name, UIParent)
        btn:SetSize(32, 40)
        btn:SetPoint('CENTER')
        btn:Hide()
        -- micromenu.lua re-skins all four states from the atlas rows below; they only have to exist for its getters.
        for _, set in ipairs({ 'SetNormalTexture', 'SetPushedTexture', 'SetDisabledTexture', 'SetHighlightTexture' }) do
            btn[set](btn, spec.sheet)
        end
        btn:GetHighlightTexture():SetBlendMode('ADD')
        btn:RegisterForClicks('LeftButtonUp', 'RightButtonUp')
        btn:SetScript('OnClick', function(self, button) call(spec.click, self, button) end)
        btn:SetScript('OnEnter', function(self)
            if spec.tip and type(_G[spec.tip]) == 'function' then return _G[spec.tip](self) end
            GameTooltip:SetOwner(self, 'ANCHOR_LEFT')
            GameTooltip:SetText(spec.title, 1, 0.82, 0.1)
            GameTooltip:AddLine(spec.text, 1, 1, 1, true)
            GameTooltip:Show()
        end)
        btn:SetScript('OnLeave', function() GameTooltip:Hide() end)
    end
    addon.EsteriaMicro[string.lower(spec.stem)] = { atlas = 'Esteria-' .. spec.stem, sheet = spec.sheet }
end

-- Talents -> Character Advancement (the classless panel; the talent window itself is switched off) ------

local function advancementOnClick()
    if type(_G.ClasslessWildcard_TogglePanel) == 'function' then
        ClasslessWildcard_TogglePanel()
    end
end

local function relabelTalentButton()
    local btn = _G.TalentMicroButton
    if not btn then return end
    btn:SetScript('OnClick', advancementOnClick)
    btn:Enable() -- the stock button is disabled below level 10; the advancement panel starts at level 1
    local text = 'Character Advancement'
    if MicroButtonTooltipText then text = MicroButtonTooltipText(text, 'CLASSLESSWILDCARD_TOGGLE') end
    btn.tooltipText = text
    btn.newbieText = 'Opens the Character Advancement panel.'
end

relabelTalentButton()
hooksecurefunc('UpdateMicroButtons', relabelTalentButton)

-- The classless addon turns the "?" Help button into a second Hero Advancement button; the strip drops it
-- (DragonUI skips suppressed buttons) now that Talents is Character Advancement.
local help = _G.HelpMicroButton
if help then
    help.dragonUISuppressed = true
    help:SetScript('OnShow', help.Hide)
    help:Hide()
end
