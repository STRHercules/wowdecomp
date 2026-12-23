-- Lists every stock global and widget method this add-on has written (loaded last; DevHarness logs it, /ruitaint prints
-- it). There must be none: stock code reading a name an add-on wrote is tainted, and using an item, casting or
-- targeting from it is blocked. Post-hooks (hooksecurefunc) keep a name secure. Give a retail version its own Retail
-- name instead (Tools/RetailUI/isolate.py).
local ADDON = "EsteriaRetailUI"
local stock = EsteriaRetailUI.stock
EsteriaRetailUI.stock = nil

function EsteriaRetailUI.WrittenStockNames()
	local written = {}
	local function check(label, ...)
		local secure, owner = issecurevariable(...)
		if not secure and owner == ADDON then written[#written + 1] = label end
	end
	for name in pairs(stock) do
		if type(name) == "string" then check(name, name) end
	end
	for kind, names in pairs(EsteriaRetailUI.stockMethods) do
		for name in pairs(names) do check(kind .. ":" .. name, EsteriaRetailUI.widgetTypes[kind], name) end
	end
	table.sort(written)
	return written
end

local function summary()
	local written = EsteriaRetailUI.WrittenStockNames()
	return "EsteriaRetailUI wrote " .. #written .. " stock names" .. (#written > 0 and ": " .. table.concat(written, " ") or "")
end
if DevHarness_Log then DevHarness_Log(summary()) end

SLASH_ESTERIARUITAINT1 = "/ruitaint"
SlashCmdList["ESTERIARUITAINT"] = function() DEFAULT_CHAT_FRAME:AddMessage(summary()) end
