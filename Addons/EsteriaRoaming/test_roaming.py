"""Behavior check for the roaming boss skulls with UI mocks; does not prove native rendering."""
import sys
from pathlib import Path
from lupa.lua51 import LuaRuntime

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "EsteriaCrates"))
from test_crates import MOCKS  # noqa: E402  shared frame/texture mocks

lua = LuaRuntime(unpack_returned_tuples=True)
lua.execute(MOCKS)
lua.execute(r'''
made = {}
local create = CreateFrame
function CreateFrame(...)
    local f = create(...)
    f.SetPoint = function(self, ...) self.at = { ... } end
    f.SetAlpha = function(self, a) self.alpha = a end
    made[#made + 1] = f
    return f
end
Minimap = CreateFrame("Frame"); Minimap.w = 140; function Minimap:GetZoom() return 0 end
WorldMapButton = CreateFrame("Frame"); WorldMapButton.w, WorldMapButton.h = 1000, 600
WorldMapTooltip = GameTooltip
rotate, facing = "0", 0
function GetCVar() return rotate end
function EsteriaHousing_GetPlayerPosition() return 100, 200, 0, facing end
function EsteriaShips_MapPoint(map, x) if x < 9000 then return 0.25, 0.5 end end
''')
lua.execute((HERE / "EsteriaRoaming.lua").read_text(encoding="utf-8"))
lua.execute(r'''
local driver = made[3]
local fire, tick = driver.scripts.OnEvent, function() driver.scripts.OnUpdate(driver, 0.1) end
local function near(a, b) assert(math.abs(a - b) < 0.01, a .. " ~= " .. b) end
local function send(x, y, sender) fire(driver, "CHAT_MSG_ADDON", "ERB", "9991065\t571\t" .. x .. "\t" .. y .. "\t-5\t73\tHrimgarn", "WHISPER", sender or "Tester") end

send(200, 200, "Someone"); assert(#made == 3, "another player cannot place a skull")
send(200, 200); tick()
local mini, world = made[4], made[5]
assert(mini.shown and world.shown and mini.alpha == 1)
near(mini.at[4], 0); near(mini.at[5], 100 * 140 / (466 + 2 / 3)) -- 100 yards north is up
near(world.at[4], 250); near(world.at[5], -300)

send(100, 100); tick(); assert(mini.at[4] > 0); near(mini.at[5], 0) -- lower y is east, right
rotate, facing = "1", 270; tick(); near(mini.at[4], 0); assert(mini.at[5] > 0) -- facing east puts it ahead
rotate = "0"
send(5000, 200); tick(); near(mini.at[5], 62); assert(mini.alpha == 0.6) -- far: on the rim
send(100, 200); tick(); near(mini.at[4], 0) -- standing on it
send(9500, 200); tick(); assert(not world.shown and mini.shown) -- not on the map being viewed

now = now + 11; tick(); assert(not mini.shown and not world.shown) -- silence: gone
send(200, 200); tick(); assert(mini.shown and #made == 5) -- same boss again reuses its pins
fire(driver, "PLAYER_ENTERING_WORLD"); tick(); assert(not mini.shown and not world.shown)
''')
print("roaming skulls: ok")
