#include "ItemIdentity.h"
#include <algorithm>
#include <unordered_map>
#include <vector>
#include "Engine/Source/Base/CDataStore.h"
#include "Engine/Source/FrameScript/FrameScript.h"
#include "Engine/Source/Os/TimeManager.h"
#include "Tooltip.h"
#include "WoW/Source/Extension/ExtensionMgr.h"

void TooltipItemCallback(int32_t id, const WOWGUID& guid, void* param, bool success);

// Must match EsteriaWoW Opcodes.h; the layouts are above HandleEsteriaItemQueryOpcode there.
static constexpr uint32_t CMSG_ESTERIA_ITEM_QUERY = 0x550;
static constexpr uint32_t SMSG_ESTERIA_ITEM_INFO = 0x551;
static constexpr uint32_t RetryMs = 5000;
static constexpr uint32_t RefreshMs = 5 * 60 * 1000;

struct CachedIdentity {
    ItemIdentityInfo m_info;
    uint32_t m_time = 0; // of the last request while pending, else of the last answer
    bool m_pending = false;
};

struct WaitingTooltip {
    uint32_t m_id;
    int32_t m_itemId;
    CGTooltip* m_tooltip;
};

static std::unordered_map<uint32_t, CachedIdentity> s_identities;
static std::vector<WaitingTooltip> s_waiting;

static int32_t Packet_ESTERIA_ITEM_INFO(void* param, NETMESSAGE msgId, uint32_t time, CDataStore* msg) {
    std::vector<uint32_t> answered;
    uint8_t count = 0;
    msg->Get(count);

    for (uint8_t i = 0; i < count; i++) {
        uint32_t id = 0;
        uint32_t itemId = 0;
        ItemIdentityInfo info;
        msg->Get(id);
        msg->Get(itemId);
        info.m_itemId = static_cast<int32_t>(itemId);

        if (itemId) {
            char text[1024]; // over the longest description, 160 characters of up to 4 bytes
            auto getText = [&](std::string& field) {
                text[0] = '\0';
                msg->GetString(text, sizeof(text));
                text[sizeof(text) - 1] = '\0';
                field = text;
            };
            msg->Get(info.m_createdAt);
            msg->Get(info.m_serial);
            msg->Get(info.m_label);

            getText(info.m_creator);
            getText(info.m_name);
            getText(info.m_description);
            msg->Get(info.m_look);
            getText(info.m_title);
            getText(info.m_engraving);
            msg->Get(info.m_frame);
            msg->Get(info.m_kills);
            msg->Get(info.m_bosses);
            msg->Get(info.m_bloodDuels);
            uint8_t owners = 0;
            msg->Get(owners);

            for (uint8_t owner = 0; owner < owners && msg->m_read < msg->m_size; owner++) {
                getText(info.m_owners.emplace_back());
            }
        }

        if (msg->m_read > msg->m_size) {
            break;
        }

        CachedIdentity& cached = s_identities[id];
        cached.m_info = info;
        cached.m_time = OsGetAsyncTimeMs();
        cached.m_pending = false;
        answered.push_back(id);
    }

    // Rebuilding a tooltip looks identities up again, so take the finished ones off the list first.
    auto done = std::stable_partition(s_waiting.begin(), s_waiting.end(), [&](const WaitingTooltip& waiting) {
        return std::find(answered.begin(), answered.end(), waiting.m_id) == answered.end();
    });
    std::vector<WaitingTooltip> ready(done, s_waiting.end());
    s_waiting.erase(done, s_waiting.end());

    for (const WaitingTooltip& waiting : ready) {
        // It may show something else by now.
        if (!waiting.m_tooltip->m_spellId && waiting.m_tooltip->m_itemId == waiting.m_itemId) {
            TooltipItemCallback(waiting.m_itemId, WOWGUID{ 0 }, waiting.m_tooltip, true);
        }
    }

    uint32_t event = sExtensionMgr->GetFrameScriptEventIndex("ESTERIA_ITEM_IDENTITY");

    if (event != UINT32_MAX) {
        FrameScript_SignalEvent(event, nullptr);
    }

    return 1;
}

void ItemIdentityInitialize() {
    s_identities.clear();
    s_waiting.clear();
    sExtensionMgr->RegisterMessageHandler(SMSG_ESTERIA_ITEM_INFO, Packet_ESTERIA_ITEM_INFO, nullptr);
}

const ItemIdentityInfo* ItemIdentityGet(uint32_t propertySeed, int32_t randomPropertiesId, int32_t itemId, CGTooltip* tooltip) {
    if (!propertySeed || randomPropertiesId < 0) {
        return nullptr;
    }

    CachedIdentity& cached = s_identities[propertySeed];
    uint32_t now = OsGetAsyncTimeMs();

    // Shown from the cache right away; asked again now and then because a name can change.
    if (!cached.m_time || now - cached.m_time > (cached.m_pending ? RetryMs : RefreshMs)) {
        CDataStore payload;
        payload.Put(static_cast<uint8_t>(1));
        payload.Put(propertySeed);
        payload.Finalize();
        sExtensionMgr->SendClientMessage(CMSG_ESTERIA_ITEM_QUERY, payload);
        cached.m_time = now ? now : 1;
        cached.m_pending = true;
    }

    if (cached.m_pending && tooltip) {
        auto waiting = std::find_if(s_waiting.begin(), s_waiting.end(), [&](const WaitingTooltip& entry) {
            return entry.m_id == propertySeed && entry.m_tooltip == tooltip;
        });

        if (waiting == s_waiting.end()) {
            s_waiting.push_back({ propertySeed, itemId, tooltip });
        } else {
            waiting->m_itemId = itemId;
        }
    }

    return cached.m_info.m_itemId == itemId ? &cached.m_info : nullptr;
}

void ItemIdentityInvalidate(uint32_t id) {
    s_identities.erase(id);
}

void ItemIdentityForgetTooltip(CGTooltip* tooltip) {
    s_waiting.erase(std::remove_if(s_waiting.begin(), s_waiting.end(), [&](const WaitingTooltip& waiting) {
        return waiting.m_tooltip == tooltip;
    }), s_waiting.end());
}
