"""Stock TotemFrame.lua hides the totem timers while a pet is out, unless the class is Shaman or Death Knight. A Hero
can have both, so every new totem hid the ones already shown (forum report, 2026-12-30). They now sit right of the pet
frame, which keeps them clear of a second pet and of DragonUI, which moves the pet frame.

  python patch_totem_frame.py <stock TotemFrame.lua from patch-enUS.MPQ> <out>     # patches, then runs the check
"""
import sys
from pathlib import Path

OLD = '''		else
			TotemFrame:Hide();
			return;
		end
	elseif ( class == "DEATHKNIGHT" ) then
		TotemFrame:SetPoint("TOPLEFT", PlayerFrame, "TOPLEFT", 65, -55);
	end
'''
NEW = '''		else
			-- Esteria: a Hero can have totems and a pet; the totems go beside the pet frame, wherever that is.
			TotemFrame:SetPoint("TOPLEFT", PetFrame, "TOPRIGHT", 0, -4);
		end
	elseif ( class == "DEATHKNIGHT" ) then
		TotemFrame:SetPoint("TOPLEFT", PlayerFrame, "TOPLEFT", 65, -55);
	elseif ( class ~= "SHAMAN" ) then
		TotemFrame:SetPoint("TOPLEFT", PlayerFrame, "BOTTOMLEFT", 99, 38);   -- the TotemFrame.xml anchor
	end
'''

# Casts three totems the way the client reports them: an update event per slot.
CHECK = '''
local shown, point, pet, up = false, nil, false, {}
TotemFrame = { SetPoint = function(_, ...) point = { ... } end, Show = function() shown = true end,
               Hide = function() shown = false end, RegisterEvent = function() end }
PlayerFrame, PetFrame = {}, { IsShown = function() return pet end }
MAX_TOTEMS, TOTEM_PRIORITIES = 4, { 2, 1, 3, 4 }
UnitClass = function() return "Paladin", "PALADIN" end
CooldownFrame_SetTimer = function() end
GetTotemInfo = function(slot) return up[slot] ~= nil, "", 0, up[slot] or 0, "" end
for i = 1, 4 do
    local name, visible = "TotemFrameTotem" .. i, false
    _G[name] = { GetName = function() return name end, Show = function() visible = true end,
                 Hide = function() visible = false end, IsShown = function() return visible end, SetScript = function() end }
    for _, part in ipairs({ "IconTexture", "Duration", "IconCooldown" }) do
        _G[name .. part] = { SetTexture = function() end, Show = function() end, Hide = function() end }
    end
end
TotemFrame_Update()
pet = PET
for slot = 1, 3 do up[slot] = 60; TotemFrame_OnEvent(TotemFrame, "PLAYER_TOTEM_UPDATE", slot) end
return shown, TotemFrame.activeTotems, point and point[5]
'''


def patch(text):
    text = text.replace("\r\n", "\n")
    if text.count(OLD) != 1:
        raise SystemExit("TotemFrame.lua: the pet branch was not found")
    return text.replace(OLD, NEW).replace("\n", "\r\n")


def run(source, pet):
    from lupa.lua51 import LuaRuntime
    lua = LuaRuntime(unpack_returned_tuples=True)
    lua.execute(source)
    return lua.execute(CHECK.replace("PET", pet))


if __name__ == "__main__":
    stock = Path(sys.argv[1]).read_bytes().decode("utf-8")
    fixed = patch(stock)
    assert run(stock, "true")[0] is False, "the stock file shows the bug"
    assert run(fixed, "true") == (True, 3, -4) and run(fixed, "false") == (True, 3, 38)
    Path(sys.argv[2]).write_bytes(fixed.encode("utf-8"))
    print("totem bar: ok")
