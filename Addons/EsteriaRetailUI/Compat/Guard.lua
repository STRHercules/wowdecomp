-- Notes the globals that exist before this add-on loads; Compat\Report.lua lists those it has written since.
local stock = {}
for name in pairs(_G) do stock[name] = true end
EsteriaRetailUI = { stock = stock }
