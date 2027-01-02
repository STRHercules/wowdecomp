// Shipyard pieces live in a ship-local frame. Map entities use the housing ghost's
// render/culling path, without static world collision or independent game objects.
struct DeckProp {
    CM2Model* model = nullptr;
    CMapEntity* entity = nullptr;
    C44Matrix local, world;
    uint32_t file = 0;
    float missing = 0;
    bool preview = false;

    void Release() {
        if (entity) World::ObjectDestroy(entity);
        if (model) model->Release();
        entity = nullptr;
        model = nullptr;
    }
};

using PropKey = std::pair<uint64_t, int>;
std::map<PropKey, DeckProp> s_props;
PropKey s_deckAction{};

// The two destroyers are Retail map objects. Their invisible vehicle owns the
// transport GUID, scale and pose, including on clients observing another captain.
std::map<uint64_t, CMapBaseObj*> s_shipObjects;
void ClearWheels();
void ClearSails();

void ClearShipyard() {
    for (auto& item : s_shipObjects) CWorld::ObjectDestroy(item.second);
    s_shipObjects.clear();
    for (auto& item : s_props) item.second.Release();
    s_props.clear();
    ClearWheels();
    ClearSails();
    s_deckAction = {};
    for (auto& rig : g_shipRigs) rig = {};
}

int32_t DrawDeckProp(void* data, uint32_t, uint64_t, uintptr_t) {
    auto& prop = *static_cast<DeckProp*>(data);
    if (!prop.model) return 0;
    prop.model->m_fFlags |= 0x8000;
    prop.model->m_worldTransform = prop.world;
    prop.model->m_baseAlpha = prop.preview ? 0.65f : 1.0f;
    return 1;
}

CGUnit_C* DeckUnit(uint64_t id) {
    auto* unit = static_cast<CGUnit_C*>(ClntObjMgrObjectPtr(WOWGUID{id}, TYPEMASK_UNIT, __FILE__, __LINE__));
    return unit && ShipIndex(unit->m_obj->m_entryID) >= 0 ? unit : nullptr;
}

// Deck coordinates are already measured in yards after art scaling. Use the
// rendered basis and origin, stripping only the hull model's scale.
C44Matrix DeckFrame(CGUnit_C* ship) {
    CM2Model* hull = ship->GetObjectModel();
    if (!hull) return ship->GetMatrix();
    C44Matrix frame = hull->m_worldTransform;
    float len = std::sqrt(frame.a0*frame.a0 + frame.a1*frame.a1 + frame.a2*frame.a2);
    if (len < 0.001f) return ship->GetMatrix();
    frame.a0 /= len; frame.a1 /= len; frame.a2 /= len;
    frame.b0 /= len; frame.b1 /= len; frame.b2 /= len;
    frame.c0 /= len; frame.c1 /= len; frame.c2 /= len;
    return ShipArt(ship->m_obj->m_entryID).AffineInverse() * frame;
}

// Called immediately after the hull is posed, even when ClientScript ticks
// before movement. Update both the draw callback and already queued models.
class DeckAttachments final : public UnitScript {
public:
    DeckAttachments() : UnitScript("ShipyardAttachments") {}
    void OnUnitWorldTransformUpdated(CGUnit_C& unit, float) override {
        if (ShipIndex(unit.m_obj->m_entryID) < 0) return;
        auto found = s_shipObjects.find(unit.m_obj->m_guid.m_guid);
        if (found != s_shipObjects.end() && unit.GetObjectModel())
            World::ObjectUpdate(reinterpret_cast<CMapEntity*>(found->second), unit.GetObjectModel()->m_worldTransform);
        if (s_props.empty()) return;
        uint64_t id = unit.m_obj->m_guid.m_guid;
        auto frame = DeckFrame(&unit);
        for (auto it = s_props.lower_bound({id, 0}); it != s_props.end() && it->first.first == id; ++it) {
            auto& prop = it->second;
            prop.world = prop.local * frame;
            if (prop.model) {
                prop.model->m_fFlags |= 0x8000;
                prop.model->m_worldTransform = prop.world;
            }
        }
    }
};

// The helm wheels: one per steered hull that carries one, kept with the deck pieces in slot 25.
constexpr int WheelSlot = 25;
struct WheelState {
    float facing = 0.0f, angle = 0.0f;
};
std::map<uint64_t, WheelState> s_wheels;

void ClearWheels() {
    s_wheels.clear();
    ShipWheel::g_spins.clear();
}

void TickWheels(float elapsed) {
    ShipWheel::g_spins.clear();
    auto* mgr = ClntObjMgrGetCurrent();
    std::map<uint64_t, CGUnit_C*> helms; // ship -> the unit at its helm
    for (auto* obj = mgr->m_visibleObjects.Head(); obj; obj = mgr->m_visibleObjects.Next(obj)) {
        if (!(obj->m_obj->m_type & TYPEMASK_UNIT)) continue;
        auto* unit = static_cast<CGUnit_C*>(obj);
        auto* seat = unit->m_vehiclePassenger;
        if (seat && ShipWheel::AtWheel(seat->m_transitionVehicleGuid.m_guid, seat->m_transitionSeat))
            helms[seat->m_transitionVehicleGuid.m_guid] = unit;
    }
    for (auto it = s_wheels.begin(); it != s_wheels.end();) {
        if (helms.count(it->first)) {
            ++it;
            continue;
        }
        auto prop = s_props.find({it->first, WheelSlot});
        if (prop != s_props.end()) {
            prop->second.Release();
            s_props.erase(prop);
        }
        it = s_wheels.erase(it);
    }
    for (const auto& [id, helm] : helms) {
        auto* ship = DeckUnit(id);
        CM2Model* hull = ship ? ship->GetObjectModel() : nullptr;
        const VehicleSeatRec* seatRec = helm->m_vehiclePassenger->m_seatRec;
        const int index = ship ? ShipIndex(ship->m_obj->m_entryID) : -1;
        if (!hull || !seatRec || index < 0 || !hull->IsLoaded(0, 0)) continue;
        // The old gunship hulls seat their helmsman on a model point, which has no deck spot to put a wheel on.
        if (seatRec->m_attachmentID >= 0 && !g_shipRigs[index].active) continue;

        const bool first = !s_wheels.count(id);
        WheelState& state = s_wheels[id];
        const float facing = ship->GetRenderFacing();
        const float turn = !first && elapsed > 0.001f ? std::remainder(facing - state.facing, 6.2831853f) / elapsed : 0.0f;
        state.facing = facing;
        // Looking forward from behind the wheel, a left turn (positive) spins it anticlockwise.
        const float want = -std::clamp(turn / 1.2f, -1.0f, 1.0f) * 2.6f;
        state.angle += (want - state.angle) * std::clamp(elapsed * 2.5f, 0.0f, 1.0f);

        auto& p = s_props[{id, WheelSlot}];
        if (p.file != ShipWheel::Model) {
            p.Release();
            p.file = ShipWheel::Model;
            p.preview = false;
        }
        // Where the helmsman stands, in deck yards: the hull's own helm spot, or the seat the server puts them in.
        const auto& rig = g_shipRigs[index];
        p.local.Identity();
        p.local.d0 = rig.active ? rig.x : seatRec->m_attachmentOffset[0];
        p.local.d1 = rig.active ? rig.y : seatRec->m_attachmentOffset[1];
        p.local.d2 = rig.active ? rig.z : seatRec->m_attachmentOffset[2];
        // A quarter bigger than the art, grown about the hub and then lowered a little so it stays at hand height.
        p.local.a0 = p.local.b1 = p.local.c2 = 1.25f;
        p.local.d2 -= 0.2f;
        if (p.model)
            ShipWheel::g_spins.push_back({p.model, state.angle});
    }
}

// Stop / Furl Sails (962001) and Half Sail (962002) are auras on the ship; the sails ease to match them.
struct SailState {
    float furl = 0.0f, half = 0.0f, still = 0.0f;
};
std::map<uint64_t, SailState> s_sails;

// Each listed hull holds a reference, so a ship leaving view between this tick and the draw stays valid.
void DropSails() {
    for (const auto& set : ShipSails::g_sails) set.model->Release();
    ShipSails::g_sails.clear();
}

void ClearSails() {
    s_sails.clear();
    DropSails();
}

void TickSails(float elapsed) {
    DropSails();
    auto* mgr = ClntObjMgrGetCurrent();
    const float step = std::clamp(elapsed / 1.6f, 0.0f, 1.0f);
    for (auto* obj = mgr->m_visibleObjects.Head(); obj; obj = mgr->m_visibleObjects.Next(obj)) {
        if (!(obj->m_obj->m_type & TYPEMASK_UNIT) || ShipIndex(obj->m_obj->m_entryID) < 0) continue;
        auto* ship = static_cast<CGUnit_C*>(obj);
        CM2Model* hull = ship->GetObjectModel();
        if (!hull) continue;
        // A ship at rest has her sails furled; under way she shows the chosen setting.
        const bool making = (ship->m_movement->m_flags & 0x3) != 0 || ship->m_movement->IsOnSpline();
        const auto [it, first] = s_sails.try_emplace(obj->m_obj->m_guid.m_guid, SailState{});
        SailState& state = it->second;
        state.still = making ? 0.0f : state.still + elapsed;
        const bool rest = !making && (first || state.still > 1.5f);
        const float furl = rest || ship->HasAuraBySpellId(962001) ? 1.0f : 0.0f;
        const float half = !rest && ship->HasAuraBySpellId(962002) ? 1.0f : 0.0f;
        if (first) { // a ship coming into view is already set; only changes are eased
            state.furl = furl;
            state.half = half;
            state.still = making ? 0.0f : 2.0f;
        }
        state.furl += std::clamp(furl - state.furl, -step, step);
        state.half += std::clamp(half - state.half, -step, step);
        if (state.furl <= 0.0f && state.half <= 0.0f) continue;
        ++hull->m_refCount;
        ShipSails::g_sails.push_back({hull, state.furl, state.half});
    }
}

void TickShipyard(float elapsed) {
    if (!World::s_m2Scene || !ClntObjMgrGetCurrent() || LoadingScreenDrawing()) return;
    for (auto it = s_shipObjects.begin(); it != s_shipObjects.end();) {
        if (DeckUnit(it->first)) {
            ++it;
        } else {
            CWorld::ObjectDestroy(it->second);
            it = s_shipObjects.erase(it);
        }
    }
    auto* mgr = ClntObjMgrGetCurrent();
    for (auto* obj = mgr->m_visibleObjects.Head(); obj; obj = mgr->m_visibleObjects.Next(obj)) {
        if (!(obj->m_obj->m_type & TYPEMASK_UNIT)) continue;
        const auto entry = obj->m_obj->m_entryID;
        if (entry != 9610076 && entry != 9610077) continue;
        auto* ship = static_cast<CGUnit_C*>(obj);
        const auto id = obj->m_obj->m_guid.m_guid;
        if (s_shipObjects.count(id) || !ship->GetObjectModel()) continue;
        auto* body = CWorld::ObjectCreate(entry == 9610076 ? "retail/1699814.wmo" : "retail/1699695.wmo",
            ship->GetPosition(), ship->GetFacing(), 0, 0, id, 0, nullptr, nullptr, 0);
        if (body) {
            s_shipObjects.emplace(id, body);
            World::ObjectUpdate(reinterpret_cast<CMapEntity*>(body), ship->GetObjectModel()->m_worldTransform);
        }
    }
    TickWheels(elapsed);
    TickSails(elapsed);
    for (auto it = s_props.begin(); it != s_props.end();) {
        auto& p = it->second;
        if (!p.file) { ++it; continue; } // a wheel still waiting for its helmsman to be placed
        auto* ship = DeckUnit(it->first.first);
        if (!ship) {
            if (p.entity) World::ObjectSetHidden(p.entity, true);
            if ((p.missing += elapsed) > 3.0f) {
                p.Release();
                it = s_props.erase(it);
                continue;
            }
        } else {
            p.missing = 0;
            p.world = p.local * DeckFrame(ship);
            if (!p.model) {
                p.model = World::s_m2Scene->CreateModel(p.preview && p.file == 99999999
                    ? "Creature\\AllianceBrassCannon\\AllianceBrassCannon.m2" : DecorModelPath(p.file).c_str(), 0);
                if (!p.model) {
                    it = s_props.erase(it);
                    continue;
                }
                p.entity = CMap::ObjectCreate(p.model, DrawDeckProp, &p, 0, 0, 10);
            }
            if (p.entity && p.model->IsLoaded(0, 0)) {
                CAaBox box = p.model->GetBoundingBox();
                CAaSphere sphere = p.model->GetBoundingSphere();
                C3Vector center = sphere.c;
                CMap::ObjectUpdate(p.entity, p.world, box, sphere, center, false, 0xFFFFFFFF);
                World::ObjectSetHidden(p.entity, false);
            }
        }
        ++it;
    }
}

uint64_t ShipId(lua_State* L) {
    return (uint64_t(uint32_t(lua_tonumber(L, 1))) << 32) | uint32_t(lua_tonumber(L, 2));
}

int32_t SetDeckProp(lua_State* L) {
    uint64_t id = ShipId(L);
    int slot = int(lua_tonumber(L, 3));
    if (slot == -1) {
        ShipWheel::g_spins.clear();
        auto it = s_props.lower_bound({id, 1});
        while (it != s_props.end() && it->first.first == id) {
            it->second.Release();
            it = s_props.erase(it);
        }
        return 0;
    }
    if (slot < 0 || slot > 24) return 0;
    uint32_t file = uint32_t(lua_tonumber(L, 4));
    PropKey key{id, slot};
    if (!file) {
        auto it = s_props.find(key);
        if (it != s_props.end()) {
            it->second.Release();
            s_props.erase(it);
        }
        return 0;
    }
    if (file >= 100000000 || s_props.size() >= 2048 && !s_props.count(key)) return 0;
    auto& p = s_props[key];
    if (p.file != file) p.Release();
    p.file = file;
    p.preview = slot == 0;
    p.local.Identity();
    p.local.RotateAroundZ(float(lua_tonumber(L, 8)) * 0.01745329252f);
    p.local.Scale(std::clamp(float(lua_tonumber(L, 9)) * .01f, .5f, 2.0f));
    p.local.d0 = float(lua_tonumber(L, 5)) * .01f;
    p.local.d1 = float(lua_tonumber(L, 6)) * .01f;
    p.local.d2 = float(lua_tonumber(L, 7)) * .01f;
    return 0;
}

int32_t SetShipRig(lua_State* L) {
    int index = ShipIndex(uint32_t(lua_tonumber(L, 1)));
    if (index < 0) return 0;
    auto& rig = g_shipRigs[index];
    rig.active = lua_tonumber(L, 2) != 0;
    rig.x = float(lua_tonumber(L, 3)) * .01f;
    rig.y = float(lua_tonumber(L, 4)) * .01f;
    rig.z = float(lua_tonumber(L, 5)) * .01f;
    rig.yaw = float(lua_tonumber(L, 6)) * .01745329252f;
    rig.stance = std::clamp(int(lua_tonumber(L, 7)), -1, 505);
    return 0;
}

bool CursorSegment(C3Vector& start, C3Vector& end);

// Intersect in local centimetres, so the selected point follows both rotation and translation.
int32_t PickDeck(lua_State* L) {
    auto* ship = DeckUnit(ShipId(L));
    C3Vector a, b;
    if (!ship || !CursorSegment(a, b)) return 0;
    auto inv = DeckFrame(ship).AffineInverse();
    a *= inv;
    b *= inv;
    a *= 100.0f;
    b *= 100.0f;
    auto mesh = ShipSurface(ship->m_obj->m_entryID);
    float nearest = 1.0f;
    C3Vector hit;
    for (size_t i = 0; i < mesh.count; ++i) {
        const short* f = mesh.faces[i];
        C3Vector v(f[0], f[1], f[2]), w(f[3], f[4], f[5]), u(f[6], f[7], f[8]);
        C4Plane plane;
        plane.From3Pos(v, w, u);
        auto distance = [&](C3Vector p) {
            return plane.n.x*p.x + plane.n.y*p.y + plane.n.z*p.z + plane.d;
        };
        float da = distance(a), db = distance(b);
        if (da <= 0 || db > 0) continue;
        float t = da / (da - db);
        if (t >= nearest) continue;
        C3Vector p(a.x + t*(b.x-a.x), a.y + t*(b.y-a.y), a.z + t*(b.z-a.z));
        auto inside = [&](C3Vector l, C3Vector r) {
            return (r.x-l.x)*(p.y-l.y) >= (r.y-l.y)*(p.x-l.x);
        };
        if (inside(v,w) && inside(w,u) && inside(u,v)) {
            nearest = t;
            hit = p;
        }
    }
    if (nearest >= 1) return 0;
    for (float x : {hit.x, hit.y, hit.z}) lua_pushnumber(L, std::round(x));
    return 3;
}


// Query in the same transport frame as the deck, with the hull GUID supplied
// by Foundation. Never turn a placement ghost into a surface.
void DeckFacets(uint64_t id, const CAaBox& query, World::FacetData* out) {
    auto it = s_props.lower_bound({id, 1});
    if (it == s_props.end() || it->first.first != id) return;
    auto* ship = DeckUnit(id);
    if (!ship) return;
    const auto frame = ship->GetMatrix();
    for (; it != s_props.end() && it->first.first == id; ++it) {
        auto& prop = it->second;
        if (!prop.model || !prop.model->IsLoaded(0, 0)) continue;
        C44Matrix matrix = prop.local * frame;
        CAaBox box = prop.model->GetBoundingBox();
        C3Vector corners[8];
        CAaBox bounds;
        for (int i=0; i<8; ++i) {
            auto& v = corners[i];
            v = C3Vector(i&1 ? box.t.x : box.b.x, i&2 ? box.t.y : box.b.y, i&4 ? box.t.z : box.b.z) * matrix;
            if (!i) bounds.b = bounds.t = v;
            bounds.b.x = std::min(bounds.b.x,v.x); bounds.t.x = std::max(bounds.t.x,v.x);
            bounds.b.y = std::min(bounds.b.y,v.y); bounds.t.y = std::max(bounds.t.y,v.y);
            bounds.b.z = std::min(bounds.b.z,v.z); bounds.t.z = std::max(bounds.t.z,v.z);
        }
        if (bounds.b.x > query.t.x || bounds.b.y > query.t.y || bounds.b.z > query.t.z ||
            bounds.t.x < query.b.x || bounds.t.y < query.b.y || bounds.t.z < query.b.z) continue;
        if (prop.model->m_shared->m_data->m_collisionFaceNormals.m_count) {
            prop.model->GetCollisionFacets(query, matrix, out->facets);
            continue;
        }
        // Some retail models have no physical mesh. Use an outward-facing
        // oriented box so a rotated crate has solid sides and a walkable lid.
        static constexpr int faces[][3] = {
            {0,2,3},{0,3,1},{4,5,7},{4,7,6},{0,1,5},{0,5,4},
            {2,6,7},{2,7,3},{0,4,6},{0,6,2},{1,3,7},{1,7,5}
        };
        for (const auto& face : faces) {
            CFacet* f = out->facets.New();
            for (int i=0; i<3; ++i) f->v[i] = corners[face[i]];
            f->plane.From3Pos(f->v[0],f->v[1],f->v[2]);
        }
    }
}

bool OnDeckHull(uint64_t id) {
    auto* player = ClntObjMgrGetActivePlayerObj();
    return id && player && player->GetTransportGUID() == id && !player->IsInVehicle() && DeckUnit(id);
}

bool DeckClick(uint64_t target) {
    auto* player = ClntObjMgrGetActivePlayerObj();
    if (!player || player->IsInVehicle() || LoadingScreenDrawing()) return false;
    if (target && DeckUnit(target) && (player->m_movementData.m_flags & MOVEMENTFLAG_SWIMMING)) {
        s_deckAction = {target, -1};
        return true;
    }
    auto id = player->GetTransportGUID();
    if (!OnDeckHull(id) || (target && target != id)) return false;
    C3Vector start, end;
    if (!CursorSegment(start,end)) return target == id;
    float best = 1.0f;
    int slot = 0;
    for (auto it=s_props.lower_bound({id,1}); it!=s_props.end() && it->first.first==id && it->first.second < WheelSlot; ++it) {
        auto& p = it->second;
        if (!p.model || !p.model->IsLoaded(0,0)) continue;
        auto inverse = p.world.Inverse(); // placement scale may differ from one
        C3Vector a=start*inverse, b=end*inverse;
        CAaBox box=p.model->GetBoundingBox();
        float enter=0, leave=best;
        auto slab = [&](float x,float y,float lo,float hi) {
            if (std::fabs(y-x)<0.00001f) return x>=lo && x<=hi;
            float t=(lo-x)/(y-x), u=(hi-x)/(y-x);
            enter=std::max(enter,std::min(t,u));
            leave=std::min(leave,std::max(t,u));
            return leave>=enter;
        };
        if (slab(a.x,b.x,box.b.x,box.t.x) && slab(a.y,b.y,box.b.y,box.t.y) &&
            slab(a.z,b.z,box.b.z,box.t.z) && enter<best) {
            best=enter;
            slot=it->first.second;
        }
    }
    if (slot) s_deckAction={id,slot};
    return slot || target==id;
}

int32_t DeckAction(lua_State* L) {
    if (!s_deckAction.first) return 0;
    auto [id,slot]=s_deckAction;
    s_deckAction={};
    lua_pushnumber(L,uint32_t(id>>32));
    lua_pushnumber(L,uint32_t(id));
    lua_pushnumber(L,slot);
    return 3;
}

int32_t ShipMapPoint(lua_State* L) {
    float x=0, y=0;
    bool other=false;
    C3Vector position(float(lua_tonumber(L,2)),float(lua_tonumber(L,3)),float(lua_tonumber(L,4)));
    // The atlas view fills coordinates but returns false, unlike a zone map.
    CGWorldMap::GetWorldPosition(position,int(lua_tonumber(L,1)),&x,&y,&other,true,0);
    if (other || !(x>=0 && x<=1 && y>=0 && y<=1) || (!x && !y)) return 0;
    lua_pushnumber(L,x); lua_pushnumber(L,y);
    return 2;
}
