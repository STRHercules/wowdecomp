#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Extension/ExtensionMgr.h"
#include "WoW/Source/Object/ObjectClient/HiddenObjects.h"
#include "WoW/Source/Object/ObjectClient/Unit_C.h"
#include "WoW/Source/ObjectMgrClient/ObjectMgrClient.h"

// The Battlemon addon's off switch (EsteriaWoW modules/mod-battlemon/addon, Options). The addon saves the choice and
// sets it again at every load; HiddenObjects.h lists what disappears.

namespace {
int32_t RefreshMount(WOWGUID guid, void*) {
    auto unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(guid, TYPEMASK_UNIT, __FILE__, __LINE__));
    if (unit) unit->OnMountDisplayChanged(unit->m_unit->m_unitFieldMountdisplayid);
    return 1;
}

// EsteriaBattlemon_SetOff(off)
int32_t SetOff(lua_State* L) {
    bool off = lua_toboolean(L, 1) != 0;
    if (off == g_battlemonOff) return 0;
    g_battlemonOff = off;
    if (ClntObjMgrGetCurrent()) ClntObjMgrEnumVisibleObjects(&RefreshMount, nullptr);
    return 0;
}
}

void AddBattlemonExtension() {
    sExtensionMgr->RegisterLuaFunction("EsteriaBattlemon_SetOff", SetOff, FRAMESCRIPT_CONTEXTS_GAME);
}
