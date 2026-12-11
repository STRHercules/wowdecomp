-- ============================================================================
-- Autora: Noa
-- ============================================================================
CHARACTER_SELECT_ROTATION_START_X = nil;
CHARACTER_SELECT_INITIAL_FACING = nil;

CHARACTER_ROTATION_CONSTANT = 0.6;

MAX_CHARACTERS_DISPLAYED = 8;
MAX_CHARACTERS_PER_REALM = 100;
CHARACTER_SELECT_ROW_HEIGHT = 67;


function CharacterSelect_OnLoad(self)
    REALM_SIRION = GetServerName();

    self:SetSequence(0);
    self:SetCamera(0);

    self.createIndex = 0;
    self.selectedIndex = 0;
    self.scrollOffset = 0;
    self.scrollMax = 0;
    self.scrollUpdating = false;
    self.skipSelectionUpdate = false;
    self.selectLast = 0;
    self.currentModel = nil;
    self:RegisterEvent("ADDON_LIST_UPDATE");
    self:RegisterEvent("CHARACTER_LIST_UPDATE");
    self:RegisterEvent("UPDATE_SELECTED_CHARACTER");
    self:RegisterEvent("SELECT_LAST_CHARACTER");
    self:RegisterEvent("SELECT_FIRST_CHARACTER");
    self:RegisterEvent("SUGGEST_REALM");
    self:RegisterEvent("FORCE_RENAME_CHARACTER");
    SetCharSelectModelFrame("CharacterSelect");

    CharacterSelectCharacterFrame:SetBackdrop({
        bgFile = "Interface\\Tooltips\\UI-Tooltip-Background",
        edgeFile = "Interface\\Tooltips\\UI-Tooltip-Border",
        tile = true,
        tileSize = 16,
        edgeSize = 16,
        insets = { left = 3, right = 3, top = 3, bottom = 3 }
    });

    CharacterSelectCharacterFrame:SetBackdropColor(0, 0, 0)

    SelectBorroso = 1;
    CharacterSelect_OnEventO();
    if CharSelectTooltip then
        CharSelectTooltipText:SetFont("Fonts\\FRIZQT__.TTF", 14, "OUTLINE")
        CharSelectTooltipText:SetTextColor(1, 1, 1)
        CharSelectTooltip:SetBackdropColor(0, 0, 0, 0.9)
        CharSelectTooltip:SetBackdropBorderColor(0.4, 0.4, 0.4, 1)
    end
end

function CharacterSelect_OnShow()
    -- request account data times from the server (so we know if we should refresh keybindings, etc...)
    ReadyForAccountDataTimes()

    local CurrentModel = CharacterSelect.currentModel;

    if ( CurrentModel ) then


        local ambience = GlueAmbienceTracks[strupper(CurrentModel)] or GlueAmbienceTracks["HUMAN"];


        if ( ambience ) then


            PlayGlueAmbience(ambience, 4.0);


        end
    end

    UpdateAddonButton();

    local serverName, isPVP, isRP = GetServerName();
    local connected = IsConnectedToServer();
    local serverType = "";
    if ( serverName ) then
        if( not connected ) then
            serverName = serverName.."\n("..SERVER_DOWN..")";
        end
        if ( isPVP ) then
            if ( isRP ) then
                serverType = RPPVP_PARENTHESES;
            else
                serverType = PVP_PARENTHESES;
            end
        elseif ( isRP ) then
            serverType = RP_PARENTHESES;
        end
        CharSelectRealmName:SetText(serverName.." "..serverType);
        CharSelectRealmName:Show();
    else
        CharSelectRealmName:Hide();
    end

    if ( connected ) then
        GetCharacterListUpdate();
    else
        UpdateCharacterList();
    end

    -- Gameroom billing stuff (For Korea and China only)
    if ( SHOW_GAMEROOM_BILLING_FRAME ) then
        local paymentPlan, hasFallBackBillingMethod, isGameRoom = GetBillingPlan();
        if ( paymentPlan == 0 ) then
            -- No payment plan
            GameRoomBillingFrame:Hide();
            CharacterSelectRealmSplitButton:ClearAllPoints();
            CharacterSelectRealmSplitButton:SetPoint("TOP", CharacterSelectLogo, "BOTTOM", 0, -5);
        else
            local billingTimeLeft = GetBillingTimeRemaining();
            -- Set default text for the payment plan
            local billingText = _G["BILLING_TEXT"..paymentPlan];
            if ( paymentPlan == 1 ) then
                -- Recurring account
                billingTimeLeft = ceil(billingTimeLeft/(60 * 24));
                if ( billingTimeLeft == 1 ) then
                    billingText = BILLING_TIME_LEFT_LAST_DAY;
                end
            elseif ( paymentPlan == 2 ) then
                -- Free account
                if ( billingTimeLeft < (24 * 60) ) then
                    billingText = format(BILLING_FREE_TIME_EXPIRE, billingTimeLeft.." "..MINUTES_ABBR);
                end
            elseif ( paymentPlan == 3 ) then
                -- Fixed but not recurring
                if ( isGameRoom == 1 ) then
                    if ( billingTimeLeft <= 30 ) then
                        billingText = BILLING_GAMEROOM_EXPIRE;
                    else
                        billingText = format(BILLING_FIXED_IGR, MinutesToTime(billingTimeLeft, 1));
                    end
                else
                    -- personal fixed plan
                    if ( billingTimeLeft < (24 * 60) ) then
                        billingText = BILLING_FIXED_LASTDAY;
                    else
                        billingText = format(billingText, MinutesToTime(billingTimeLeft));
                    end
                end
            elseif ( paymentPlan == 4 ) then
                -- Usage plan
                if ( isGameRoom == 1 ) then
                    -- game room usage plan
                    if ( billingTimeLeft <= 600 ) then
                        billingText = BILLING_GAMEROOM_EXPIRE;
                    else
                        billingText = BILLING_IGR_USAGE;
                    end
                else
                    -- personal usage plan
                    if ( billingTimeLeft <= 30 ) then
                        billingText = BILLING_TIME_LEFT_30_MINS;
                    else
                        billingText = format(billingText, billingTimeLeft);
                    end
                end
            end
            -- If fallback payment method add a note that says so
            if ( hasFallBackBillingMethod == 1 ) then
                billingText = billingText.."\n\n"..BILLING_HAS_FALLBACK_PAYMENT;
            end
            GameRoomBillingFrameText:SetText(billingText);
            GameRoomBillingFrame:SetHeight(GameRoomBillingFrameText:GetHeight() + 26);
            GameRoomBillingFrame:Show();
            CharacterSelectRealmSplitButton:ClearAllPoints();
            CharacterSelectRealmSplitButton:SetPoint("TOP", GameRoomBillingFrame, "BOTTOM", 0, -10);
        end
    end

    if( IsTrialAccount() ) then
        CharacterSelectUpgradeAccountButton:Show();
    else
        CharacterSelectUpgradeAccountButton:Hide();
    end

    -- fadein the character select ui
    GlueFrameFadeIn(CharacterSelectUI, CHARACTER_SELECT_FADE_IN)

    RealmSplitCurrentChoice:Hide();
    RequestRealmSplitInfo();

    --Clear out the addons selected item
    GlueDropDownMenu_SetSelectedValue(AddonCharacterDropDown, ALL);
end

function CharacterSelect_OnHide()
    CharacterDeleteDialog:Hide();
    CharacterRenameDialog:Hide();
    if ( DeclensionFrame ) then
        DeclensionFrame:Hide();
    end
    SERVER_SPLIT_STATE_PENDING = -1;
end

function CharacterSelect_OnUpdate(elapsed)
    if ( SERVER_SPLIT_STATE_PENDING > 0 ) then
        CharacterSelectRealmSplitButton:Show();

        if ( SERVER_SPLIT_CLIENT_STATE > 0 ) then
            RealmSplit_SetChoiceText();
            RealmSplitPending:SetPoint("TOP", RealmSplitCurrentChoice, "BOTTOM", 0, -10);
        else
            RealmSplitPending:SetPoint("TOP", CharacterSelectRealmSplitButton, "BOTTOM", 0, 0);
            RealmSplitCurrentChoice:Hide();
        end

        if ( SERVER_SPLIT_STATE_PENDING > 1 ) then
            CharacterSelectRealmSplitButton:Disable();
            CharacterSelectRealmSplitButtonGlow:Hide();
            RealmSplitPending:SetText( SERVER_SPLIT_PENDING );
        else
            CharacterSelectRealmSplitButton:Enable();
            CharacterSelectRealmSplitButtonGlow:Show();
            local datetext = SERVER_SPLIT_CHOOSE_BY.."\n"..SERVER_SPLIT_DATE;
            RealmSplitPending:SetText( datetext );
        end

        if ( SERVER_SPLIT_SHOW_DIALOG and not GlueDialog:IsShown() ) then
            SERVER_SPLIT_SHOW_DIALOG = false;
            local dialogString = format(SERVER_SPLIT,SERVER_SPLIT_DATE);
            if ( SERVER_SPLIT_CLIENT_STATE > 0 ) then
                local serverChoice = RealmSplit_GetFormatedChoice(SERVER_SPLIT_REALM_CHOICE);
                local stringWithDate = format(SERVER_SPLIT,SERVER_SPLIT_DATE);
                dialogString = stringWithDate.."\n\n"..serverChoice;
                GlueDialog_Show("SERVER_SPLIT_WITH_CHOICE", dialogString);
            else
                GlueDialog_Show("SERVER_SPLIT", dialogString);
            end
        end
    else
        CharacterSelectRealmSplitButton:Hide();
    end

    -- Account Msg stuff
    if ( (ACCOUNT_MSG_NUM_AVAILABLE > 0) and not GlueDialog:IsShown() ) then
        if ( ACCOUNT_MSG_HEADERS_LOADED ) then
            if ( ACCOUNT_MSG_BODY_LOADED ) then
                local dialogString = AccountMsg_GetHeaderSubject( ACCOUNT_MSG_CURRENT_INDEX ).."\n\n"..AccountMsg_GetBody();
                GlueDialog_Show("ACCOUNT_MSG", dialogString);
            end
        end
    end
end

function CharacterSelect_ClampScrollOffset(offset)
    local maxOffset = CharacterSelect.scrollMax or 0;
    offset = tonumber(offset) or 0;
    if ( offset < 0 ) then
        return 0;
    elseif ( offset > maxOffset ) then
        return maxOffset;
    end
    return math.floor(offset + 0.5);
end

function CharacterSelect_ApplyScrollOffset()
    if ( CharacterSelectCharacterScrollFrame and not CharacterSelect.scrollUpdating ) then
        CharacterSelect.scrollUpdating = true;
        CharacterSelectCharacterScrollFrame:SetVerticalScroll((CharacterSelect.scrollOffset or 0) * CHARACTER_SELECT_ROW_HEIGHT);
        local scrollbar = CharacterSelectCharacterScrollFrameScrollBar;
        if scrollbar then
            scrollbar:SetValue((CharacterSelect.scrollOffset or 0) * CHARACTER_SELECT_ROW_HEIGHT);
            GlueScrollFrame_OnVerticalScroll(CharacterSelectCharacterScrollFrame, scrollbar:GetValue());
        end
        CharacterSelect.scrollUpdating = false;
    end
end

function CharacterSelect_AdjustOffsetForSelection()
    local selectedIndex = CharacterSelect.selectedIndex or 0;
    if ( selectedIndex <= 0 or selectedIndex > GetNumCharacters() ) then
        return;
    end

    local offset = CharacterSelect.scrollOffset or 0;
    if ( selectedIndex <= offset ) then
        offset = selectedIndex - 1;
    elseif ( selectedIndex > offset + MAX_CHARACTERS_DISPLAYED ) then
        offset = selectedIndex - MAX_CHARACTERS_DISPLAYED;
    end
    CharacterSelect.scrollOffset = CharacterSelect_ClampScrollOffset(offset);
end

function CharacterSelect_RefreshVisibleList()
    local skipSelectionUpdate = CharacterSelect.skipSelectionUpdate;
    CharacterSelect.skipSelectionUpdate = true;
    UpdateCharacterList();
    CharacterSelect.skipSelectionUpdate = skipSelectionUpdate;
end

function CharacterSelect_SetScrollOffset(offset)
    local clamped = CharacterSelect_ClampScrollOffset(offset);
    if ( clamped == (CharacterSelect.scrollOffset or 0) ) then
        CharacterSelect_ApplyScrollOffset();
        return;
    end

    CharacterSelect.scrollOffset = clamped;
    CharacterSelect_RefreshVisibleList();
end

function CharacterSelect_ScrollBy(delta)
    if ( delta and delta ~= 0 ) then
        CharacterSelect_SetScrollOffset((CharacterSelect.scrollOffset or 0) - delta);
    end
end

function CharacterSelect_OnVerticalScroll(self, offset)
    if ( CharacterSelect.scrollUpdating ) then
        return;
    end
    -- Delegate to the stock glue helper first so it can do its own bookkeeping;
    -- guarded because the global is provided by GlueTemplates.lua and may be
    -- absent in a trimmed load order.
    if ( type(GlueScrollFrame_OnVerticalScroll) == "function" ) then
        GlueScrollFrame_OnVerticalScroll(self, offset);
    end
    CharacterSelect_SetScrollOffset(offset / CHARACTER_SELECT_ROW_HEIGHT);
end

function CharacterSelect_OnKeyDown(self,key)
    if ( key == "ESCAPE" ) then
        CharacterSelect_Exit();
    elseif ( key == "ENTER" ) then
        CharacterSelect_EnterWorld();
    elseif ( key == "PRINTSCREEN" ) then
        Screenshot();
    elseif ( key == "UP" or key == "LEFT" ) then
        local numChars = GetNumCharacters();
        if ( numChars > 1 ) then
            -- ECS walks the VISUAL order, which stops matching server order as
            -- soon as a custom order or a search filter is active. Without ECS
            -- loaded this falls back to the original server-index behaviour.
            --
            -- Both directions must delegate. Only DOWN/RIGHT used to, so with a
            -- custom order or a filter active, DOWN moved to the next row the
            -- user could SEE while UP jumped to an unrelated server index.
            if ( ECS and ECS.Integrate and ECS.Integrate.StepSelection ) then
                ECS.Integrate.StepSelection(-1);
            elseif ( self.selectedIndex > 1 ) then
                CharacterSelect_SelectCharacter(self.selectedIndex - 1);
            else
                CharacterSelect_SelectCharacter(numChars);
            end
        end
    elseif ( key == "DOWN" or key == "RIGHT" ) then
        local numChars = GetNumCharacters();
        if ( numChars > 1 ) then
            -- ECS walks the VISUAL order, which stops matching server order as
            -- soon as a custom order or a search filter is active. Without ECS
            -- loaded this falls back to the original server-index behaviour.
            if ( ECS and ECS.Integrate and ECS.Integrate.StepSelection ) then
                ECS.Integrate.StepSelection(1);
            elseif ( self.selectedIndex < GetNumCharacters() ) then
                CharacterSelect_SelectCharacter(self.selectedIndex + 1);
            else
                CharacterSelect_SelectCharacter(1);
            end
        end
    end
end

function CharacterSelect_OnEventO()
    local numChars = GetNumCharacters();
    local index = 1;
    local coords;

    if ( SelectBorroso == 0 ) then
        CharSelectCharacterName:SetAlpha(0);
        CharacterSelectCharacterFrame:SetAlpha(0);
        CharacterSelectCharacterFrame:SetPoint("TOPRIGHT", 5000, -8);
        CharSelectCharacterName2:SetPoint("CENTER", 330, 100);
        CharSelectCharacterName2:SetAlpha(1);
        CharSelectCharacterName2:SetFont("Fonts\\FRIZQT__.ttf", 43, "OUTLINE");
        CharSelectCharacterName2:Show();
        CharSelectCharacterName3:SetPoint("TOP", "CharSelectCharacterName2", 0, 120);
        CharSelectCharacterName3:SetFont("Fonts\\FRIZQT__.ttf", 83, "OUTLINE");
        CharSelectCharacterName3:Show();
        CharacterSelectRotateLeft:SetAlpha(0);
        CharacterSelectRotateRight:SetAlpha(0);
        CharacterSelectAddonsButton:SetAlpha(0);
        CharSelectEnterWorldButton:SetAlpha(0);
        CharacterSelectBackButton:SetAlpha(0);
        CharacterSelectAddonsButton:Disable();
        CharacterSelectBackButton:Disable();
        DesenfoBoton:SetText(" ");
        DesenfoBoton2:Hide();
        OptionsButton2:Hide();
        CharSelectChangeRealmButton:Hide();
        CharacterSelectDeleteButton:Hide();

    elseif ( SelectBorroso == 1 ) then
        CharSelectCharacterName:SetAlpha(1);
        CharacterSelectCharacterFrame:SetAlpha(1);
        CharacterSelectCharacterFrame:SetPoint("TOPRIGHT", -5, -42);
        CharSelectCharacterName2:SetPoint("CENTER", 330, 100);
        CharSelectCharacterName2:SetFont("Fonts\\FRIZQT__.ttf", 43, "OUTLINE");
        CharSelectCharacterName2:SetAlpha(0);
        CharSelectCharacterName2:Hide();
        CharSelectCharacterName3:SetPoint("TOP", "CharSelectCharacterName2", 0, 120);
        CharSelectCharacterName3:SetFont("Fonts\\FRIZQT__.ttf", 83, "OUTLINE");
        CharSelectCharacterName3:Hide();
        CharacterSelectRotateLeft:SetAlpha(1);
        CharacterSelectRotateRight:SetAlpha(1);
        CharacterSelectAddonsButton:SetAlpha(1);
        CharSelectEnterWorldButton:SetAlpha(1);
        CharacterSelectBackButton:SetAlpha(1);
        CharacterSelectAddonsButton:Enable();
        CharacterSelectBackButton:Enable();
        DesenfoBoton:SetText(" ");
        DesenfoBoton2:Show();
        OptionsButton2:Show();
        CharSelectChangeRealmButton:Show();
        CharacterSelectDeleteButton:Show();
    end
    PlaySound("igMainMenuOptionCheckBoxOn")
end

function CharacterSelect_OnEventO2()
    if (SelectBorroso2 == 0) then
        CharacterSelectCharacterFrame:Hide();
        if CharacterSelectDeleteButton then
            CharacterSelectDeleteButton:Hide();
        end

    elseif (SelectBorroso2 == 1) then
        CharacterSelectCharacterFrame:Show();
        if CharacterSelectDeleteButton then
            CharacterSelectDeleteButton:Show();
        end
    end
    PlaySound("igMainMenuOptionCheckBoxOn");
end

function CharacterSelect_OnEvent(self, event, ...)
    if ( event == "ADDON_LIST_UPDATE" ) then
        UpdateAddonButton();
    elseif ( event == "CHARACTER_LIST_UPDATE" ) then
        UpdateCharacterList();
        CharSelectCharacterName:SetText(GetCharacterInfo(self.selectedIndex));
    elseif ( event == "UPDATE_SELECTED_CHARACTER" ) then
        local index = ...;
        if ( index == 0 ) then
            CharSelectCharacterName:SetText("");
        else
            CharSelectCharacterName:SetText(GetCharacterInfo(index));
            self.selectedIndex = index;
        end
        CharacterSelect_AdjustOffsetForSelection();
        CharacterSelect_RefreshVisibleList();
    elseif ( event == "SELECT_LAST_CHARACTER" ) then
        self.selectLast = 1;
    elseif ( event == "SELECT_FIRST_CHARACTER" ) then
        CharacterSelect_SelectCharacter(1, 1);
    elseif ( event == "SUGGEST_REALM" ) then
        local category, id = ...;
        local name = GetRealmInfo(category, id);
        if ( name ) then
            SetGlueScreen("charselect");
            ChangeRealm(category, id);
        else
            if ( RealmList:IsShown() ) then
                RealmListUpdate();
            else
                RealmList:Show();
            end
        end
    elseif ( event == "FORCE_RENAME_CHARACTER" ) then
        local message = ...;
        CharacterRenameDialog:Show();
        CharacterRenameText1:SetText(_G[message]);
    end
end

function CharacterSelect_UpdateModel(self)
    UpdateSelectionCustomizationScene();
    self:AdvanceTime();
end

function UpdateCharacterSelection(self)
    for i=1, MAX_CHARACTERS_DISPLAYED, 1 do
        _G["CharSelectCharacterButton"..i]:UnlockHighlight();
    end

    local index = (self.selectedIndex or 0) - (CharacterSelect.scrollOffset or 0);
    if ( (index > 0) and (index <= MAX_CHARACTERS_DISPLAYED) )then
        _G["CharSelectCharacterButton"..index]:LockHighlight();
    end
end

function UpdateCharacterList()
    local numChars = GetNumCharacters();
    local index = 1;
    local coords;
    local maxOffset = math.max(numChars - MAX_CHARACTERS_DISPLAYED, 0);

    CharacterSelect.scrollMax = maxOffset;
    if ( numChars == 0 ) then
        CharacterSelect.scrollOffset = 0;
    elseif ( not CharacterSelect.skipSelectionUpdate ) then
        CharacterSelect_AdjustOffsetForSelection();
        CharacterSelect.scrollOffset = CharacterSelect_ClampScrollOffset(CharacterSelect.scrollOffset or 0);
    end

    if ( CharacterSelectCharacterScrollChild and CharacterSelectCharacterScrollFrame ) then
        local viewportHeight = CharacterSelectCharacterScrollFrame:GetHeight();
        if ( viewportHeight <= 0 ) then
            viewportHeight = 580;
        end
        CharacterSelectCharacterScrollChild:SetHeight(viewportHeight + maxOffset * CHARACTER_SELECT_ROW_HEIGHT);
        -- Tell the scroll frame to recompute its range from the new child height.
        -- Without this the scrollbar keeps a stale range after the child grows.
        CharacterSelectCharacterScrollFrame:UpdateScrollChildRect();
        CharacterSelect_ApplyScrollOffset();
    end

    for i = 1, MAX_CHARACTERS_DISPLAYED do
        local button = _G["CharSelectCharacterButton"..i];
        button:Show();
    end

    _G["CharacterSelectCharacterFrame"]:SetHeight(620);

    local GENERAL_BACKGROUND = {
        texture = "Interface\\Glues\\CharacterSelect\\uicharacterselectglues2x",
        coords = {0.656250000, 0.965820313, 0.123046875, 0.217285156}
    };

    for i = 1, MAX_CHARACTERS_DISPLAYED do
        local button = _G["CharSelectCharacterButton"..i];

        local generalBg = _G["CharSelectCharacterButton"..i.."GeneralBackground"];
        if generalBg then generalBg:Hide(); end

        local background = _G["CharSelectCharacterButton"..i.."Background"];
        if background then background:Hide(); end

        local factionIcon = _G["CharSelectCharacterButton"..i.."FactionIcon"];
        if factionIcon then factionIcon:Hide(); end

        local nameText = _G["CharSelectCharacterButton"..i.."ButtonTextName"];
        if nameText then nameText:SetText(""); end

        local levelText = _G["CharSelectCharacterButton"..i.."ButtonTextLevel"];
        if levelText then levelText:SetText(""); end

        local classText = _G["CharSelectCharacterButton"..i.."ButtonTextClass"];
        if classText then classText:SetText(""); end

        local zoneText = _G["CharSelectCharacterButton"..i.."ButtonTextZone"];
        if zoneText then zoneText:SetText(""); end

        local statusText = _G["CharSelectCharacterButton"..i.."ButtonTextStatus"];
        if statusText then statusText:SetText(""); end

        local defaultBg = _G["CharSelectCharacterButton"..i.."DefaultBackground"];
        if defaultBg then defaultBg:Hide(); end
    end

    local CLASS_COLORS = {
        -- Español
        ["GUERRERO"]="|cffC79C6E",["GUERRERA"]="|cffC79C6E",
        ["PALADIN"]="|cffF58CBA",
        ["CAZADOR"]="|cffABD473",["CAZADORA"]="|cffABD473",
        ["PICARO"]="|cffFFF569",["PICARA"]="|cffFFF569",
        ["SACERDOTE"]="|cffFFFFFF",["SACERDOTISA"]="|cffFFFFFF",
        ["CABALLERO DE LA MUERTE"]="|cffC41F3B",
        ["CHAMÃN"]="|cff0070DE",
        ["MAGO"]="|cff69CCF0",["MAGA"]="|cff69CCF0",
        ["BRUJO"]="|cff9482C9",["BRUJA"]="|cff9482C9",
        ["DRUIDA"]="|cffFF7D0A",
        -- English
        ["WARRIOR"]="|cffC79C6E",
        ["PALADIN"]="|cffF58CBA",
        ["HUNTER"]="|cffABD473",
        ["ROGUE"]="|cffFFF569",
        ["PRIEST"]="|cffFFFFFF",
        ["DEATHKNIGHT"]="|cffC41F3B",
        ["SHAMAN"]="|cff0070DE",
        ["MAGE"]="|cff69CCF0",
        ["WARLOCK"]="|cff9482C9",
        ["DRUID"]="|cffFF7D0A"
    };

    local function GetCharacterFaction(race)
        return GetFactionForRaceName(race)
    end

    local FACTION_ICONS = {
        ["Alliance"] = "Interface\\Glues\\CharacterSelect\\AllianceLogo",
        ["Horde"] = "Interface\\Glues\\CharacterSelect\\HordeLogo"
    };

    for actualIndex = (CharacterSelect.scrollOffset or 0) + 1, math.min(numChars, (CharacterSelect.scrollOffset or 0) + MAX_CHARACTERS_DISPLAYED), 1 do
        local name, race, class, level, zone, sex, ghost, PCC, PRC, PFC = GetCharacterInfo(actualIndex);
        local button = _G["CharSelectCharacterButton"..index];
        button:SetID(actualIndex);

        if ( not name ) then
            button:SetText("ERROR - Contact Admin");
        else
            if ( not zone ) then
                zone = "";
            end

            local faction = GetCharacterFaction(race);
            -- Both Darkfallen races share a display name, so take the side from the
            -- client's own per-character race string (the select backdrop key).
            local raceModel = strupper(GetSelectBackgroundModel(actualIndex) or "");
            if ( strfind(raceModel, "HORDE") ) then
                faction = "Horde";
            elseif ( raceModel == "OGREALLIANCE" or raceModel == "OGREHORDE" or raceModel == "DARKFALLEN" or raceModel == "TUSKARR" or raceModel == "VRYKUL" or raceModel == "THINHUMAN" or raceModel == "DRAKONIDALLIANCE" or raceModel == "SLIMEGIANTALLIANCE" or raceModel == "KYRIANALLIANCE" or raceModel == "ETHEREALALLIANCE" or raceModel == "CENTAURALLIANCE" or raceModel == "CENTAURHORDE" or raceModel == "SLIMEGIANTHORDE" or raceModel == "DRAKKINALLIANCE" or raceModel == "DRAKKINHORDE" or raceModel == "JINYUALLIANCE" or raceModel == "SETHRAKALLIANCE" ) then
                faction = "Alliance";
            end

            local defaultBg = _G["CharSelectCharacterButton"..index.."DefaultBackground"];
            if defaultBg then defaultBg:Hide(); end

            local generalBg = _G["CharSelectCharacterButton"..index.."GeneralBackground"];
            if not generalBg then
                generalBg = button:CreateTexture("CharSelectCharacterButton"..index.."GeneralBackground", "BACKGROUND", nil, 1);
            end
            generalBg:ClearAllPoints();
            generalBg:SetPoint("CENTER", button, "CENTER", -22, 1);
            generalBg:SetSize(243, 62);
            generalBg:SetTexture(GENERAL_BACKGROUND.texture);
            generalBg:SetTexCoord(unpack(GENERAL_BACKGROUND.coords));
            generalBg:Show();

            local background = _G["CharSelectCharacterButton"..index.."Background"];
            if not background then
                background = button:CreateTexture("CharSelectCharacterButton"..index.."Background", "OVERLAY", nil, 2);
            end
            background:ClearAllPoints();
            background:SetPoint("CENTER", button, "CENTER", -35, 0);
            background:SetSize(205, 55);
            background:Show();

            local factionIcon = _G["CharSelectCharacterButton"..index.."FactionIcon"];
            if not factionIcon then
                factionIcon = button:CreateTexture("CharSelectCharacterButton"..index.."FactionIcon", "OVERLAY", nil, 3);
            end
            factionIcon:ClearAllPoints();
            factionIcon:SetPoint("TOPLEFT", button, "TOPLEFT", 170, -5);
            factionIcon:SetSize(60, 60);

            if faction == "Alliance" then
                factionIcon:SetTexture(FACTION_ICONS["Alliance"]);
            else
                factionIcon:SetTexture(FACTION_ICONS["Horde"]);
            end
            factionIcon:Show();

            -- Nombre
            local nameText = _G["CharSelectCharacterButton"..index.."ButtonTextName"];
            if not nameText then
                nameText = button:CreateFontString("CharSelectCharacterButton"..index.."ButtonTextName", "OVERLAY", "GlueFontNormal");
            end
            nameText:ClearAllPoints();
            nameText:SetPoint("TOPLEFT", button, "TOPLEFT", 0, -8);
            nameText:SetText(name);

            -- Nivel
            local levelText = _G["CharSelectCharacterButton"..index.."ButtonTextLevel"];
            if not levelText then
                levelText = button:CreateFontString("CharSelectCharacterButton"..index.."ButtonTextLevel", "OVERLAY", "GlueFontNormalSmall");
            end
            levelText:ClearAllPoints();

            -- Separador entre nivel y clase
            local separatorText = _G["CharSelectCharacterButton"..index.."ButtonTextSeparator"];
            if not separatorText then
                separatorText = button:CreateFontString("CharSelectCharacterButton"..index.."ButtonTextSeparator", "OVERLAY", "GlueFontNormalSmall");
            end
            separatorText:ClearAllPoints();
            separatorText:SetPoint("TOPLEFT", button, "TOPLEFT", 20, -25);
            separatorText:SetText("|cffffffff-|r");

            if level < 10 then
                levelText:SetPoint("TOPLEFT", button, "TOPLEFT", 5, -25);
                levelText:SetText("|cffffffff"..level.."|r");
            else
                levelText:SetPoint("TOPLEFT", button, "TOPLEFT", 0, -25);
                levelText:SetText("|cffffffff"..level.."|r");
            end

            -- Clase
            local classText = _G["CharSelectCharacterButton"..index.."ButtonTextClass"];
            if not classText then
                classText = button:CreateFontString("CharSelectCharacterButton"..index.."ButtonTextClass", "OVERLAY", "GlueFontNormalSmall");
            end
            classText:ClearAllPoints();
            classText:SetPoint("TOPLEFT", button, "TOPLEFT", 30, -25);

            classText:SetWidth(150);
            classText:SetJustifyH("LEFT");
            classText:SetWordWrap(false);

            local classColor = CLASS_COLORS[strupper(class)] or "|cffFFFFFF";
            classText:SetText(classColor..class.."|r");

            -- Zona
            local zoneText = _G["CharSelectCharacterButton"..index.."ButtonTextZone"];
            if not zoneText then
                zoneText = button:CreateFontString("CharSelectCharacterButton"..index.."ButtonTextZone", "OVERLAY", "GlueFontNormalSmall");
            end
            zoneText:ClearAllPoints();
            zoneText:SetPoint("TOPLEFT", button, "TOPLEFT", 0, -40);

            zoneText:SetWidth(180);
            zoneText:SetJustifyH("LEFT");
            zoneText:SetWordWrap(false);

            zoneText:SetText(zone);
            zoneText:SetTextColor(0.3, 0.3, 0.3);

            -- Estado: Vivo/Muerto
            local statusText = _G["CharSelectCharacterButton"..index.."ButtonTextStatus"];
            if not statusText then
                statusText = button:CreateFontString("CharSelectCharacterButton"..index.."ButtonTextStatus", "OVERLAY", "GlueFontNormalSmall");
            end
            statusText:ClearAllPoints();

            if ghost then
                statusText:SetPoint("TOPLEFT", button, "TOPLEFT", 170, -5);
                statusText:SetFont("Fonts\\FRIZQT__.TTF", 12, "OUTLINE");
                statusText:SetTextColor(1, 0.2, 0.2);

                local deadText = _G["DEAD_INF"] or
                                (_G["GlueStrings"] and _G["GlueStrings"]["DEAD_INF"] and
                                 _G["GlueStrings"]["DEAD_INF"][GetLocale()]);
                statusText:SetText(deadText);
            else
                statusText:SetPoint("TOPLEFT", button, "TOPLEFT", 182, -5);
                statusText:SetFont("Fonts\\FRIZQT__.TTF", 12, "OUTLINE");
                statusText:SetTextColor(0.2, 1, 0.2);

                local aliveText = _G["LIFE_INF"] or
                                 (_G["GlueStrings"] and _G["GlueStrings"]["LIFE_INF"] and
                                  _G["GlueStrings"]["LIFE_INF"][GetLocale()]);
                statusText:SetText(aliveText);
            end
        end

        button:Show();

        local customizeButton = _G["CharSelectCharacterCustomize"..index];
        local raceChangeButton = _G["CharSelectRaceChange"..index];
        local factionChangeButton = _G["CharSelectFactionChange"..index];
        customizeButton:SetID(actualIndex);
        raceChangeButton:SetID(actualIndex);
        factionChangeButton:SetID(actualIndex);
        customizeButton:Hide();
        raceChangeButton:Hide();
        factionChangeButton:Hide();
        if (PFC) then
            factionChangeButton:Show();
        elseif (PRC) then
            raceChangeButton:Show();
        elseif (PCC) then
            customizeButton:Show();
        end

        index = index + 1;
        if (index > MAX_CHARACTERS_DISPLAYED) then
            break;
        end
    end

    for i = index, MAX_CHARACTERS_DISPLAYED do
        local button = _G["CharSelectCharacterButton"..i];
        button:SetID((CharacterSelect.scrollOffset or 0) + i);

        local defaultBg = _G["CharSelectCharacterButton"..i.."DefaultBackground"];
        if not defaultBg then
            defaultBg = button:CreateTexture("CharSelectCharacterButton"..i.."DefaultBackground", "BACKGROUND");
        end
        defaultBg:ClearAllPoints();
        defaultBg:SetPoint("CENTER", button, "CENTER", -22, 1);
        defaultBg:SetSize(242, 61);
        defaultBg:SetTexture("Interface\\Glues\\CharacterSelect\\uicharacterselectglues2x");
        defaultBg:SetTexCoord(0.619628906, 0.929199219, 0.242675781, 0.336425781);
        defaultBg:Show();

        local generalBg = _G["CharSelectCharacterButton"..i.."GeneralBackground"];
        if generalBg then generalBg:Hide(); end

        local background = _G["CharSelectCharacterButton"..i.."Background"];
        if background then background:Hide(); end

        local factionIcon = _G["CharSelectCharacterButton"..i.."FactionIcon"];
        if factionIcon then factionIcon:Hide(); end

        local nameText = _G["CharSelectCharacterButton"..i.."ButtonTextName"];
        if nameText then nameText:SetText(""); end

        local levelText = _G["CharSelectCharacterButton"..i.."ButtonTextLevel"];
        if levelText then levelText:SetText(""); end

        local separatorText = _G["CharSelectCharacterButton"..i.."ButtonTextSeparator"];
        if separatorText then separatorText:Hide(); end

        local classText = _G["CharSelectCharacterButton"..i.."ButtonTextClass"];
        if classText then classText:SetText(""); end

        local zoneText = _G["CharSelectCharacterButton"..i.."ButtonTextZone"];
        if zoneText then zoneText:SetText(""); end

        local statusText = _G["CharSelectCharacterButton"..i.."ButtonTextStatus"];
        if statusText then statusText:SetText(""); end

        _G["CharSelectCharacterCustomize"..i]:Hide();
        _G["CharSelectRaceChange"..i]:Hide();
        _G["CharSelectFactionChange"..i]:Hide();

        button:Show();
    end

    if ( numChars == 0 ) then
        CharacterSelect.selectedIndex = 0;
        if ( not CharacterSelect.skipSelectionUpdate ) then
            CharacterSelect_SelectCharacter(CharacterSelect.selectedIndex, 1);
        end
        CharacterSelectDeleteButton:Disable();
        CharSelectEnterWorldButton:Disable();
    else
        CharacterSelectDeleteButton:Enable();
        CharSelectEnterWorldButton:Enable();
    end

    CharacterSelect.createIndex = 0;
    local connected = IsConnectedToServer();

    if (numChars < MAX_CHARACTERS_PER_REALM and connected) then
        CharacterSelect.createIndex = numChars + 1;
        CharSelectCreateCharacterButton:SetID(CharacterSelect.createIndex);
        CharSelectCreateCharacterButton:Show();
    else
        CharSelectCreateCharacterButton:Hide();
    end

    if ( CharacterSelect.selectLast == 1 ) then
        CharacterSelect.selectLast = 0;
        CharacterSelect.scrollOffset = CharacterSelect.scrollMax;
        CharacterSelect_ApplyScrollOffset();
        if ( not CharacterSelect.skipSelectionUpdate ) then
            CharacterSelect_SelectCharacter(numChars, 1);
        end
        return;
    end

    if ( (CharacterSelect.selectedIndex == 0) or (CharacterSelect.selectedIndex > numChars) ) then
        CharacterSelect.selectedIndex = 1;
        CharacterSelect.scrollOffset = 0;
        CharacterSelect_ApplyScrollOffset();
    end
    UpdateCharacterSelection(CharacterSelect);
    if ( not CharacterSelect.skipSelectionUpdate ) then
        CharacterSelect_SelectCharacter(CharacterSelect.selectedIndex, 1);
    end
end

function CharacterSelectButton_OnClick(self)
    local id = self:GetID();
    local numChars = GetNumCharacters();

    if ( id <= numChars and id ~= CharacterSelect.selectedIndex ) then
        CharacterSelect_SelectCharacter(id);
    else
        PlaySound("igMainMenuOptionCheckBoxOn");
    end
end

function CharacterSelectButton_OnDoubleClick(self)
    local id = self:GetID();
    local numChars = GetNumCharacters();

    if ( id <= numChars ) then
        if ( id ~= CharacterSelect.selectedIndex ) then
            CharacterSelect_SelectCharacter(id);
        end
        CharacterSelect_EnterWorld();
    else
        PlaySound("igMainMenuOptionCheckBoxOn");
    end
end

function CharacterSelect_TabResize(self)
    local buttonMiddle = _G[self:GetName().."Middle"];
    local buttonMiddleDisabled = _G[self:GetName().."MiddleDisabled"];
    local width = self:GetTextWidth() - 8;
    local leftWidth = _G[self:GetName().."Left"]:GetWidth();
    buttonMiddle:SetWidth(width);
    buttonMiddleDisabled:SetWidth(width);
    self:SetWidth(width + (2 * leftWidth));
end

function CharacterSelect_SelectCharacter(id, noCreate)
    if ( id == CharacterSelect.createIndex ) then
        if ( not noCreate ) then
            PlaySound("gsCharacterSelectionCreateNew");
            SetGlueScreen("charcreate");
        end
    else
        CharacterSelect.currentModel = GetSelectBackgroundModel(id);
        SetBackgroundModel(CharacterSelect,CharacterSelect.currentModel);

        SelectCharacter(id);
    end
end

function CharacterDeleteDialog_OnShow()
    local name, race, class, level = GetCharacterInfo(CharacterSelect.selectedIndex);
    local faction, isAlliance;

    if name == "You" or name == "Found" or name == "Asecret" or name == "Area" then
        DisconnectFromServer();
        CharacterDeleteDialog:Hide();
        return;
    end

    local factionType = GetFactionForRaceName(race)

    if factionType == "Alliance" then
        faction = ALLIANCE_RACE;
        isAlliance = true;
    else
        faction = HORDE_RACE;
        isAlliance = false;
    end

    CharacterDeleteText1:SetFont("Fonts\\FRIZQT__.TTF", 12)
    CharacterDeleteText2:SetFont("Fonts\\FRIZQT__.TTF", 10)
    CharacterDeleteAlertText:SetFont("Fonts\\FRIZQT__.TTF", 10)
    CharacterDeleteAlertText:SetTextColor(1, 0.2, 0.2)
    CharacterDeleteAlertText:SetText(WARNING_CHAR_INF)

    CharacterDeleteCenterText:SetFont("Fonts\\FRIZQT__.TTF", 11)
    CharacterDeleteCenterText:SetTextColor(1, 0, 0)
    CharacterDeleteCenterText:SetText(WARNING_INF)

    CharacterDeleteText1:SetFormattedText(CONFIRM_CHAR_DELETE, name, level, class, faction);

    CharacterDeleteText1:ClearAllPoints()
    CharacterDeleteText1:SetPoint("CENTER", CharacterDeleteBackground, "CENTER", 0, 50)

    CharacterDeleteText2:ClearAllPoints()
    CharacterDeleteText2:SetPoint("CENTER", CharacterDeleteBackground, "CENTER", 0, -20)

    CharacterDeleteBackground:SetWidth(300);
    CharacterDeleteBackground:SetHeight(250);
    CharacterDeleteButton1:Disable();

    if not CharacterDeleteLeftTexture then
        CharacterDeleteLeftTexture = CharacterDeleteBackground:CreateTexture(nil, "ARTWORK")
        CharacterDeleteLeftTexture:SetSize(42, 42)
        CharacterDeleteLeftTexture:SetPoint("RIGHT", CharacterDeleteText1, "LEFT", 70, 0)
        CharacterDeleteLeftTexture:SetTexture("Interface\\Glues\\CharacterSelect\\PlusManz-Alliance")
    end

    if not CharacterDeleteRightTexture then
        CharacterDeleteRightTexture = CharacterDeleteBackground:CreateTexture(nil, "ARTWORK")
        CharacterDeleteRightTexture:SetSize(42, 42)
        CharacterDeleteRightTexture:SetPoint("LEFT", CharacterDeleteText1, "RIGHT", -70, 0)
        CharacterDeleteRightTexture:SetTexture("Interface\\Glues\\CharacterSelect\\PlusManz-Horde")
    end

    if isAlliance == true then
        CharacterDeleteLeftTexture:SetDesaturated(false)
        CharacterDeleteLeftTexture:SetAlpha(1.0)
        CharacterDeleteRightTexture:SetDesaturated(true)
        CharacterDeleteRightTexture:SetAlpha(0.6)
    else
        CharacterDeleteRightTexture:SetDesaturated(false)
        CharacterDeleteRightTexture:SetAlpha(1.0)
        CharacterDeleteLeftTexture:SetDesaturated(true)
        CharacterDeleteLeftTexture:SetAlpha(0.6)
    end

    CharacterDeleteLeftTexture:Show()
    CharacterDeleteRightTexture:Show()

    if not CharacterDeleteTooltip then
        CharacterDeleteTooltip = CreateFrame("Frame", nil, CharacterDeleteBackground)
        CharacterDeleteTooltip:SetFrameLevel(CharacterDeleteBackground:GetFrameLevel() - 1)

        CharacterDeleteTooltip:SetBackdrop({
            bgFile = "Interface\\Tooltips\\UI-Tooltip-Background",
            edgeFile = "Interface\\Tooltips\\ui-tooltip-border-mawBlack",
            tile = true,
            tileSize = 12,
            edgeSize = 12,
            insets = { left = 3, right = 3, top = 3, bottom = 3 }
        })

        CharacterDeleteTooltip:SetBackdropColor(0, 0, 0)
    end

    CharacterDeleteTooltip:ClearAllPoints()
    CharacterDeleteTooltip:SetPoint("LEFT", CharacterDeleteLeftTexture, "LEFT", -10, 0)
    CharacterDeleteTooltip:SetPoint("RIGHT", CharacterDeleteRightTexture, "RIGHT", 10, 0)
    CharacterDeleteTooltip:SetPoint("TOP", CharacterDeleteText1, "TOP", 0, 8)
    CharacterDeleteTooltip:SetPoint("BOTTOM", CharacterDeleteText1, "BOTTOM", 0, -10)

    CharacterDeleteTooltip:Show()

    if not CharacterDeleteCenterTooltip then
        CharacterDeleteCenterTooltip = CreateFrame("Frame", nil, CharacterDeleteBackground)
        CharacterDeleteCenterTooltip:SetFrameLevel(CharacterDeleteBackground:GetFrameLevel() - 1)

        CharacterDeleteCenterTooltip:SetBackdrop({
            bgFile = "Interface\\Tooltips\\UI-Tooltip-Background",
            edgeFile = "Interface\\Tooltips\\ui-tooltip-border-mawBlack",
            tile = true,
            tileSize = 12,
            edgeSize = 12,
            insets = { left = 3, right = 3, top = 3, bottom = 3 }
        })

        CharacterDeleteCenterTooltip:SetBackdropColor(0, 0, 0)
    end

    CharacterDeleteCenterTooltip:ClearAllPoints()
    CharacterDeleteCenterTooltip:SetPoint("TOP", CharacterDeleteCenterText, "TOP", 0, 5)
    CharacterDeleteCenterTooltip:SetPoint("BOTTOM", CharacterDeleteCenterText, "BOTTOM", 0, -5)
    CharacterDeleteCenterTooltip:SetPoint("LEFT", CharacterDeleteCenterText, "LEFT", 20, 0)
    CharacterDeleteCenterTooltip:SetPoint("RIGHT", CharacterDeleteCenterText, "RIGHT", -20, 0)

    CharacterDeleteCenterTooltip:Show()

    CharacterDeleteEditBox:SetText("")
    CharacterDeleteEditBox:SetFocus()
end

function CharacterSelect_EnterWorld()
    PlaySound("gsCharacterSelectionEnterWorld");
    StopGlueAmbience();
    EnterWorld();
end

function CharacterSelect_Exit()
    PlaySound("gsCharacterSelectionExit");
    DisconnectFromServer();
    SetGlueScreen("login");
end

function CharacterSelect_AccountOptions()
    PlaySound("gsCharacterSelectionAcctOptions");
end

function CharacterSelect_TechSupport()
    PlaySound("gsCharacterSelectionAcctOptions");
    LaunchURL(TECH_SUPPORT_URL);
end

function CharacterSelect_Delete()
    PlaySound("gsCharacterSelectionDelCharacter");
    if ( CharacterSelect.selectedIndex > 0 ) then
        CharacterDeleteDialog:Show();
    end
end

function CharacterSelect_ChangeRealm()
    PlaySound("gsCharacterSelectionDelCharacter");
    RequestRealmList(1);
end

function CharacterSelectFrame_OnMouseDown(button)
    if ( button == "LeftButton" ) then
        CHARACTER_SELECT_ROTATION_START_X = GetCursorPosition();
        CHARACTER_SELECT_INITIAL_FACING = GetCharacterSelectFacing();
    end
end

function CharacterSelectFrame_OnMouseUp(button)
    if ( button == "LeftButton" ) then
        CHARACTER_SELECT_ROTATION_START_X = nil
    end
end

function CharacterSelectFrame_OnUpdate()
    if ( CHARACTER_SELECT_ROTATION_START_X ) then
        local x = GetCursorPosition();
        local diff = (x - CHARACTER_SELECT_ROTATION_START_X) * CHARACTER_ROTATION_CONSTANT;
        CHARACTER_SELECT_ROTATION_START_X = GetCursorPosition();
        SetCharacterSelectFacing(GetCharacterSelectFacing() + diff);
    end
end

function CharacterSelectRotateRight_OnUpdate(self)
    if ( self:GetButtonState() == "PUSHED" ) then
        SetCharacterSelectFacing(GetCharacterSelectFacing() + CHARACTER_FACING_INCREMENT);
    end
end

function CharacterSelectRotateLeft_OnUpdate(self)
    if ( self:GetButtonState() == "PUSHED" ) then
        SetCharacterSelectFacing(GetCharacterSelectFacing() - CHARACTER_FACING_INCREMENT);
    end
end

function CharacterSelect_ManageAccount()
    PlaySound("gsCharacterSelectionAcctOptions");
    LaunchURL(AUTH_NO_TIME_URL);
end

function RealmSplit_GetFormatedChoice(formatText)
    if ( SERVER_SPLIT_CLIENT_STATE == 1 ) then
        realmChoice = SERVER_SPLIT_SERVER_ONE;
    else
        realmChoice = SERVER_SPLIT_SERVER_TWO;
    end
    return format(formatText, realmChoice);
end

function RealmSplit_SetChoiceText()
    RealmSplitCurrentChoice:SetText( RealmSplit_GetFormatedChoice(SERVER_SPLIT_CURRENT_CHOICE) );
    RealmSplitCurrentChoice:Show();
end

function CharacterSelect_PaidServiceOnClick(self, button, down, service)
    PAID_SERVICE_CHARACTER_ID = self:GetID();
    PAID_SERVICE_TYPE = service;
    PlaySound("gsCharacterSelectionCreateNew");
    SetGlueScreen("charcreate");
end

function CharacterSelect_DeathKnightSwap(self)
    if ( CharacterSelect.currentModel == "DEATHKNIGHT" ) then
        if (self.currentModel ~= "DEATHKNIGHT") then
            self.currentModel = "DEATHKNIGHT";
            self:SetNormalTexture("Interface\\Glues\\Common\\Glue-Panel-Button-Up-Blue");
            self:SetPushedTexture("Interface\\Glues\\Common\\Glue-Panel-Button-Down-Blue");
            self:SetHighlightTexture("Interface\\Glues\\Common\\Glue-Panel-Button-Highlight-Blue");
        end
    else
        if (self.currentModel == "DEATHKNIGHT") then
            self.currentModel = nil;
            self:SetNormalTexture("Interface\\Glues\\Common\\Glue-Panel-Button-Up");
            self:SetPushedTexture("Interface\\Glues\\Common\\Glue-Panel-Button-Down");
            self:SetHighlightTexture("Interface\\Glues\\Common\\Glue-Panel-Button-Highlight");
        end
    end
end

-- Esteria Vrykul preview sizing.
local creaturePreviewUpdate = CharacterSelect_UpdateModel;
function CharacterSelect_UpdateModel(self)
    creaturePreviewUpdate(self);
    local index = self.selectedIndex or 0;
    if index and index > 0 and type(CycleCharCustomization) == "function" then
        CycleCharCustomization("EA_PREVIEW_SCALE", index);
    end
end

-- Character select skin (wowdecomp)
-- Chrome around the Esteria Character Select (ECS_*.lua), which owns the roster, search and favorites. The skin
-- never touches rows or controls ECS positions; it adds: dark edge panels in the creator's style, a realm header, a
-- compact favorites list (ECS's own rows, scaled down, portraits kept), a details panel for the selected character,
-- a name plate, and the scene dip (out to black, swap at the darkest point, fade back in; the native side fades the
-- new model in and plays its salute). Any error turns the skin off for the session.
-- The stock screen is saved in Tools\RetailAssets\glue\backup\charselect-stock (ECS files in ..\ecs).
-- Its own function: keeps the chunk clear of Lua's 200-locals-per-function limit.
(function()
local SK = { ready = false, broken = nil, fade = nil, pending = nil, alpha = 0 };

local GOLD = { 0.91, 0.77, 0.42 };
local GOLD_DIM = { 0.54, 0.43, 0.18 };
local INK = { 0.03, 0.04, 0.055 };
local TEXT = { 0.88, 0.86, 0.80 };
local MUTED = { 0.60, 0.59, 0.55 };
local FONT = "Fonts\\FRIZQT__.TTF";
local WHITE = "Interface\\Buttons\\WHITE8X8";
local PANEL_W, EDGE_X = 300, 14;
-- The logo texture is a 1024 square whose art spans y 240..692, so crop to that band to fill the panel's width.
local LOGO_W, LOGO_H = PANEL_W - 2 * EDGE_X, 122;
local COUNT_Y, RULE_Y, LABEL_Y = LOGO_H + 12, LOGO_H + 34, LOGO_H + 42;
local FAV_SCALE, FAV_TOP = 0.72, LOGO_H + 62; -- favorites keep ECS's rows (portraits and all), drawn at 72%
local GEAR_SLOTS = 19;

-- Scene dip: out to black, swap, back in.
local FADE_PEAK, FADE_OUT, FADE_IN = 0.92, 0.16, 0.55;

local function SK_Log(text)
    if BodyShapeLog then BodyShapeLog("select skin: " .. tostring(text)); end
end

local function Solid(parent, layer, r, g, b, a)
    local tex = parent:CreateTexture(nil, layer or "ARTWORK");
    tex:SetTexture(WHITE);
    tex:SetVertexColor(r, g, b, a or 1);
    return tex;
end

local function Text(parent, size, color, layer)
    local fs = parent:CreateFontString(nil, layer or "OVERLAY", "GlueFontHighlightSmall");
    fs:SetFont(FONT, size);
    fs:SetTextColor(color[1], color[2], color[3]);
    fs:SetShadowOffset(1, -1);
    fs:SetShadowColor(0, 0, 0, 0.8);
    return fs;
end

local function Smooth(t)
    if t <= 0 then return 0; elseif t >= 1 then return 1; end
    return t * t * (3 - 2 * t);
end

local function Hex(colour)
    colour = colour or { 1, 1, 1 };
    return string.format("|cff%02x%02x%02x", math.floor(colour[1] * 255 + 0.5), math.floor(colour[2] * 255 + 0.5),
        math.floor(colour[3] * 255 + 0.5));
end

-- The selected character as ECS sees it (custom race names, faction, note); stock fields when ECS is absent.
local function Current()
    local selected = CharacterSelect.selectedIndex or 0;
    local data = ECS and ECS.Integrate and ECS.Integrate.data;
    if data then
        for _, character in ipairs(data) do
            if character.realIndex == selected then return character; end
        end
    end
    local name, race, class, level, zone, _, ghost = GetCharacterInfo(selected);
    if not name then return nil; end
    return { realIndex = selected, name = name, raceName = race, className = class, level = level, zone = zone, ghost = ghost };
end

local function InfoLine(character)
    return (LEVEL or "Level") .. " " .. tostring(character.level or "?") .. "  " .. (character.raceName or "") .. "  "
        .. Hex(character.classColour) .. (character.className or "") .. "|r";
end

-- ---- static chrome -------------------------------------------------------------------------------------------

local function BuildChrome()
    local chrome = CreateFrame("Frame", "CharSelectSkinChrome", CharacterSelectUI);
    chrome:SetAllPoints(CharacterSelectUI);
    chrome:SetFrameLevel(CharacterSelectUI:GetFrameLevel());
    SK.chrome = chrome;

    for _, side in ipairs({ "LEFT", "RIGHT" }) do
        local left = side == "LEFT";
        local panel = Solid(chrome, "BACKGROUND", INK[1], INK[2], INK[3], 0.84);
        panel:SetPoint("TOP" .. side, chrome, "TOP" .. side, 0, 0);
        panel:SetPoint("BOTTOM" .. side, chrome, "BOTTOM" .. side, 0, 0);
        panel:SetWidth(PANEL_W);
        local fade = chrome:CreateTexture(nil, "BACKGROUND");
        fade:SetTexture(WHITE);
        fade:SetWidth(70);
        fade:SetPoint("TOP" .. (left and "LEFT" or "RIGHT"), panel, "TOP" .. (left and "RIGHT" or "LEFT"), 0, 0);
        fade:SetPoint("BOTTOM" .. (left and "LEFT" or "RIGHT"), panel, "BOTTOM" .. (left and "RIGHT" or "LEFT"), 0, 0);
        if left then
            fade:SetGradientAlpha("HORIZONTAL", INK[1], INK[2], INK[3], 0.5, INK[1], INK[2], INK[3], 0);
        else
            fade:SetGradientAlpha("HORIZONTAL", INK[1], INK[2], INK[3], 0, INK[1], INK[2], INK[3], 0.5);
        end
        local edge = Solid(chrome, "BORDER", GOLD_DIM[1], GOLD_DIM[2], GOLD_DIM[3], 0.9);
        edge:SetWidth(1);
        edge:SetPoint("TOP", panel, "TOP" .. (left and "RIGHT" or "LEFT"), 0, 0);
        edge:SetPoint("BOTTOM", panel, "BOTTOM" .. (left and "RIGHT" or "LEFT"), 0, 0);
    end

    -- Logo across the panel with the character count under it, then the favorites label.
    -- The stock logo belongs to the parent frame and would sit under the panel; draw the same art from the chrome.
    local logo = chrome:CreateTexture(nil, "OVERLAY");
    logo:SetTexture(CharacterSelectLogo:GetTexture());
    logo:SetTexCoord(0, 1, 0.23, 0.68);
    logo:SetSize(LOGO_W, LOGO_H);
    logo:SetPoint("TOPLEFT", chrome, "TOPLEFT", EDGE_X, -8);
    CharacterSelectLogo:SetAlpha(0);
    SK.count = Text(chrome, 12, MUTED);
    SK.count:SetPoint("TOP", chrome, "TOPLEFT", PANEL_W / 2, -COUNT_Y);
    local rule = Solid(chrome, "BORDER", GOLD_DIM[1], GOLD_DIM[2], GOLD_DIM[3], 0.6);
    rule:SetSize(PANEL_W - 2 * EDGE_X, 1);
    rule:SetPoint("TOPLEFT", chrome, "TOPLEFT", EDGE_X, -RULE_Y);
    SK.favLabel = Text(chrome, 13, GOLD);
    SK.favLabel:SetPoint("TOPLEFT", chrome, "TOPLEFT", EDGE_X + 6, -LABEL_Y);
    SK.favLabel:SetText("FAVORITES");

    -- The name and info line under the character are hidden (the details panel and roster already show them).
    -- Tick still fills SK.nameInfo, so keep it, hidden.
    SK.nameInfo = Text(chrome, 14, MUTED);
    SK.nameInfo:Hide();
    CharSelectCharacterName:Hide();

    -- Scene dip, above the 3D view and below every control.
    local overlay = CreateFrame("Frame", "CharSelectSkinFade", CharacterSelect);
    overlay:SetAllPoints(CharacterSelect);
    overlay:SetFrameLevel(CharacterSelectUI:GetFrameLevel());
    local black = overlay:CreateTexture(nil, "BACKGROUND");
    black:SetAllPoints(overlay);
    black:SetTexture(WHITE);
    black:SetVertexColor(0, 0, 0, 1);
    overlay:SetAlpha(0);
    SK.overlay = overlay;
end

-- ---- details panel -------------------------------------------------------------------------------------------

local DETAIL_ROWS = { "Level", "Race", "Class", "Faction", "Zone", "Status", "Gear", "Pet" };
local ROW_PITCH = 20;

local function BuildDetails()
    local panel = CreateFrame("Frame", "CharSelectSkinDetails", SK.chrome);
    panel:SetWidth(PANEL_W - 2 * EDGE_X);
    panel:SetHeight(48 + #DETAIL_ROWS * ROW_PITCH + 40);
    local back = Solid(panel, "BACKGROUND", 1, 1, 1, 0.04);
    back:SetAllPoints(panel);
    local top = Solid(panel, "BORDER", GOLD_DIM[1], GOLD_DIM[2], GOLD_DIM[3], 0.7);
    top:SetHeight(1);
    top:SetPoint("TOPLEFT", panel, "TOPLEFT", 0, 0);
    top:SetPoint("TOPRIGHT", panel, "TOPRIGHT", 0, 0);

    panel.title = Text(panel, 15, GOLD);
    panel.title:SetPoint("TOPLEFT", panel, "TOPLEFT", 12, -12);
    panel.title:SetPoint("RIGHT", panel, "RIGHT", -12, 0);
    panel.title:SetJustifyH("LEFT");
    local sub = Text(panel, 11, MUTED);
    sub:SetPoint("TOPLEFT", panel.title, "BOTTOMLEFT", 0, -3);
    sub:SetText("CHARACTER DETAILS");

    panel.labels, panel.values = {}, {};
    for index, label in ipairs(DETAIL_ROWS) do
        local y = -(44 + (index - 1) * ROW_PITCH);
        local line = Solid(panel, "BACKGROUND", 1, 1, 1, 0.06);
        line:SetHeight(1);
        line:SetPoint("TOPLEFT", panel, "TOPLEFT", 12, y + 3);
        line:SetPoint("TOPRIGHT", panel, "TOPRIGHT", -12, y + 3);
        panel.labels[index] = Text(panel, 12, MUTED);
        panel.labels[index]:SetPoint("TOPLEFT", panel, "TOPLEFT", 12, y - 2);
        panel.labels[index]:SetText(label);
        panel.values[index] = Text(panel, 12, TEXT);
        panel.values[index]:SetPoint("TOPRIGHT", panel, "TOPRIGHT", -12, y - 2);
        panel.values[index]:SetJustifyH("RIGHT");
        panel.values[index]:SetWidth(170);
    end
    panel.note = Text(panel, 11, MUTED);
    panel.note:SetPoint("TOPLEFT", panel, "TOPLEFT", 12, -(48 + #DETAIL_ROWS * ROW_PITCH + 2));
    panel.note:SetWidth(PANEL_W - 2 * EDGE_X - 24);
    panel.note:SetJustifyH("LEFT");
    SK.details = panel;
end

local function UpdateDetails(character)
    local panel = SK.details;
    if not character then panel:Hide(); return; end
    panel:Show();
    panel.title:SetText(character.name or "");
    local faction = character.factionAccent or MUTED;
    local equipped, petLevel = 0, 0;
    if GetCharacterDetails then equipped, petLevel = GetCharacterDetails(character.realIndex); end
    local values = {
        tostring(character.level or "?"),
        character.raceName or "Unknown",
        Hex(character.classColour) .. (character.className or "Hero") .. "|r",
        Hex(faction) .. (character.factionName or "Neutral") .. "|r",
        character.zone or "Unknown Zone",
        character.ghost and "|cffff4040Dead|r" or "|cff5fd35fAlive|r",
        (equipped or 0) .. " / " .. GEAR_SLOTS .. " slots",
        (petLevel and petLevel > 0) and ("Level " .. petLevel) or "None",
    };
    for index, value in ipairs(values) do panel.values[index]:SetText(value); end
    local note = character.note;
    if type(note) == "string" and note ~= "" then
        panel.note:SetText("Note: " .. note);
    else
        panel.note:SetText("");
    end
end

-- ---- bottom-left buttons -------------------------------------------------------------------------------------

-- Back, then Options to its right. AddOns lives inside the Options menu now, so the standalone button goes.
-- ECS re-lays these on every roster refresh, so this runs after its layout and again on each tick.
local function Buttons()
    local back, options, addons = CharacterSelectBackButton, OptionsButton2, CharacterSelectAddonsButton;
    if addons then addons:Hide(); addons:EnableMouse(false); end
    if back and options then
        options:ClearAllPoints();
        options:SetPoint("BOTTOMLEFT", back, "BOTTOMRIGHT", -14, 0);
    end
end

-- ---- per-tick refresh ----------------------------------------------------------------------------------------

local function Tick()
    local numChars = GetNumCharacters();
    SK.count:SetText(numChars .. (numChars == 1 and " character" or " characters"));

    -- Favorites: ECS's own rows, smaller. Re-assert every tick; ECS only sets the anchor once at build.
    Buttons();
    local favorites = ECSFavoritesPanel;
    local below = nil;
    if favorites then
        if favorites:GetScale() ~= FAV_SCALE then favorites:SetScale(FAV_SCALE); end
        favorites:ClearAllPoints();
        favorites:SetPoint("TOPLEFT", SK.chrome, "TOPLEFT", EDGE_X / FAV_SCALE, -FAV_TOP / FAV_SCALE);
        if favorites:IsShown() then below = favorites; end
    end
    if below then SK.favLabel:Show(); else SK.favLabel:Hide(); end
    SK.details:ClearAllPoints();
    if below then
        SK.details:SetPoint("TOPLEFT", below, "BOTTOMLEFT", 0, -10);
    else
        SK.details:SetPoint("TOPLEFT", SK.chrome, "TOPLEFT", EDGE_X, -LABEL_Y);
    end

    local character = Current();
    UpdateDetails(character);
    SK.nameInfo:SetText(character and InfoLine(character) .. ((character.zone and character.zone ~= "") and ("  \194\183  " .. character.zone) or "") or "");
end

-- ---- scene dip -----------------------------------------------------------------------------------------------

local stockSelect = CharacterSelect_SelectCharacter;
function CharacterSelect_SelectCharacter(id, noCreate)
    if SK.broken or not SK.ready or noCreate or id == CharacterSelect.createIndex
        or id == CharacterSelect.selectedIndex or not CharacterSelect:IsVisible() then
        return stockSelect(id, noCreate);
    end
    SK.pending = id;
    if not SK.fade or SK.fade.phase == "in" then
        -- Continue from the current darkness so a quick second pick does not flash.
        SK.fade = { phase = "out", t = SK.alpha / FADE_PEAK * FADE_OUT };
    end
end

local function Fade(elapsed)
    local fade = SK.fade;
    if not fade then return; end
    fade.t = fade.t + elapsed;
    if fade.phase == "out" then
        SK.alpha = FADE_PEAK * Smooth(fade.t / FADE_OUT);
        if fade.t >= FADE_OUT then
            local id = SK.pending;
            SK.pending = nil;
            SK.fade = { phase = "in", t = 0 };
            if id then stockSelect(id); end
        end
    else
        SK.alpha = FADE_PEAK * (1 - Smooth(fade.t / FADE_IN));
        if fade.t >= FADE_IN then SK.alpha = 0; SK.fade = nil; end
    end
    SK.overlay:SetAlpha(SK.alpha);
end

-- ---- install -------------------------------------------------------------------------------------------------

local function SetSkin(on)
    if SK.chrome then if on then SK.chrome:Show(); else SK.chrome:Hide(); end end
    if not on then
        if SK.overlay then SK.overlay:SetAlpha(0); end
        if ECSFavoritesPanel then ECSFavoritesPanel:SetScale(1); end
        if SK.pending then local id = SK.pending; SK.pending = nil; SK.fade = nil; stockSelect(id); end
    end
end

local function Fail(where, err)
    SK.broken = tostring(err);
    SK_Log(where .. ": " .. SK.broken);
    pcall(SetSkin, false);
end

local function SK_Install()
    BuildChrome();
    BuildDetails();
    CharacterSelectUI:EnableMouseWheel(true);
    CharacterSelectUI:SetScript("OnMouseWheel", function(_, delta) CycleCharCustomization("EA_ZOOM", delta); end);
    SK.ready = true;
    if ECS and ECS.UI and type(ECS.UI.Layout) == "function" then
        local layout = ECS.UI.Layout;
        ECS.UI.Layout = function(...)
            layout(...);
            if not SK.broken then pcall(Buttons); end
        end;
    end
    local driver = CreateFrame("Frame");
    driver:SetScript("OnUpdate", function(self, elapsed)
        if not CharacterSelectUI:IsVisible() then return; end
        -- "Hide All" hides the roster frame; the panels go with it.
        if CharacterSelectCharacterFrame:IsShown() then SK.chrome:Show(); else SK.chrome:Hide(); end
        local ok, err = pcall(Fade, elapsed);
        if not ok then Fail("fade error", err); self:SetScript("OnUpdate", nil); return; end
        self.elapsed = (self.elapsed or 0) + elapsed;
        if self.elapsed < 0.1 then return; end
        self.elapsed = 0;
        ok, err = pcall(Tick);
        if not ok then Fail("tick error", err); self:SetScript("OnUpdate", nil); end
    end);
    SK_Log("installed");
end

-- ---- camera zoom and pan -------------------------------------------------------------------------------------

-- Mouse wheel zooms to the face and right-drag pans, as in the creator (the native side handles the camera).
-- Left-drag still turns the character. Right-click without moving resets the pan.
local stockMouseDown, stockMouseUp, stockUpdate = CharacterSelectFrame_OnMouseDown, CharacterSelectFrame_OnMouseUp, CharacterSelectFrame_OnUpdate;
local panX, panY, panMoved;

function CharacterSelectFrame_OnMouseDown(button, ...)
    if button == "RightButton" then
        panX, panY = GetCursorPosition();
        panMoved = false;
    end
    return stockMouseDown(button, ...);
end

function CharacterSelectFrame_OnMouseUp(button, ...)
    if button == "RightButton" and panX then
        if not panMoved then CycleCharCustomization("EA_PAN_RESET", 1); end
        panX = nil;
    end
    return stockMouseUp(button, ...);
end

function CharacterSelectFrame_OnUpdate(...)
    if panX then
        local x, y = GetCursorPosition();
        local dx, dy = x - panX, y - panY;
        if dx ~= 0 or dy ~= 0 then
            panMoved = true;
            CycleCharCustomization("EA_PAN", dx / GetScreenHeight(), dy / GetScreenHeight());
            panX, panY = x, y;
        end
    end
    return stockUpdate(...);
end

local waiter = CreateFrame("Frame");
waiter:SetScript("OnUpdate", function(self)
    if not (CharacterSelect and CharacterSelectUI and CharacterSelectCharacterFrame and CharacterSelectLogo
        and CharSelectCharacterName) then
        return;
    end
    self:SetScript("OnUpdate", nil);
    local ok, err = pcall(SK_Install);
    if not ok then Fail("install failed", err); end
end);
end)();

-- Screen transitions (wowdecomp)
-- Character select <-> create and the create screen's race page <-> customization page dip to black and back
-- instead of snapping. The change itself runs at the darkest point. Any error runs the change at once and turns
-- the fade off for the session.
(function()
local FADE_OUT, FADE_IN = 0.18, 0.35;
local T = { alpha = 0, fade = nil, pending = nil, running = false, broken = nil };
local SCREENS = { charselect = true, charcreate = true };
local WHITE_TEX = "Interface" .. string.char(92) .. "Buttons" .. string.char(92) .. "WHITE8X8";

local function Smooth(t)
    if t <= 0 then return 0; elseif t >= 1 then return 1; end
    return t * t * (3 - 2 * t);
end

local function Run(fn)
    T.running = true;
    local ok, err = pcall(fn);
    T.running = false;
    if not ok then T.broken = tostring(err); T.fade = nil; T.alpha = 0; if T.overlay then T.overlay:SetAlpha(0); end end
end

local function Step(elapsed)
    local fade = T.fade;
    if not fade then return; end
    fade.t = fade.t + elapsed;
    if fade.phase == "out" then
        T.alpha = Smooth(fade.t / FADE_OUT);
        if fade.t >= FADE_OUT then
            local fn = T.pending;
            T.pending = nil;
            T.fade = { phase = "in", t = 0 };
            if fn then Run(fn); end
        end
    else
        T.alpha = 1 - Smooth(fade.t / FADE_IN);
        if fade.t >= FADE_IN then T.alpha = 0; T.fade = nil; end
    end
    T.overlay:SetAlpha(T.alpha);
end

local function Overlay()
    if T.overlay then return T.overlay; end
    if not (GlueParent and CreateFrame) then return nil; end
    local frame = CreateFrame("Frame", "GlueTransitionFade", GlueParent);
    frame:SetAllPoints(GlueParent);
    frame:SetFrameStrata("TOOLTIP");
    local black = frame:CreateTexture(nil, "BACKGROUND");
    black:SetAllPoints(frame);
    black:SetTexture(WHITE_TEX);
    black:SetVertexColor(0, 0, 0, 1);
    frame:SetAlpha(0);
    frame:SetScript("OnUpdate", function(_, elapsed)
        if not T.broken then
            local ok, err = pcall(Step, elapsed);
            if not ok then
                T.broken = tostring(err);
                local fn = T.pending;
                T.pending, T.fade, T.alpha = nil, nil, 0;
                frame:SetAlpha(0);
                if fn then Run(fn); end
            end
        end
    end);
    T.overlay = frame;
    return frame;
end

local function Transition(fn)
    if T.broken or T.running or not Overlay() then return fn(); end
    if T.pending then
        -- A second change while the first waits: do both now and fade in over them.
        local old = T.pending;
        T.pending = nil;
        Run(old);
        Run(fn);
        T.fade = { phase = "in", t = 0 };
        return;
    end
    T.pending = fn;
    -- Continue from the current darkness so a change mid fade-in does not flash.
    T.fade = { phase = "out", t = T.alpha * FADE_OUT };
end

local stockScreen = SetGlueScreen;
function SetGlueScreen(name, ...)
    local from = CURRENT_GLUE_SCREEN;
    if T.broken or T.running or not (SCREENS[name] and SCREENS[from] and name ~= from) then
        return stockScreen(name, ...);
    end
    local args = { ... };
    Transition(function() stockScreen(name, unpack(args)); end);
end

-- The create screen's functions are defined after this file loads, so wrap them once they exist.
local waiter = CreateFrame("Frame");
waiter:SetScript("OnUpdate", function(self)
    local toggle, back = CharacterCreate_TogglePersonalization, CharacterCreate_Back;
    if type(toggle) ~= "function" or type(back) ~= "function" then return; end
    self:SetScript("OnUpdate", nil);
    function CharacterCreate_TogglePersonalization(...)
        if T.broken or T.running then return toggle(...); end
        local args = { ... };
        Transition(function() toggle(unpack(args)); end);
    end
    function CharacterCreate_Back(...)
        -- Back from the customization page toggles it; Back from the race page goes through SetGlueScreen.
        if T.broken or T.running or not (CharacterCreate and CharacterCreate.personalizationMode) then return back(...); end
        local args = { ... };
        Transition(function() back(unpack(args)); end);
    end
end);
end)();

-- AddOns entry in the Options menu (wowdecomp)
-- The character select screen's AddOns button moved into the Options menu. The menu is shared with the login screen,
-- so the entry only shows (and the menu only grows to fit it) while character select is the current screen.
(function()
local EXTRA = 55;
local waiter = CreateFrame("Frame");
waiter:SetScript("OnUpdate", function(self)
    local container = OptionsSelectFrameBackgroundContainer;
    local last = OptionsSelectFrameBackgroundContainerRealmResetOptionsButton;
    if not (OptionsSelectFrame and OptionsSelectFrameBackground and container and last and AddonList) then return; end
    self:SetScript("OnUpdate", nil);
    local ok = pcall(function()
        local button = CreateFrame("Button", "OptionsSelectAddOnsButton", container, "GlueButtonTemplateBlue");
        button:SetSize(220, 45);
        button:SetPoint("TOP", last, "BOTTOM", 0, -10);
        button:SetText(ADDONS or "AddOns");
        button:SetScript("OnClick", function()
            PlaySound("igMainMenuOption");
            OptionsSelectFrame:Hide();
            AddonList:Show();
        end);
        local height = OptionsSelectFrameBackground:GetHeight();
        OptionsSelectFrame:HookScript("OnShow", function()
            local inSelect = CURRENT_GLUE_SCREEN == "charselect";
            if inSelect then button:Show(); else button:Hide(); end
            OptionsSelectFrameBackground:SetHeight(height + (inSelect and EXTRA or 0));
        end);
    end);
    if not ok then return; end
end);
end)();

-- Esteria Legacy (wowdecomp Addons/EsteriaLegacy)
-- Esteria style kit (wowdecomp)
-- The creator's look in one place: palette, font and the solid/text/border helpers drawn from WHITE8X8. Shared by
-- the creator skin, the Body page and the in-game Esteria UI, so glue and game stay identical. A global table, not
-- locals: the creator chunk is near Lua's 200-locals-per-function limit.
EsteriaStyle = EsteriaStyle or {};
do
    local ES = EsteriaStyle;
    ES.GOLD = { 0.91, 0.77, 0.42 };
    ES.GOLD_DIM = { 0.54, 0.43, 0.18 };
    ES.INK = { 0.03, 0.04, 0.055 };
    ES.TEXT = { 0.88, 0.86, 0.80 };
    ES.MUTED = { 0.60, 0.59, 0.55 };
    ES.GOOD = { 0.55, 0.85, 0.50 };
    ES.BAD = { 0.95, 0.42, 0.36 };
    ES.FONT = "Fonts\\FRIZQT__.TTF";
    ES.WHITE = "Interface\\Buttons\\WHITE8X8";

    function ES.Solid(parent, layer, color, a)
        local tex = parent:CreateTexture(nil, layer or "ARTWORK");
        tex:SetTexture(ES.WHITE);
        tex:SetVertexColor(color[1], color[2], color[3], a or 1);
        return tex;
    end

    function ES.Text(parent, size, color, layer, font)
        -- Glue and the game name their font templates differently; checked per call so load order can't matter.
        local template = GlueFontHighlightSmall and "GlueFontHighlightSmall" or "GameFontHighlightSmall";
        local fs = parent:CreateFontString(nil, layer or "OVERLAY", template);
        fs:SetFont(font or ES.FONT, size);
        fs:SetTextColor(color[1], color[2], color[3]);
        fs:SetShadowOffset(1, -1);
        fs:SetShadowColor(0, 0, 0, 0.8);
        return fs;
    end

    -- A 1px line on each side of the frame; returns the four lines for Tint.
    function ES.Border(frame, color, a)
        local lines = {};
        for _, side in ipairs({ { "TOPLEFT", "TOPRIGHT" }, { "BOTTOMLEFT", "BOTTOMRIGHT" }, { "TOPLEFT", "BOTTOMLEFT" },
                                { "TOPRIGHT", "BOTTOMRIGHT" } }) do
            local line = ES.Solid(frame, "BORDER", color, a);
            line:SetPoint(side[1], frame, side[1], 0, 0);
            line:SetPoint(side[2], frame, side[2], 0, 0);
            if side[1] == "TOPLEFT" and side[2] == "BOTTOMLEFT" or side[1] == "TOPRIGHT" then line:SetWidth(1); else line:SetHeight(1); end
            lines[#lines + 1] = line;
        end
        return lines;
    end

    function ES.Tint(lines, color, a)
        for _, line in ipairs(lines) do line:SetVertexColor(color[1], color[2], color[3], a); end
    end

    -- Cubic ease-out: fast start, soft landing.
    function ES.Ease(t) return 1 - (1 - t) ^ 3; end

    -- Tweens: apply(p) runs with p eased from 0 to 1 over `duration` seconds after `delay`. A tween started under a
    -- key that is still running replaces it. apply(0) runs at once so the start state shows during the delay.
    -- With ES.reduceMotion set, apply(1) runs at once instead.
    local tweens, driver = {}, nil;
    function ES.Tween(key, duration, delay, apply)
        if ES.reduceMotion then
            tweens[key] = nil;
            apply(1);
            return;
        end
        tweens[key] = { t = -(delay or 0), d = math.max(duration, 0.001), apply = apply };
        apply(0);
        if not driver then
            driver = CreateFrame("Frame");
            driver:SetScript("OnUpdate", function(_, elapsed)
                for k, tween in pairs(tweens) do
                    tween.t = tween.t + elapsed;
                    if tween.t >= 0 then
                        local p = math.min(1, tween.t / tween.d);
                        -- A failing tween is dropped instead of erroring every frame.
                        if not pcall(tween.apply, ES.Ease(p)) or p >= 1 then
                            if tweens[k] == tween then tweens[k] = nil; end
                        end
                    end
                end
            end);
        end
    end
end
if type(GetLegacyGlueData) == "function" then (function()
-- Esteria Legacy (/legacy): the account-wide talent trees every character on the account shares.
-- The realm owns everything (EsteriaWoW modules/mod-esteria-legacy): nodes, ranks, points and every purchase are
-- checked there; this window only draws them and sends requests. Wire: addon whispers to yourself,
-- client -> realm "ELGC", realm -> client "ELGS" (two prefixes, so our own echoed request is never read as a reply).
-- The same file also runs at character select (appended to GlueXML by Tools/RetailAssets/glue/patch_character_select.py):
-- there the client natives GetLegacyGlueData() / LegacyGlueLearn(id) replace the addon whispers, the data rides the
-- character list, and Reset Tree stays in game (it costs a character's gold).
local ES = EsteriaStyle
local OUT, IN = "ELGC", "ELGS"
local GLUE = type(GetLegacyGlueData) == "function"
local PARENT = GLUE and GlueParent or UIParent
local W, H, MARGIN, HEADER = 1240, 700, 14, 64
local RAIL_W, DETAIL_W, GUTTER = 250, 284, 16
local CANVAS_W = W - 2 * MARGIN - RAIL_W - DETAIL_W - 2 * GUTTER
local CANVAS_H = H - HEADER - MARGIN
local LEFT = 26                     -- canvas margin for the tier numerals
local NODE, STEP = 42, 52           -- node size, vertical distance between stacked nodes
local POINTS_PER_TIER = 5           -- must match LegacyMgr.cpp
local ROOT = 255
local ICONS = "Interface\\Icons\\"
local GLOW = "Interface\\Buttons\\UI-ActionButton-Border"
local STAR = "Interface\\Cooldown\\star4"
local LOCK = "Interface\\LFGFrame\\UI-LFG-ICON-LOCK"
local TIER_NAMES = { "I", "II", "III", "IV" }   -- IV is the capstone

-- Branch art is the client's; the realm only numbers branches. Tree 0 = main, tree 1 = PvP.
local BRANCHES = {
    [0] = {
        { name = "Warfare",       color = { 0.88, 0.45, 0.40 }, icon = "INV_Sword_27" },
        { name = "Exploration",   color = { 0.47, 0.68, 0.94 }, icon = "INV_Misc_Spyglass_03" },
        { name = "Artisanry",     color = { 0.91, 0.77, 0.42 }, icon = "Trade_Engineering" },
        { name = "Survival",      color = { 0.55, 0.82, 0.50 }, icon = "Spell_Nature_Rejuvenation" },
        { name = "Commerce",      color = { 0.98, 0.86, 0.38 }, icon = "INV_Misc_Coin_01" },
        { name = "Homesteading",  color = { 0.80, 0.60, 0.40 }, icon = "INV_Misc_Wrench_01" },
        { name = "Companionship", color = { 0.74, 0.58, 0.94 }, icon = "Ability_Hunter_BeastCall" },
        { name = "Infamy",        color = { 0.64, 0.66, 0.72 }, icon = "Ability_Stealth" },
    },
    [1] = {
        { name = "Vanguard",   color = { 0.92, 0.38, 0.32 }, icon = "Ability_Warrior_Charge" },
        { name = "Bulwark",    color = { 0.62, 0.72, 0.84 }, icon = "INV_Shield_06" },
        { name = "Skirmish",   color = { 0.40, 0.82, 0.78 }, icon = "Ability_Rogue_Sprint" },
        { name = "Bloodprice", color = { 0.78, 0.22, 0.26 }, icon = "INV_Misc_Bone_HumanSkull_01" },
    },
}
local TREE_TITLES = { [0] = "Legacy Tree", [1] = "PvP Tree" }
local TREE_NOTES = {
    [0] = "Convenience across eight themes. Shared by every character on your account.",
    [1] = "Open-world PvP power. Active in Wilderness zones and while PvP-flagged; never in battlegrounds or arenas.",
}
local ERRORS = {
    [1] = "Legacy is not available right now.", [2] = "That talent no longer exists.",
    [3] = "That talent is already at its highest rank.", [4] = "Learn the talent it builds on first.",
    [5] = "Spend more points in that branch to reach this tier.", [6] = "That talent needs more branch activity first.",
    [7] = "You have no Legacy Points to spend.", [100] = "That tree has no talents to reset.",
    [101] = "You don't have enough gold to reset that tree.",
}

local nodes, incoming, talents, pendingTalents = {}, {}, {}, nil
local incomingText, nodesText = {}, nil
local state = { xp = 0, rank = 0, rankXp = 0, nextXp = 1, spent = 0, daily = 0, cap = 0, respec = { [0] = 0, [1] = 0 },
    affinity = {}, affinityTier = { 250, 1000 } }
local PVP_AFFINITY = 8                -- affinity slot every PvP-tree branch reads (LegacyMgr.h)
local AFFINITY_NAMES = { [0] = "Warfare", "Exploration", "Artisanry", "Survival", "Commerce", "Homesteading",
    "Companionship", "Infamy", "PvP" }
local frame, rail, detail, tabs, canvases, toast, banner = nil, nil, nil, {}, {}, nil, nil
local tab, selectedId, hoverBranch = 0, nil, nil
local refresh

-- -----------------------------------------------------------------------------------------------------------------
-- helpers
-- -----------------------------------------------------------------------------------------------------------------
local handle    -- the realm-message handler, below
local function glueRefresh()
    for line in string.gmatch(GetLegacyGlueData() or "", "[^\n]+") do handle(line) end
end
local function send(body)
    if not GLUE then SendAddonMessage(OUT, body, "WHISPER", UnitName("player")); return end
    local node = body:match("^B\t(%d+)$")
    if node then LegacyGlueLearn(tonumber(node))   -- the answer comes back with the refreshed character list
    elseif body == "HI" then glueRefresh() end
end
local function shown(region, on) if on then region:Show() else region:Hide() end end
local function money(copper)
    if GetCoinTextureString then return GetCoinTextureString(copper) end
    return math.floor((copper or 0) / 10000) .. "g"
end

-- GameTooltip in game; at character select a small tooltip of our own with the same few methods.
local Tip = GameTooltip
if GLUE then
    Tip = CreateFrame("Frame", "EsteriaLegacyGlueTip", GlueParent)
    Tip:SetFrameStrata("TOOLTIP")
    Tip:Hide()
    ES.Solid(Tip, "BACKGROUND", ES.INK, 0.96):SetAllPoints()
    ES.Border(Tip, ES.GOLD_DIM)
    Tip.lines = {}
    function Tip:SetOwner(owner) self.owner, self.count = owner, 0; for _, l in ipairs(self.lines) do l:Hide() end end
    function Tip:AddLine(text, r, g, b, wrap)
        self.count = self.count + 1
        local l = self.lines[self.count]
        if not l then
            l = ES.Text(self, self.count == 1 and 13 or 11, ES.TEXT)
            l:SetJustifyH("LEFT")
            l:SetWidth(260)
            self.lines[self.count] = l
        end
        l:ClearAllPoints()
        l:SetPoint("TOPLEFT", self.count == 1 and self or self.lines[self.count - 1],
            self.count == 1 and "TOPLEFT" or "BOTTOMLEFT", self.count == 1 and 10 or 0, self.count == 1 and -9 or -4)
        l:SetText(text)
        l:SetTextColor(r or 1, g or 1, b or 1)
        l:Show()
    end
    Tip.SetText = Tip.AddLine
    local show = Tip.Show
    function Tip:Show()
        local h = 18
        for i = 1, self.count do h = h + self.lines[i]:GetHeight() + 4 end
        self:SetSize(280, h)
        self:ClearAllPoints()
        if self.owner then self:SetPoint("TOPLEFT", self.owner, "TOPRIGHT", 8, 0) end
        show(self)
    end
end

local function errorMessage(text)
    if UIErrorsFrame then UIErrorsFrame:AddMessage(text, 1, 0.1, 0.1) end
    if detail and detail.hint then
        detail.hint:SetText("|cffe06c5c" .. text .. "|r")
        detail.hintReset = GetTime() + 4
    end
end

local function commas(n)
    local s = tostring(math.floor(n or 0))
    local out = s:reverse():gsub("(%d%d%d)", "%1,"):reverse()
    return (out:gsub("^,", ""))
end

local function hex(c) return ("|cff%02x%02x%02x"):format(c[1] * 255, c[2] * 255, c[3] * 255) end

local function available() return math.max(0, state.rank - state.spent) end

local function rankOf(id) return talents[id] or 0 end

local function pointsIn(tree, branch)
    local total = 0
    for id, rank in pairs(talents) do
        local n = nodes[id]
        if n and n.tree == tree and n.branch == branch then total = total + rank * n.cost end
    end
    return total
end

local function affinitySlot(tree, branch) return tree == 1 and PVP_AFFINITY or branch end
local function affinityOf(tree, branch) return state.affinity[affinitySlot(tree, branch)] or 0 end

local function branchInfo(node)
    if node.branch == ROOT then return { name = "Legacy", color = ES.GOLD } end
    return BRANCHES[node.tree] and BRANCHES[node.tree][node.branch + 1] or { name = "Unknown", color = ES.MUTED }
end

-- Mirrors LegacyMgr::Buy so the window can say why a node is locked; the realm still decides.
-- Returns can-learn, then a list of { met, text } requirement lines.
local function requirements(node)
    local lines, ok = {}, true
    local function need(met, text) lines[#lines + 1] = { met, text }; ok = ok and met end
    local rank = rankOf(node.id)
    if node.req ~= 0 then
        local parent = nodes[node.req]
        need(rankOf(node.req) > 0, "Requires " .. (parent and parent.name or "another talent"))
    end
    if node.branch ~= ROOT and node.tier > 1 then
        local have, want = pointsIn(node.tree, node.branch), (node.tier - 1) * POINTS_PER_TIER
        need(have >= want, ("%s: %d points in %s (%d/%d)"):format(node.tier == 4 and "Capstone" or ("Tier " .. (TIER_NAMES[node.tier] or node.tier)), want,
            branchInfo(node).name, math.min(have, want), want))
    end
    if node.aff > 0 then
        local have, want = affinityOf(node.tree, node.branch), state.affinityTier[node.aff] or 0
        need(have >= want, ("%s Affinity %s / %s"):format(AFFINITY_NAMES[affinitySlot(node.tree, node.branch)],
            commas(math.min(have, want)), commas(want)))
    end
    if rank < node.max then
        need(available() >= node.cost, ("%d Legacy Point%s (you have %d)"):format(node.cost, node.cost == 1 and "" or "s", available()))
    end
    return ok and rank < node.max, lines
end

local function flatButton(parent, width, height, text, primary)
    local b = CreateFrame("Button", nil, parent)
    b:SetSize(width, height)
    b.bg = ES.Solid(b, "BACKGROUND", primary and { 0.36, 0.25, 0.06 } or ES.INK, primary and 0.95 or 0.9)
    b.bg:SetAllPoints()
    b.glow = ES.Solid(b, "ARTWORK", ES.GOLD, 0)
    b.glow:SetAllPoints()
    b.lines = ES.Border(b, primary and ES.GOLD or ES.GOLD_DIM)
    b.label = ES.Text(b, primary and 13 or 12, primary and { 1, 0.92, 0.7 } or ES.TEXT)
    b.label:SetPoint("CENTER", 0, 1)
    b.label:SetText(text)
    b:SetScript("OnEnter", function(self)
        if self:IsEnabled() == 1 then self.glow:SetAlpha(0.12); ES.Tint(self.lines, ES.GOLD, 1) end
    end)
    b:SetScript("OnLeave", function(self) self.glow:SetAlpha(0); ES.Tint(self.lines, primary and ES.GOLD or ES.GOLD_DIM, 1) end)
    b.SetLabel = function(self, t) self.label:SetText(t) end
    b.SetActive = function(self, on)
        if on then self:Enable(); self.label:SetAlpha(1); self.bg:SetAlpha(primary and 0.95 or 0.9)
        else self:Disable(); self.label:SetAlpha(0.35); self.bg:SetAlpha(0.5); self.glow:SetAlpha(0) end
    end
    return b
end

-- Alphas run bottom -> top (vertical) or left -> right (horizontal), as SetGradientAlpha takes them.
local function gradient(parent, layer, color, a1, a2, vertical)
    local tex = parent:CreateTexture(nil, layer)
    tex:SetTexture(ES.WHITE)
    tex:SetGradientAlpha(vertical == false and "HORIZONTAL" or "VERTICAL", color[1], color[2], color[3], a1, color[1], color[2], color[3], a2)
    return tex
end

-- An expanding star where something was learned: the Legacy "spark".
local function burst(parent, anchor, size, color)
    if ES.reduceMotion then return end
    local star = parent:CreateTexture(nil, "OVERLAY")
    star:SetTexture(STAR)
    star:SetBlendMode("ADD")
    star:SetPoint("CENTER", anchor, "CENTER")
    local c = color or ES.GOLD
    star:SetVertexColor(c[1], c[2], c[3])
    ES.Tween(star, 0.6, 0, function(p)
        star:SetSize(size * (0.3 + 1.2 * p), size * (0.3 + 1.2 * p))
        star:SetAlpha(1 - p)
        if p >= 1 then star:Hide() end
    end)
end

-- -----------------------------------------------------------------------------------------------------------------
-- left rail: rank emblem, XP, points, branches, respec
-- -----------------------------------------------------------------------------------------------------------------
local function buildRail()
    rail = CreateFrame("Frame", nil, frame)
    rail:SetPoint("TOPLEFT", MARGIN, -HEADER)
    rail:SetPoint("BOTTOMLEFT", MARGIN, MARGIN)
    rail:SetWidth(RAIL_W)
    ES.Solid(rail, "BACKGROUND", { 0.05, 0.06, 0.08 }, 0.92):SetAllPoints()
    ES.Border(rail, ES.GOLD_DIM, 0.6)

    -- emblem
    local emblem = CreateFrame("Frame", nil, rail)
    emblem:SetSize(112, 112)
    emblem:SetPoint("TOP", 0, -26)
    rail.halo = emblem:CreateTexture(nil, "BACKGROUND")
    rail.halo:SetTexture(GLOW)
    rail.halo:SetBlendMode("ADD")
    rail.halo:SetVertexColor(unpack(ES.GOLD))
    rail.halo:SetPoint("CENTER")
    rail.halo:SetSize(170, 170)
    ES.Solid(emblem, "BORDER", { 0.10, 0.08, 0.04 }, 1):SetAllPoints()
    gradient(emblem, "ARTWORK", ES.GOLD, 0.0, 0.25):SetAllPoints()
    ES.Border(emblem, ES.GOLD)
    local inner = CreateFrame("Frame", nil, emblem)
    inner:SetPoint("TOPLEFT", 6, -6); inner:SetPoint("BOTTOMRIGHT", -6, 6)
    ES.Border(inner, ES.GOLD_DIM, 0.8)
    rail.rankLabel = ES.Text(emblem, 9, ES.GOLD_DIM)
    rail.rankLabel:SetPoint("TOP", 0, -16)
    rail.rankLabel:SetText("LEGACY RANK")
    rail.rankText = ES.Text(emblem, 42, ES.GOLD)
    rail.rankText:SetPoint("CENTER", 0, -6)
    rail.emblem = emblem

    -- XP bar
    local bar = CreateFrame("Frame", nil, rail)
    bar:SetSize(RAIL_W - 36, 12)
    bar:SetPoint("TOP", emblem, "BOTTOM", 0, -26)
    ES.Solid(bar, "BACKGROUND", ES.INK, 1):SetAllPoints()
    ES.Border(bar, ES.GOLD_DIM, 0.8)
    rail.fill = gradient(bar, "ARTWORK", ES.GOLD, 0.55, 1)
    rail.fill:SetPoint("TOPLEFT", 1, -1); rail.fill:SetPoint("BOTTOMLEFT", 1, 1)
    rail.fill:SetWidth(1)
    rail.spark = bar:CreateTexture(nil, "OVERLAY")
    rail.spark:SetTexture(STAR)
    rail.spark:SetBlendMode("ADD")
    rail.spark:SetSize(26, 26)
    rail.spark:SetPoint("CENTER", rail.fill, "RIGHT", 0, 0)
    rail.xpText = ES.Text(rail, 10, ES.MUTED)
    rail.xpText:SetPoint("TOP", bar, "BOTTOM", 0, -6)
    rail.bar = bar
    rail.fillFrac = 0

    -- points
    local function stat(y, label)
        local l = ES.Text(rail, 11, ES.MUTED)
        l:SetPoint("TOPLEFT", 18, y)
        l:SetText(label)
        local v = ES.Text(rail, 13, ES.TEXT)
        v:SetPoint("TOPRIGHT", -18, y + 1)
        return v
    end
    rail.points = ES.Text(rail, 30, ES.GOOD)
    rail.points:SetPoint("TOPLEFT", bar, "BOTTOMLEFT", 0, -34)
    local pl = ES.Text(rail, 10, ES.MUTED)
    pl:SetPoint("LEFT", rail.points, "RIGHT", 8, -2)
    pl:SetText("LEGACY POINTS\nTO SPEND")
    pl:SetJustifyH("LEFT")
    rail.spent = stat(-272, "Points spent")
    rail.learned = stat(-292, "Talents learned")

    -- today's soft cap
    rail.dailyLabel = ES.Text(rail, 10, ES.MUTED)
    rail.dailyLabel:SetPoint("TOPLEFT", 18, -318)
    local daily = CreateFrame("Frame", nil, rail)
    daily:SetSize(RAIL_W - 36, 4)
    daily:SetPoint("TOPLEFT", 18, -334)
    ES.Solid(daily, "BACKGROUND", ES.INK, 1):SetAllPoints()
    rail.dailyFill = ES.Solid(daily, "ARTWORK", ES.MUTED, 0.8)
    rail.dailyFill:SetPoint("TOPLEFT"); rail.dailyFill:SetPoint("BOTTOMLEFT")
    rail.daily = daily

    -- branch legend
    local head = ES.Text(rail, 10, ES.GOLD_DIM)
    head:SetPoint("TOPLEFT", 18, -350)
    head:SetText("BRANCHES")
    rail.rows = {}
    for i = 1, 8 do
        local row = CreateFrame("Button", nil, rail)
        row:SetSize(RAIL_W - 24, 25)
        row:SetPoint("TOPLEFT", 12, -364 - (i - 1) * 26)
        row.wash = ES.Solid(row, "BACKGROUND", ES.GOLD, 0)
        row.wash:SetAllPoints()
        row.chip = ES.Solid(row, "ARTWORK", ES.GOLD, 1)
        row.chip:SetSize(8, 8)
        row.chip:SetPoint("LEFT", 8, 2)
        row.name = ES.Text(row, 11, ES.TEXT)
        row.name:SetPoint("LEFT", row.chip, "RIGHT", 10, 0)
        row.value = ES.Text(row, 11, ES.MUTED)
        row.value:SetPoint("RIGHT", -8, 2)
        -- Branch Affinity: full at the capstone gate, with a tick where tier III opens
        row.affBg = ES.Solid(row, "BORDER", ES.INK, 1)
        row.affBg:SetPoint("BOTTOMLEFT", 26, 2); row.affBg:SetPoint("BOTTOMRIGHT", -8, 2); row.affBg:SetHeight(3)
        row.affFill = ES.Solid(row, "ARTWORK", ES.GOLD, 0.9)
        row.affFill:SetPoint("TOPLEFT", row.affBg); row.affFill:SetPoint("BOTTOMLEFT", row.affBg)
        row.affTick = ES.Solid(row, "OVERLAY", ES.TEXT, 0.7)
        row.affTick:SetSize(1, 5)
        row.affWidth = RAIL_W - 24 - 34
        row:SetScript("OnEnter", function(self)
            hoverBranch = self.branch; self.wash:SetAlpha(0.07); refresh()
            local slot = affinitySlot(tab, self.branch)
            local have, t1, t2 = state.affinity[slot] or 0, state.affinityTier[1], state.affinityTier[2]
            Tip:SetOwner(self, "ANCHOR_RIGHT")
            Tip:SetText(AFFINITY_NAMES[slot] .. " Affinity", ES.GOLD[1], ES.GOLD[2], ES.GOLD[3])
            Tip:AddLine(commas(have) .. " earned by doing this branch's activities on any character.", 1, 1, 1, true)
            Tip:AddLine((have >= t1 and "|cff8cd97fOpen|r" or commas(t1)) .. "  Tier III talents", 0.8, 0.8, 0.8)
            Tip:AddLine((have >= t2 and "|cff8cd97fOpen|r" or commas(t2)) .. "  Capstone", 0.8, 0.8, 0.8)
            Tip:Show()
        end)
        row:SetScript("OnLeave", function(self) hoverBranch = nil; self.wash:SetAlpha(0); Tip:Hide(); refresh() end)
        rail.rows[i] = row
    end

    rail.respec = flatButton(rail, RAIL_W - 36, 28, "Reset Tree")
    rail.respec:SetPoint("BOTTOM", 0, 16)
    rail.respec:SetScript("OnClick", function()
        StaticPopup_Show("ESTERIA_LEGACY_RESPEC", TREE_TITLES[tab], money(state.respec[tab] or 0))
    end)
end

local function paintRail()
    rail.rankText:SetText(state.rank)
    local span = math.max(1, state.nextXp - state.rankXp)
    local frac = math.max(0, math.min(1, (state.xp - state.rankXp) / span))
    local from, width = rail.fillFrac, rail.bar:GetWidth() - 2
    if math.abs(frac - from) > 0.001 then
        rail.fillFrac = frac
        -- a new rank restarts the bar from empty instead of draining it backwards
        if frac < from then from = 0 end
        ES.Tween("legacy-xp", 0.6, 0, function(p) rail.fill:SetWidth(math.max(1, width * (from + (frac - from) * p))) end)
    else
        rail.fill:SetWidth(math.max(1, width * frac))
    end
    rail.xpText:SetText(("%s / %s XP to Rank %d"):format(commas(state.xp - state.rankXp), commas(span), state.rank + 1))
    rail.points:SetText(available())
    rail.points:SetTextColor(unpack(available() > 0 and ES.GOOD or ES.MUTED))
    rail.spent:SetText(state.spent)
    local count = 0
    for _, rank in pairs(talents) do if rank > 0 then count = count + 1 end end
    rail.learned:SetText(count)

    if state.cap > 0 then
        local full = state.daily < state.cap
        rail.dailyLabel:SetText(("Today %s / %s  ·  %s"):format(commas(state.daily), commas(state.cap),
            full and "|cff8cd97ffull rate|r" or "|cffe0a060reduced rate|r"))
        rail.dailyFill:SetWidth(math.max(1, (RAIL_W - 36) * math.min(1, state.daily / state.cap)))
        rail.dailyFill:SetVertexColor(unpack(full and ES.MUTED or { 0.88, 0.62, 0.36 }))
    else
        rail.dailyLabel:SetText("No daily limit")
        rail.dailyFill:SetWidth(1)
    end

    local branches = BRANCHES[tab]
    for i, row in ipairs(rail.rows) do
        local b = branches[i]
        if b then
            row.branch = i - 1
            row.chip:SetVertexColor(unpack(b.color))
            row.name:SetText(b.name)
            local pts = pointsIn(tab, i - 1)
            row.value:SetText(pts > 0 and (pts .. " pts") or "·")
            row.value:SetTextColor(unpack(pts > 0 and b.color or ES.MUTED))
            local have, t1, t2 = affinityOf(tab, i - 1), state.affinityTier[1], math.max(1, state.affinityTier[2])
            row.affFill:SetWidth(math.max(1, row.affWidth * math.min(1, have / t2)))
            row.affFill:SetVertexColor(unpack(have >= t2 and ES.GOLD or b.color))
            row.affTick:ClearAllPoints()
            row.affTick:SetPoint("CENTER", row.affBg, "LEFT", row.affWidth * math.min(1, t1 / t2), 0)
            row:Show()
        else
            row:Hide()
        end
    end
    local anyInTree = false
    for id in pairs(talents) do if nodes[id] and nodes[id].tree == tab then anyInTree = true end end
    if GLUE then
        rail.respec:SetLabel("Reset trees in game")
        rail.respec:SetActive(false)
    else
        rail.respec:SetLabel(("Reset %s  ·  %s"):format(tab == 0 and "Tree" or "PvP", money(state.respec[tab] or 0)))
        rail.respec:SetActive(anyInTree)
    end
end

-- -----------------------------------------------------------------------------------------------------------------
-- canvas: one per tree, rebuilt when the realm sends a new node list
-- -----------------------------------------------------------------------------------------------------------------
local function line(parent, x1, y1, x2, y2)
    -- axis-aligned only (3.3.5 has no line primitive): vertical when x1 == x2, else horizontal
    local tex = ES.Solid(parent, "BORDER", ES.GOLD_DIM, 0.35)
    if x1 == x2 then
        tex:SetPoint("TOP", parent, "TOPLEFT", x1, y1)
        tex:SetSize(2, math.max(1, y1 - y2))
    else
        tex:SetPoint("LEFT", parent, "TOPLEFT", math.min(x1, x2), y1)
        tex:SetSize(math.abs(x2 - x1), 2)
    end
    return tex
end

local function nodeButton(canvas, node, x, y)
    local b = CreateFrame("Button", nil, canvas)
    b:SetSize(NODE, NODE)
    b:SetPoint("CENTER", canvas, "TOPLEFT", x, y)
    b:SetFrameLevel(canvas:GetFrameLevel() + 3)
    b.node = node
    b.glow = b:CreateTexture(nil, "BACKGROUND")
    b.glow:SetTexture(GLOW)
    b.glow:SetBlendMode("ADD")
    b.glow:SetPoint("CENTER")
    b.glow:SetSize(NODE * 1.9, NODE * 1.9)
    b.glow:SetAlpha(0)
    ES.Solid(b, "BORDER", ES.INK, 1):SetAllPoints()
    b.icon = b:CreateTexture(nil, "ARTWORK")
    b.icon:SetPoint("TOPLEFT", 2, -2); b.icon:SetPoint("BOTTOMRIGHT", -2, 2)
    b.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    b.icon:SetTexture(ICONS .. (node.icon ~= "" and node.icon or "INV_Misc_QuestionMark"))
    b.flash = ES.Solid(b, "OVERLAY", { 1, 0.95, 0.8 }, 0)
    b.flash:SetAllPoints(b.icon)
    b.lines = ES.Border(b, ES.GOLD_DIM)
    b.badge = CreateFrame("Frame", nil, b)
    b.badge:SetSize(26, 13)
    b.badge:SetPoint("BOTTOMRIGHT", 6, -5)
    b.badge:SetFrameLevel(b:GetFrameLevel() + 2)
    b.badge.bg = ES.Solid(b.badge, "BACKGROUND", ES.INK, 0.95)
    b.badge.bg:SetAllPoints()
    b.badge.lines = ES.Border(b.badge, ES.GOLD_DIM)
    b.badge.text = ES.Text(b.badge, 9, ES.TEXT)
    b.badge.text:SetPoint("CENTER", 0, 0)
    b:RegisterForClicks("LeftButtonUp")
    b:SetScript("OnClick", function(self)
        PlaySound("igMainMenuOptionCheckBoxOn")
        selectedId = self.node.id
        refresh()
    end)
    b:SetScript("OnDoubleClick", function(self)
        if requirements(self.node) then send("B\t" .. self.node.id) end
    end)
    b:SetScript("OnEnter", function(self)
        self.hover = true
        ES.Tween(self, 0.15, 0, function(p) self.flash:SetAlpha(0.12 * p) end)
        Tip:SetOwner(self, "ANCHOR_RIGHT")
        local info = branchInfo(self.node)
        Tip:SetText(self.node.name, ES.GOLD[1], ES.GOLD[2], ES.GOLD[3])
        Tip:AddLine(info.name .. "  ·  Rank " .. rankOf(self.node.id) .. "/" .. self.node.max, info.color[1], info.color[2], info.color[3])
        Tip:AddLine(self.node.desc, 1, 1, 1, true)
        if requirements(self.node) then Tip:AddLine("Double-click to learn", 0.55, 0.85, 0.5) end
        Tip:Show()
    end)
    b:SetScript("OnLeave", function(self)
        self.hover = nil
        self.flash:SetAlpha(0)
        Tip:Hide()
    end)
    return b
end

local function sealedSlot(canvas, x, y, text)
    local s = CreateFrame("Frame", nil, canvas)
    s:SetSize(NODE - 8, NODE - 8)
    s:SetPoint("CENTER", canvas, "TOPLEFT", x, y)
    s:SetFrameLevel(canvas:GetFrameLevel() + 2)
    ES.Solid(s, "BACKGROUND", { 0.07, 0.07, 0.09 }, 1):SetAllPoints()
    ES.Border(s, ES.GOLD_DIM, 0.25)
    local lock = s:CreateTexture(nil, "ARTWORK")
    lock:SetTexture(LOCK)
    lock:SetSize(18, 18)
    lock:SetPoint("CENTER")
    lock:SetAlpha(0.35)
    s:EnableMouse(true)
    s:SetScript("OnEnter", function(self)
        Tip:SetOwner(self, "ANCHOR_RIGHT")
        Tip:SetText("Sealed", ES.MUTED[1], ES.MUTED[2], ES.MUTED[3])
        Tip:AddLine(text, 1, 1, 1, true)
        Tip:Show()
    end)
    s:SetScript("OnLeave", function() Tip:Hide() end)
    return s
end

local function buildCanvas(tree)
    local canvas = CreateFrame("Frame", nil, frame)
    canvas:SetPoint("TOPLEFT", rail, "TOPRIGHT", GUTTER, 0)
    canvas:SetSize(CANVAS_W, CANVAS_H)
    canvas.tree = tree
    canvas.buttons, canvas.segments, canvas.flows, canvas.columns = {}, {}, {}, {}
    ES.Solid(canvas, "BACKGROUND", { 0.04, 0.045, 0.06 }, 1):SetAllPoints()
    local floor = gradient(canvas, "BACKGROUND", ES.GOLD, 0, 0.10)
    floor:SetPoint("TOPLEFT", 1, -1); floor:SetPoint("TOPRIGHT", -1, -1); floor:SetHeight(180)
    ES.Border(canvas, ES.GOLD_DIM, 0.6)

    -- drifting motes behind the tree
    canvas.motes = {}
    for i = 1, 18 do
        local m = canvas:CreateTexture(nil, "BORDER")
        m:SetTexture(STAR)
        m:SetBlendMode("ADD")
        m:SetVertexColor(unpack(ES.GOLD))
        local size = math.random(6, 14)
        m:SetSize(size, size)
        m.x, m.y, m.speed, m.phase = math.random(8, CANVAS_W - 8), -math.random(8, CANVAS_H - 8), math.random(6, 16), math.random() * 6.28
        canvas.motes[i] = m
    end

    local branches = BRANCHES[tree]
    local cols = #branches
    local colW = (CANVAS_W - LEFT) / cols
    local function cx(i) return math.floor(LEFT + colW * (i + 0.5)) end

    -- sort the tree's nodes into root, branch -> tier -> list
    -- The root gates both trees, so both draw it: one talent, learned from either tab.
    local root, grid = nil, {}
    for _, n in pairs(nodes) do
        if n.branch == ROOT then root = root or n
        elseif n.tree == tree then
            if n.branch < cols then
                grid[n.branch] = grid[n.branch] or {}
                grid[n.branch][n.tier] = grid[n.branch][n.tier] or {}
                table.insert(grid[n.branch][n.tier], n)
            end
        end
    end
    for _, tiers in pairs(grid) do for _, list in pairs(tiers) do table.sort(list, function(a, b) return a.id < b.id end) end end

    -- tier bands: as tall as the branch with the most nodes in that tier
    local bands, y = {}, -168
    for t = 1, 4 do
        local most = 1
        for b = 0, cols - 1 do most = math.max(most, grid[b] and grid[b][t] and #grid[b][t] or 0) end
        bands[t] = { top = y, first = y - 6 - NODE / 2, count = most }
        y = y - (most - 1) * STEP - NODE - 12
        bands[t].bottom = y
        local band = ES.Solid(canvas, "BACKGROUND", ES.GOLD, t % 2 == 1 and 0.025 or 0)
        band:SetPoint("TOPLEFT", 1, bands[t].top); band:SetPoint("TOPRIGHT", -1, bands[t].top)
        band:SetHeight(bands[t].top - bands[t].bottom)
        local numeral = ES.Text(canvas, t == 4 and 13 or 10, ES.GOLD_DIM)
        numeral:SetPoint("CENTER", canvas, "TOPLEFT", 13, (bands[t].top + bands[t].bottom) / 2)
        numeral:SetText(TIER_NAMES[t])
    end

    -- root
    local rootX, rootY = math.floor(LEFT + (CANVAS_W - LEFT) / 2), -42
    local busY = -96
    if root then
        local rb = nodeButton(canvas, root, rootX, rootY)
        rb:SetSize(NODE + 12, NODE + 12)
        rb.glow:SetSize((NODE + 12) * 1.9, (NODE + 12) * 1.9)
        canvas.buttons[#canvas.buttons + 1] = rb
        canvas.root = rb
    else
        local title = ES.Text(canvas, 15, ES.GOLD)
        title:SetPoint("CENTER", canvas, "TOPLEFT", rootX, rootY)
        title:SetText(TREE_TITLES[tree])
    end
    local rootLit = function() return root == nil or rankOf(root.id) > 0 end
    canvas.segments[#canvas.segments + 1] = { tex = line(canvas, rootX, rootY - (NODE + 12) / 2, rootX, busY), lit = rootLit }
    canvas.segments[#canvas.segments + 1] = { tex = line(canvas, cx(0), busY, cx(cols - 1), busY), lit = rootLit }

    for b = 0, cols - 1 do
        local info, x = branches[b + 1], cx(b)
        local column = { branch = b, x = x }
        canvas.columns[#canvas.columns + 1] = column
        -- hover wash for the whole column (from the branch legend)
        column.wash = ES.Solid(canvas, "BACKGROUND", info.color, 0)
        column.wash:SetPoint("TOP", canvas, "TOPLEFT", x, busY)
        column.wash:SetSize(colW - 4, busY - bands[4].bottom)
        -- heading
        local headY = -128
        canvas.segments[#canvas.segments + 1] = { tex = line(canvas, x, busY, x, headY + 15), lit = rootLit }
        local head = CreateFrame("Frame", nil, canvas)
        head:SetSize(30, 30)
        head:SetPoint("CENTER", canvas, "TOPLEFT", x, headY)
        head:SetFrameLevel(canvas:GetFrameLevel() + 3)
        ES.Solid(head, "BACKGROUND", info.color, 0.25):SetAllPoints()
        local hi = head:CreateTexture(nil, "ARTWORK")
        hi:SetPoint("TOPLEFT", 2, -2); hi:SetPoint("BOTTOMRIGHT", -2, 2)
        hi:SetTexCoord(0.08, 0.92, 0.08, 0.92)
        hi:SetTexture(ICONS .. info.icon)
        column.headLines = ES.Border(head, info.color, 0.9)
        column.headIcon = hi
        local name = ES.Text(canvas, 9, info.color)
        name:SetPoint("TOP", head, "BOTTOM", 0, -3)
        name:SetWidth(colW)
        name:SetText(info.name)

        -- nodes, top to bottom; the trunk runs behind them
        local lastY, lastNode = headY - 15 - 12, nil
        for t = 1, 4 do
            local list = grid[b] and grid[b][t] or {}
            if #list == 0 then
                local sy = bands[t].first
                local note = t <= 2 and "More talents arrive for this branch in a later update."
                    or (t == 4 and "This branch's capstone arrives in a later update."
                    or "This branch's tier III talents arrive in a later update.")
                sealedSlot(canvas, x, sy, note)
                local seg = line(canvas, x, lastY, x, sy + (NODE - 8) / 2)
                seg:SetAlpha(0.12)
                lastY = sy - (NODE - 8) / 2
            else
                for k, n in ipairs(list) do
                    local ny = bands[t].first - (k - 1) * STEP
                    local nb = nodeButton(canvas, n, x, ny)
                    canvas.buttons[#canvas.buttons + 1] = nb
                    local lower = n
                    canvas.segments[#canvas.segments + 1] = {
                        tex = line(canvas, x, lastY, x, ny + NODE / 2),
                        lit = function() return rankOf(lower.id) > 0 end,
                        color = info.color,
                    }
                    lastY, lastNode = ny - NODE / 2, n
                    column.deepest = column.deepest or {}
                    column.deepest[#column.deepest + 1] = { node = n, y = ny }
                end
            end
        end
        column.top = headY - 15

        -- a bright pulse that runs down each lit trunk
        local flow = canvas:CreateTexture(nil, "ARTWORK")
        flow:SetTexture(STAR)
        flow:SetBlendMode("ADD")
        flow:SetSize(16, 16)
        flow:SetVertexColor(unpack(info.color))
        flow:Hide()
        column.flow, column.phase = flow, b * 0.37
    end

    -- empty-tree note (the PvP tree until its nodes ship)
    local any = root ~= nil
    for _ in pairs(grid) do any = true end
    if not any then
        local note = CreateFrame("Frame", nil, canvas)
        note:SetSize(420, 74)
        note:SetPoint("CENTER", 0, -40)
        note:SetFrameLevel(canvas:GetFrameLevel() + 6)
        ES.Solid(note, "BACKGROUND", ES.INK, 0.95):SetAllPoints()
        ES.Border(note, ES.GOLD_DIM)
        local t1 = ES.Text(note, 14, ES.GOLD)
        t1:SetPoint("TOP", 0, -14)
        t1:SetText("The " .. TREE_TITLES[tree] .. " opens in a later update")
        local t2 = ES.Text(note, 10, ES.MUTED)
        t2:SetPoint("TOP", t1, "BOTTOM", 0, -8)
        t2:SetWidth(390)
        t2:SetText(TREE_NOTES[tree])
    end

    canvas:Hide()
    return canvas
end

local function paintCanvas(canvas)
    for _, b in ipairs(canvas.buttons) do
        local n, rank = b.node, rankOf(b.node.id)
        local can = requirements(n)
        local info = branchInfo(n)
        local maxed, learned = rank >= n.max, rank > 0
        b.icon:SetDesaturated(not learned and not can)
        b.icon:SetAlpha((learned or can) and 1 or 0.45)
        ES.Tint(b.lines, (maxed or learned) and ES.GOLD or (can and info.color or ES.GOLD_DIM), (learned or can) and 1 or 0.5)
        b.badge.text:SetText(rank .. "/" .. n.max)
        b.badge.text:SetTextColor(unpack(maxed and ES.GOOD or (learned and ES.GOLD or ES.MUTED)))
        ES.Tint(b.badge.lines, maxed and ES.GOOD or (learned and ES.GOLD or ES.GOLD_DIM), 1)
        b.pulse = can
        b.glow:SetVertexColor(unpack(maxed and ES.GOLD or info.color))
        b.glowBase = maxed and 0.35 or (learned and 0.2 or 0)
        b.selected = n.id == selectedId
    end
    for _, seg in ipairs(canvas.segments) do
        local on = seg.lit()
        local c = on and (seg.color or ES.GOLD) or ES.GOLD_DIM
        seg.tex:SetVertexColor(c[1], c[2], c[3])
        seg.tex:SetAlpha(on and 0.9 or 0.3)
    end
    for _, col in ipairs(canvas.columns) do
        col.wash:SetAlpha(hoverBranch == col.branch and 0.06 or 0)
        local deepY
        for _, d in ipairs(col.deepest or {}) do if rankOf(d.node.id) > 0 then deepY = d.y end end
        col.flowTo = deepY
        shown(col.flow, deepY ~= nil and not ES.reduceMotion)
    end
end

-- -----------------------------------------------------------------------------------------------------------------
-- right panel: the selected talent
-- -----------------------------------------------------------------------------------------------------------------
local function buildDetail()
    detail = CreateFrame("Frame", nil, frame)
    detail:SetPoint("TOPRIGHT", -MARGIN, -HEADER)
    detail:SetPoint("BOTTOMRIGHT", -MARGIN, MARGIN)
    detail:SetWidth(DETAIL_W)
    ES.Solid(detail, "BACKGROUND", { 0.05, 0.05, 0.07 }, 1):SetAllPoints()
    local glow = gradient(detail, "BORDER", ES.GOLD, 0, 0.18)
    glow:SetPoint("TOPLEFT", 1, -1); glow:SetPoint("TOPRIGHT", -1, -1); glow:SetHeight(200)
    ES.Border(detail, ES.GOLD, 0.8)

    local holder = CreateFrame("Frame", nil, detail)
    holder:SetSize(76, 76)
    holder:SetPoint("TOP", 0, -30)
    detail.halo = holder:CreateTexture(nil, "BACKGROUND")
    detail.halo:SetTexture(GLOW)
    detail.halo:SetBlendMode("ADD")
    detail.halo:SetPoint("CENTER")
    detail.halo:SetSize(160, 160)
    ES.Solid(holder, "BORDER", ES.INK, 1):SetAllPoints()
    detail.icon = holder:CreateTexture(nil, "ARTWORK")
    detail.icon:SetPoint("TOPLEFT", 2, -2); detail.icon:SetPoint("BOTTOMRIGHT", -2, 2)
    detail.icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    detail.iconLines = ES.Border(holder, ES.GOLD)
    detail.holder = holder

    detail.branch = ES.Text(detail, 10, ES.GOLD_DIM)
    detail.branch:SetPoint("TOP", holder, "BOTTOM", 0, -18)
    detail.name = ES.Text(detail, 18, ES.GOLD)
    detail.name:SetPoint("TOP", detail.branch, "BOTTOM", 0, -6)
    detail.name:SetWidth(DETAIL_W - 28)

    detail.pips = {}
    for i = 1, 5 do
        local pip = CreateFrame("Frame", nil, detail)
        pip:SetSize(18, 6)
        pip.fill = ES.Solid(pip, "ARTWORK", ES.GOLD, 1)
        pip.fill:SetAllPoints()
        pip.lines = ES.Border(pip, ES.GOLD_DIM)
        detail.pips[i] = pip
    end
    detail.rank = ES.Text(detail, 11, ES.MUTED)
    detail.rank:SetPoint("TOP", detail.name, "BOTTOM", 0, -24)

    local rule = ES.Solid(detail, "ARTWORK", ES.GOLD_DIM, 0.6)
    rule:SetPoint("TOPLEFT", 18, -232); rule:SetPoint("TOPRIGHT", -18, -232); rule:SetHeight(1)
    detail.desc = ES.Text(detail, 12, ES.TEXT)
    detail.desc:SetPoint("TOPLEFT", 18, -246)
    detail.desc:SetWidth(DETAIL_W - 36)
    detail.desc:SetJustifyH("LEFT")
    detail.desc:SetSpacing(3)

    local reqHead = ES.Text(detail, 10, ES.GOLD_DIM)
    reqHead:SetPoint("TOPLEFT", detail.desc, "BOTTOMLEFT", 0, -20)
    reqHead:SetText("REQUIREMENTS")
    detail.reqHead = reqHead
    detail.reqs = {}
    for i = 1, 4 do
        local r = ES.Text(detail, 11, ES.TEXT)
        r:SetPoint("TOPLEFT", reqHead, "BOTTOMLEFT", 0, -8 - (i - 1) * 18)
        r:SetWidth(DETAIL_W - 36)
        r:SetJustifyH("LEFT")
        detail.reqs[i] = r
    end

    detail.learn = flatButton(detail, DETAIL_W - 36, 34, "Learn", true)
    detail.learn:SetPoint("BOTTOM", 0, 18)
    detail.learn:SetScript("OnClick", function() if selectedId then send("B\t" .. selectedId) end end)
    detail.hint = ES.Text(detail, 9, ES.MUTED)
    detail.hint:SetPoint("BOTTOM", detail.learn, "TOP", 0, 8)
    detail.hint:SetText("Learned talents apply to every character on your account.")

    detail.empty = ES.Text(detail, 12, ES.MUTED)
    detail.empty:SetPoint("CENTER", 0, 40)
    detail.empty:SetWidth(DETAIL_W - 50)
    detail.empty:SetText("Select a talent to see what it does.\n\nDouble-click a glowing talent to learn it.")
end

local function paintDetail()
    local n = selectedId and nodes[selectedId]
    if n and n.tree ~= tab then n = nil end
    local parts = { detail.holder, detail.branch, detail.name, detail.rank, detail.desc, detail.reqHead, detail.learn }
    for _, p in ipairs(parts) do shown(p, n ~= nil) end
    shown(detail.empty, n == nil)
    if not n then
        for _, pip in ipairs(detail.pips) do pip:Hide() end
        for _, r in ipairs(detail.reqs) do r:Hide() end
        return
    end
    local info, rank = branchInfo(n), rankOf(n.id)
    detail.icon:SetTexture(ICONS .. (n.icon ~= "" and n.icon or "INV_Misc_QuestionMark"))
    detail.halo:SetVertexColor(unpack(info.color))
    ES.Tint(detail.iconLines, info.color, 1)
    local tierText = n.tier == 4 and "CAPSTONE" or ("TIER " .. (TIER_NAMES[n.tier] or n.tier))
    detail.branch:SetText(info.name:upper() .. (n.branch ~= ROOT and ("  ·  " .. tierText) or ""))
    detail.branch:SetTextColor(unpack(info.color))
    detail.name:SetText(n.name)
    local total = math.min(n.max, #detail.pips)
    for i, pip in ipairs(detail.pips) do
        if i <= total then
            pip:ClearAllPoints()
            pip:SetPoint("TOP", detail.name, "BOTTOM", (i - (total + 1) / 2) * 22, -10)
            pip.fill:SetAlpha(i <= rank and 1 or 0)
            ES.Tint(pip.lines, i <= rank and ES.GOLD or ES.GOLD_DIM, 1)
            pip:Show()
        else
            pip:Hide()
        end
    end
    detail.rank:SetText(rank >= n.max and "|cff8cd97fFully learned|r" or ("Rank %d of %d"):format(rank, n.max))
    detail.desc:SetText(n.desc)
    local can, lines = requirements(n)
    for i, r in ipairs(detail.reqs) do
        local l = lines[i]
        if l then
            r:SetText((l[1] and "|cff8cd97f•|r  " or "|cffe06c5c•|r  ") .. l[2])
            r:SetTextColor(unpack(l[1] and ES.TEXT or ES.MUTED))
            r:Show()
        else
            r:Hide()
        end
    end
    shown(detail.reqHead, #lines > 0)
    if rank >= n.max then detail.learn:SetLabel("Fully Learned")
    else detail.learn:SetLabel(rank > 0 and ("Learn Rank %d  ·  %d pt"):format(rank + 1, n.cost) or ("Learn  ·  %d pt"):format(n.cost)) end
    detail.learn:SetActive(can)
end

-- -----------------------------------------------------------------------------------------------------------------
-- celebrations: the learn burst, the rank-up banner and the toast when the window is closed
-- -----------------------------------------------------------------------------------------------------------------
local function buttonFor(id)   -- the open tab's button first: the root is drawn on both
    local open = canvases[tab]
    if open then for _, b in ipairs(open.buttons) do if b.node.id == id then return b, open end end end
    for _, canvas in pairs(canvases) do
        for _, b in ipairs(canvas.buttons) do if b.node.id == id then return b, canvas end end
    end
end

local function celebrateLearn(id)
    local b, canvas = buttonFor(id)
    if not b or not frame:IsShown() then return end
    burst(canvas, b, 120, branchInfo(b.node).color)
    ES.Tween(b.flash, 0.5, 0, function(p) b.flash:SetAlpha(0.8 * (1 - p)) end)
    if selectedId == id then
        burst(detail, detail.holder, 200)
    end
end

local floaters, nextFloater = {}, 0
local function floatXp(amount)
    if not frame or not frame:IsShown() or ES.reduceMotion then return end
    -- four reusable labels: a kill streak recycles them instead of making a font string per kill
    nextFloater = nextFloater % 4 + 1
    local fs = floaters[nextFloater]
    if not fs then fs = ES.Text(rail, 12, ES.GOOD); floaters[nextFloater] = fs end
    fs:Show()
    fs:SetText("+" .. commas(amount) .. " XP")
    fs:SetPoint("BOTTOM", rail.bar, "TOP", 0, 2)
    fs:ClearAllPoints()
    ES.Tween(fs, 1.4, 0, function(p)
        fs:SetPoint("BOTTOM", rail.bar, "TOP", 0, 2 + 26 * p)
        fs:SetAlpha(1 - p * p)
        if p >= 1 then fs:Hide() end
    end)
end

local function buildBanner()
    banner = CreateFrame("Frame", nil, frame)
    banner:SetPoint("LEFT", frame, "LEFT", 1, 40)
    banner:SetPoint("RIGHT", frame, "RIGHT", -1, 40)
    banner:SetHeight(110)
    banner:SetFrameLevel(frame:GetFrameLevel() + 40)
    local fade = gradient(banner, "BACKGROUND", ES.INK, 0.95, 0)
    fade:SetPoint("TOPLEFT"); fade:SetPoint("BOTTOMRIGHT", banner, "RIGHT", 0, 0)
    local fade2 = gradient(banner, "BACKGROUND", ES.INK, 0, 0.95)
    fade2:SetPoint("TOPLEFT", banner, "LEFT", 0, 0); fade2:SetPoint("BOTTOMRIGHT")
    local band = gradient(banner, "BORDER", ES.GOLD, 0.0, 0.3)
    band:SetPoint("TOPLEFT", 0, -40); band:SetPoint("TOPRIGHT", 0, -40); band:SetHeight(30)
    banner.kicker = ES.Text(banner, 11, ES.GOLD_DIM)
    banner.kicker:SetPoint("TOP", 0, -14)
    banner.kicker:SetText("YOUR LEGACY GROWS")
    banner.title = ES.Text(banner, 30, ES.GOLD)
    banner.title:SetPoint("CENTER", 0, -2)
    banner.sub = ES.Text(banner, 11, ES.TEXT)
    banner.sub:SetPoint("BOTTOM", 0, 14)
    banner:Hide()
end

local function buildToast()
    toast = CreateFrame("Frame", "EsteriaLegacyToast", PARENT)
    toast:SetSize(340, 64)
    toast:SetPoint("TOP", 0, -150)
    toast:SetFrameStrata("HIGH")
    ES.Solid(toast, "BACKGROUND", ES.INK, 0.95):SetAllPoints()
    gradient(toast, "BORDER", ES.GOLD, 0, 0.22):SetAllPoints()
    ES.Border(toast, ES.GOLD)
    local icon = toast:CreateTexture(nil, "ARTWORK")
    icon:SetSize(40, 40)
    icon:SetPoint("LEFT", 12, 0)
    icon:SetTexture(ICONS .. "Spell_Holy_SurgeOfLight")
    icon:SetTexCoord(0.08, 0.92, 0.08, 0.92)
    toast.title = ES.Text(toast, 15, ES.GOLD)
    toast.title:SetPoint("TOPLEFT", icon, "TOPRIGHT", 12, -2)
    toast.sub = ES.Text(toast, 10, ES.MUTED)
    toast.sub:SetPoint("TOPLEFT", toast.title, "BOTTOMLEFT", 0, -5)
    toast:EnableMouse(true)
    toast:SetScript("OnMouseUp", function(self) self:Hide(); EsteriaLegacy_Toggle() end)
    toast:Hide()
end

local function announce(kicker, title, sub, toastTitle, toastSub)
    if frame and frame:IsShown() then
        banner.kicker:SetText(kicker)
        banner.title:SetText(title)
        banner.sub:SetText(sub)
        banner:Show()
        burst(rail, rail.emblem, 260)
        ES.Tween("legacy-banner", 3.2, 0, function(p)
            local a = p < 0.12 and p / 0.12 or (p > 0.8 and (1 - p) / 0.2 or 1)
            banner:SetAlpha(a)
            banner.title:SetFont(ES.FONT, 22 + 10 * math.min(1, p / 0.12))
            if p >= 1 then banner:Hide() end
        end)
    else
        if not toast then buildToast() end
        toast.title:SetText(toastTitle)
        toast.sub:SetText(toastSub)
        toast:Show()
        ES.Tween("legacy-toast", 5, 0, function(p)
            toast:SetAlpha(p < 0.08 and p / 0.08 or (p > 0.85 and (1 - p) / 0.15 or 1))
            if p >= 1 then toast:Hide() end
        end)
    end
end

local function celebrateRank(rank)
    if PlaySoundFile then PlaySoundFile("Sound\\Interface\\LevelUp.wav") end
    announce("YOUR LEGACY GROWS", "LEGACY RANK " .. rank, "+1 Legacy Point for every character on your account",
        "Legacy Rank " .. rank, "A new Legacy Point is ready.  /legacy")
end

local function celebrateAffinity(slot, tier)
    PlaySound("igQuestListComplete")
    local name, what = AFFINITY_NAMES[slot] or "Branch", tier == 1 and "Tier III talents" or "the capstone"
    announce(name:upper() .. " AFFINITY", tier == 1 and "TIER III OPENS" or "CAPSTONE OPENS",
        "Your " .. name .. " activity opened " .. what .. " for every character on your account",
        name .. " Affinity", (tier == 1 and "Tier III talents are open." or "The capstone is open.") .. "  /legacy")
end

-- A small "+N" that rises off a branch row when its Affinity grows.
local function floatAffinity(slot, amount)
    if not frame or not frame:IsShown() or ES.reduceMotion or not rail then return end
    local index
    if tab == 1 and slot == PVP_AFFINITY then index = 1        -- PvP Affinity feeds every PvP branch; show it once
    elseif tab == 0 and slot < PVP_AFFINITY then index = slot + 1 end
    local row = index and rail.rows[index]
    if not row or not row:IsShown() then return end
    local fs = row.floater or ES.Text(row, 10, ES.GOLD)
    row.floater = fs
    fs:SetText("+" .. amount)
    fs:Show()
    ES.Tween(fs, 1.0, 0, function(p)
        fs:ClearAllPoints()
        fs:SetPoint("RIGHT", row.value, "LEFT", -6, 10 * p)
        fs:SetAlpha(1 - p)
        if p >= 1 then fs:Hide() end
    end)
end

-- -----------------------------------------------------------------------------------------------------------------
-- window
-- -----------------------------------------------------------------------------------------------------------------
local function rebuildCanvases()
    for _, c in pairs(canvases) do c:Hide() end
    canvases = { [0] = buildCanvas(0), [1] = buildCanvas(1) }
end

local function selectTab(t)
    tab = t
    if selectedId and nodes[selectedId] and nodes[selectedId].tree ~= tab then selectedId = nil end
    for i, b in pairs(tabs) do
        local on = i == t
        b.label:SetTextColor(unpack(on and ES.GOLD or ES.MUTED))
        b.underline:SetAlpha(on and 1 or 0)
    end
    for i, c in pairs(canvases) do shown(c, i == t) end
    if canvases[t] then ES.Tween("legacy-canvas", 0.3, 0, function(p) canvases[t]:SetAlpha(p) end) end
    refresh()
end

local function buildTabs()
    local x = -60
    for t = 1, 0, -1 do
        local b = CreateFrame("Button", nil, frame)
        b:SetSize(120, 30)
        b:SetPoint("TOPRIGHT", x, -18)
        b.label = ES.Text(b, 13, ES.MUTED)
        b.label:SetPoint("CENTER", 0, 0)
        b.label:SetText(TREE_TITLES[t])
        b.underline = ES.Solid(b, "ARTWORK", ES.GOLD, 0)
        b.underline:SetPoint("BOTTOMLEFT", 12, 0); b.underline:SetPoint("BOTTOMRIGHT", -12, 0); b.underline:SetHeight(2)
        b:SetScript("OnClick", function() PlaySound("igCharacterInfoTab"); selectTab(t) end)
        b:SetScript("OnEnter", function(self) if tab ~= t then self.label:SetTextColor(unpack(ES.TEXT)) end end)
        b:SetScript("OnLeave", function(self) if tab ~= t then self.label:SetTextColor(unpack(ES.MUTED)) end end)
        tabs[t] = b
        x = x - 124
    end
end

-- One driver for everything that breathes while the window is open: glows, motes, trunk pulses, the rank halo.
local function animate(_, elapsed)
    if detail and detail.hintReset and GetTime() > detail.hintReset then
        detail.hintReset = nil
        detail.hint:SetText("Learned talents apply to every character on your account.")
    end
    if ES.reduceMotion then return end
    local t = GetTime()
    local breathe = 0.5 + 0.5 * math.sin(t * 2.6)
    rail.halo:SetAlpha(0.18 + 0.12 * math.sin(t * 1.3))
    rail.spark:SetAlpha(0.5 + 0.5 * breathe)
    local canvas = canvases[tab]
    if not canvas or not canvas:IsShown() then return end
    for _, b in ipairs(canvas.buttons) do
        local a = b.glowBase or 0
        if b.pulse then a = math.max(a, 0.35 + 0.45 * breathe) end
        if b.selected then a = math.max(a, 0.9) end
        if b.hover then a = math.max(a, 0.7) end
        b.glow:SetAlpha(a)
    end
    for _, m in ipairs(canvas.motes) do
        m.y = m.y + m.speed * elapsed
        if m.y > -6 then m.y, m.x = -CANVAS_H + 6, math.random(8, CANVAS_W - 8) end
        m:SetPoint("CENTER", canvas, "TOPLEFT", m.x + 6 * math.sin(t * 0.7 + m.phase), m.y)
        m:SetAlpha(0.10 + 0.14 * (0.5 + 0.5 * math.sin(t * 1.7 + m.phase)))
    end
    for _, col in ipairs(canvas.columns) do
        if col.flowTo then
            local span = col.top - col.flowTo
            local p = ((t * 0.55 + col.phase) % 1.4) / 1.4
            col.flow:SetPoint("CENTER", canvas, "TOPLEFT", col.x, col.top - span * p)
            col.flow:SetAlpha(math.sin(p * math.pi) * 0.9)
        end
    end
end

local function build()
    frame = CreateFrame("Frame", "EsteriaLegacyFrame", PARENT)
    frame:SetSize(W, H)
    frame:SetPoint("CENTER")
    frame:SetFrameStrata(GLUE and "DIALOG" or "HIGH")
    frame:SetToplevel(true)
    frame:EnableMouse(true)
    frame:SetMovable(true)
    frame:SetClampedToScreen(true)
    frame:RegisterForDrag("LeftButton")
    frame:SetScript("OnDragStart", frame.StartMoving)
    frame:SetScript("OnDragStop", frame.StopMovingOrSizing)
    frame:Hide()
    if UISpecialFrames then tinsert(UISpecialFrames, "EsteriaLegacyFrame") end
    ES.Solid(frame, "BACKGROUND", ES.INK, 0.97):SetAllPoints()
    local header = gradient(frame, "BORDER", ES.GOLD, 0, 0.22)
    header:SetPoint("TOPLEFT", 1, -1); header:SetPoint("TOPRIGHT", -1, -1); header:SetHeight(56)
    ES.Border(frame, ES.GOLD)
    -- a slow shimmer that sweeps across the header now and then
    local shimmer = gradient(frame, "ARTWORK", { 1, 0.9, 0.6 }, 0, 0.10, false)
    shimmer:SetSize(160, 54)
    shimmer:SetPoint("TOPLEFT", 1, -1)
    frame.shimmer = shimmer

    local title = ES.Text(frame, 22, ES.GOLD)
    title:SetPoint("TOPLEFT", 20, -12)
    title:SetText("Legacy")
    local subtitle = ES.Text(frame, 11, ES.MUTED)
    subtitle:SetPoint("TOPLEFT", title, "BOTTOMLEFT", 1, -4)
    subtitle:SetText("Many lives. One destiny.  Every character on your account earns Legacy and shares these talents.")
    -- which combat set is on where the character stands (the server re-checks every second); none at character select
    if not GLUE then
        local CONTEXTS = {
            [0] = { "Combat: PvE talents", ES.GOOD, "Your Legacy combat talents work against creatures here." },
            [1] = { "Combat: PvP Tree", { 0.92, 0.38, 0.32 }, "Wilderness or PvP-flagged: your PvP Tree works against " ..
                "players, and your PvE combat talents are off." },
            [2] = { "Combat talents off", ES.MUTED, "Battlegrounds, arenas and duels use neither your PvE combat " ..
                "talents nor your PvP Tree." },
        }
        local pill = CreateFrame("Frame", nil, frame)
        pill:SetSize(176, 22)
        pill:SetPoint("TOPRIGHT", -316, -22)
        pill:EnableMouse(true)
        pill.bg = ES.Solid(pill, "BACKGROUND", ES.INK, 0.85)
        pill.bg:SetAllPoints()
        pill.lines = ES.Border(pill, ES.GOLD_DIM)
        pill.dot = ES.Solid(pill, "ARTWORK", ES.GOOD, 1)
        pill.dot:SetSize(7, 7)
        pill.dot:SetPoint("LEFT", 9, 0)
        pill.glow = ES.Solid(pill, "BORDER", ES.GOOD, 0)
        pill.glow:SetAllPoints()
        pill.text = ES.Text(pill, 11, ES.TEXT)
        pill.text:SetPoint("LEFT", pill.dot, "RIGHT", 7, 0)
        function pill:Paint(changed)
            local c = CONTEXTS[state.context or 0] or CONTEXTS[0]
            self.text:SetText(c[1])
            self.dot:SetVertexColor(unpack(c[2]))
            self.glow:SetVertexColor(unpack(c[2]))
            if state.context ~= nil then self:Show() else self:Hide() end
            if changed then   -- a short flash when the set switches
                ES.Tween("legacy-context", 0.9, 0, function(p) self.glow:SetAlpha(0.35 * (1 - p)) end)
            end
        end
        pill:SetScript("OnEnter", function(self)
            local c = CONTEXTS[state.context or 0] or CONTEXTS[0]
            Tip:SetOwner(self, "ANCHOR_BOTTOM")
            Tip:SetText(c[1], c[2][1], c[2][2], c[2][3])
            Tip:AddLine(c[3], 0.85, 0.85, 0.85, true)
            Tip:Show()
        end)
        pill:SetScript("OnLeave", function() Tip:Hide() end)
        pill:Paint(false)
        frame.context = pill
    end

    local close
    if GLUE then
        close = flatButton(frame, 26, 26, "X")
        close:SetPoint("TOPRIGHT", -10, -10)
        close:SetScript("OnClick", function() frame:Hide() end)
    else
        close = CreateFrame("Button", nil, frame, "UIPanelCloseButton")
        close:SetPoint("TOPRIGHT", 2, 2)
    end

    buildRail()
    buildDetail()
    buildTabs()
    buildBanner()
    rebuildCanvases()

    frame:SetScript("OnShow", function(self)
        PlaySound("igCharacterInfoOpen")
        if not next(nodes) then send("HI") end
        selectTab(tab)
        ES.Tween("legacy-open", 0.25, 0, function(p) self:SetAlpha(p) end)
    end)
    frame:SetScript("OnHide", function() PlaySound("igCharacterInfoClose") end)
    local sweep = 0
    frame:SetScript("OnUpdate", function(self, elapsed)
        animate(self, elapsed)
        sweep = sweep + elapsed
        local p = (sweep % 7) / 1.6   -- 1.6 s sweep, then rest until the 7 s cycle ends
        shown(self.shimmer, p < 1 and not ES.reduceMotion)
        if p < 1 then self.shimmer:SetPoint("TOPLEFT", 1 + (W - 160) * p, -1) end
    end)
end

refresh = function()
    if not frame or not frame:IsShown() then return end
    paintRail()
    if canvases[tab] then paintCanvas(canvases[tab]) end
    paintDetail()
end

if StaticPopupDialogs then StaticPopupDialogs["ESTERIA_LEGACY_RESPEC"] = {
    text = "Reset your %s?\n\nEvery point in it is refunded for all your characters.\nCost: %s",
    button1 = ACCEPT, button2 = CANCEL,
    OnAccept = function() send("P\t" .. tab) end,
    timeout = 0, whileDead = 1, hideOnEscape = 1,
} end

-- -----------------------------------------------------------------------------------------------------------------
-- realm traffic and slash commands
-- -----------------------------------------------------------------------------------------------------------------
handle = function(message)
    local f = { strsplit("\t", message) }
    local kind = f[1]
    if kind == "N" then
        incomingText[#incomingText + 1] = message
        incoming[tonumber(f[2])] = {
            id = tonumber(f[2]), tree = tonumber(f[3]), branch = tonumber(f[4]), tier = tonumber(f[5]),
            max = tonumber(f[6]), cost = tonumber(f[7]), req = tonumber(f[8]), aff = tonumber(f[9]),
            icon = f[10] or "", name = f[11] or "?", desc = f[12] or "",
        }
        return
    elseif kind == "NE" then
        -- Frames can't be freed: rebuild the tree only when the definitions really changed (at character select every
        -- list refresh resends them).
        local text = table.concat(incomingText, "\n")
        nodes, incoming, incomingText = incoming, {}, {}
        if text ~= nodesText then
            nodesText = text
            if frame then rebuildCanvases(); selectTab(tab) end
        end
        return
    elseif kind == "T" then
        pendingTalents = pendingTalents or {}
        for id, rank in string.gmatch(f[2] or "", "(%d+):(%d+)") do pendingTalents[tonumber(id)] = tonumber(rank) end
        return
    elseif kind == "TE" then
        talents, pendingTalents = pendingTalents or {}, nil
    elseif kind == "S" then
        state.xp, state.rank, state.rankXp, state.nextXp = tonumber(f[2]) or 0, tonumber(f[3]) or 0, tonumber(f[4]) or 0, tonumber(f[5]) or 1
        state.spent, state.daily, state.cap = tonumber(f[6]) or 0, tonumber(f[7]) or 0, tonumber(f[8]) or 0
        state.respec[0], state.respec[1] = tonumber(f[9]) or 0, tonumber(f[10]) or 0
    elseif kind == "F" then
        local slot = 0
        for v in string.gmatch(f[2] or "", "[^,]+") do state.affinity[slot] = tonumber(v) or 0; slot = slot + 1 end
        state.affinityTier[1], state.affinityTier[2] = tonumber(f[3]) or 250, tonumber(f[4]) or 1000
    elseif kind == "C" then
        floatAffinity(tonumber(f[2]) or 0, tonumber(f[3]) or 0)
        return
    elseif kind == "BF" then   -- the one-time launch grant, after its X / R lines
        if PlaySoundFile then PlaySoundFile("Sound\\Interface\\LevelUp.wav") end
        announce("YOUR LEGACY REMEMBERS", "+" .. commas(tonumber(f[2]) or 0) .. " LEGACY XP",
            "For everything your characters have already done.  Legacy Rank " .. state.rank,
            "Your Legacy remembers", "+" .. commas(tonumber(f[2]) or 0) .. " Legacy XP.  /legacy")
        return
    elseif kind == "CX" then
        state.context = tonumber(f[2])
        if frame and frame.context then frame.context:Paint(true) end
        return
    elseif kind == "AU" then
        celebrateAffinity(tonumber(f[2]) or 0, tonumber(f[3]) or 1)
    elseif kind == "X" then
        floatXp(tonumber(f[2]) or 0)
        return
    elseif kind == "R" then
        celebrateRank(tonumber(f[2]) or 0)
    elseif kind == "B" then
        local id = tonumber(f[2])
        talents[id] = tonumber(f[3])
        PlaySound("igQuestListComplete")
        refresh()
        celebrateLearn(id)
        return
    elseif kind == "P" then
        PlaySound("igAbilityIconDrop")
    elseif kind == "E" then
        errorMessage(ERRORS[tonumber(f[2])] or "That didn't work.")
    end
    refresh()
end

local events = CreateFrame("Frame")
if GLUE then
    -- every character list (the first one, and the refresh after LegacyGlueLearn) carries the account's Legacy
    events:RegisterEvent("CHARACTER_LIST_UPDATE")
    events:SetScript("OnEvent", function() glueRefresh() end)
else
    events:RegisterEvent("PLAYER_LOGIN")
    events:RegisterEvent("CHAT_MSG_ADDON")
    events:SetScript("OnEvent", function(_, event, prefix, message, _, sender)
        if event == "PLAYER_LOGIN" then send("HI"); return end
        if prefix == IN and sender == UnitName("player") then handle(message) end
    end)
end

function EsteriaLegacy_Toggle()
    if not frame then build() end
    shown(frame, not frame:IsShown())
end

function EsteriaLegacy_MicroClick() EsteriaLegacy_Toggle() end   -- DragonUI's strip (Addons/EsteriaShell)

if SlashCmdList then
    SLASH_ESTERIALEGACY1, SLASH_ESTERIALEGACY2 = "/legacy", "/legacytree"
    SlashCmdList.ESTERIALEGACY = EsteriaLegacy_Toggle
end

-- Character select: a Legacy button over Back and Options (the select skin re-anchors them every tick; this follows).
if GLUE then
    local function glueButton()
        local options = OptionsButton2
        if not options or CharacterSelectLegacyButton then return end
        local b = CreateFrame("Button", "CharacterSelectLegacyButton", options:GetParent(), "GlueButtonTemplateBlue")
        b:SetHeight(options:GetHeight())
        local back = CharacterSelectBackButton
        if back then   -- a full-width row inside the left panel, over Back and Options (they follow ECS's re-layout)
            b:SetPoint("BOTTOMLEFT", back, "TOPLEFT", 0, -8)
            b:SetPoint("BOTTOMRIGHT", options, "TOPRIGHT", 0, -8)
        else
            b:SetWidth(options:GetWidth())
            b:SetPoint("BOTTOMLEFT", options, "BOTTOMRIGHT", -14, 0)
        end
        b:SetText("Legacy")
        b:SetScript("OnClick", function() PlaySound("gsTitleOptionOK"); EsteriaLegacy_Toggle() end)
    end
    glueButton()
    if not CharacterSelectLegacyButton then
        local waiter = CreateFrame("Frame")
        waiter:SetScript("OnUpdate", function(self)
            glueButton()
            if CharacterSelectLegacyButton then self:SetScript("OnUpdate", nil) end
        end)
    end
end
end)(); end
