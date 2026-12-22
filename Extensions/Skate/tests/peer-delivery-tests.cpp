#include "SkatePeerPose.h"
#include "Engine/Source/lua-5.1/src/lua.h"
#include "Engine/Source/lua-5.1/src/lauxlib.h"
#include "Engine/Source/lua-5.1/src/lualib.h"
#include <cassert>
#include <windows.h>
int64_t OsGetAsyncClocksPerSecond() { LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x.QuadPart; }
uint64_t OsGetAsyncTimeClocks() { LARGE_INTEGER x; QueryPerformanceCounter(&x); return x.QuadPart; }
void OsValidateFunctionPointer(const void* p) { assert(p); }
int main() {
    skatepeer::Packet packet; packet.epoch=1; packet.map=1820; packet.mesh=42; packet.state.flags=skatepeer::Active;
    skatepeer::Lease stream;
    for(unsigned i=0;i<100;++i) {
        packet.state.sequence=uint16_t(i);
        const uint32_t now=1000+i*100-(i%2?30:0); // 70/130 ms arrival gaps, still exactly 10 Hz.
        assert(stream.Accept(packet,now));
    }
    skatepeer::Lease burst;
    for(unsigned i=0;i<4;++i) { packet.state.sequence=uint16_t(i); assert(burst.Accept(packet,1000)); }
    packet.state.sequence=4; assert(!burst.Accept(packet,1000));
    assert(burst.Accept(packet,1050)); // Refill is bounded; a rejected packet did not consume its sequence.
    assert(!burst.Accept(packet,1060)); // Duplicates never refresh expiry.
    assert(burst.Visible(2549) && !burst.Visible(2550));

    lua_State* L=luaL_newstate(); assert(L); luaL_openlibs(L);
    for(unsigned i=1;i<=3;++i) {
        packet.state.sequence=uint16_t(i); const auto board=skatepeer::Encode(packet);
        skatepeerpose::Packet pose; pose.epoch=packet.epoch; pose.sequence=packet.state.sequence; pose.map=packet.map; pose.mesh=packet.mesh;
        const auto body=skatepeerpose::Encode(pose);
        lua_pushlstring(L,board.data(),board.size()); lua_setglobal(L,("board"+std::to_string(i)).c_str());
        lua_pushlstring(L,body.data(),body.size()); lua_setglobal(L,("pose"+std::to_string(i)).c_str());
    }
    assert(luaL_dostring(L,R"lua(
active=true sent=0 log={}
function UnitName() return "Self" end
function CreateFrame() frame={} function frame:RegisterEvent() end function frame:SetScript(k,v) self[k]=v end return frame end
function WrathSkatePeerReceive(name,text) assert(name=="Peer") log[#log+1]=text end
function WrathSkatePeerPoseReceive(name,text) assert(name=="Peer") log[#log+1]=text end
function WrathSkatePeerState() return board1,active,pose1 end
function SendAddonMessage(prefix,text,channel,to) assert(channel=="WHISPER" and to=="Self") assert(#prefix+#text+1<255) sent=sent+1 end
)lua")==0);
    assert(luaL_dostring(L,skatepeer::Lua)==0);
    assert(luaL_dostring(L,R"lua(
-- Keep the fractional timer remainder: all common display rates sustain the intended ten pairs/second.
for i=1,30 do frame.OnUpdate(frame,.033) end
assert(sent==18) -- nine pairs in .99 s; discarding the remainder emitted only seven
-- Bunched pairs all reach the playback buffer, in order.
for i=1,3 do
 frame.OnEvent(frame,"CHAT_MSG_ADDON","WRSP5",_G["board"..i],"WHISPER","Peer")
 frame.OnEvent(frame,"CHAT_MSG_ADDON","WRRP5",_G["pose"..i],"WHISPER","Peer")
end
assert(#log==6 and log[1]==board1 and log[2]==pose1 and log[5]==board3 and log[6]==pose3)
)lua")==0);
    lua_close(L);
}
