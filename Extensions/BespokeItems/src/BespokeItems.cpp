#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "WoW/Source/Extension/ExtensionMgr.h"
#include "WoW/Source/UIUtil/ItemIdentity.h"

// Bespoke crafting: the packets behind Addons/EsteriaItems, where a crafter names, describes and restyles what they
// made, and an owner picks titles, engravings and glows for gear they know well. Layouts and rules: EsteriaWoW
// modules/mod-esteria-items/src/EsteriaItems.cpp and ItemFamiliarity.cpp. The server checks everything.

namespace {
constexpr uint32_t CMSG_ESTERIA_ITEM_ACTION = 0x552;
constexpr uint32_t SMSG_ESTERIA_ITEM_RESULT = 0x553;

enum Action : uint8_t { List = 1, Looks = 2, Personalize = 3, Report = 4, Familiar = 5, Choices = 6, Choose = 7, Hide = 8 };

struct OpenItem {
    uint32_t id = 0, item = 0, serial = 0;
};

struct FamiliarItem {
    uint32_t id = 0, item = 0, points = 0, next = 0; // next: points of the tier after this one, 0 at the last
    std::string tier;
};

struct Choice {
    uint8_t kind = 0, id = 0, state = 0; // kind 1 title, 2 engraving, 3 effect; state 0 locked, 1 open, 2 chosen
    std::string text, needs;
};

struct ChoiceList {
    uint32_t id = 0, dust = 0, kills = 0, bosses = 0, duels = 0;
    uint8_t hidden = 0;
    std::vector<Choice> choices;
};

std::vector<FamiliarItem> s_familiar;
ChoiceList s_choices;
uint32_t s_dust = 0;
std::vector<OpenItem> s_items;
uint32_t s_looksId = 0, s_looksTotal = 0;
std::vector<uint32_t> s_looks;

template <typename... Args> void Signal(const char* name, const char* format, Args... args) {
    uint32_t event = sExtensionMgr->GetFrameScriptEventIndex(name);
    if (event != UINT32_MAX) FrameScript_SignalEvent(event, format, args...);
}

void GetText(CDataStore* message, std::string& out) {
    char text[256] = "";
    message->GetString(text, sizeof(text));
    text[sizeof(text) - 1] = '\0';
    out = text;
}

int32_t ReceiveResult(void*, NETMESSAGE, uint32_t, CDataStore* message) {
    uint8_t action = 0, count = 0;
    message->Get(action);
    if (action == List) {
        std::vector<OpenItem> items;
        uint32_t dust = 0;
        message->Get(dust);
        message->Get(count);
        for (uint8_t i = 0; i < count; ++i) {
            OpenItem& item = items.emplace_back();
            message->Get(item.id);
            message->Get(item.item);
            message->Get(item.serial);
        }
        if (message->m_read > message->m_size) return 0;
        s_dust = dust;
        s_items = std::move(items);
        Signal("ESTERIA_ITEMS_LIST", nullptr);
    } else if (action == Looks) {
        uint32_t id = 0, total = 0;
        message->Get(id);
        message->Get(total);
        message->Get(count);
        std::vector<uint32_t> looks(count);
        for (uint32_t& look : looks) message->Get(look);
        if (message->m_read > message->m_size) return 0;
        s_looksId = id;
        s_looksTotal = total;
        s_looks = std::move(looks);
        Signal("ESTERIA_ITEMS_LOOKS", nullptr);
    } else if (action == Familiar) {
        std::vector<FamiliarItem> items;
        message->Get(count);
        for (uint8_t i = 0; i < count && message->m_read < message->m_size; ++i) {
            FamiliarItem& item = items.emplace_back();
            message->Get(item.id);
            message->Get(item.item);
            message->Get(item.points);
            message->Get(item.next);
            GetText(message, item.tier);
        }
        if (message->m_read > message->m_size) return 0;
        s_familiar = std::move(items);
        Signal("ESTERIA_ITEMS_FAMILIAR", nullptr);
    } else if (action == Choices) {
        ChoiceList list;
        message->Get(list.id);
        message->Get(list.dust);
        message->Get(list.kills);
        message->Get(list.bosses);
        message->Get(list.duels);
        message->Get(list.hidden);
        message->Get(count);
        for (uint8_t i = 0; i < count && message->m_read < message->m_size; ++i) {
            Choice& choice = list.choices.emplace_back();
            message->Get(choice.kind);
            message->Get(choice.id);
            message->Get(choice.state);
            GetText(message, choice.text);
            GetText(message, choice.needs);
        }
        if (message->m_read > message->m_size) return 0;
        s_choices = std::move(list);
        Signal("ESTERIA_ITEMS_CHOICES", nullptr);
    } else {
        uint32_t id = 0;
        uint8_t result = 0;
        message->Get(id);
        message->Get(result);
        if (message->m_read > message->m_size) return 0;
        if (action != Report && !result) ItemIdentityInvalidate(id);
        Signal("ESTERIA_ITEMS_RESULT", "%d%d%d", int(action), int(id), int(result));
    }
    return 1;
}

int Send(lua_State* L, CDataStore& payload) {
    payload.Finalize();
    lua_pushboolean(L, sExtensionMgr->SendClientMessage(CMSG_ESTERIA_ITEM_ACTION, payload));
    return 1;
}

uint32_t IdArg(lua_State* L, int index) {
    return uint32_t(luaL_checknumber(L, index));
}

// EsteriaItems_RequestList(): ESTERIA_ITEMS_LIST follows.
int RequestList(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(List));
    return Send(L, payload);
}

// EsteriaItems_RequestLooks(id, search): ESTERIA_ITEMS_LOOKS follows.
int RequestLooks(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(Looks));
    payload.Put(IdArg(L, 1));
    payload.PutString(luaL_optstring(L, 2, ""));
    return Send(L, payload);
}

// EsteriaItems_Personalize(id, lookItem or 0, name, description): ESTERIA_ITEMS_RESULT(action, id, result) follows.
int SendPersonalize(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(Personalize));
    payload.Put(IdArg(L, 1));
    payload.Put(IdArg(L, 2));
    payload.PutString(luaL_checkstring(L, 3));
    payload.PutString(luaL_checkstring(L, 4));
    return Send(L, payload);
}

// EsteriaItems_Report(id): ESTERIA_ITEMS_RESULT follows.
int SendReport(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(Report));
    payload.Put(IdArg(L, 1));
    return Send(L, payload);
}

// EsteriaItems_RequestFamiliar(): ESTERIA_ITEMS_FAMILIAR follows.
int RequestFamiliar(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(Familiar));
    return Send(L, payload);
}

// EsteriaItems_RequestChoices(id): ESTERIA_ITEMS_CHOICES follows.
int RequestChoices(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(Choices));
    payload.Put(IdArg(L, 1));
    return Send(L, payload);
}

// EsteriaItems_Choose(id, kind, choice or 0): ESTERIA_ITEMS_RESULT follows.
int SendChoose(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(Choose));
    payload.Put(IdArg(L, 1));
    payload.Put(uint8_t(luaL_checkinteger(L, 2)));
    payload.Put(uint8_t(luaL_checkinteger(L, 3)));
    return Send(L, payload);
}

// EsteriaItems_Hide(id, hidden): keeps your name out of the item's tooltip. ESTERIA_ITEMS_RESULT follows.
int SendHide(lua_State* L) {
    CDataStore payload;
    payload.Put(uint8_t(Hide));
    payload.Put(IdArg(L, 1));
    payload.Put(uint8_t(lua_toboolean(L, 2) ? 1 : 0));
    return Send(L, payload);
}

void NumberField(lua_State* L, const char* key, double value) {
    lua_pushnumber(L, value); lua_setfield(L, -2, key);
}

void StringField(lua_State* L, const char* key, const std::string& value) {
    lua_pushlstring(L, value.data(), value.size()); lua_setfield(L, -2, key);
}

// EsteriaItems_GetList() -> dust price, { { id, item, serial }, ... }
int GetList(lua_State* L) {
    lua_pushnumber(L, s_dust);
    lua_createtable(L, int(s_items.size()), 0);
    for (size_t i = 0; i < s_items.size(); ++i) {
        lua_createtable(L, 0, 3);
        NumberField(L, "id", s_items[i].id);
        NumberField(L, "item", s_items[i].item);
        NumberField(L, "serial", s_items[i].serial);
        lua_rawseti(L, -2, int(i + 1));
    }
    return 2;
}

// EsteriaItems_GetLooks() -> id, total found, { item, ... }
int GetLooks(lua_State* L) {
    lua_pushnumber(L, s_looksId);
    lua_pushnumber(L, s_looksTotal);
    lua_createtable(L, int(s_looks.size()), 0);
    for (size_t i = 0; i < s_looks.size(); ++i) {
        lua_pushnumber(L, s_looks[i]);
        lua_rawseti(L, -2, int(i + 1));
    }
    return 3;
}

// EsteriaItems_GetFamiliar() -> { { id, item, points, next, tier }, ... }
int GetFamiliar(lua_State* L) {
    lua_createtable(L, int(s_familiar.size()), 0);
    for (size_t i = 0; i < s_familiar.size(); ++i) {
        lua_createtable(L, 0, 5);
        NumberField(L, "id", s_familiar[i].id);
        NumberField(L, "item", s_familiar[i].item);
        NumberField(L, "points", s_familiar[i].points);
        NumberField(L, "next", s_familiar[i].next);
        StringField(L, "tier", s_familiar[i].tier);
        lua_rawseti(L, -2, int(i + 1));
    }
    return 1;
}

// EsteriaItems_GetChoices() -> { id, dust, kills, bosses, duels, hidden, { kind, id, state, text, needs }, ... }
int GetChoices(lua_State* L) {
    lua_createtable(L, int(s_choices.choices.size()), 6);
    NumberField(L, "id", s_choices.id);
    NumberField(L, "dust", s_choices.dust);
    NumberField(L, "kills", s_choices.kills);
    NumberField(L, "bosses", s_choices.bosses);
    NumberField(L, "duels", s_choices.duels);
    lua_pushboolean(L, s_choices.hidden); lua_setfield(L, -2, "hidden");
    for (size_t i = 0; i < s_choices.choices.size(); ++i) {
        const Choice& choice = s_choices.choices[i];
        lua_createtable(L, 0, 5);
        NumberField(L, "kind", choice.kind);
        NumberField(L, "id", choice.id);
        NumberField(L, "state", choice.state);
        StringField(L, "text", choice.text);
        StringField(L, "needs", choice.needs);
        lua_rawseti(L, -2, int(i + 1));
    }
    return 1;
}

// EsteriaItems_GetIdentity(id, item, suffix) -> { name, description, creator, label, serial, frame }, or nil when there is
// none or it is still on its way (ESTERIA_ITEM_IDENTITY). The three numbers are the item link's 8th, 1st and 7th.
int GetIdentity(lua_State* L) {
    const ItemIdentityInfo* info = ItemIdentityGet(uint32_t(int64_t(luaL_checknumber(L, 1))),
        int32_t(luaL_optnumber(L, 3, 0)), int32_t(luaL_checknumber(L, 2)), nullptr);
    if (!info) return 0;
    lua_createtable(L, 0, 6);
    StringField(L, "name", info->m_name);
    StringField(L, "description", info->m_description);
    StringField(L, "creator", info->m_creator);
    NumberField(L, "label", info->m_label);
    NumberField(L, "serial", info->m_serial);
    NumberField(L, "frame", info->m_frame);
    return 1;
}

class Lifecycle : public ClientScript {
public:
    Lifecycle() : ClientScript("BespokeItemsLifecycle") { }
    void OnLeaveWorld() override {
        s_dust = s_looksId = s_looksTotal = 0;
        s_items.clear();
        s_looks.clear();
        s_familiar.clear();
        s_choices = {};
    }
};
}

void AddBespokeItemsExtension() {
    sExtensionMgr->RegisterMessageHandler(SMSG_ESTERIA_ITEM_RESULT, ReceiveResult, nullptr);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_RequestList", RequestList, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_RequestLooks", RequestLooks, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_Personalize", SendPersonalize, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_Report", SendReport, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_RequestFamiliar", RequestFamiliar, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_RequestChoices", RequestChoices, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_Choose", SendChoose, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_Hide", SendHide, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_GetFamiliar", GetFamiliar, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_GetChoices", GetChoices, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_GetList", GetList, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_GetLooks", GetLooks, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterLuaFunction("EsteriaItems_GetIdentity", GetIdentity, FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterFrameScriptEvent("ESTERIA_ITEMS_LIST", FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterFrameScriptEvent("ESTERIA_ITEMS_LOOKS", FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterFrameScriptEvent("ESTERIA_ITEMS_FAMILIAR", FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterFrameScriptEvent("ESTERIA_ITEMS_CHOICES", FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterFrameScriptEvent("ESTERIA_ITEMS_RESULT", FRAMESCRIPT_CONTEXTS_GAME);
    sExtensionMgr->RegisterFrameScriptEvent("ESTERIA_ITEM_IDENTITY", FRAMESCRIPT_CONTEXTS_GAME);
    new Lifecycle();
}
