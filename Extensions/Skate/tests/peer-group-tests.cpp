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
    using namespace skatepeer;
    Packet p; p.epoch=123; p.map=1820; p.mesh=42; p.state.flags=Active; p.state.sequence=65534;
    auto text=Encode(p); Packet decoded;
    assert(text.size()==70 && Decode(text.data(),text.size(),decoded));
    assert(decoded.map==1820 && decoded.epoch==123 && decoded.mesh==42);
    auto bad=text; bad[8]='G'; assert(!Decode(bad.data(),bad.size(),decoded));
    assert(!Decode(text.data(),69,decoded));
    Lease lease; assert(lease.Accept(p,1000) && !lease.Accept(p,1100));
    p.state.sequence=65535; assert(lease.Accept(p,1100)); p.state.sequence=0; assert(lease.Accept(p,1200));
    p.epoch=124; p.state.sequence=1; assert(lease.Accept(p,1300));
    p.epoch=123; p.state.sequence=1; assert(!lease.Accept(p,1400));
    assert(lease.Visible(2799) && !lease.Visible(2800));

    skatevisual::Mesh mesh; mesh.colors.assign(8,0xff32859d); mesh.uv.resize(8);
    mesh.indices={0,1,2,0,2,3}; mesh.materials={0,0};
    std::vector<skatevisual::Point> a={{-.1f,-.03f,-.5f},{.1f,-.03f,-.5f},{.1f,.03f,-.5f},{-.1f,.03f,-.5f},
        {-.1f,-.03f,.5f},{.1f,-.03f,.5f},{.1f,.03f,.5f},{-.1f,.03f,.5f}};
    auto b=a; for(auto& v:b) { float x=v.x; v.x=v.z+2; v.z=-x+3; v.y+=1; }
    skateboard::Rest ar,br; assert(ar.Make(a) && br.Make(b));
    skateboard::M3 ab,bb; assert(Basis(mesh,ar,ab) && Basis(mesh,br,bb));
    p={}; p.epoch=1; p.map=1820; p.mesh=MeshId(mesh); p.state.flags=Active;
    skateboard::Placed placed{}; float rotation[16];
    characterretarget::Matrix({sinf(.2f),0,0,cosf(.2f)},{},rotation);
    placed.scale=1.3f;
    for(unsigned r=0;r<3;++r) for(unsigned c=0;c<3;++c) {
        placed.rotation[r*3+c]=rotation[r*4+c]; placed.matrix[r*4+c]=rotation[r*4+c]*placed.scale;
    }
    placed.matrix[12]=10; placed.matrix[13]=20; placed.matrix[14]=30; placed.matrix[15]=1;
    Capture(p,placed,{1,2,3},ab); text=Encode(p); assert(Decode(text.data(),text.size(),decoded));
    float remote[16]; assert(Matrix(decoded,bb,{1,2,3},remote));
    for(unsigned i=0;i<a.size();++i) {
        const float x=(a[i].x-ar.centre.x)/.9144f,y=-(a[i].z-ar.centre.z)/.9144f,z=(a[i].y-ar.centre.y)/.9144f;
        const float bx=(b[i].x-br.centre.x)/.9144f,by=-(b[i].z-br.centre.z)/.9144f,bz=(b[i].y-br.centre.y)/.9144f;
        for(unsigned k=0;k<3;++k) {
            const float want=x*placed.matrix[k]+y*placed.matrix[4+k]+z*placed.matrix[8+k]+placed.matrix[12+k];
            const float got=bx*remote[k]+by*remote[4+k]+bz*remote[8+k]+remote[12+k];
            assert(fabsf(want-got)<.002f);
        }
    }
    auto changed=mesh; changed.indices[0]=1; assert(MeshId(changed)!=p.mesh);

    // Execute the actual embedded Lua transport without using any live account or sending a real message.
    lua_State* L=luaL_newstate(); assert(L); luaL_openlibs(L);
    lua_pushlstring(L,text.data(),text.size()); lua_setglobal(L,"packet");
    skatepeerpose::Packet body; body.epoch=p.epoch; body.sequence=p.state.sequence; body.map=p.map; body.mesh=p.mesh; body.rig=1;
    const auto poseText=skatepeerpose::Encode(body); assert(poseText.size()==244);
    lua_pushlstring(L,poseText.data(),poseText.size()); lua_setglobal(L,"posePacket");
    p.actorKnown=true; p.actor[0]=-9480; p.actor[1]=70; p.actor[2]=56; p.sentAt=0xfedcba98;
    const auto riding=Encode(p); assert(riding.size()==104 && Decode(riding.data(),riding.size(),decoded) && decoded.sentAt==0xfedcba98);
    lua_pushlstring(L,riding.data(),riding.size()); lua_setglobal(L,"riding");
    assert(luaL_dostring(L,R"lua(
active=false sent=0 received=0 poseReceived=0 body=nil state=packet
function UnitName() return "Self" end
function CreateFrame() frame={} function frame:RegisterEvent() end function frame:SetScript(k,v) self[k]=v end return frame end
function WrathSkatePeerReceive(name,text) received=received+1 lastName=name end
function WrathSkatePeerPoseReceive(name,text) poseReceived=poseReceived+1 lastPoseName=name end
function WrathSkatePeerState() return state,active,body end
function SendAddonMessage(prefix,text,channel,to)
 -- The sizes mod-esteria-skate relays.
 assert((prefix=="WRSP5" and (#text==70 or #text==104)) or (prefix=="WRRP5" and #text==244))
 assert(channel=="WHISPER" and to=="Self" and #prefix+#text+1<255) sent=sent+1
end
)lua")==0);
    assert(luaL_dostring(L,Lua)==0);
    assert(luaL_dostring(L,R"lua(
frame.OnUpdate(frame,.11) assert(sent==0)
active=true frame.OnUpdate(frame,.05) assert(sent==0)
frame.OnUpdate(frame,.06) assert(sent==1)
active=false frame.OnUpdate(frame,.11) assert(sent==2)
frame.OnUpdate(frame,.11) assert(sent==2) -- one off message, not continuous idle spam
active=true body=posePacket state=riding frame.OnUpdate(frame,.11) assert(sent==4) -- board, then its rider pose
active=false frame.OnUpdate(frame,.11) assert(sent==5) -- off board only, no stale pose
local function Event(...) frame.OnEvent(frame,"CHAT_MSG_ADDON",...) end
Event("WRSP5",packet,"PARTY","Peer") assert(received==0) -- only the relay's channel
Event("WRSP5",packet,"WHISPER","Self") assert(received==0) -- our own echo
Event("WRSP5",packet,"WHISPER","Peer") assert(received==1 and lastName=="Peer")
Event("WRSP5",riding,"WHISPER","Peer") assert(received==2)
Event("WRSP5",packet.."X","WHISPER","Peer") Event("OTHER",packet,"WHISPER","Peer") assert(received==2)
Event("WRRP5",posePacket,"WHISPER","Peer") assert(poseReceived==1 and lastPoseName=="Peer")
Event("WRRP5",posePacket.."X","WHISPER","Peer") Event("WRRP5",posePacket,"RAID","Peer") assert(poseReceived==1)
)lua")==0);
    lua_close(L);
}
