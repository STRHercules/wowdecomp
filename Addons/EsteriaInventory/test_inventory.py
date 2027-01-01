"""Lua smoke check for EsteriaInventory with UI mocks: login, every options section and style, list view and the
backpack tooltip run without errors. Does not prove in-game rendering."""
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).resolve().parent

MOCKS = r'''
unpack = unpack or table.unpack; tinsert = table.insert; wipe = function(t) for k in pairs(t) do t[k] = nil end end
UISpecialFrames, SlashCmdList, StaticPopupDialogs = {}, {}, {}
local methods = {}
function methods:SetText(t) self.text = t end
function methods:GetText() return rawget(self, "text") or "" end
function methods:GetName() return rawget(self, "_name") end
function methods:GetParent() return rawget(self, "parent") end
function methods:SetParent(p) self.parent = p end
function methods:GetWidth() return 120 end
function methods:GetHeight() return 14 end
function methods:GetScale() return 1 end
function methods:GetEffectiveScale() return 1 end
function methods:GetLeft() return 100 end
function methods:GetCenter() return 50, 50 end
function methods:GetTop() return 600 end
function methods:GetPoint() return "CENTER", nil, "CENTER", 0, 0 end
function methods:GetFrameLevel() return 1 end
function methods:SetID(id) self.id = id end
function methods:GetID() return rawget(self, "id") or 0 end
function methods:GetValue() return rawget(self, "value") or 0 end
function methods:Show() local was = rawget(self, "shown"); self.shown = true
  local s = rawget(self, "scripts"); if not was and s and s.OnShow then s.OnShow(self) end end
function methods:Hide() local was = rawget(self, "shown"); self.shown = false
  local s = rawget(self, "scripts"); if was and s and s.OnHide then s.OnHide(self) end end
function methods:IsShown() return rawget(self, "shown") end
function methods:SetScript(k, f) self.scripts = rawget(self, "scripts") or {}; self.scripts[k] = f end
function methods:GetScript(k) local s = rawget(self, "scripts"); return s and s[k] end
function methods:HookScript(k, f)
  local s = rawget(self, "scripts") or {}; self.scripts = s
  local old = s[k]; s[k] = function(...) if old then old(...) end f(...) end
end
function methods:RegisterEvent(e) self.events = rawget(self, "events") or {}; self.events[e] = true end
function methods:CreateTexture() return New("Texture") end
function methods:CreateFontString() return New("FontString") end
function methods:SetThumbTexture() self.thumb = New("Texture") end
function methods:GetThumbTexture() return rawget(self, "thumb") end
function methods:SetValue(v) self.value = v
  local s = rawget(self, "scripts"); if s and s.OnValueChanged then s.OnValueChanged(self, v) end end
function methods:Click(button) local s = rawget(self, "scripts"); if s and s.OnClick then s.OnClick(self, button or "LeftButton") end end
frames = {}
function New(kind, name, parent)
  local f = setmetatable({ kind = kind, _name = name, parent = parent, shown = true },
    { __index = function(_, k)
      -- Like a real frame: API methods (capitalised) exist, plain fields start out nil.
      return methods[k] or (type(k) == "string" and k:match("^%u") and function() end) or nil
    end })
  if name then _G[name] = f end
  frames[#frames + 1] = f
  return f
end
function CreateFrame(kind, name, parent, template)
  local f = New(kind, name, parent)
  if name then for _, part in ipairs({ "IconTexture", "Count", "Cooldown", "Text", "Left", "Middle", "Right" }) do
    New("Texture", name .. part) end end
  return f
end
UIParent = New("Frame", "UIParent"); GameTooltip = New("GameTooltip"); ColorPickerFrame = New("Frame")
MainMenuBarBackpackButton = New("Button", "MainMenuBarBackpackButton")
New("FontString", "MainMenuBarBackpackButtonCount")
function MainMenuBarBackpackButton_UpdateFreeSlots() MainMenuBarBackpackButtonCount:SetText("(23)") end
function hooksecurefunc(name, hook)
  local original = _G[name]; _G[name] = function(...) original(...); hook(...) end
end
function PlaySound() end
function GetTime() return clock or 0 end
function UnitName() return "Zach" end
function GetMoney() return 1000 end
function GetCoinTextureString(v) return tostring(v) end
function GetItemQualityColor() return 1, 1, 1, "ffffffff" end
function GetBindingKey() return "B" end
function GetItemCooldown() return 0, 0, 0 end
function CooldownFrame_SetTimer() end
function SetItemButtonTexture() end
function SetItemButtonCount(button, count) button.count = count end
function SetItemButtonDesaturated() end
function GetContainerNumSlots() return 0 end
function IsShiftKeyDown() return false end
function SendAddonMessage() end
function EsteriaInventory_Request() return nil end
DEFAULT_CHAT_FRAME = New("Frame")
function StaticPopup_Show() end
function GetCursorInfo() return nil end
function GetMouseFocus() return nil end
function IsAltKeyDown() return false end
function IsControlKeyDown() return false end
function CursorHasItem() return false end
function ClearCursor() end
function GetCurrentGuildBankTab() return 1 end
function GetNumGuildBankTabs() return 0 end
function IsGuildLeader() return false end
'''

DRIVE = r'''
local events
for _, f in ipairs(frames) do
  local s = rawget(f, "events")
  if s and s.PLAYER_LOGIN then events = f end
end
events.scripts.OnEvent(events, "PLAYER_LOGIN")
local inv = EsteriaInventory
-- A carried snapshot as the server would deliver it.
inv.active = true
inv.snaps[0] = { rows = { { guid = 1, entry = 4306, count = 20, digital = true, bag = 0, slot = 0, quality = 1,
  favorite = false, tag = "", split = false, name = "Silk Cloth", icon = "INV_Fabric_Silk_01", inventoryType = 0,
  link = "item:4306", durability = 0, maxDurability = 0 } },
  revision = 1, offset = 0, total = 1, used = 121, capacity = 1024, active = true }
inv.snapshot = inv.snaps[0]
inv:Render()
local options = EsteriaInventoryOptionsFrame
assert(options, "options window was not built")
options:Show()
-- Click every button and move every slider in the options window, twice (toggles go on and back off).
local clicked = 0
for pass = 1, 2 do
  for _, f in ipairs(frames) do
    local s = rawget(f, "scripts")
    local inside, node = false, f
    while node do if node == options then inside = true end; node = rawget(node, "parent") end
    if inside and s and s.OnClick then s.OnClick(f, "LeftButton"); clicked = clicked + 1 end
    if inside and s and s.OnValueChanged then s.OnValueChanged(f, 1) end
  end
end
for _, key in ipairs({ "esteria", "midnight", "verdant", "crimson", "frost", "minimal", "classic" }) do
  EsteriaInventoryDB.style = key
  inv:Apply(); inv:Render()
end
EsteriaInventoryDB.accent = { 0.2, 0.9, 0.4 }; inv:Apply()
EsteriaInventoryDB.viewMode = "list"; inv:Apply(); inv:Render()
EsteriaInventoryDB.viewMode = "grid"; EsteriaInventoryDB.showBar = false; EsteriaInventoryDB.showStatus = false
inv:Apply()
assert(inv:FooterHeight() == 12 + 30 + 22, "footer height without bar and help line: " .. inv:FooterHeight())
-- Backpack tooltip shows storage usage.
clock = 1; events.scripts.OnUpdate(events, 0.3)
local enter = MainMenuBarBackpackButton.scripts.OnEnter
assert(enter, "backpack tooltip not hooked")
local lines = {}
GameTooltip.AddLine = function(_, text) lines[#lines + 1] = text end
GameTooltip.SetText = function(_, text) lines[#lines + 1] = text end
enter(MainMenuBarBackpackButton)
assert(lines[2] == "121 / 1024 slots used", tostring(lines[2]))
-- So does the number on the button, and the stock refresh must not bring the physical count back.
MainMenuBarBackpackButton_UpdateFreeSlots()
assert(MainMenuBarBackpackButtonCount:GetText() == "(903)", MainMenuBarBackpackButtonCount:GetText())
-- Continuous scrolling: moves inside the fetched block are local; leaving it asks the server once.
local requests = {}
EsteriaInventory_Request = function(action, revision, guid, count, offset)
  requests[#requests + 1] = { action = action, count = count, offset = offset }; return nil
end
inv.serverReady = true
EsteriaInventoryDB.scrollMode, EsteriaInventoryDB.viewMode = true, "list"
EsteriaInventoryDB.showBar, EsteriaInventoryDB.showStatus = true, true
inv:Apply()
local rows = {}
for i = 1, 255 do rows[i] = { guid = i, entry = 4306, count = 1, digital = true, bag = 0, slot = 0, quality = 1,
  favorite = false, tag = "", split = false, name = "Item " .. i, icon = "x", inventoryType = 0, link = "item:4306",
  durability = 0, maxDurability = 0 } end
inv.snaps[0] = { rows = rows, revision = 1, offset = 0, total = 600, used = 600, capacity = 1024, active = true }
inv.snapshot = inv.snaps[0]; inv.viewOffset = 0; inv.targetOffset = nil
inv:Render()
local step = inv:Step()
inv:Scroll(step * 3)
assert(#requests == 0, "a scroll inside the block asked the server")
assert(inv.buttons[1].row == rows[step * 3 + 1], "view did not move locally")
inv:Scroll(400)
assert(#requests == 1 and requests[1].count == 255, "leaving the block should ask once for a full block")
assert(requests[1].offset > 0 and requests[1].offset <= inv.viewOffset, "block should start at or before the view")
EsteriaInventory_Request = function() return nil end
-- Physical tiles: plain right-click runs the bag template's own (secure) OnClick on the real slot; anything the
-- addon handles parks the template on an empty bag, then PostClick restores the IDs and runs the addon click.
function GetContainerItemInfo() return nil end
function ContainerFrame_UpdateCooldown() end
local menuLines, buildMenu = {}, nil
UIDROPDOWNMENU_MAXBUTTONS = 24
for i = 1, 24 do New("Button", "DropDownList1Button" .. i):Hide() end
function UIDropDownMenu_Initialize(_, build) buildMenu = build end
function UIDropDownMenu_AddButton(info)
  menuLines[#menuLines + 1] = info
  local line = _G["DropDownList1Button" .. #menuLines]; line:SetText(info.text); line:Show()
end
function CloseDropDownMenus()
  for i = 1, 24 do
    local line = _G["DropDownList1Button" .. i]; line:Hide()
    for _, f in ipairs(frames) do if f:GetParent() == line then f:Hide() end end -- like the client's OnHide for children
  end
  menuLines = {}
end
function ToggleDropDownMenu() CloseDropDownMenus(); buildMenu(nil, 1) end
function DressUpItemLink() end
local targeting = false
function SpellIsTargeting() return targeting end
function SpellCanTargetItem() return targeting end
function IsModifierKeyDown() return IsShiftKeyDown() or IsControlKeyDown() or IsAltKeyDown() end
local used, handled = {}, {}
function ContainerFrameItemButton_OnClick(b, mouse) handled[#handled + 1] = b:GetParent():GetID() end
EsteriaInventoryDB.scrollMode, EsteriaInventoryDB.contextMenu = false, false
inv.view = 0
inv.snaps[0] = { rows = { { guid = 7, entry = 965001, count = 3, digital = false, bag = 2, slot = 5, quality = 1,
  favorite = false, tag = "", split = false, name = "Poke Ball", icon = "x", inventoryType = 0, link = "item:965001",
  durability = 0, maxDurability = 0 } }, revision = 2, offset = 0, total = 1, used = 1, capacity = 1024, active = true }
inv.snapshot = inv.snaps[0]; inv:Render()
local tile = inv.buttons[1]
assert(tile:GetParent():GetID() == 2 and tile:GetID() == 5, "tile not pointed at bag 2 slot 5")
assert(tile:GetScript("OnClick") == nil, "tiles must keep the template's OnClick")
local function press(mouse)
  local s = tile.scripts
  s.PreClick(tile, mouse); used[#used + 1] = tile:GetParent():GetID(); s.PostClick(tile, mouse)
end
press("RightButton")
assert(used[1] == 2 and #handled == 0, "plain right-click should be left to the secure template")
EsteriaInventoryDB.contextMenu = true; press("RightButton"); EsteriaInventoryDB.contextMenu = false
assert(used[2] == 99 and tile:GetParent():GetID() == 2 and tile.count == 3, "context-menu click should park and restore")
-- Using or disenchanting from the menu goes through the buttons laid over its lines, not the shared dropdown.
do
  local did, useItem = {}, UseContainerItem
  UseContainerItem = function(bag, slot) did[#did + 1] = "use" .. bag .. ":" .. slot end
  EsteriaInventory_TargetItem = function(bag, slot) did[#did + 1] = "target" .. bag .. ":" .. slot end
  CastSpellByName = function(name) did[#did + 1] = name; targeting = true end
  local function over(label)
    for _, f in ipairs(frames) do
      local holder = f.kind == "Button" and f:GetParent()
      local line = holder and holder:IsShown() and holder:GetParent()
      if line and line:GetText() == label and f:GetScript("PostClick") then return f end
    end
  end
  local function choose(label)
    inv:OpenMenu(tile); local b = assert(over(label), "nothing over " .. label)
    b.scripts.OnClick(b); b.scripts.PostClick(b); targeting = false
  end
  choose("Use")
  assert(#did == 1 and did[1] == "use2:5", "menu Use should use bag 2 slot 5")
  local row = tile.row
  tile.row = setmetatable({ inventoryType = 13, quality = 3 }, { __index = row })
  did = {}; choose("Disenchant")
  assert(did[1] == "Disenchant" and did[2] == "target2:5", "menu Disenchant should cast, then pick the item")
  tile.row = setmetatable({ digital = true }, { __index = row }); inv:OpenMenu(tile)
  assert(not over("Use"), "a stored item is used by the server")
  CloseDropDownMenus(); tile.row, UseContainerItem = row, useItem
end
IsControlKeyDown = function() return true end; press("RightButton"); IsControlKeyDown = function() return false end
assert(used[3] == 99 and #handled == 0, "ctrl-click should stay with the addon (dress up)")
-- A spell waiting for an item (Disenchant) takes a stored item out and is then pointed at it in the bag.
do
  local physical, target, spent = inv.Physical, EsteriaInventory_TargetItem
  inv.Physical = function(_, row, fn) spent = row.guid; fn(1, 4) end
  EsteriaInventory_TargetItem = function(bag, slot) spent = spent .. ":" .. bag .. ":" .. slot end
  local row = tile.row; tile.row = setmetatable({ guid = 9, digital = true }, { __index = row })
  targeting = true; press("LeftButton"); targeting = false
  assert(spent == "9:1:4", "a targeting spell should reach the withdrawn item")
  tile.row, inv.Physical, EsteriaInventory_TargetItem = row, physical, target
end
-- Dragging. A stored item has no cursor item: it leaves storage only for a frame that accepts it, then lands there.
local sent, put = {}, {}
EsteriaInventory_Request = function(action, _, guid, _, _, _, _, _, _, scope)
  sent[#sent + 1] = { action = action, guid = guid, scope = scope }; return #sent
end
GetMouseFocus = function() return focus end
PickupContainerItem = function(bag, slot) put[#put + 1] = "pick" .. bag .. ":" .. slot end
local function item(guid, digital, bag, slot)
  return { guid = guid, entry = 900 + guid, count = 1, digital = digital, bag = bag, slot = slot, quality = 2,
    favorite = false, tag = "", split = false, name = "Blade", icon = "x", inventoryType = 13, link = "item:1",
    durability = 0, maxDurability = 0 }
end
EsteriaInventoryDB.autoSort, inv.pending = true, nil
inv:Deliver({ rows = { item(1, true, 0, 0), item(2, false, 0, 3) }, revision = 5, offset = 0, total = 2, used = 2,
  capacity = 1024, active = true, message = "" }, 0)
local function drag(target) focus = target; tile.scripts.OnDragStart(tile); tile.scripts.OnDragStop(tile) end
sent, inv.pending = {}, nil
drag(nil); drag(New("Frame"))
assert(#sent == 0, "dropping a stored item on the world must not withdraw it")
local gear = New("Button"); gear:SetScript("OnReceiveDrag", function(f) put[#put + 1] = f == gear and "gear" or "?" end)
drag(New("Texture", nil, gear))
assert(#sent == 1 and sent[1].action == 3 and sent[1].guid == 1, "a gear slot should withdraw the item")
GetContainerNumSlots = function(bag) return bag == 0 and 4 or 0 end
GetContainerItemLink = function(bag, slot) return slot == 4 and "item:901" or nil end
inv:Deliver({ request = 1, rows = { item(2, false, 0, 3) }, revision = 6, offset = 0, total = 1, used = 1,
  capacity = 1024, active = true, message = "" }, 0)
assert(table.concat(put, " ") == "pick0:4 gear", "withdrawn item should land on the slot: " .. table.concat(put, " "))
-- A carried item dropped on the bank window is banked; dropped on its own window it is just released.
local bank, cleared = nil, 0
for _, f in ipairs(frames) do if rawget(f, "window") and f.window.scope == 1 then bank = f.window end end
assert(bank, "no bank window")
CursorHasItem = function() return true end
GetCursorInfo = function() return "item", 902 end
GetContainerItemInfo = function(bag, slot) if slot == 3 then return "x", 1, 1 end return nil end
ClearCursor = function() cleared = cleared + 1 end
sent, put, inv.pending = {}, {}, nil
bank:DropCursor()
assert(#sent == 1 and sent[1].action == 1 and sent[1].guid == 2 and sent[1].scope == 1 and cleared == 1, "bank drop")
inv.pending = nil; inv:DropCursor()
assert(#sent == 1 and #put == 0 and cleared == 2, "dropping a carried item at home should only clear the cursor")
-- An item from elsewhere (a worn piece) goes to the first free bag slot.
GetCursorInfo = function() return "item", 555 end
inv:DropCursor()
assert(put[1] == "pick0:1", "worn item should land in a free slot")
-- With every slot taken the server is asked to make room instead of refusing.
GetContainerItemInfo = function() return "x", 1 end
PutItemInBackpack = function() put[#put + 1] = "backpack" end
inv:DropCursor()
assert(put[2] == "backpack", "a full bag should still accept the item")
CursorHasItem = function() return false end; GetMouseFocus = function() return nil end
SlashCmdList.ESTERIAINVENTORY("debug")
SlashCmdList.ESTERIAINVENTORY("reset")
return clicked
'''

lua = LuaRuntime()
lua.execute(MOCKS)
lua.execute((HERE / "EsteriaInventory.lua").read_text(encoding="utf-8"))
clicked = lua.execute(DRIVE)
assert clicked > 40, clicked
print(f"ok: {clicked} clicks across options, 7 styles, list view, footer, local scrolling, dragging and backpack tooltip")

# Startup after a loading screen: whichever reply goes missing or comes late, the inventory must come back by itself.
RESTART = r'''
return function(lose)
  local events
  for _, f in ipairs(frames) do local s = rawget(f, "events"); if s and s.PLAYER_LOGIN then events = f end end
  local inbox, hellos, activates, stock, id, zoned, current, logged = {}, 0, 0, 0, 0, false, nil, 0
  ToggleBackpack = function() stock = stock + 1 end
  EsteriaInventory_Log = function() logged = logged + 1 end
  SendAddonMessage = function()
    hellos = hellos + 1
    if zoned and hellos == 1 and lose == "hello" then return end
    inbox[#inbox + 1] = { at = clock + (zoned and hellos == 1 and lose == "late" and 9 or 0.1),
      "CHAT_MSG_ADDON", "ESTERIADI", "READY:1", "WHISPER", "Zach" }
  end
  EsteriaInventory_Request = function(action, _, _, _, _, category)
    id = id + 1
    if action == 8 then activates = activates + 1 end
    if zoned and lose == "activate" and activates == 1 then return id end
    if zoned then assert(category == 0, "a loading screen should return to the All tab") end
    inbox[#inbox + 1] = { at = clock + 0.1, "ESTERIA_INVENTORY_UPDATE", 0, 1, snapshot = { rows = {}, revision = 1,
      offset = 0, total = 0, used = 0, capacity = 256, active = true, message = "", request = id,
      specialTabs = true, hasKeys = true } }
    return id
  end
  EsteriaInventory_GetSnapshot = function() return current end
  local function fire(...) events.scripts.OnEvent(events, ...) end
  local function run(seconds)
    for _ = 1, seconds * 20 do
      clock = clock + 0.05
      local due = inbox; inbox = {}
      for _, m in ipairs(due) do
        if m.at <= clock then current = m.snapshot or current; fire(unpack(m)) else inbox[#inbox + 1] = m end
      end
      events.scripts.OnUpdate(events, 0.05)
    end
  end
  clock = 100; fire("PLAYER_LOGIN"); fire("PLAYER_ENTERING_WORLD"); run(5)
  assert(EsteriaInventory.active, "login")
  EsteriaInventory.category = 7
  fire("PLAYER_LEAVING_WORLD"); zoned, hellos, activates = true, 0, 0
  run(30); assert(hellos == 0, "nothing may be sent during the loading screen")
  fire("PLAYER_ENTERING_WORLD"); run(30)
  assert(EsteriaInventory.active, lose .. ": inventory did not come back")
  EsteriaInventory.frame:Hide(); ToggleBackpack()
  assert(stock == 0 and EsteriaInventory.frame:IsShown(), lose .. ": the bag key opened the stock bags")
  assert((logged > 0) == (lose ~= "nothing"), lose .. ": log lines " .. logged)
end
'''
for lose in ("nothing", "hello", "late", "activate"):
    fresh = LuaRuntime()
    fresh.execute(MOCKS)
    fresh.execute((HERE / "EsteriaInventory.lua").read_text(encoding="utf-8"))
    fresh.execute(RESTART)(lose)
print("ok: inventory restarts after a loading screen with a lost or late reply")
