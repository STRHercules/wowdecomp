-- Retail events the 3.3.5a engine never sends (BN_*, CLUB_*, SOCIAL_QUEUE_* ...): frames that register for them are
-- remembered here, and the providers deliver them with EsteriaRetailUI.Fire(event, ...).
local registered = {} -- event -> { [frame] = true } (weak keys: frames are never released, but stay tidy)

-- Post-hooks, never replacements: a method this add-on wrote is tainted, so every Blizzard or built-in caller of
-- RegisterEvent/UnregisterEvent ran as EsteriaRetailUI from then on, and the Esteria Inventory's bag item use was
-- forbidden. hooksecurefunc keeps the stock method secure (unknown events are ignored by the engine, not errors).
local function track(methods)
	if not methods.RegisterEvent or methods.retailEventsTracked then return end
	methods.retailEventsTracked = true
	hooksecurefunc(methods, "RegisterEvent", function(self, event)
		if type(event) == "string" then
			registered[event] = registered[event] or setmetatable({}, { __mode = "k" })
			registered[event][self] = true
		end
	end)
	hooksecurefunc(methods, "UnregisterEvent", function(self, event)
		if registered[event] then registered[event][self] = nil end
	end)
	hooksecurefunc(methods, "UnregisterAllEvents", function(self)
		for _, frames in pairs(registered) do frames[self] = nil end
	end)
end
for _, methods in pairs(EsteriaRetailUI.widgetTypes) do track(methods) end

function EsteriaRetailUI.Fire(event, ...)
	for frame in pairs(registered[event] or {}) do
		local handler = frame:GetScript("OnEvent")
		if handler then
			local ok, err = pcall(handler, frame, event, ...)
			if not ok then geterrorhandler()(err) end
		end
	end
end

-- 3.3.5a has no GLOBAL_MOUSE_DOWN / GLOBAL_MOUSE_UP: menus and popups rely on them to close, so send them by polling.
do
	local pressed, watcher = {}, CreateFrame("Frame")
	watcher:SetScript("OnUpdate", function()
		for _, button in ipairs({ "LeftButton", "RightButton" }) do
			local down = IsMouseButtonDown(button) and true or false
			if down ~= (pressed[button] or false) then
				pressed[button] = down
				if EsteriaRetailUI.debugMouse and down then
					local focus = GetMouseFocus()
					DEFAULT_CHAT_FRAME:AddMessage("mouse " .. button .. " focus=" .. tostring(focus and (focus:GetName() or focus:GetObjectType())) .. " menu=" .. tostring(RetailMenu and RetailMenu.GetManager and RetailMenu.GetManager():GetOpenMenu() ~= nil))
				end
				EsteriaRetailUI.Fire(down and "GLOBAL_MOUSE_DOWN" or "GLOBAL_MOUSE_UP", button)
			end
		end
	end)
end
