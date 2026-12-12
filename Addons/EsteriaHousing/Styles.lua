-- Esteria housing: the house style browser, opened from the World Home window and the Plot window. Every style as a tile with
-- its 3D model, under tabs by category. A style's category is the last field of the "whstyle" records (H.styleCategory,
-- WorldHome.lua fills it); its model is World\Esteria\Houses\Preview\<style>.m2 (wowdecomp Tools/ArcadeProp build.py and
-- previews.py write them).

if not EsteriaHousing_IsAvailable or not EsteriaHousingUI or not EsteriaHousingUI.Kit then return end
local H = EsteriaHousingUI
local K = H.Kit

local COLS, ROWS, TILE, GAP = 3, 3, 140, 6
local PER_PAGE = COLS * ROWS
H.styleCategory = {}

local W = K.Window("EsteriaHousingStyles", COLS * (TILE + GAP) + 44, ROWS * (TILE + GAP) + 190, "Interface\\Icons\\INV_Misc_Map02")
W:SetPoint("CENTER", 0, 20)
W:SetFrameStrata("DIALOG") -- over the window that opened it
W.title:SetText("House Styles")
local box = K.Inset(W, K.BOX_TOP, 46)

local open -- what it was opened with: see H.OpenStyles
local category, page = nil, 1 -- nil: all

-- by name, sizes small to large
local SIZES = { ["(Small)"] = "1", ["(Medium)"] = "2", ["(Large)"] = "3" }
local function SortName(name) return (name:gsub("%(%a+%)$", SIZES)) end
local function Shown()
  local list = {}
  for _, st in ipairs(open.styles) do
    if not category or H.styleCategory[st.id] == category then list[#list + 1] = st end
  end
  table.sort(list, function(a, b) return SortName(a.name) < SortName(b.name) end)
  if open.own and not category then table.insert(list, 1, { id = 0, name = "Its own look", model = open.own }) end
  return list
end

local tiles = {}
for i = 1, PER_PAGE do
  local t = CreateFrame("Button", nil, box)
  t:SetSize(TILE, TILE)
  t:SetPoint("TOPLEFT", 8 + (i - 1) % COLS * (TILE + GAP), -8 - math.floor((i - 1) / COLS) * (TILE + GAP))
  H.Atlas(t:CreateTexture(nil, "BORDER"), "house-chest-list-item-default"):SetAllPoints()
  t.picked = H.Atlas(t:CreateTexture(nil, "ARTWORK"), "house-chest-list-item-active")
  t.picked:SetAllPoints(); t.picked:SetBlendMode("ADD")
  t.model = CreateFrame("Model", nil, t)
  t.model:SetPoint("TOPLEFT", 6, -6); t.model:SetPoint("BOTTOMRIGHT", -6, 30)
  t.name = t:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall")
  t.name:SetPoint("BOTTOMLEFT", 8, 6); t.name:SetPoint("BOTTOMRIGHT", -8, 6); t.name:SetHeight(24)
  -- framed once loaded, then turning while the mouse is on its tile
  t.model:SetScript("OnUpdate", function(self, elapsed)
    if self.waiting then
      if not RetailModelFit or not RetailModelFit(self, 1.15) then return end
      self.waiting, self.facing = nil, 0
    end
    if t:IsMouseOver() then self.facing = self.facing + elapsed * 0.9; self:SetFacing(self.facing) end
  end)
  t:SetScript("OnClick", function(self)
    PlaySound("igMainMenuOptionCheckBoxOn")
    W:Hide()
    open.pick(self.style)
  end)
  tiles[i] = t
end

local pageText = W:CreateFontString(nil, "OVERLAY", "GameFontHighlightSmall"); pageText:SetPoint("BOTTOM", 0, 24)
local function Turn(step) page = page + step; H.RedrawStyles() end
local prev = K.Button(W, "<", 28); prev:SetPoint("RIGHT", pageText, "LEFT", -10, 0)
prev:SetScript("OnClick", function() Turn(-1) end)
local nextButton = K.Button(W, ">", 28); nextButton:SetPoint("LEFT", pageText, "RIGHT", 10, 0)
nextButton:SetScript("OnClick", function() Turn(1) end)
box:EnableMouseWheel(true)
box:SetScript("OnMouseWheel", function(_, delta) Turn(-delta) end)

-- the tabs: All, then each category in the order the styles name them
local tabs = {}
local function DrawTabs()
  local names, seen = { "All" }, {}
  for _, st in ipairs(open.styles) do
    local c = H.styleCategory[st.id]
    if c and not seen[c] then seen[c] = true; names[#names + 1] = c end
  end
  if category and not seen[category] then category = nil end
  for i = #tabs + 1, #names do
    local b = CreateFrame("Button", "EsteriaHousingStylesTab" .. i, W, "OptionsFrameTabButtonTemplate")
    b:SetID(i)
    if i == 1 then b:SetPoint("BOTTOMLEFT", box, "TOPLEFT", 6, -2) else b:SetPoint("LEFT", tabs[i - 1], "RIGHT", -14, 0) end
    b:SetScript("OnClick", function(self)
      PlaySound("igCharacterInfoTab")
      category, page = self.category, 1
      H.RedrawStyles()
    end)
    tabs[i] = b
  end
  W.numTabs = #tabs
  for i, b in ipairs(tabs) do
    b.category = i > 1 and names[i] or nil
    K.Show(b, names[i] ~= nil)
    if names[i] then b:SetText(names[i]); PanelTemplates_TabResize(b, 0) end
    if names[i] and b.category == category then PanelTemplates_SetTab(W, i) end
  end
end

function H.RedrawStyles()
  if not open or not W:IsShown() then return end
  DrawTabs()
  local list = Shown()
  local pages = math.max(1, math.ceil(#list / PER_PAGE))
  page = math.max(1, math.min(page, pages))
  for i, t in ipairs(tiles) do
    local st = list[(page - 1) * PER_PAGE + i]
    K.Show(t, st ~= nil)
    if st then
      t.style = st.id
      t.name:SetText(st.name)
      K.Show(t.picked, st.id == open.picked)
      local model = st.model or st.id
      if t.shown ~= model then
        t.shown = model
        t.model:ClearModel()
        t.model:SetModel("World\\Esteria\\Houses\\Preview\\" .. model .. ".m2")
        t.model.waiting = true
      end
    end
  end
  W.status:SetText(#list .. " styles")
  pageText:SetText(page .. " / " .. pages)
  if page > 1 then prev:Enable() else prev:Disable() end
  if page < pages then nextButton:Enable() else nextButton:Disable() end
end

-- o: styles = { { id, name } }, picked = the style in use, own = the style "Its own look" shows (nil: no such tile),
-- pick = function(style) called with the one clicked (0: its own look)
function H.OpenStyles(o)
  open = o
  W:Show()
  -- open at the page with the one in use
  for i, st in ipairs(Shown()) do if st.id == o.picked then page = math.ceil(i / PER_PAGE) end end
  H.RedrawStyles()
  if not next(H.styleCategory) and H.AskWorldHome then H.AskWorldHome() end -- the answer redraws the tabs
end
