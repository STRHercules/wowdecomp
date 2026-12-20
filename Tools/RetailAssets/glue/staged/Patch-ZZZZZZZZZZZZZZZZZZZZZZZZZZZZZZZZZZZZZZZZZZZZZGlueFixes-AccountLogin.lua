-- ==============================================================================================
-- Autora: Noa - SISTEMA DE AUTOLOGIN CON BOTONES DE REDES SOCIALES CON ANIMACIÓN BLP Y ESCENA 3D
-- ==============================================================================================
local Config = {
    FADE_IN_TIME = 2,
    DEFAULT_TOOLTIP_COLOR = {0.8, 0.8, 0.8, 0.09, 0.09, 0.09},
    MAX_PIN_LENGTH = 10,
    AUTO_LOGIN_DELAY = 3.0,
    BACKGROUND_TEXTURE = "Interface/Loginscreen/Background.blp",
    LOGIN_AMBIENCE = false,

    ENABLE_BLP_ANIMATION = false,
    FRAME_COUNT = 3,
    ANIMATION_DURATION = 16.0,
    FPS_LIMIT = 30,
    ANIMATION_PATH = "Interface\\Loginscreen\\Scene\\",

    MODEL_UPDATE_INTERVAL = 0.1,
    MODEL_UPDATE_COUNT_REQUIRED = 2,
    SCROLL_THRESHOLD = 20,
    FADE_DURATION = 0.5,
    LOGO_TEXTURE = "Interface\\Glues\\Common\\glues-wow-wotlklogo",
    LOGO_SIZE = 293,
    LOGO_POSITION_X = 0,
    LOGO_POSITION_Y = 20,
    CUSTOM_PANEL_WIDTH = 352,
    CUSTOM_PANEL_SCROLL_WIDTH = 300,
    DEFAULT_FRAME_LEVEL = 2,
    AMBIENCE_FADE_TIME = 5.0,
    UNDEAD_AMBIENCE_FADE_TIME = 4.0,
    SFX_STOP_TIME = 1.0,
    TOS_FRAME_WIDTH = 640,
    TOS_FRAME_HEIGHT = 512,
    TOS_SCROLL_WIDTH = 540,
    TOS_SCROLL_HEIGHT = 407,
    TOS_HEADER_WIDTH = 300,
    TOS_TITLE_OFFSET = 12,
    TOS_TEXT_OFFSET = 56,
    BUTTON_HEIGHT_SMALL = 38,
    BUTTON_HEIGHT_LARGE = 55,
    CINEMATICS_BUTTON_HEIGHT = 80,
    CINEMATICS_BACKGROUND_HEIGHT_BASE = 70
}

local LoginState = {
    autoLoginTimer = nil, autoLoginDelay = Config.AUTO_LOGIN_DELAY, autoLoginAttempted = false, musicTimer = 0, sceneTimer = 0, currentFrame = 0, lastUpdateTime = 0, currentScene = 1
}

local ModelManager = {
    models = {}, loginModels = {}
}

local UICache = {
    accountEdit = nil, passwordEdit = nil, saveAccountName = nil, savePassword = nil, autoLogin = nil, autoLoginText = nil, loginButton = nil, versionText = nil, realmName = nil, upgradeButton = nil, tosFrame = nil, tosAccept = nil, tosDecline = nil, backgroundTexture = nil, animatedTexture = nil, newLogo = nil, newLogoFrame = nil
}

LOGIN_MODEL_LIGHTS = {
    [0] = {1, 0, 0, -0.707, -0.707, 0.7, 1.0, 1.0, 1.0, 0, 1.0, 1.0, 0.8},
}
LOGIN_MODEL_STRUCT = {
    SCENE_ID = 1, POS_Y = 2, POS_Z = 3, POS_X = 4, FACING = 5, SCALE = 6, ALPHA = 7, LIGHT = 8, SEQUENCE = 9, WIDTH_SQUISH = 10, HEIGHT_SQUISH = 11, MODEL_PATH = 12,
}

local WAR_WITHIN_PATH = "Interface\\Glues\\Models\\UI_MainMenu_WarWithin\\"

LOGIN_MODELS = {
    -- War Within environment: sky, Dornogal architecture, bridge, clouds and foreground.
    {1, 0.000, 0.000, 0.000, 0.000, 1.000, 1.000, nil, 0, 1, 1, WAR_WITHIN_PATH .. "ui_mainmenu_warwithin_02.m2"},
    -- War Within foreground VFX: ring, orb, flares and related effects.
    {1, 0.000, 0.000, 0.000, 0.000, 1.000, 1.000, nil, 0, 1, 1, WAR_WITHIN_PATH .. "ui_mainmenu_warwithin.m2"},
}

BACKGROUND_MODELS = {
    [WAR_WITHIN_PATH .. "ui_mainmenu_warwithin_02.m2"] = { frameLevel = 2 },
    [WAR_WITHIN_PATH .. "ui_mainmenu_warwithin.m2"] = { frameLevel = 2 },
}
-- ==================== CONFIGURACIÓN ADICIONAL ====================
local function InitializeUICache()
    UICache.accountEdit = _G["AccountLoginAccountEdit"]
    UICache.passwordEdit = _G["AccountLoginPasswordEdit"]
    UICache.saveAccountName = _G["AccountLoginSaveAccountName"]
    UICache.savePassword = _G["AccountLoginSavePassword"]
    UICache.autoLogin = _G["AccountLoginAutoLogin"]
    UICache.autoLoginText = _G["AccountLoginAutoLoginText"]
    UICache.loginButton = _G["AccountLoginLoginButton"]
    UICache.versionText = _G["AccountLoginVersion"]
    UICache.realmName = _G["AccountLoginRealmName"]
    UICache.upgradeButton = _G["AccountLoginUpgradeAccountButton"]
    UICache.tosFrame = _G["TOSFrame"]
    UICache.tosAccept = _G["TOSAccept"]
    UICache.tosDecline = _G["TOSDecline"]
end

function GetLoginConfig()
    return Config
end

function GetLoginState()
    return LoginState
end
-- ============================================================================
-- SISTEMA DE ANIMACIÓN BLP
-- ============================================================================
local function UpdateBackgroundAnimation(self, elapsed)
    if not Config.ENABLE_BLP_ANIMATION or Config.FRAME_COUNT <= 0 then
        return
    end

    local currentTime = GetTime()
    if (currentTime - LoginState.lastUpdateTime) < (1 / Config.FPS_LIMIT) then
        return
    end

    LoginState.lastUpdateTime = currentTime
    LoginState.currentFrame = (LoginState.currentFrame + 1) % Config.FRAME_COUNT

    if self.animatedTexture then
        local texturePath = Config.ANIMATION_PATH .. string.format("%04d.blp", LoginState.currentFrame)
        self.animatedTexture:SetTexture(texturePath)
    end
end
-- ============================================================================
-- DIÁLOGOS
-- ============================================================================
GlueDialogTypes["REMEMBER_PASSWORD"] = {
    text = SAVE_PASSWORD_NOTICE,
    button1 = OKAY,
    button2 = CANCEL,
    OnAccept = function()
        LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED = true
        LoginScenePicker_SaveSession()
        UICache.autoLoginText:Show()
        UICache.autoLogin:Show()
    end,
    OnCancel = function()
        UICache.savePassword:SetChecked(0)
        UICache.autoLoginText:Hide()
        UICache.autoLogin:Hide()
        UICache.autoLogin:SetChecked(0)
        LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED = false
        LoginScenePicker_SaveSession()
    end,
}

GlueDialogTypes["AUTO_LOGIN"] = {
    text = SAVE_AUTOLOGIN_NOTICE,
    button1 = OKAY,
    button2 = CANCEL,
    OnAccept = function()
        LoginScenePicker_SaveSession()
    end,
    OnCancel = function()
        UICache.autoLogin:SetChecked(0)
        LoginScenePicker_SaveSession()
    end,
}
-- ============================================================================
-- GESTIÓN DE MODELOS 3D
-- ============================================================================
local function SetLoginModelFile(model, data)
    -- Model frames keep their native update handler; setup runs from the login parent.
    model:SetAlpha(1)
    model:SetPosition(0, 0, 0)
    model:SetFacing(0)
    model:SetModelScale(1)
    model:SetModel(data.camera and "Character/Human/Male/HumanMale.mdx" or data[LOGIN_MODEL_STRUCT.MODEL_PATH])
    model.loginLoad = { data = data, phase = data.camera and "donor" or "target", time = 0, frames = 0 }
end

function LoginModels_Update(parent, elapsed)
    local pending = false
    for _, model in ipairs(parent.Models or {}) do
        local state = model.loginLoad
        if state then
            pending = true
            state.time = state.time + elapsed
            state.frames = state.frames + 1
            local data = state.data
            if state.phase == "donor" then
                model:SetPosition(0, 0, 0)
                model:SetFacing(0)
                model:SetModelScale(1)
            end
            if state.time >= 0.12 and state.frames >= 3 then
                if state.phase == "donor" then
                    model:SetCamera(data.camera)
                    model:SetModel(data[LOGIN_MODEL_STRUCT.MODEL_PATH])
                    state.phase = "target"
                    state.time = 0
                    state.frames = 0
                else
                    if not data.camera then model:SetCamera(0) end
                    model:SetFogNear(0)
                    model:SetFogFar(1200)
                    model:SetPosition(data[LOGIN_MODEL_STRUCT.POS_X], data[LOGIN_MODEL_STRUCT.POS_Y],
                                      data[LOGIN_MODEL_STRUCT.POS_Z])
                    model:SetFacing(data[LOGIN_MODEL_STRUCT.FACING])
                    model:SetModelScale(data[LOGIN_MODEL_STRUCT.SCALE])
                    model:SetSequence(data[LOGIN_MODEL_STRUCT.SEQUENCE])
                    if data[LOGIN_MODEL_STRUCT.LIGHT] then
                        model:SetLight(unpack(data[LOGIN_MODEL_STRUCT.LIGHT]))
                    end
                    model:SetAlpha(1)
                    model.loginLoad = nil
                end
            end
        end
    end
    if not parent.loginLoadingCover then
        local cover = CreateFrame("Frame", nil, parent)
        cover:SetAllPoints(parent)
        cover:SetFrameLevel(4)
        local texture = cover:CreateTexture(nil, "BACKGROUND")
        texture:SetAllPoints(cover)
        texture:SetTexture(0, 0, 0, 1)
        parent.loginLoadingCover = cover
    end
    if pending then parent.loginLoadingCover:Show() else parent.loginLoadingCover:Hide() end
end


local function CreateLoginModel(parent, modelData)
    local model = CreateFrame("Model", nil, parent)
    local width, height = parent:GetSize()

    model:SetSize(
        width * (modelData[LOGIN_MODEL_STRUCT.WIDTH_SQUISH] or 1),
        height * (modelData[LOGIN_MODEL_STRUCT.HEIGHT_SQUISH] or 1)
    )
    model:SetPoint("CENTER")
    SetLoginModelFile(model, modelData)
    model:SetFogNear(0)
    model:SetFogFar(1200)
    model:SetPosition(
        modelData[LOGIN_MODEL_STRUCT.POS_X],
        modelData[LOGIN_MODEL_STRUCT.POS_Y],
        modelData[LOGIN_MODEL_STRUCT.POS_Z]
    )
    model:SetFacing(modelData[LOGIN_MODEL_STRUCT.FACING])
    model:SetModelScale(modelData[LOGIN_MODEL_STRUCT.SCALE])
    model:SetAlpha(1)
    model:SetSequence(modelData[LOGIN_MODEL_STRUCT.SEQUENCE])

    if modelData[LOGIN_MODEL_STRUCT.LIGHT] then
        model:SetLight(unpack(modelData[LOGIN_MODEL_STRUCT.LIGHT]))
    end

    return model
end

local function InitializeLoginScene(parent)
    for _, model in ipairs(ModelManager.loginModels) do
        model:Hide()
        model:SetParent(nil)
    end
    ModelManager.loginModels = {}

    for _, modelData in ipairs(LOGIN_MODELS) do
        if modelData[LOGIN_MODEL_STRUCT.SCENE_ID] == LoginState.currentScene then
            local model = CreateLoginModel(parent, modelData)
            table.insert(ModelManager.loginModels, model)
        end
    end
end
-- ============================================================================
-- ACTUALIZACIÓN DE LA ESCENA
-- ============================================================================
function LoginScene_OnUpdate(self, elapsed)
    LoginModels_Update(self, elapsed)
    if Config.LOGIN_AMBIENCE and not self.ambiencePlayed then
        PlayGlueAmbience(Config.LOGIN_AMBIENCE, Config.AMBIENCE_FADE_TIME)
        self.ambiencePlayed = true
    end

    if LoginState.autoLoginTimer and LoginState.autoLoginTimer < LoginState.autoLoginDelay then
        LoginState.autoLoginTimer = LoginState.autoLoginTimer + elapsed
        if LoginState.autoLoginTimer >= LoginState.autoLoginDelay then
            AccountLogin_Login()
            LoginState.autoLoginTimer = nil
        end
    end
    UpdateBackgroundAnimation(self, elapsed)

    if not self.modelsInitialized and self.Models then
        self.modelUpdateTimer = (self.modelUpdateTimer or 0) + elapsed

        if self.modelUpdateTimer >= Config.MODEL_UPDATE_INTERVAL then
            self.modelUpdateTimer = 0
            self.modelUpdateCount = (self.modelUpdateCount or 0) + 1

            if self.modelUpdateCount == 1 then
                for i = 1, #self.Models do
                    local model = self.Models[i]
                    local data = LOGIN_MODELS[i]

                    if model and data then
                        SetLoginModelFile(model, data)
                        model:SetFogNear(0)
                        model:SetFogFar(1200)
                        model:SetPosition(data[LOGIN_MODEL_STRUCT.POS_X], data[LOGIN_MODEL_STRUCT.POS_Y], data[LOGIN_MODEL_STRUCT.POS_Z])
                        model:SetFacing(data[LOGIN_MODEL_STRUCT.FACING])
                        model:SetModelScale(data[LOGIN_MODEL_STRUCT.SCALE])
                        model:SetSequence(data[LOGIN_MODEL_STRUCT.SEQUENCE])
                        if data[LOGIN_MODEL_STRUCT.LIGHT] then
                            model:SetLight(unpack(data[LOGIN_MODEL_STRUCT.LIGHT]))
                        end
                        model:Show()
                    end
                end
            end
            if self.modelUpdateCount >= Config.MODEL_UPDATE_COUNT_REQUIRED then
                self.modelsInitialized = true
                self.modelsCreated = true
                self.modelUpdateTimer = nil
                self.modelUpdateCount = nil
            end
        end
    end
    LoginState.sceneTimer = LoginState.sceneTimer + elapsed
end
-- ============================================================================
-- INICIALIZACIÓN Y EVENTOS
-- ============================================================================
local function isBackgroundModel(modelPath)
    return BACKGROUND_MODELS[modelPath] ~= nil
end

local function getModelFrameLevel(modelPath)
    return isBackgroundModel(modelPath) and BACKGROUND_MODELS[modelPath].frameLevel or Config.DEFAULT_FRAME_LEVEL
end

function AccountLogin_OnLoad(self)
    InitializeUICache()

    AccountLogin_SetupServerAlert()

    UICache.tosFrame.noticeType = "EULA"
    self:RegisterEvent("SHOW_SERVER_ALERT")
    self:RegisterEvent("SHOW_SURVEY_NOTIFICATION")
    self:RegisterEvent("CLIENT_ACCOUNT_MISMATCH")
    self:RegisterEvent("CLIENT_TRIAL")
    self:RegisterEvent("SCANDLL_ERROR")
    self:RegisterEvent("SCANDLL_FINISHED")

    local versionType, buildType, version, internalVersion, date = GetBuildInfo()
    UICache.versionText:SetText(buildType.." "..version.." ("..internalVersion..")")

    local backdropColor = Config.DEFAULT_TOOLTIP_COLOR
    UICache.accountEdit:SetBackdropBorderColor(backdropColor[1], backdropColor[2], backdropColor[3])
    UICache.accountEdit:SetBackdropColor(backdropColor[4], backdropColor[5], backdropColor[6])
    UICache.passwordEdit:SetBackdropBorderColor(backdropColor[1], backdropColor[2], backdropColor[3])
    UICache.passwordEdit:SetBackdropColor(backdropColor[4], backdropColor[5], backdropColor[6])

    self.Models = {}
    for i = 1, #LOGIN_MODELS do
        local data = LOGIN_MODELS[i]
        local model = CreateFrame("Model", "AccountLoginModel"..i, self)

        model:SetModel("Character/Human/Male/HumanMale.mdx")
        model:SetPoint("CENTER", 0, 0)
        model:SetSize(self:GetWidth() / (data[LOGIN_MODEL_STRUCT.WIDTH_SQUISH] or 1),
                      self:GetHeight() / (data[LOGIN_MODEL_STRUCT.HEIGHT_SQUISH] or 1))
        model:SetCamera(0)

        if data[LOGIN_MODEL_STRUCT.LIGHT] then
            model:SetLight(unpack(data[LOGIN_MODEL_STRUCT.LIGHT]))
        end
        model:SetAlpha(data[LOGIN_MODEL_STRUCT.ALPHA])

        local frameLevel = getModelFrameLevel(data[LOGIN_MODEL_STRUCT.MODEL_PATH])
        model:SetFrameLevel(frameLevel)
        model:Hide()
        self.Models[i] = model
    end
    self.modelUpdateCount = 0
    self.modelUpdateTimer = 0
    self.modelsInitialized = false
    self.ambiencePlayed = false
    self.modelsCreated = false

    AcceptTOS()
    AcceptEULA()
end

function AccountLogin_OnShow(self)
    self:Show()
    self:SetAlpha(1)
    WorldOfWarcraftRating:Hide()
    if not self.backgroundTexture then
        self.backgroundTexture = self:CreateTexture("AccountLoginBackground", "BACKGROUND")
        self.backgroundTexture:SetTexture(Config.BACKGROUND_TEXTURE)
        self.backgroundTexture:SetAllPoints(self)
        self.backgroundTexture:SetTexCoord(0, 1, 0, 1)
        UICache.backgroundTexture = self.backgroundTexture
    else
        self.backgroundTexture:Show()
    end

    if Config.ENABLE_BLP_ANIMATION and Config.FRAME_COUNT > 0 then
        if not self.animatedTexture then
            self.animatedTexture = self:CreateTexture("AccountLoginAnimatedBackground", "BACKGROUND")
            self.animatedTexture:SetAllPoints(self)
            self.animatedTexture:SetTexture(Config.ANIMATION_PATH .. "0000.blp")
            UICache.animatedTexture = self.animatedTexture
            LoginState.currentFrame = 0
            LoginState.lastUpdateTime = GetTime()
        else
            self.animatedTexture:Show()
            LoginState.currentFrame = 0
            LoginState.lastUpdateTime = GetTime()
        end
    elseif self.animatedTexture then
        self.animatedTexture:Hide()
    end
    AccountLoginUI:Show()
    AccountLoginUI:SetAlpha(1)
    AccountLoginUI:SetFrameLevel(10)

    if not self.newLogo then
        self.newLogoFrame = CreateFrame("Frame", nil, self)
        self.newLogoFrame:SetSize(Config.LOGO_SIZE, Config.LOGO_SIZE)
        self.newLogoFrame:SetPoint("BOTTOM", UICache.accountEdit, "TOP", Config.LOGO_POSITION_X, Config.LOGO_POSITION_Y)

        self.newLogo = self.newLogoFrame:CreateTexture("AccountLoginNewLogo", "OVERLAY")
        self.newLogo:SetTexture(Config.LOGO_TEXTURE)
        self.newLogo:SetAllPoints(self.newLogoFrame)
        self.newLogo:Show()
        UICache.newLogo = self.newLogo
        UICache.newLogoFrame = self.newLogoFrame
    else
        self.newLogoFrame:Show()
    end

    if self.Models then
        for i = 1, #self.Models do
            local model = self.Models[i]
            if model then
                model:Show()
            end
        end
    end

    if self.modelsCreated then
        self.modelsInitialized = true
    else
        self.modelsInitialized = false
    end
    self.modelUpdateCount = 0
    self.modelUpdateTimer = 0

    local accountName, password = unpack(string_explode(GetSavedAccountName(), "#&|&#"))
    UICache.accountEdit:SetText(accountName or "")
    UICache.passwordEdit:SetText(password or "")

    PlayGlueAmbience("GlueScreenUndead", Config.UNDEAD_AMBIENCE_FADE_TIME)
    AccountLogin_ShowUserAgreements()

    local serverName = GetServerName()
    if serverName then
        UICache.realmName:SetText(serverName)
    else
        UICache.realmName:SetText("No Recent Server")
    end

    if accountName == "" then
        AccountLogin_FocusAccountName()
    else
        AccountLogin_FocusPassword()
    end

    if UICache.savePassword:GetChecked() then
        UICache.autoLoginText:Show()
        UICache.autoLogin:Show()
    else
        UICache.autoLoginText:Hide()
        UICache.autoLogin:Hide()
    end

    if IsTrialAccount() then
        UICache.upgradeButton:Show()
    else
        UICache.upgradeButton:Hide()
    end
    ACCOUNT_MSG_NUM_AVAILABLE = 0
    ACCOUNT_MSG_PRIORITY = 0
    ACCOUNT_MSG_HEADERS_LOADED = false
    ACCOUNT_MSG_BODY_LOADED = false
    ACCOUNT_MSG_CURRENT_INDEX = nil

    AccountLogin_CheckAutoLogin()
    self:SetScript("OnUpdate", LoginScene_OnUpdate)
end

function AccountLogin_OnHide(self)
    StopAllSFX(Config.SFX_STOP_TIME)
    if not UICache.saveAccountName:GetChecked() then
        SetSavedAccountList("")
    end
    self:SetScript("OnUpdate", nil)

    if self.Models then
        for i = 1, #self.Models do
            local model = self.Models[i]
            if model then
                model:Hide()
            end
        end
    end
    self.modelsInitialized = false
    self.ambiencePlayed = false

    if UICache.backgroundTexture then
        UICache.backgroundTexture:Hide()
    end
    if UICache.animatedTexture then
        UICache.animatedTexture:Hide()
    end
    if UICache.newLogoFrame then
        UICache.newLogoFrame:Hide()
    end
    StopGlueAmbience()
end

function AccountLogin_FocusPassword()
    UICache.passwordEdit:SetFocus()
end

function AccountLogin_FocusAccountName()
    UICache.accountEdit:SetFocus()
end

function AccountLogin_OnKeyDown(key)
    if key == "ESCAPE" then
        if ConnectionHelpFrame:IsShown() then
            ConnectionHelpFrame:Hide()
            AccountLoginUI:Show()
        elseif SurveyNotificationFrame:IsShown() then
        else
            AccountLogin_Exit()
        end
    elseif key == "ENTER" then
        if not TOSAccepted() then
            return
        elseif TOSFrame:IsShown() or ConnectionHelpFrame:IsShown() then
            return
        elseif SurveyNotificationFrame:IsShown() then
            AccountLogin_SurveyNotificationDone(1)
        end
        AccountLogin_Login()
    elseif key == "PRINTSCREEN" then
        Screenshot()
    end
end

function AccountLogin_OnEvent(event, arg1, arg2, arg3)
    if event == "SHOW_SERVER_ALERT" then
        ServerAlertFrame:Hide()
    elseif event == "SHOW_SURVEY_NOTIFICATION" then
        AccountLogin_ShowSurveyNotification()
    elseif event == "CLIENT_ACCOUNT_MISMATCH" then
        local accountExpansionLevel = arg1
        local installationExpansionLevel = arg2
        if accountExpansionLevel == 1 then
            GlueDialog_Show("CLIENT_ACCOUNT_MISMATCH", CLIENT_ACCOUNT_MISMATCH_BC)
        else
            GlueDialog_Show("CLIENT_ACCOUNT_MISMATCH", CLIENT_ACCOUNT_MISMATCH_LK)
        end
    elseif event == "CLIENT_TRIAL" then
        GlueDialog_Show("CLIENT_TRIAL")
    elseif event == "SCANDLL_ERROR" then
        GlueDialog:Hide()
        ScanDLLContinueAnyway()
        AccountLoginUI:Show()
    elseif event == "SCANDLL_FINISHED" then
        if arg1 == "OK" then
            GlueDialog:Hide()
            AccountLoginUI:Show()
        else
            AccountLogin.hackURL = _G["SCANDLL_URL_"..arg1]
            AccountLogin.hackName = arg2
            AccountLogin.hackType = arg1
            local formatString = _G["SCANDLL_MESSAGE_"..arg1]
            if arg3 == 1 then
                formatString = _G["SCANDLL_MESSAGE_HACKNOCONTINUE"]
            end
            local msg = format(formatString, AccountLogin.hackName, AccountLogin.hackURL)
            if arg3 == 1 then
                GlueDialog_Show("SCANDLL_HACKFOUND_NOCONTINUE", msg)
            else
                GlueDialog_Show("SCANDLL_HACKFOUND", msg)
            end
            PlaySoundFile("Sound\\Creature\\MobileAlertBot\\MobileAlertBotIntruderAlert01.wav")
        end
    end
end
-- ============================================================================
-- SISTEMA DE LOGIN CON GUARDADO DE CONTRASEÑA
-- ============================================================================
function AccountLogin_Login()
    PlaySound("gsLogin")
    local accountName = UICache.accountEdit:GetText()
    local password = UICache.passwordEdit:GetText()
    local savedData = ""

    if UICache.saveAccountName:GetChecked() then
        if UICache.savePassword:GetChecked() then
            local autoLoginFlag = UICache.autoLogin:GetChecked() and "1" or "0"
            savedData = accountName.."#&|&#"..password.."#&|&#"..autoLoginFlag.."#&|&#"..(LOGIN_SCENE_PICKER_COMMITTED or "ww")
        else
            local autoLoginFlag = UICache.autoLogin:GetChecked() and "1" or "0"
            savedData = accountName.."#&|&#".."".."#&|&#"..autoLoginFlag.."#&|&#"..(LOGIN_SCENE_PICKER_COMMITTED or "ww")
        end
    else
        if UICache.autoLogin:GetChecked() then
            GlueDialog_Show("AUTO_LOGIN_NEEDS_ACCOUNT")
            UICache.autoLogin:SetChecked(0)
        end
        savedData = "#&|&#".."".."#&|&#0#&|&#"..(LOGIN_SCENE_PICKER_COMMITTED or "ww")
        SetUsesToken(false)
    end

    if savedData ~= "" then
        SetSavedAccountName(savedData)
        if GetCVar and SetCVar then
            local cvarReadOK = pcall(GetCVar, "accountName")
            if cvarReadOK then
                pcall(SetCVar, "accountName", savedData)
            end
        end
    end
    DefaultServerLogin(accountName, password)
end
-- ============================================================================
-- SISTEMA DE AUTOLOGIN
-- ============================================================================
function AccountLogin_CheckAutoLogin()
    if not LoginState.autoLoginAttempted then
        LoginState.autoLoginAttempted = true
        local savedAccountInfo = GetSavedAccountName()

        if savedAccountInfo and savedAccountInfo ~= "" then
            local accountData = string_explode(savedAccountInfo, "#&|&#")
            local accountName = accountData[1] or ""
            local password = accountData[2] or ""
            local autoLogin = accountData[3] or "0"

            if autoLogin == "1" and accountName ~= "" and password ~= "" then
                LoginState.autoLoginTimer = 0
                LoginState.autoLoginDelay = Config.AUTO_LOGIN_DELAY
            else
                LoginState.autoLoginTimer = nil
            end
        end
    end
end
-- ============================================================================
-- ANIMACIÓN PARA SERVER ALERT FRAME
-- ============================================================================
function AccountLogin_ToggleServerAlert()
    if true then
        ServerAlertFrame:Hide()
        return
    end

    local frame = ServerAlertFrame
    if not frame then return end

    if frame.isAnimating then
        return
    end

    if frame.fadeInfo then
        frame:SetScript("OnUpdate", nil)
        frame.fadeInfo = nil
    end

    frame.isAnimating = true

    local logoTexture = UICache.newLogo

    if frame:IsShown() then
        local startWidth = frame:GetWidth()
        local scrollFrame = _G["ServerAlertScrollFrame"]

        if not scrollFrame then
            frame:Hide()
            frame.isAnimating = false
            return
        end

        local startScrollWidth = scrollFrame:GetWidth()

        frame.fadeInfo = {
            mode = "OUT",
            timeToFade = 0.5,
            startAlpha = 1,
            endAlpha = 0,
            startWidth = startWidth,
            endWidth = 0,
            startScrollWidth = startScrollWidth,
            endScrollWidth = 0,
            scrollFrame = scrollFrame,
            savedWidth = startWidth,
            savedScrollWidth = startScrollWidth,
            logoAlpha = logoTexture and logoTexture:GetAlpha() or 1,
            logoEndAlpha = 0
        }

        frame:SetScript("OnUpdate", function(self, elapsed)
            if not self.fadeInfo then return end
            local fadeInfo = self.fadeInfo
            fadeInfo.elapsed = (fadeInfo.elapsed or 0) + elapsed

            if fadeInfo.elapsed < fadeInfo.timeToFade then
                local progress = fadeInfo.elapsed / fadeInfo.timeToFade
                self:SetAlpha(fadeInfo.startAlpha + (fadeInfo.endAlpha - fadeInfo.startAlpha) * progress)

                if logoTexture then
                    local logoProgress = progress
                    local logoAlpha = fadeInfo.logoAlpha + (fadeInfo.logoEndAlpha - fadeInfo.logoAlpha) * logoProgress
                    logoTexture:SetAlpha(logoAlpha)
                end

                local currentWidth = fadeInfo.startWidth + (fadeInfo.endWidth - fadeInfo.startWidth) * progress
                self:SetWidth(currentWidth)

                local currentScrollWidth = fadeInfo.startScrollWidth + (fadeInfo.endScrollWidth - fadeInfo.startScrollWidth) * progress
                if fadeInfo.scrollFrame then
                    fadeInfo.scrollFrame:SetWidth(currentScrollWidth)
                end
            else
                self:SetAlpha(fadeInfo.endAlpha)
                self:SetWidth(fadeInfo.endWidth)

                if logoTexture then
                    logoTexture:SetAlpha(fadeInfo.logoEndAlpha)
                end

                if fadeInfo.scrollFrame then
                    fadeInfo.scrollFrame:SetWidth(fadeInfo.endScrollWidth)
                end

                self:Hide()
                self:SetWidth(fadeInfo.savedWidth or 341)
                if fadeInfo.scrollFrame then
                    fadeInfo.scrollFrame:SetWidth(fadeInfo.savedScrollWidth or 300)
                end

                self:SetScript("OnUpdate", nil)
                self.fadeInfo = nil
                self.isAnimating = false
            end
        end)
    else
        local targetWidth = 341
        local targetScrollWidth = 300

        local scrollFrame = _G["ServerAlertScrollFrame"]
        if not scrollFrame then
            frame:Show()
            frame.isAnimating = false
            return
        end

        frame:SetWidth(0)
        scrollFrame:SetWidth(0)
        frame:SetAlpha(0)
        frame:Show()

        if logoTexture then
            logoTexture:SetAlpha(0)
            logoTexture:Show()
        end

        frame.fadeInfo = {
            mode = "IN",
            timeToFade = 0.5,
            startAlpha = 0,
            endAlpha = 1,
            startWidth = 0,
            endWidth = targetWidth,
            startScrollWidth = 0,
            endScrollWidth = targetScrollWidth,
            scrollFrame = scrollFrame,
            logoAlpha = 0,
            logoEndAlpha = 1
        }

        frame:SetScript("OnUpdate", function(self, elapsed)
            if not self.fadeInfo then return end
            local fadeInfo = self.fadeInfo
            fadeInfo.elapsed = (fadeInfo.elapsed or 0) + elapsed

            if fadeInfo.elapsed < fadeInfo.timeToFade then
                local progress = fadeInfo.elapsed / fadeInfo.timeToFade
                self:SetAlpha(fadeInfo.startAlpha + (fadeInfo.endAlpha - fadeInfo.startAlpha) * progress)

                if logoTexture then
                    local logoProgress = progress
                    local logoAlpha = fadeInfo.logoAlpha + (fadeInfo.logoEndAlpha - fadeInfo.logoAlpha) * logoProgress
                    logoTexture:SetAlpha(logoAlpha)
                end

                local currentWidth = fadeInfo.startWidth + (fadeInfo.endWidth - fadeInfo.startWidth) * progress
                self:SetWidth(currentWidth)

                local currentScrollWidth = fadeInfo.startScrollWidth + (fadeInfo.endScrollWidth - fadeInfo.startScrollWidth) * progress
                if fadeInfo.scrollFrame then
                    fadeInfo.scrollFrame:SetWidth(currentScrollWidth)
                end
            else
                self:SetAlpha(fadeInfo.endAlpha)
                self:SetWidth(fadeInfo.endWidth)

                if logoTexture then
                    logoTexture:SetAlpha(fadeInfo.logoEndAlpha)
                end

                if fadeInfo.scrollFrame then
                    fadeInfo.scrollFrame:SetWidth(fadeInfo.endScrollWidth)
                end

                self:SetScript("OnUpdate", nil)
                self.fadeInfo = nil
                self.isAnimating = false
            end
        end)
    end
    PlaySound("gsLoginNewAccount")
end

function AccountLogin_SetupServerAlert()
    if ServerAlertFrame then
        ServerAlertFrame.isAnimating = false
        ServerAlertFrame.fadeInfo = nil
    end
end
-- ============================================================================
-- FUNCIONES ADICIONALES
-- ============================================================================
function AccountLogin_TOS()
    if not GlueDialog:IsShown() then
        PlaySound("gsLoginNewAccount")
        AccountLoginUI:Hide()
        UICache.tosFrame:Show()
        TOSScrollFrameScrollBar:SetValue(0)
        TOSScrollFrame:Show()
        TOSFrameTitle:SetText(TOS_FRAME_TITLE)
        TOSText:Show()
    end
end

function AccountLogin_ManageAccount()
    PlaySound("gsLoginNewAccount")
    LaunchURL(AUTH_NO_TIME_URL)
end

function AccountLogin_LaunchCommunitySite()
    PlaySound("gsLoginNewAccount")
    LaunchURL(COMMUNITY_URL)
end

function CharacterSelect_UpgradeAccount()
    PlaySound("gsLoginNewAccount")
    LaunchURL(AUTH_NO_TIME_URL)
end

function AccountLogin_Credits()
    CreditsFrame.creditsType = 3
    PlaySound("gsTitleCredits")
    SetGlueScreen("credits")
end

function AccountLogin_Cinematics()
    if not GlueDialog:IsShown() then
        PlaySound("gsLoginNewAccount")
        MOVIE_RETURN_SCREEN = "login"
        if CinematicsFrame.numMovies > 1 then
            CinematicsFrame:Show()
        else
            MovieFrame.version = 1
            SetGlueScreen("movie")
        end
    end
end

function AccountLogin_Options()
    PlaySound("gsTitleOptions")
end

function AccountLogin_Exit()
    QuitGame()
end

function AccountLogin_ShowSurveyNotification()
    GlueDialog:Hide()
    AccountLoginUI:Hide()
    SurveyNotificationAccept:Enable()
    SurveyNotificationDecline:Enable()
    SurveyNotificationFrame:Show()
end

function AccountLogin_SurveyNotificationDone(accepted)
    SurveyNotificationFrame:Hide()
    SurveyNotificationAccept:Disable()
    SurveyNotificationDecline:Disable()
    SurveyNotificationDone(accepted)
    AccountLoginUI:Show()
end

function AccountLogin_ShowUserAgreements()
    TOSScrollFrame:Hide()
    EULAScrollFrame:Hide()
    TerminationScrollFrame:Hide()
    ScanningScrollFrame:Hide()
    ContestScrollFrame:Hide()
    TOSText:Hide()
    EULAText:Hide()
    TerminationText:Hide()
    ScanningText:Hide()

    if not EULAAccepted() then
        if ShowEULANotice() then
            TOSNotice:SetText(EULA_NOTICE)
            TOSNotice:Show()
        end
        AccountLoginUI:Hide()
        TOSFrame.noticeType = "EULA"
        TOSFrameTitle:SetText(EULA_FRAME_TITLE)
        TOSFrameHeader:SetWidth(TOSFrameTitle:GetWidth())
        EULAScrollFrame:Show()
        EULAText:Show()
        TOSFrame:Show()
    elseif not TOSAccepted() then
        if ShowTOSNotice() then
            TOSNotice:SetText(TOS_NOTICE)
            TOSNotice:Show()
        end
        AccountLoginUI:Hide()
        TOSFrame.noticeType = "TOS"
        TOSFrameTitle:SetText(TOS_FRAME_TITLE)
        TOSFrameHeader:SetWidth(TOSFrameTitle:GetWidth())
        TOSScrollFrame:Show()
        TOSText:Show()
        TOSFrame:Show()
    elseif not IsScanDLLFinished() then
        AccountLoginUI:Hide()
        TOSFrame:Hide()
        local dllURL = ""
        if IsWindowsClient() then
            dllURL = SCANDLL_URL_WIN32_SCAN_DLL
        end
        ScanDLLStart(SCANDLL_URL_LAUNCHER_TXT, dllURL)
    else
        AccountLoginUI:Show()
        TOSFrame:Hide()
    end
end

function AccountLogin_UpdateAcceptButton(scrollFrame, isAcceptedFunc, noticeType)
    local scrollbar = _G[scrollFrame:GetName().."ScrollBar"]
    local min, max = scrollbar:GetMinMaxValues()

    if scrollbar:GetValue() >= max - Config.SCROLL_THRESHOLD then
        UICache.tosAccept:Enable()
    else
        if not isAcceptedFunc() and UICache.tosFrame.noticeType == noticeType then
            UICache.tosAccept:Disable()
        end
    end
end
-- ============================================================================
-- FUNCIONES DE CINEMATICS
-- ============================================================================
function CinematicsFrame_OnLoad(self)
    local numMovies = GetClientExpansionLevel()
    CinematicsFrame.numMovies = numMovies
    if numMovies < 2 then
        return
    end

    for i = 1, numMovies do
        _G["CinematicsButton"..i]:Show()
    end
    CinematicsBackground:SetHeight(numMovies * 40 + 70)
end

function CinematicsFrame_OnKeyDown(key)
    if key == "PRINTSCREEN" then
        Screenshot()
    else
        PlaySound("igMainMenuOptionCheckBoxOff")
        CinematicsFrame:Hide()
    end
end

function Cinematics_PlayMovie(self)
    CinematicsFrame:Hide()
    PlaySound("gsTitleOptionOK")
    MovieFrame.version = self:GetID()
    SetGlueScreen("movie")
end
-- ============================================================================
-- FUNCIONES AUXILIARES
-- ============================================================================
function string_explode(str, div)
    assert(type(str) == "string" and type(div) == "string", "invalid arguments")
    local o = {}
    while true do
        local pos1, pos2 = str:find(div, 1, true)
        if not pos1 then
            o[#o+1] = str
            break
        end
        o[#o+1], str = str:sub(1, pos1-1), str:sub(pos2+1)
    end
    return o
end
-- ============================================================================
-- TOKEN SYSTEM - FUNCIONES SIMPLES
-- ============================================================================
function TokenEnterDialog_Okay(self)
    local editBox = TokenEnterDialogBackgroundEdit
    if not editBox then return end

    local text = editBox:GetText()
    if not text or string.len(text) < 6 then return end

    TokenEntered(text)
    TokenEnterDialog:Hide()
end

function TokenEnterDialog_Cancel(self)
    if TokenEnterDialog then
        TokenEnterDialog:Hide()
    end
    CancelLogin()
end

function TokenEntry_Okay(self)
    TokenEnterDialog_Okay(self)
end

function TokenEntry_Cancel(self)
    TokenEnterDialog_Cancel(self)
end

function TokenEntryOkayButton_OnLoad(self)
    self:RegisterEvent("PLAYER_ENTER_TOKEN")
end

function TokenEntryOkayButton_OnEvent(self, event)
    if event == "PLAYER_ENTER_TOKEN" then
        if AccountLoginSaveAccountName:GetChecked() then
            if GetUsesToken() then
                if AccountLoginTokenEdit:GetText() ~= "" then
                    TokenEntered(AccountLoginTokenEdit:GetText())
                    return
                end
            else
                SetUsesToken(true)
            end
        end
        self:Show()
    end
end

function TokenEntryOkayButton_OnShow()
    if TokenEnterDialogBackgroundEdit then
        TokenEnterDialogBackgroundEdit:SetText("")
        TokenEnterDialogBackgroundEdit:SetFocus()
    end
end

function TokenEntryOkayButton_OnKeyDown(self, key)
    if key == "ENTER" then
        TokenEntry_Okay(self)
    elseif key == "ESCAPE" then
        TokenEntry_Cancel(self)
    end
end
-- ============================================================================

-- Login-scene picker. This is intentionally confined to AccountLogin.lua so it
-- does not need changes to GlueParent, GlueXML.toc, or character-select files.
-- Sirus placements retain its Human camera, authored light, position and sequence.
local SIRUS_LOGIN_PATH = [[custom\esteria_login\sirus\]]
local MIDNIGHT_LOGIN_PATH = [[custom\esteria_login\midnight\interface\glues\models\ui_mainmenu_midnight\]]
local ESTERIA_LOGIN_SCENES = {
{ id = "mi", label = "Retail Midnight", layers = {
    { model = MIDNIGHT_LOGIN_PATH .. [[ui_mainmenu_midnight_02.m2]] },
    { model = MIDNIGHT_LOGIN_PATH .. [[ui_mainmenu_midnight.m2]] },
} },
{ id = "si", label = "Sirus WoW", layers = {
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\ui_mainmenu_sirusdefault.m2]] },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\humanmalefarmer.m2]],
        data = {1, -1.574, -1.663, -12.7, 2.456, 0.35, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\goober\g_fishingbobber.m2]],
        data = {1, -1.861, -2.436, -19.4, 2.456, 0.22, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[creature\frogduck\frogduck.m2]],
        data = {1, 2.026, -1.997, -14.4, 2.63, 0.37, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[creature\frogduck\frogduck.m2]],
        data = {1, -5.432, -1.526, -14.4, 1.059, 0.46, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\kalimdor\azshara\seaplants\starfish01_02\starfish01_02.m2]],
        data = {1, -5.736, -2.506, -16.6, 2.282, 0.25, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\generic\passivedoodads\particleemitters\blacksmith_smoke.m2]],
        data = {1, -2.523, 0.882, -12.5, -1.383, 0.01, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\generic\passivedoodads\particleemitters\blacksmith_smoke.m2]],
        data = {1, -2.911, 1.025, -12.5, -1.383, 0.01, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\generic\passivedoodads\particleemitters\blacksmith_smoke.m2]],
        data = {1, -3.327, 1.11, -12.5, -1.383, 0.02, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\generic\passivedoodads\particleemitters\blacksmith_smoke.m2]],
        data = {1, -0.959, 1.528, -12.5, -1.383, 0.01, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\generic\passivedoodads\particleemitters\blacksmith_smoke.m2]],
        data = {1, 0.555, 1.692, -12.5, -0.859, 0.01, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, -2.613, 1.534, -23.8, -1.034, 0.07, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, -2.229, 1.507, -22, -1.035, 0.08, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, -1.999, 1.556, -23.7, 1.059, 0.09, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, -1.653, 1.539, -22.2, -1.035, 0.1, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, -1.38, 1.801, -23.8, -1.035, 0.11, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, -1.016, 1.863, -23.8, -0.86, 0.12, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 0.25, 1.956, -24.1, -1.035, 0.13, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 0.659, 2.021, -23.8, -0.86, 0.13, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 2.063, 2.226, -23.8, -0.86, 0.15, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 2.63, 2.255, -23.2, -0.86, 0.15, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 3.361, 2.707, -23.8, -0.86, 0.16, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 4.109, 2.74, -23.8, -1.035, 0.19, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 5.303, 3.382, -23.8, -1.209, 0.25, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 6.071, 3.437, -23.8, -1.035, 0.26, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 4.375, 4.852, -23.8, -1.035, 0.18, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, 1.796, 3.794, -23.8, -1.035, 0.24, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\8hu_kultiras_proudmoorekeep_flag02.m2]],
        data = {1, -0.013, 3.311, -22.8, -0.86, 0.13, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 4.703, -0.058, -12.5, -1.209, 0.16, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 4.545, -0.348, -12.5, -2.256, 0.16, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\nodxt\detail\itkfish01.m2]],
        data = {1, 0.405, -2.397, -13, 2.107, 0.41, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion07\doodads\nazjatar\8nzj_creepystarfish_clump_b01.m2]],
        data = {1, -8.609, -3.795, -23.5, -1.034, 0.21, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion06\doodads\murloc\7mu_murloc_food_fish04.m2]],
        data = {1, -1.378, -1.831, -13.1, -0.162, 0.42, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion05\doodads\human\doodads\6hu_fishing_bucket02.m2]],
        data = {1, -1.175, -1.726, -13, 0.886, 0.3, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\azeroth\bootybay\passivedoodad\fishingpoles\fishingpole02.m2]],
        data = {1, -1.059, -1.364, -12.5, -2.779, 0.33, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion04\doodads\pandaren\birds\pa_butterfly_red_loop.m2]],
        data = {1, 3.825, 0.137, -12.5, 2.98, 0.3, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion04\doodads\pandaren\birds\pa_dragonfly_red_loop.m2]],
        data = {1, 1.242, -1.745, -12.5, 2.98, 0.33, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\bird01.m2]],
        data = {1, 0.855, 3.636, -14, -0.161, 0.18, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\bird01.m2]],
        data = {1, -0.83, 2.048, -14, 0.362, 0.07, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\bird01.m2]],
        data = {1, 3.243, 2.991, -14, 1.235, 0.13, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\bird01.m2]],
        data = {1, 3.313, 3.044, -14, 1.933, 0.15, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\bird02.m2]],
        data = {1, -4.663, 2.185, -17.4, 2.98, 0.06, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\bird02.m2]],
        data = {1, -4.733, 2.044, -17.4, -1.907, 0.06, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\bird02.m2]],
        data = {1, -1.131, 2.603, -17.4, -2.605, 0.08, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\birds_condor_01.m2]],
        data = {1, -0.224, 5.393, -16.3, 2.98, 0.1, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\wasp01.m2]],
        data = {1, -6.095, -2.701, -20.5, 2.98, 0.11, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\critter\birds\wasp02.m2]],
        data = {1, 0.062, -2.305, -17.7, -1.034, 0.09, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\cat2large.m2]],
        data = {1, -1.791, -2.355, -14.4, 2.63, 0.35, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\explorersleague\10el_explorersleague_waterskin02.m2]],
        data = {1, -2.154, -1.519, -12.5, 0.711, 0.22, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\explorersleague\10el_explorersleague_stool01.m2]],
        data = {1, -1.649, -1.661, -12.4, 2.456, 0.31, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 5.442, 0.02, -12.5, -1.035, 0.19, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 5.156, -0.048, -12.5, -0.162, 0.15, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_plant16.m2]],
        data = {1, -6.209, -2.923, -12.5, 2.282, 0.32, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_plant13.m2]],
        data = {1, 5.365, -0.171, -12.5, 1.932, 0.46, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 4.886, -0.398, -12.5, -1.907, 0.19, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 4.301, -0.144, -12.5, -0.86, 0.14, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 5.961, 0.044, -12.5, -1.558, 0.26, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_tree17.m2]],
        data = {1, -7.877, -3.489, -15.4, -0.511, 0.26, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_tree17.m2]],
        data = {1, 5.1, -0.413, -15.4, 1.758, 0.08, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\6ng_foresttreeyoung_b01.m2]],
        data = {1, 6.804, -0.264, -15.2, 1.759, 0.1, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion04\doodads\pandaren\birds\pa_butterfly_red_loop.m2]],
        data = {1, 3.825, 0.137, -12.5, 2.98, 0.3, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_rock_a02.m2]],
        data = {1, 1.863, -2.947, -16.2, -2.605, 0.15, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_rock_a02.m2]],
        data = {1, 2.388, -3.013, -16.2, 0.712, 0.14, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_rock_a02.m2]],
        data = {1, -3.851, -3.076, -16.2, -2.081, 0.19, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_plant16.m2]],
        data = {1, -6.209, -2.923, -12.5, 2.282, 0.32, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\10xp_plant13.m2]],
        data = {1, -6.679, -2.929, -12.5, -2.78, 0.6, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 4.173, -0.417, -12.5, -2.256, 0.17, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\humanmalekid.m2]],
        data = {1, -0.93, -1.65, -12.5, -2.431, 0.35, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 134, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 4.023, -2.974, -12.5, 2.631, 0.39, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\6ng_aridtree_b03.m2]],
        data = {1, 1.95, -0.298, -1, -0.336, 0.57, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\volcanic\10can_beachfillerbush_b01.m2]],
        data = {1, 4.929, -3.157, -12.5, -0.685, 0.56, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion09\doodads\grasslands\10gsl_foothillsfillerbush_a01.m2]],
        data = {1, 5.534, -2.573, -10, 2.98, 0.84, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[world\expansion06\doodads\hippogryph\7hg_hippogryph_nest02.m2]],
        data = {1, -3.718, -2.958, -14.3, -3.13, 0.14, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 0, 1, 1, camera = 1} },
    { model = SIRUS_LOGIN_PATH ..
        [[interface\glues\models\ui_mainmenu_sirusdefault\duckbaby.m2]],
        data = {1, -3.732, -2.837, -14.4, 0.71, 0.21, 1,
            {1, 0, 0, -0.707, -0.707, 1, 0.7, 0.7, 0.7, 0, 1.0, 1.0, 1.0}, 97, 1, 1, camera = 1} },
} },
}

local LOGIN_SCENE_PICKER_SCENES = {
    ESTERIA_LOGIN_SCENES[1],
    ESTERIA_LOGIN_SCENES[2],
	{ id = "cl", label = "Classic", model = [[Interface\Glues\Models\UI_MainMenu\UI_MainMenu.m2]] },
	{ id = "bc", label = "The Burning Crusade",
		model = [[Interface\Glues\Models\UI_MainMenu_BurningCrusade\UI_MainMenu_BurningCrusade.m2]] },
	{ id = "lk", label = "Wrath of the Lich King",
		model = [[Interface\Glues\Models\UI_MainMenu_Northrend\UI_MainMenu_Northrend.m2]] },
	{ id = "ns", label = "Wrath (No Sindragosa)",
		model = [[Interface\Glues\Models\UI_MainMenu_Northrend\UI_MainMenu_Northrend_noSindra.m2]] },
	{ id = "ca", label = "Cataclysm", model = [[Interface\Glues\Models\ui_mainmenu_cataclysm\ui_mainmenu_cataclysm.m2]] },
	{ id = "mp", label = "Mists of Pandaria",
		model = [[Interface\Glues\Models\ui_mainmenu_pandaria\ui_mainmenu_pandaria.m2]] },
	{ id = "wd", label = "Warlords of Draenor",
		model = [[Interface\Glues\Models\ui_mainmenu_warlords\ui_mainmenu_warlords.m2]] },
	{ id = "le", label = "Legion", model = [[Interface\Glues\Models\ui_mainmenu_legion\ui_mainmenu_legion.m2]] },
	{ id = "ln", label = "Legion (Alternate)",
		model = [[Interface\Glues\Models\ui_mainmenu_legio2\ui_mainmenu_legio2.m2]] },
	{ id = "ba", label = "Battle for Azeroth",
		model = [[Interface\Glues\Models\ui_mainmenu_battleforazeroth\ui_mainmenu_battleforazeroth.m2]] },
	{ id = "sl", label = "Shadowlands",
		model = [[Interface\Glues\Models\ui_mainmenu_shadowlands\ui_mainmenu_shadowlands.m2]] },
	{ id = "df", label = "Dragonflight",
		model = [[Interface\Glues\Models\ui_mainmenu_dragonflight\ui_mainmenu_dragonisles.m2]] },
	{ id = "nd", label = "Dragonflight (No Alexstrasza)",
		model = [[Interface\Glues\Models\ui_mainmenu_dragonflight\ui_mainmenu_dragonisles_nd.m2]] },
	{ id = "ww", label = "The War Within",
		model = [[Interface\Glues\Models\ui_mainmenu_warwithin\ui_mainmenu_warwithin.m2]] },
	{ id = "wn", label = "The War Within (Alternate)",
		model = [[Interface\Glues\Models\ui_mainmenu_warwithin\ui_mainmenu_warwithin_02.m2]] },
	{ id = "dy", label = "Dracthyr", model = [[Interface\Glues\Models\ui_dracthyr\ui_dracthyr.m2]] },
	{ id = "al", label = "Alliance", model = [[Interface\Glues\Models\ui_alliance\ui_alliance.m2]] },
	{ id = "ho", label = "Horde", model = [[Interface\Glues\Models\ui_horde\ui_horde.m2]] },
	{ id = "be", label = "Blood Elf", model = [[Interface\Glues\Models\UI_BloodElf\UI_BloodElf.m2]] },
	{ id = "dk", label = "Death Knight", model = [[Interface\Glues\Models\UI_DeathKnight\UI_DeathKnight.m2]] },
	{ id = "dt", label = "Death Knight (Alternate)", model = [[Interface\Glues\Models\UI_DeathKnigh2\UI_DeathKnigh2.m2]] },
	{ id = "dh", label = "Demon Hunter", model = [[Interface\Glues\Models\ui_demonhunter\ui_demonhunter.m2]] },
	{ id = "dr", label = "Draenei", model = [[Interface\Glues\Models\UI_Draenei\UI_DRAENEI.M2]] },
	{ id = "ld", label = "Lightforged Draenei",
		model = [[Interface\Glues\Models\ui_lightforgeddraenei\ui_lightforgeddraenei.m2]] },
	{ id = "dg", label = "Dwarf", model = [[Interface\Glues\Models\UI_Dwarf\UI_Dwarf.m2]] },
	{ id = "dw", label = "Dwarf (Alternate)", model = [[Interface\Glues\Models\UI_Dwar2\UI_Dwar2.m2]] },
	{ id = "id", label = "Dark Iron Dwarf", model = [[Interface\Glues\Models\ui_darkirondwarf\ui_darkirondwarf.m2]] },
	{ id = "gn", label = "Gnome", model = [[Interface\Glues\Models\ui_gnome\ui_gnome.m2]] },
	{ id = "mg", label = "Mechagnome", model = [[Interface\Glues\Models\ui_mechagnome\ui_mechagnome.m2]] },
	{ id = "hm", label = "Human", model = [[Interface\Glues\Models\UI_Human\UI_Human.m2]] },
	{ id = "hu", label = "Human (Alternate)", model = [[Interface\Glues\Models\UI_Huma2\UI_Huma2.m2]] },
	{ id = "wr", label = "Worgen", model = [[Interface\Glues\Models\ui_worgen\ui_worgen.m2]] },
	{ id = "ne", label = "Night Elf", model = [[Interface\Glues\Models\UI_NightElf\UI_NightElf.m2]] },
	{ id = "nl", label = "Night Elf (Alternate)", model = [[Interface\Glues\Models\UI_NightEl2\UI_NightEl2.m2]] },
	{ id = "nf", label = "Nightborne", model = [[Interface\Glues\Models\ui_nightborneelf\ui_nightborneelf.m2]] },
	{ id = "ot", label = "Orc", model = [[Interface\Glues\Models\UI_Orc\UI_Orc.m2]] },
	{ id = "or", label = "Orc (Alternate)", model = [[Interface\Glues\Models\UI_Or2\UI_Or2.m2]] },
	{ id = "oc", label = "Mag'har Orc", model = [[Interface\Glues\Models\ui_orcclan\ui_orcclan.m2]] },
	{ id = "gb", label = "Goblin", model = [[Interface\Glues\Models\ui_goblin\ui_goblin.m2]] },
	{ id = "tl", label = "Troll", model = [[Interface\Glues\Models\ui_troll\ui_troll.m2]] },
	{ id = "ud", label = "Undead", model = [[Interface\Glues\Models\UI_Scourge\UI_Scourge.m2]] },
	{ id = "sc", label = "Undead (Alternate)", model = [[Interface\Glues\Models\UI_SCOURG2\UI_Scourg2.m2]] },
	{ id = "tr", label = "Tauren", model = [[Interface\Glues\Models\UI_Tauren\UI_Tauren.m2]] },
	{ id = "ta", label = "Tauren (Alternate)", model = [[Interface\Glues\Models\UI_Taure2\UI_Taure2.m2]] },
	{ id = "hr", label = "Highmountain Tauren",
		model = [[Interface\Glues\Models\ui_highmountaintauren\ui_highmountaintauren.m2]] },
	{ id = "pd", label = "Pandaren", model = [[Interface\Glues\Models\ui_pandaren\ui_pandaren.m2]] },
	{ id = "pn", label = "Pandaren Character Select",
		model = [[Interface\Glues\Models\ui_pandarencharacterselect\ui_pandarencharacterselect.m2]] },
	{ id = "kt", label = "Kul Tiran", model = [[Interface\Glues\Models\ui_kultiran\ui_kultiran.m2]] },
	{ id = "vp", label = "Vulpera", model = [[Interface\Glues\Models\ui_vulpera\ui_vulpera.m2]] },
	{ id = "ve", label = "Void Elf", model = [[Interface\Glues\Models\ui_voidelf\ui_voidelf.m2]] },
	{ id = "zl", label = "Zandalari Troll", model = [[Interface\Glues\Models\ui_zandalari\ui_zandalari.m2]] },
	{ id = "ea", label = "Earthen", model = [[Interface\Glues\Models\ui_earthen\ui_earthen.m2]] },
	{ id = "tp", label = "Pirate", model = [[Interface\Glues\Models\ui_pirate\ui_pirate.m2]] },
	{ id = "cs", label = "Character Select", model = [[Interface\Glues\Models\UI_CharacterSelect\UI_CharacterSelect.M2]] },
};

LOGIN_SCENE_PICKER_ROW_HEIGHT = 28;
LOGIN_SCENE_PICKER_COMMITTED = LOGIN_SCENE_PICKER_COMMITTED or "ww";
local LOGIN_SCENE_PICKER_RESTORE_FOCUS;

local function LoginScenePicker_FindScene(sceneID)
	for _, scene in ipairs(LOGIN_SCENE_PICKER_SCENES) do
		if ( scene.id == sceneID ) then
			return scene;
		end
	end
	return nil;
end

function LoginScenePicker_Apply(sceneID)
    local scene = LoginScenePicker_FindScene(sceneID)
    if not scene or not AccountLogin or not AccountLogin.Models then
        return false
    end

    local success = pcall(function()
        local scenes = scene.layers or { scene }
        if scene.id == "ww" then
            local warWithinEnvironment = LoginScenePicker_FindScene("wn")
            if warWithinEnvironment then
                scenes = { warWithinEnvironment, scene }
            end
        end

        local previousModels = AccountLogin.Models
        local models = {}
        local modelData = {}
        for index, selectedScene in ipairs(scenes) do
            local data = selectedScene.data or { 1, 0, 0, 0, 0, 1, 1, nil, 0, 1, 1, selectedScene.model }
            data[LOGIN_MODEL_STRUCT.MODEL_PATH] = selectedScene.model
            local poolKey = data.camera and ("sirus"..index) or index
            local model = ModelManager.models[poolKey]
            if not model and not data.camera then
                model = _G["AccountLoginModel"..index]
            end
            if not model then
                model = CreateLoginModel(AccountLogin, data)
            end
            ModelManager.models[poolKey] = model

            SetLoginModelFile(model, data)
            model:SetFogNear(0)
            model:SetFogFar(1200)
            model:SetPosition(data[LOGIN_MODEL_STRUCT.POS_X], data[LOGIN_MODEL_STRUCT.POS_Y], data[LOGIN_MODEL_STRUCT.POS_Z])
            model:SetFacing(data[LOGIN_MODEL_STRUCT.FACING])
            model:SetModelScale(data[LOGIN_MODEL_STRUCT.SCALE])
            model:SetSequence(data[LOGIN_MODEL_STRUCT.SEQUENCE])
            model:SetAlpha(1)
            if data[LOGIN_MODEL_STRUCT.LIGHT] then
                model:SetLight(unpack(data[LOGIN_MODEL_STRUCT.LIGHT]))
            end
            model:SetFrameLevel(getModelFrameLevel(selectedScene.model))
            model:Show()
            models[index] = model
            modelData[index] = data
        end

        for index, previousModel in ipairs(previousModels) do
            if previousModel ~= models[index] then
                previousModel.loginLoad = nil
                previousModel:Hide()
            end
        end

        AccountLogin.Models = models
        ModelManager.loginModels = models
        LOGIN_MODELS = modelData
        LoginState.currentScene = 1
        AccountLogin.modelsCreated = true
        AccountLogin.modelsInitialized = true
        AccountLogin.modelUpdateCount = 0
        AccountLogin.modelUpdateTimer = 0
        if AccountLogin.backgroundTexture then
            AccountLogin.backgroundTexture:Hide()
        end
    end)

    if success then
        LOGIN_SCENE_PICKER_CURRENT = scene.id
    end
    return success
end

function LoginScenePicker_Cancel(restoreFocus)
	LOGIN_SCENE_PICKER_PENDING = LOGIN_SCENE_PICKER_COMMITTED;
	LoginScenePicker_Apply(LOGIN_SCENE_PICKER_COMMITTED);
	if ( LoginScenePickerDialog ) then
		LoginScenePickerDialog:Hide();
	end
	if ( restoreFocus and LOGIN_SCENE_PICKER_RESTORE_FOCUS ) then
		LOGIN_SCENE_PICKER_RESTORE_FOCUS:SetFocus();
	end
	LOGIN_SCENE_PICKER_RESTORE_FOCUS = nil;
end

local function LoginScenePicker_RefreshRows(rows, pendingSceneID, selectionLabel)
	for index, button in ipairs(rows) do
		local scene = LOGIN_SCENE_PICKER_SCENES[index];
		if ( scene.id == pendingSceneID ) then
			button:LockHighlight();
		else
			button:UnlockHighlight();
		end
	end
	local selectedScene = LoginScenePicker_FindScene(pendingSceneID);
	if ( selectionLabel and selectedScene ) then
		selectionLabel:SetText("Previewing: "..selectedScene.label);
	end
end

function LoginScenePicker_Build()
	if ( not AccountLogin or not AccountLoginUI or LoginScenePickerDialog ) then
		return;
	end

	local button = LoginScenePickerButton;
	if ( not button ) then
		button = CreateFrame("Button", "LoginScenePickerButton", AccountLoginUI, "GlueButtonSmallTemplateBlue");
		button:SetSize(150, 38);
		button:SetPoint("BOTTOMLEFT", AccountLoginUI, "BOTTOMLEFT", 30, 48);
	end
	button:SetText("EDIT");
	button:SetScript("OnClick", function()
		LOGIN_SCENE_PICKER_RESTORE_FOCUS = nil;
		if ( AccountLoginAccountEdit and AccountLoginAccountEdit:HasFocus() ) then
			LOGIN_SCENE_PICKER_RESTORE_FOCUS = AccountLoginAccountEdit;
		elseif ( AccountLoginPasswordEdit and AccountLoginPasswordEdit:HasFocus() ) then
			LOGIN_SCENE_PICKER_RESTORE_FOCUS = AccountLoginPasswordEdit;
		elseif ( AccountLoginTokenEdit and AccountLoginTokenEdit:HasFocus() ) then
			LOGIN_SCENE_PICKER_RESTORE_FOCUS = AccountLoginTokenEdit;
		end
		if ( AccountLoginAccountEdit ) then AccountLoginAccountEdit:ClearFocus(); end
		if ( AccountLoginPasswordEdit ) then AccountLoginPasswordEdit:ClearFocus(); end
		if ( AccountLoginTokenEdit ) then AccountLoginTokenEdit:ClearFocus(); end
		LoginScenePickerDialog:Show();
	end);

	local overlay = CreateFrame("Frame", "LoginScenePickerDialog", AccountLogin);
	overlay:SetAllPoints(AccountLogin);
	overlay:SetFrameStrata("DIALOG");
	overlay:SetToplevel(true);
	overlay:EnableMouse(true);
	overlay:SetBackdrop({
		bgFile = [[Interface\Tooltips\UI-Tooltip-Background]],
		tile = true,
		tileSize = 16,
	});
	overlay:SetBackdropColor(0, 0, 0, 0.55);
	overlay:Hide();

	local window = CreateFrame("Frame", nil, overlay);
	window:SetSize(590, 530);
	window:SetPoint("CENTER", overlay, "CENTER", 0, 0);
	window:SetFrameStrata("DIALOG");
	window:SetBackdrop({
		bgFile = [[Interface\Tooltips\UI-Tooltip-Background]],
		edgeFile = [[Interface\Glues\Common\Glue-Tooltip-Border]],
		tile = true,
		tileSize = 16,
		edgeSize = 16,
		insets = { left = 4, right = 4, top = 4, bottom = 4 },
	});
	window:SetBackdropColor(0.03, 0.03, 0.03, 0.96);

	local title = window:CreateFontString(nil, "OVERLAY", "GlueFontNormal");
	title:SetPoint("TOP", window, "TOP", 0, -20);
	title:SetText("Choose a Login Screen");

	local hint = window:CreateFontString(nil, "OVERLAY", "GlueFontNormalSmall");
	hint:SetPoint("TOPLEFT", window, "TOPLEFT", 22, -54);
	hint:SetWidth(535);
	hint:SetJustifyH("LEFT");
	hint:SetText("Select a scene to preview it. Apply keeps it for this session; Cancel restores the previous scene.");

	local scroll = CreateFrame("ScrollFrame", nil, window);
	scroll:SetPoint("TOPLEFT", window, "TOPLEFT", 22, -80);
	scroll:SetSize(270, 392);
	scroll:EnableMouseWheel(true);

	local content = CreateFrame("Frame", nil, scroll);
	content:SetWidth(270);
	content:SetHeight(#LOGIN_SCENE_PICKER_SCENES * LOGIN_SCENE_PICKER_ROW_HEIGHT);
	scroll:SetScrollChild(content);

	local selectionLabel;
	local rows = {};
	for index, scene in ipairs(LOGIN_SCENE_PICKER_SCENES) do
		local row = CreateFrame("Button", nil, content, "GlueButtonSmallTemplate");
		row:SetSize(260, LOGIN_SCENE_PICKER_ROW_HEIGHT);
		row:SetPoint("TOPLEFT", content, "TOPLEFT", 0, -((index - 1) * LOGIN_SCENE_PICKER_ROW_HEIGHT));
		row:SetText(scene.label);
		row:SetID(index);
		row:SetScript("OnClick", function(self)
			local chosenScene = LOGIN_SCENE_PICKER_SCENES[self:GetID()];
			if ( LoginScenePicker_Apply(chosenScene.id) ) then
				LOGIN_SCENE_PICKER_PENDING = chosenScene.id;
				LoginScenePicker_RefreshRows(rows, LOGIN_SCENE_PICKER_PENDING, selectionLabel);
			end
		end);
		rows[index] = row;
	end

	scroll:SetScript("OnMouseWheel", function(self, delta)
		local current = self:GetVerticalScroll();
		local distance = LOGIN_SCENE_PICKER_ROW_HEIGHT * 3;
		local maximum = math.max(content:GetHeight() - self:GetHeight(), 0);
		if ( delta > 0 ) then
			self:SetVerticalScroll(math.max(current - distance, 0));
		else
			self:SetVerticalScroll(math.min(current + distance, maximum));
		end
	end);

	local slider = CreateFrame("Slider", nil, window);
	slider:SetOrientation("VERTICAL");
	slider:SetPoint("TOPLEFT", scroll, "TOPRIGHT", 8, 0);
	slider:SetPoint("BOTTOMRIGHT", scroll, "BOTTOMRIGHT", 26, 0);
	slider:SetMinMaxValues(0, math.max(content:GetHeight() - scroll:GetHeight(), 0));
	slider:SetValueStep(LOGIN_SCENE_PICKER_ROW_HEIGHT);
	slider:SetThumbTexture([[Interface\Buttons\UI-ScrollBar-Knob]]);
	slider:SetScript("OnValueChanged", function(self, value)
		scroll:SetVerticalScroll(value);
	end);
	scroll:SetScript("OnVerticalScroll", function(_, offset)
		if ( math.abs(slider:GetValue() - offset) > 0.5 ) then
			slider:SetValue(offset);
		end
	end);

	selectionLabel = window:CreateFontString(nil, "OVERLAY", "GlueFontNormal");
	selectionLabel:SetPoint("TOPLEFT", scroll, "TOPRIGHT", 36, -8);
	selectionLabel:SetWidth(235);
	selectionLabel:SetJustifyH("LEFT");
	selectionLabel:SetText("Previewing: Wrath of the Lich King");

	local liveNote = window:CreateFontString(nil, "OVERLAY", "GlueFontNormalSmall");
	liveNote:SetPoint("TOPLEFT", selectionLabel, "BOTTOMLEFT", 0, -18);
	liveNote:SetWidth(230);
	liveNote:SetJustifyH("LEFT");
	liveNote:SetText("Select a scene to preview it. The login controls remain available "..
		"after you close this dialog.");

	local apply = CreateFrame("Button", nil, window, "GlueButtonSmallTemplateBlue");
	apply:SetSize(150, 38);
	apply:SetPoint("BOTTOMRIGHT", window, "BOTTOMRIGHT", -22, 18);
	apply:SetText("APPLY");
	apply:SetScript("OnClick", function()
		if ( LOGIN_SCENE_PICKER_PENDING ) then
			LOGIN_SCENE_PICKER_COMMITTED = LOGIN_SCENE_PICKER_PENDING;
		end
		LoginScenePicker_SaveSession();
		overlay:Hide();
		if ( LOGIN_SCENE_PICKER_RESTORE_FOCUS ) then
			LOGIN_SCENE_PICKER_RESTORE_FOCUS:SetFocus();
			LOGIN_SCENE_PICKER_RESTORE_FOCUS = nil;
		end
	end);

	local cancel = CreateFrame("Button", nil, window, "GlueButtonSmallTemplateBlue");
	cancel:SetSize(150, 38);
	cancel:SetPoint("BOTTOMLEFT", window, "BOTTOMLEFT", 22, 18);
	cancel:SetText("CANCEL");
	cancel:SetScript("OnClick", function()
		LoginScenePicker_Cancel(true);
		LoginScenePicker_RefreshRows(rows, LOGIN_SCENE_PICKER_PENDING, selectionLabel);
	end);

	overlay:SetScript("OnShow", function()
		LOGIN_SCENE_PICKER_PENDING = LOGIN_SCENE_PICKER_COMMITTED;
		LoginScenePicker_Apply(LOGIN_SCENE_PICKER_PENDING);
		LoginScenePicker_RefreshRows(rows, LOGIN_SCENE_PICKER_PENDING, selectionLabel);
	end);
end

LOGIN_SCENE_PICKER_LOADING_SETTINGS = true
LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED = false

function LoginScenePicker_GetSavedData()
    local saved = GetSavedAccountName() or ""
    if GetCVar then
        local cvarOK, cvarValue = pcall(GetCVar, "accountName")
        if cvarOK and cvarValue and cvarValue ~= "" then
            if string.find(cvarValue, "#&|&#", 1, true) or saved == "" then
                saved = cvarValue
            end
        end
    end
    if saved == "" then
        return "", "", "0", ""
    end
    local fields = string_explode(saved, "#&|&#")
    return fields[1] or "", fields[2] or "", fields[3] or "0", fields[4] or ""
end

function LoginScenePicker_SaveSession()
    if LOGIN_SCENE_PICKER_LOADING_SETTINGS then
        return false
    end
    if not (AccountLoginAccountEdit and AccountLoginPasswordEdit and AccountLoginSaveAccountName) then
        return false
    end

    local accountName = AccountLoginAccountEdit:GetText() or ""
    local password = AccountLoginPasswordEdit:GetText() or ""
    local saveAccount = AccountLoginSaveAccountName:GetChecked() and accountName ~= ""
    local savePassword = saveAccount and AccountLoginSavePassword
        and AccountLoginSavePassword:GetChecked() and LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED
    local autoLogin = savePassword and AccountLoginAutoLogin and AccountLoginAutoLogin:GetChecked()

    if not saveAccount then
        accountName = ""
        password = ""
    elseif not savePassword then
        password = ""
    end

    local autoLoginValue = autoLogin and "1" or "0"
    local sceneID = LOGIN_SCENE_PICKER_COMMITTED or "ww"
    local saved = accountName.."#&|&#"..password.."#&|&#"..autoLoginValue.."#&|&#"..sceneID
    pcall(SetSavedAccountName, saved)
    if GetCVar and SetCVar then
        local cvarReadOK = pcall(GetCVar, "accountName")
        if cvarReadOK then
            pcall(SetCVar, "accountName", saved)
        end
    end
    local savedNameOK, savedName = pcall(GetSavedAccountName)
    if savedNameOK and savedName == saved then
        return true
    end
    if GetCVar then
        local cvarOK, cvarValue = pcall(GetCVar, "accountName")
        return cvarOK and cvarValue == saved
    end
    return false
end

local LoginScenePickerOriginalOnShow = AccountLogin_OnShow;
function AccountLogin_OnShow(self)
    LOGIN_SCENE_PICKER_LOADING_SETTINGS = true
    LoginScenePickerOriginalOnShow(self)

    local accountName, password, autoLogin, sceneID = LoginScenePicker_GetSavedData()
    if AccountLoginAccountEdit then
        AccountLoginAccountEdit:SetText(accountName)
    end
    if AccountLoginPasswordEdit then
        AccountLoginPasswordEdit:SetText(password)
    end
    LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED = accountName ~= "" and password ~= ""

    if AccountLoginSaveAccountName then
        AccountLoginSaveAccountName:SetChecked(accountName ~= "" and 1 or 0)
    end
    if AccountLoginSavePassword then
        AccountLoginSavePassword:SetChecked(LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED and 1 or 0)
        if accountName ~= "" then
            AccountLoginSavePasswordText:Show()
            AccountLoginSavePassword:Show()
        else
            AccountLoginSavePasswordText:Hide()
            AccountLoginSavePassword:Hide()
        end
    end
    if AccountLoginAutoLogin then
        local canAutoLogin = LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED and autoLogin == "1"
        AccountLoginAutoLogin:SetChecked(canAutoLogin and 1 or 0)
        if LOGIN_SCENE_PICKER_PASSWORD_CONFIRMED then
            AccountLoginAutoLoginText:Show()
            AccountLoginAutoLogin:Show()
        else
            AccountLoginAutoLoginText:Hide()
            AccountLoginAutoLogin:Hide()
        end
    end

    if LoginScenePicker_FindScene(sceneID) then
        LOGIN_SCENE_PICKER_COMMITTED = sceneID
    end
    if autoLogin == "1" and accountName ~= "" and password ~= "" then
        LoginState.autoLoginAttempted = true
        LoginState.autoLoginTimer = 0
        LoginState.autoLoginDelay = Config.AUTO_LOGIN_DELAY
    else
        LoginState.autoLoginTimer = nil
    end
    LOGIN_SCENE_PICKER_LOADING_SETTINGS = false
    LOGIN_SCENE_PICKER_PENDING = LOGIN_SCENE_PICKER_COMMITTED
    LoginScenePicker_Apply(LOGIN_SCENE_PICKER_COMMITTED)
end

local LoginScenePickerOriginalOnHide = AccountLogin_OnHide;
function AccountLogin_OnHide(self)
    if ( LoginScenePickerDialog and LoginScenePickerDialog:IsShown() ) then
        LoginScenePicker_Cancel();
    else
        LOGIN_SCENE_PICKER_PENDING = LOGIN_SCENE_PICKER_COMMITTED;
    end
    -- Do not persist from OnHide. The glue transition may already have changed
    -- edit/checkbutton state; saving here can overwrite a good explicit login
    -- save with blanks. Noa's reference implementation persists from the login
    -- action and reads it on the next OnShow, so keep teardown side-effect free.
    LoginScenePickerOriginalOnHide(self);
end

local LoginScenePickerOriginalOnKeyDown = AccountLogin_OnKeyDown;
function AccountLogin_OnKeyDown(key)
    if ( LoginScenePickerDialog and LoginScenePickerDialog:IsShown() ) then
        if ( key == "ESCAPE" ) then
            LoginScenePicker_Cancel(true);
        end
        return;
    end
    LoginScenePickerOriginalOnKeyDown(key);
end

local LoginScenePickerOriginalOnLoad = AccountLogin_OnLoad;
function AccountLogin_OnLoad(self)
    LoginScenePickerOriginalOnLoad(self);
    LoginScenePicker_Build();
end
