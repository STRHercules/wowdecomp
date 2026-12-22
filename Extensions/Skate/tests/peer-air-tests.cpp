#include "SkatePeerPose.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>

using Point=skatepeerpose::Point;
static float AirGap(Point a,Point b) { return characterretarget::Length(characterretarget::Sub(a,b)); }
static std::vector<unsigned char> File(const std::string& path) {
    std::ifstream f(path,std::ios::binary); return {std::istreambuf_iterator<char>(f),{}};
}
int main() {
    skatepeer::Packet board; board.epoch=1; board.map=1820; board.mesh=42;
    board.state.flags=skatepeer::Active; board.actorKnown=true;
    board.actor[0]=-9480; board.actor[1]=70; board.actor[2]=56;
    auto text=skatepeer::Encode(board); skatepeer::Packet decoded;
    assert(text.size()==104 && text.size()+6<255 && skatepeer::Decode(text.data(),text.size(),decoded));
    assert(decoded.actorKnown && decoded.actor[0]==-9480 && decoded.actor[2]==56);
    assert(skatepeer::NearActor(decoded,{-9480,70,56}) && skatepeer::NearActor(decoded,{-9496,70,56}));
    assert(!skatepeer::NearActor(decoded,{-9496.1f,70,56}));
    auto bad=text; bad[70]=';'; assert(!skatepeer::Decode(bad.data(),bad.size(),decoded));
    bad=text; bad.replace(71,8,"7F800000"); assert(!skatepeer::Decode(bad.data(),bad.size(),decoded));
    bad=text; bad.replace(71,8,"7FC00000"); assert(!skatepeer::Decode(bad.data(),bad.size(),decoded));
    board.actor[0]=1e6f+1; assert(skatepeer::Encode(board).empty()); board.actor[0]=-9480;
    assert(!skatepeer::Decode(text.data(),text.size()-1,decoded));
    auto legacy=board; legacy.actorKnown=false; text=skatepeer::Encode(legacy);
    assert(text.size()==70 && skatepeer::Decode(text.data(),text.size(),decoded) && !decoded.actorKnown);

    skatepeerpose::Packet pose; pose.epoch=1; pose.map=board.map; pose.mesh=board.mesh; pose.rig=3;
    {
        // The reported jitter: 14 yd/s with an ollie, sent every 100 ms, arriving 20..70 ms later, shown at 60 fps.
        const auto path=[](uint32_t ms) { const float s=ms*.001f,air=s-2; return Point{14*s,0,air>0 && air<1.6f?8*air-5*air*air:0}; };
        skatepeerpose::Presentation p; uint32_t next=0,last=0; Point prior{}; float worst=0,wrong=0; unsigned shown=0;
        std::vector<std::pair<uint32_t,uint32_t>> arrivals; // arrival, sent
        for(uint32_t sent=0;sent<5000;sent+=100) { last=(std::max)(last,sent+20+(sent*7/100%6)*10); arrivals.push_back({last,sent}); }
        for(uint32_t now=0;now<5000;now+=16) {
            for(;next<arrivals.size() && arrivals[next].first<=now;++next) {
                const Point at=path(arrivals[next].second); memcpy(board.actor,&at,sizeof(at));
                board.sentAt=arrivals[next].second+70000; board.state.sequence=pose.sequence=uint16_t(next);
                p.Push(board,pose,now);
            }
            if(now<1000) continue;
            skatepeer::Packet b; skatepeerpose::Packet q; Point anchor; p.Sample(now,b,q,anchor);
            const Point ideal=path(now-(p.clock+70000)-p.DelayMs);
            wrong=(std::max)(wrong,AirGap(anchor,ideal));
            if(shown++) worst=(std::max)(worst,AirGap(anchor,prior));
            prior=anchor;
        }
        printf("playback max step=%.3f yd (14 yd/s is %.3f), max error=%.3f yd\n",worst,14*.016f,wrong);
        assert(shown>200 && wrong<.05f && worst<.34f); // up and forward at takeoff is .26 yd a frame
    }
    board.actor[0]=-9480; board.actor[1]=70; board.actor[2]=56;
    const Point ground{-9480,70,56};
    // The board and body consume the same visual anchor; native actor/model data are not rewritten.
    skaterig::Rig rig; rig.skeleton.count=1; rig.skeleton.bones[0].parent=-1;
    float model[16]; characterretarget::Matrix({},ground,model);
    const Point wanted{-9480,70,59}; characterretarget::Pose restored; Point offset;
    assert(skatepeerpose::Restore(pose,rig,model,wanted,restored,offset));
    assert(fabsf(model[14]+offset.z-wanted.z)<1e-5f && model[14]==ground.z);
    skateboard::M3 basis; const double id[]{1,0,0,0,1,0,0,0,1}; std::copy(id,id+9,basis.a);
    float deck[16]; assert(skatepeer::Matrix(board,basis,{wanted.x,wanted.y,wanted.z},deck));
    assert(fabsf(deck[14]-(model[14]+offset.z))<1e-5f);

    if(const char* capture=getenv("SKATE_OLLIE_CAPTURE")) {
        const auto schema=skatevisual::Schema(File(std::string(capture)+"/mesh.bin")); assert(schema);
        const auto bytes=File(std::string(capture)+"/frames.bin");
        std::vector<Point> actors; std::vector<bool> airborne; size_t at=0;
        while(at<bytes.size()) {
            assert(bytes.size()-at>=4); const size_t size=skatewire::Get(bytes.data()+at); at+=4;
            assert(size<=bytes.size()-at && bytes.size()-at-size>=4);
            std::vector<unsigned char> frame(bytes.begin()+at,bytes.begin()+at+size); at+=size+4;
            const auto f=skatevisual::Decode(frame,*schema,true,nullptr,true); assert(f);
            actors.push_back({12345+f->pose.position[0]/.9144f,-23456-f->pose.position[2]/.9144f,1000+f->pose.position[1]/.9144f});
            airborne.push_back(f->pose.airborne!=0);
        }
        assert(actors.size()==604); unsigned airFrames=0; float worstNative=0,worstVisual=0;
        skatepeerpose::Presentation replay; Point priorNative{},priorVisual{}; bool previousAir=false,shown=false;
        board.epoch=pose.epoch=1; board.actorKnown=true;
        for(unsigned i=0;i<actors.size();++i) {
            const uint32_t now=i*1000/60;
            Point native=actors[i];
            // Controlled observer corrections exercise the captured trajectory independently of stock jump prediction.
            if(airborne[i]) native.z+=(i%12==0?.9f:0.f);
            if(i%6==0) {
                board.state.flags=skatepeer::Active|(airborne[i]?skatepeer::Airborne:0);
                board.actor[0]=actors[i].x; board.actor[1]=actors[i].y; board.actor[2]=actors[i].z;
                board.state.sequence=pose.sequence=uint16_t(i); board.sentAt=now;
                replay.Push(board,pose,now);
            }
            skatepeer::Packet b; skatepeerpose::Packet q; Point visual; replay.Sample(now,b,q,visual);
            if(airborne[i] && previousAir && shown) {
                worstNative=(std::max)(worstNative,AirGap(native,priorNative));
                worstVisual=(std::max)(worstVisual,AirGap(visual,priorVisual)); ++airFrames;
            }
            priorNative=native; priorVisual=visual; previousAir=airborne[i]; shown=true;
        }
        printf("captured airborne frames=%u injected-correction max step native=%.6f paired-visual=%.6f yd\n",airFrames,worstNative,worstVisual);
        assert(airFrames>60 && worstNative>.8f && worstVisual<worstNative*.6f);
    }
}
