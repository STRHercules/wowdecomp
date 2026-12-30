-- What is inside a Pet Crate, on its tooltip wherever the item is shown: bags, trade, mail, auctions, links. The item's
-- link carries the crate's own number, which the server (PetCrate.cpp) looks up.
local ES = EsteriaStyle
local CRATE = 3450300
local crates, asked = {}, {}    -- crate number -> its contents; when it was asked for

EsteriaPetStats = { "Health", "Attack", "Armor", "Resistance", "Speed", "Recovery" }     -- the server's order

local function numbers(text)
    local list = {}
    for number in (text or ""):gmatch("%d+") do list[#list + 1] = tonumber(number) end
    return list
end
EsteriaPets_Numbers = numbers

local function short(n)
    if n >= 1e6 then return ("%.1fM"):format(n / 1e6) end
    if n >= 1e4 then return ("%.1fK"):format(n / 1e3) end
    return tostring(n)
end

local function hours(seconds)
    if seconds >= 86400 then return ("%d d %d h"):format(seconds / 86400, seconds % 86400 / 3600) end
    return ("%d h %d min"):format(seconds / 3600, seconds % 3600 / 60)
end

local function miles(yards)
    return yards >= 1760 and ("%.1f miles"):format(yards / 1760) or yards .. " yards"
end

local COUNTERS = {      -- PetHistoryRules.h has the same order
    { "Kills" }, { "Helped to kill" }, { "Players killed" }, { "Dungeon bosses" }, { "Raid bosses" }, { "Deaths" },
    { "Damage dealt", short }, { "Damage taken", short }, { "Times healed" }, { "Healing received", short },
    { "Times fed" }, { "Distance travelled", miles }, { "Time at your side", hours },
}

-- "<first owner>\t<tamed>\t<owners>\t<count,...>" as { label, text, whether it is more than nothing } in order.
function EsteriaPets_History(text)
    local owner, tamed, owners, counts = strsplit("\t", text)
    local lines = {
        { "First owner", owner, true },
        { "Tamed", tamed ~= "0" and date("%d %b %Y", tonumber(tamed)) or "Before records began", tamed ~= "0" },
        { "Owners so far", owners, tonumber(owners) > 1 },
    }
    for i, count in ipairs(numbers(counts)) do
        local counter = COUNTERS[i]
        if counter then lines[#lines + 1] = { counter[1], (counter[2] or tostring)(count), count > 0 } end
    end
    return lines
end

function EsteriaPets_CrateMessage(head, rest)
    local id, more = rest:match("^(%d+)\t?(.*)$")
    id = tonumber(id)
    if not id then return end
    if head == "past" then
        if crates[id] then crates[id].past = EsteriaPets_History(more) end
    else
        local level, name, species, family, exotic, values, ranks, percents = strsplit("\t", more)
        crates[id] = { empty = level == "", level = level, name = name, species = species, family = family,
            exotic = exotic == "1", values = numbers(values), ranks = numbers(ranks), percents = numbers(percents) }
    end
    for _, tip in ipairs({ GameTooltip, ItemRefTooltip }) do
        if tip:IsShown() and tip.esteriaCrate == id then EsteriaPets_PaintCrate(tip) end
    end
end

function EsteriaPets_PaintCrate(tip)
    local crate = crates[tip.esteriaCrate]
    if tip.esteriaPainted or not crate or not (crate.empty or crate.past) then return end
    tip.esteriaPainted = true
    local gold, text, muted = ES.GOLD, ES.TEXT, ES.MUTED
    if crate.empty then
        tip:AddLine("This crate is empty.", unpack(muted))
        return tip:Show()
    end
    local function pair(left, right, color)
        tip:AddDoubleLine(left, right, muted[1], muted[2], muted[3], unpack(color or text))
    end
    tip:AddDoubleLine(crate.name, "Level " .. crate.level, gold[1], gold[2], gold[3], unpack(text))
    tip:AddLine(crate.species .. (crate.family ~= "" and "  ·  " .. crate.family or "")
        .. (crate.exotic and "  ·  Exotic" or ""), unpack(text))
    tip:AddLine(" ")
    for i, stat in ipairs(EsteriaPetStats) do
        local rank = crate.ranks[i] > 0 and "  |cffe8c46b+" .. crate.ranks[i] .. "|r" or ""
        pair(stat, crate.values[i] .. rank .. "  (" .. crate.percents[i] .. "%)", crate.values[i] == 31 and gold)
    end
    tip:AddLine(" ")
    for _, line in ipairs(crate.past) do if line[3] then pair(line[1], line[2]) end end
    tip:Show()
end

local function look(tip)
    local _, link = tip:GetItem()
    -- item:<id>:<enchant>:<4 gems>:<suffix>:<unique>:<level>
    local item, id = (link or ""):match("item:(%d+):[^:]*:[^:]*:[^:]*:[^:]*:[^:]*:[^:]*:(%d+)")
    id = tonumber(id)
    if tonumber(item) ~= CRATE or id == 0 then return end
    tip.esteriaCrate = id
    if crates[id] then return EsteriaPets_PaintCrate(tip) end
    if GetTime() - (asked[id] or -10) > 5 then      -- a shown tooltip is set again and again
        asked[id] = GetTime()
        SendAddonMessage("ESTPET", "crate\t" .. id, "WHISPER", UnitName("player"))
    end
end
for _, tip in ipairs({ GameTooltip, ItemRefTooltip }) do
    tip:HookScript("OnTooltipSetItem", look)
    tip:HookScript("OnTooltipCleared", function(self) self.esteriaCrate, self.esteriaPainted = nil, nil end)
end
