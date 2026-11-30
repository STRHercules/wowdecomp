// Battlemon Ride Fitter: EsteriaRideSeatInfo() -> mount display, offset x, y, z, saved, bone (-1 automatic), the
// bone in use, the mount's bone count; EsteriaRideSetSeat(display, x, y, z[, bone]) sets (EsteriaRideSetSeat(display)
// clears) the seat for that mount display and re-seats the player if they ride it. Offsets are in the mount
// model's units from its attachment 0.
int RideSeatInfo(lua_State* L) {
    auto* player = ClntObjMgrGetActivePlayerObj();
    if (!player || !player->m_mountModel || player->m_mountDisplayId <= 0) return 0;
    EsteriaRiderSeat seat{C3Vector(0.0f, 0.0f, 0.0f), -1};
    const bool saved = EsteriaGetRiderSeat(player->m_mountDisplayId, seat);
    uint32_t bone = 0;
    C3Vector position;
    const bool loaded = EsteriaResolveRiderSeat(player, bone, position);
    lua_pushinteger(L, player->m_mountDisplayId);
    lua_pushnumber(L, seat.offset.x);
    lua_pushnumber(L, seat.offset.y);
    lua_pushnumber(L, seat.offset.z);
    lua_pushboolean(L, saved);
    lua_pushinteger(L, seat.bone);
    lua_pushinteger(L, loaded ? int(bone) : -1);
    lua_pushinteger(L, loaded ? int(player->m_mountModel->m_shared->m_data->m_bones.m_count) : 0);
    return 8;
}
int RideSetSeat(lua_State* L) {
    const int display = luaL_checkint(L, 1);
    bool valid = display > 0 && display <= 5000000;
    if (lua_isnoneornil(L, 2)) {
        if (valid) EsteriaSetRiderSeat(display, nullptr);
    } else {
        const EsteriaRiderSeat seat{C3Vector(float(luaL_checknumber(L, 2)), float(luaL_checknumber(L, 3)),
                                             float(luaL_checknumber(L, 4))), int32_t(luaL_optint(L, 5, -1))};
        for (float v : {seat.offset.x, seat.offset.y, seat.offset.z})
            valid = valid && std::isfinite(v) && std::fabs(v) <= 3.0f;
        valid = valid && seat.bone >= -1 && seat.bone < 1024;
        if (valid) EsteriaSetRiderSeat(display, &seat);
    }
    auto* player = ClntObjMgrGetActivePlayerObj();
    if (valid && player && player->m_mountDisplayId == display) EsteriaApplyRiderSeat(player);
    lua_pushboolean(L, valid);
    return 1;
}
