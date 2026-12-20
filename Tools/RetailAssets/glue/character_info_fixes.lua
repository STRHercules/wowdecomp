-- Character info fixes (wowdecomp)
-- The base race table is Spanish; the localization pass above only translates racials that have an
-- ABILITY_INFO_* string, and leaves the Blood Elf entry untouched. Races cloned from a donor (Tuskarr from Dwarf,
-- Naga/Vrykul/Ogre from Orc or Human) keep the donor's description. Forum reports, 2026-12-19.
do
    local racials = {
        ["Diplomacia"] = {"Diplomacy", "Reputation gains increased by 10%."},
        ["Diplomacy"] = {"Diplomacy", "Reputation gains increased by 10%."},
        ["Espíritu de Fuego Fatuo"] = {"Wisp Spirit", "Transform into a wisp upon death, increasing movement speed by 75%."},
        ["Wisp Spirit"] = {"Wisp Spirit", "Transform into a wisp upon death, increasing movement speed by 75%."},
        ["El Vudú Zalamero"] = {"Da Voodoo Shuffle", "Reduces the duration of all movement impairing effects by 15%. Trolls be flippin' out!"},
        ["Da Voodoo Shuffle"] = {"Da Voodoo Shuffle", "Reduces the duration of all movement impairing effects by 15%. Trolls be flippin' out!"},
        ["Torrente Arcano"] = {"Arcane Torrent", "Silences all enemies within 8 yards for 2 sec and restores 6% of your mana."},
        ["Afinidad Arcana"] = {"Arcane Affinity", "Enchanting skill increased by 10."},
        ["Resistencia Mágica"] = {"Magic Resistance", "Reduces the chance to be hit by spells by 2%."},
    };
    local seen = {};
    for _, info in pairs(RaceInfoByFileString or {}) do
        if type(info) == "table" then
            for key, spell in pairs(info) do
                local english = type(spell) == "table" and spell.name and racials[spell.name];
                if english and not seen[spell] then
                    seen[spell] = true;
                    spell.name, spell.description = english[1], english[2];
                end
            end
        end
    end
    if RaceInfoByFileString and RaceInfoByFileString.BLOODELF then
        RaceInfoByFileString.BLOODELF.Name = "Blood Elf";
    end

    local descriptions = {
        TUSKARR = "The walrus-folk of Northrend's frozen shores live by the hunt and the catch. Generous to friends and "
            .. "patient in hardship, tuskarr adventurers now sail with the Alliance.",
        NAGAHORDE = "Once the Highborne of ancient Kalimdor, the naga were reshaped beneath the waves after the Sundering. "
            .. "Those who have broken with Azshara's service now fight alongside the Horde.",
        VRYKUL = "Towering descendants of the titans' iron giants, the vrykul of Northrend prize strength, honor and "
            .. "glorious battle. These warriors have sworn their axes to the Alliance.",
        VRYKULHORDE = "Towering descendants of the titans' iron giants, the vrykul of Northrend prize strength, honor and "
            .. "glorious battle. These warriors have sworn their axes to the Horde.",
        OGREHORDE = "Massive and fearsome, ogres respect power above all else. These brutes have found worthy chieftains "
            .. "among the Horde.",
    };
    for token, text in pairs(descriptions) do
        local source = RaceInfoByFileString and RaceInfoByFileString[token];
        if source then
            local info = {};
            for key, value in pairs(source) do info[key] = value; end
            info.Description = text;
            RaceInfoByFileString[token] = info;
        end
    end

    -- Racial lists for races whose entry is (re)defined after the RACIALS pass, or never had one. Texts mirror the
    -- server spells: EsteriaWoW tools/race_racials.py, slime_centaur_racials.py, kyrian_racials.cpp, darkfallen SQL.
    local function kit(...)
        local spells = {};
        for i = 1, select("#", ...), 3 do
            local name, icon, description = select(i, ...);
            spells[#spells + 1] = {name = name, icon = icon, description = description};
        end
        return spells;
    end
    local kits = {};
    kits.KULTIRAN = kit(
        "Haymaker", "Ability_Druid_Bash", "Wind up a punch for 1.5 sec, then knock the target back and stun it for 3 sec. 2.5 min cooldown.",
        "Brush It Off", "Ability_Warrior_ShieldWall", "When a single hit deals more than 5% of your maximum health, 10% of that damage is dealt to you over 6 sec instead.",
        "Child of the Sea", "Spell_Frost_SummonWaterElemental", "Swim speed increased by 50% and you can breathe underwater indefinitely.",
        "Jack of All Trades", "Trade_Engineering", "All profession skills increased by 10.");
    kits.VENTHYRHORDE = kit(
        "Door of Shadows", "Spell_Shadow_Teleport", "Step through the shadows to a location up to 30 yards away after 1.5 sec. Taking damage interrupts the cast. 2 min cooldown.",
        "Anima Thirst", "Ability_Racial_Cannibalize", "Killing an enemy that yields experience or honor restores 5% of your health and mana.",
        "Masquerade", "Ability_Stealth", "Threat you cause is reduced by 2%.",
        "Sinstone Ledger", "INV_Misc_Coin_02", "Vendor, repair and training costs reduced by 5%.");
    kits.ETHEREALALLIANCE = kit(
        "Phase Shift", "Spell_Nature_Invisibilty", "Partially phase out of reality for 8 sec, increasing your dodge chance by 25% and reducing spell damage taken by 25%. 2 min cooldown.",
        "Energy Being", "Spell_Arcane_ArcaneTorrent", "Maximum mana, rage, energy and runic power increased by 2%.",
        "Arcane Resistance", "Spell_Nature_StarFall", "Arcane spells are 2% less likely to hit you.",
        "Consortium Broker", "INV_Misc_Coin_02", "Items sell to vendors for 10% more.",
        "Ethereal Two Forms", "Spell_Shadow_DetectInvisibility", "Change between your Darkweaver and Dreadnaught forms, keeping your abilities and equipment.");
    kits.ETHEREALHORDE = kits.ETHEREALALLIANCE;
    kits.KYRIANALLIANCE = kit(
        "Ascendant Charge", "Spell_Holy_HolyBolt", "Leap to an enemy within 25 yards, dealing Holy damage, slowing nearby enemies and consecrating the ground. While hovering, dive for more damage. 2 min cooldown.",
        "Ascended Hover", "Spell_Holy_InnerFire", "Spread your wings and hover in the air.",
        "Ascended Wings", "Spell_Holy_PowerWordShield", "Reduces falling damage by 50%.",
        "Purity of Bastion", "Spell_Nature_Purge", "Disease, Poison, and Curse effects last 10% less time.",
        "Virtue of Courage", "Spell_Holy_DevotionAura", "Increases critical strike chance by 1%.",
        "Soul Guide", "Spell_Nature_Sleep", "Move 40% faster as a released spirit.",
        "Steward's Craft", "INV_Misc_Gem_01", "Increases Jewelcrafting skill by 5.");
    kits.SLIMEGIANTALLIANCE = kit(
        "Bouncy", "Spell_Nature_SpiritArmor", "Reduces falling damage by 50%. Damaging falls bounce you upward by 25% of the drop height, up to 12 yards.",
        "Toxic Composition", "Spell_Nature_CorrosiveBreath", "Poison damage taken reduced by 20% and Poison durations reduced by 10%.",
        "Reconstitution", "Spell_Nature_HealingTouch", "Restores 1% of maximum health every 5 sec outside combat, even while moving.",
        "Slime Trail", "Spell_Nature_AbolishMagic", "For 6 sec, leave sticky slimes beneath you that slow enemies within 3 yards by 30% and attack enemies fighting you. 2 min cooldown.");
    kits.SLIMEGIANTHORDE = kits.SLIMEGIANTALLIANCE;
    kits.CENTAURALLIANCE = kit(
        "Gallop", "Ability_Mount_RidingHorse", "Travel on your own hooves at a speed set by your riding training, then take flight as Ohn'ahra with flying training. A party or raid member can ride on your back.",
        "Polearm Specialty", "INV_Weapon_Halberd_10", "Grants 5 Expertise while wielding a polearm.",
        "High Horsepower", "Ability_Warrior_DefensiveStance", "Reduces knockback distance by 20% and knockdown duration by 10%.",
        "Warband Plainsrunner", "Ability_Rogue_Sprint", "After running outside combat for 8 sec, gain 5% movement speed indoors or 10% outdoors, shared with moving party members within 30 yards.",
        "Warcry of the Plains", "Ability_Warrior_BattleShout", "Increases your damage by 5% and nearby party members' damage by 3% for 10 sec. 2 min cooldown.");
    kits.CENTAURHORDE = kits.CENTAURALLIANCE;
    kits.DARKFALLEN = kit(
        "Crimson Thirst", "Spell_Shadow_LifeDrain", "For 10 sec, damaging attacks and spells can restore 4% of maximum health, at most once every 2 sec. 2 min cooldown.",
        "Vampiric Sustenance", "Ability_Racial_Cannibalize", "Feed on a nearby Humanoid or Undead corpse, restoring 7% health every 2 sec for 10 sec.",
        "Children of the Night", "Spell_Shadow_Twilight", "Improved stealth detection and concealment. 10% faster while stealthed, 40% faster while dead.",
        "Shadow Resistance", "Spell_Shadow_DetectInvisibility", "Reduces the chance Shadow spells will hit you by 2%.");
    kits.DARKFALLENHORDE = kits.DARKFALLEN;
    kits.ILLIDARI = kit(
        "Spectral Sight", "Spell_Shadow_DetectInvisibility", "Greatly improves your detection of stealthed and invisible enemies for 10 sec. 2 min cooldown.",
        "Fel Glide", "Spell_Magic_FeatherFall", "Spread your fel wings, slowing your fall for 10 sec. 1 min cooldown.",
        "Demon Slayer", "Spell_Shadow_Metamorphosis", "Damage dealt to demons increased by 5%.",
        "Felborne", "Spell_Fire_FelFire", "Fire and Shadow spells are 2% less likely to hit you.");
    for token, spells in pairs(kits) do
        local info = {};
        for key, value in pairs((RaceInfoByFileString and RaceInfoByFileString[token]) or {Name = token, Description = ""}) do
            info[key] = value;
        end
        for i = 1, 8 do info["Spell_" .. i] = spells[i]; end
        if RaceInfoByFileString then RaceInfoByFileString[token] = info; end
    end
end
