#include "tensile_press.h"
#include <algorithm>
#include <bit>
#include <array>

namespace tensile {
namespace {
constexpr float r=.022f, pitch=2*r;
constexpr uint32_t weave=0, payload=1, frame=2, receiver=3, rib=4, lug=5, seam=6;
constexpr int cargoSize=27;
constexpr Vec3 front{.478f,.82f,0};
Scene build(Chamber chamber) {
    const bool bridge=chamber==Chamber::Bridge;
    const bool transfer=chamber==Chamber::Transfer;
    const Vec3 end=transfer?Vec3{.478f,1.0f,0}:bridge?Vec3{.478f,1.10f,0}:front;
    Scene s;
    s.boxMin={-1.05f,0,-.55f}; s.boxMax={1.45f,1.7f,.55f};
    s.substeps=16;
    s.matCount=(bridge||transfer)?7:6;
    auto material=[&](uint32_t id,const char* name,float red,float green,float blue,float friction,float mass,float stiff,float strain) {
        auto& m=s.mat[id]; m.color[0]=red; m.color[1]=green; m.color[2]=blue;
        m.friction=friction; m.density=mass; m.linkStiffness=stiff; m.linkBreak=strain;
        s.matName[id]=name;
    };
    material(weave,"Woven sling",.19f,.69f,.72f,.31f,.65f,6e5f,.47f);
    material(payload,"Sealed cargo",1,.72f,.25f,.31f,.85f,3e7f,0);
    material(frame,"Steel anchor",.37f,.40f,.47f,.38f,1,1e7f,0);
    material(receiver,"Catcher",.30f,.65f,.43f,.67f,1,1e7f,0);
    material(rib,"Interlock rib",.78f,.29f,.22f,.56f,1,1e7f,0);
    material(lug,"Draw bar",.55f,.77f,.78f,.30f,1,1e7f,0);
    if(bridge) {
        material(seam,"Sacrificial seam",.86f,.42f,.18f,.31f,.65f,6e5f,.16f);
        s.mat[weave].linkBreak=.92f;
        s.grips={{end}};
    } else if(transfer) {material(seam,"Lift bar",.88f,.57f,.25f,.30f,1,1e7f,0);s.mat[weave].linkBreak=.92f;s.grips={{end},{{-.798f,1.f,0}}};}
    else s.grips={{front},{{.52f,.61f,0}}};
    std::array<std::vector<Link>,64> groups;
    std::vector<uint64_t> used;
    auto add=[&](float x,float y,float z,uint32_t m,uint32_t flags=0) {
        uint32_t id=uint32_t(s.pos.size());
        s.pos.push_back({x,y,z,r}); s.vel.push_back({}); s.phase.push_back(makePhase(m,flags,0));
        s.source.push_back(m==payload?1:0); used.push_back(0);
        return id;
    };
    auto link=[&](uint32_t a,uint32_t b,uint16_t m) {
        unsigned g=std::countr_zero(~(used[a]|used[b]));
        if(g>=groups.size()) throw "Invalid sling link coloring";
        used[a]|=1ull<<g; used[b]|=1ull<<g;
        const auto p=s.pos[a],q=s.pos[b];
        groups[g].push_back({a,b,std::hypot(p.x-q.x,p.y-q.y,p.z-q.z),m});
    };
    constexpr int nx=30,nz=13;
    for(int z=0;z<nz;z++) for(int x=0;x<nx;x++) {
        float t=x/float(nx-1);
        float y=transfer?1.f-.070f*std::sin(t*3.14159265f):bridge?1.10f-.025f*std::sin(t*3.14159265f):
            .82f-.24f*std::sin(t*3.14159265f)+.105f*std::sin(t*3.14159265f)*(z-6)*(z-6)/36.f;
        add(end.x+(x-nx+1)*pitch,y,(z-6)*pitch,x==nx-1?lug:(transfer&&x==0?seam:weave),
            x==0?(transfer?heldBy(1):kFlagPinned):x==nx-1?heldBy(0):0);
    }
    for(auto d: {std::array{1,0}, {0,1},{1,1},{1,-1},{2,0},{0,2}}) {
        for(int z=0;z<nz;z++) for(int x=0;x<nx;x++) {
            int X=x+d[0],Z=z+d[1];
            if(X>=0&&X<nx&&Z>=0&&Z<nz) link(z*nx+x,Z*nx+X,(bridge&&((x<15)!=(X<15)))?seam:weave);
        }
    }
    const auto cargoStart=uint32_t(s.pos.size());
    for(int z=0;z<3;z++) for(int y=0;y<3;y++) for(int x=0;x<3;x++)
        add((bridge||transfer?-.204f:-.292f)+x*pitch,(transfer?.99f:bridge?1.145f:.67f)+y*pitch,(z-1)*pitch,payload);
    for(unsigned i=0;i<cargoSize;i++) for(unsigned j=i+1;j<cargoSize;j++) {
        const auto a=s.pos[cargoStart+i],b=s.pos[cargoStart+j];
        if(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)<pitch*1.75f) link(cargoStart+i,cargoStart+j,payload);
    }
    if(!transfer) for(int z=-6;z<=6;z++) for(int y=0;y<(bridge?23:16);y++)
        add(end.x-(nx-1)*pitch,.13f+y*pitch,z*pitch,frame,kFlagPinned);
    if(bridge) {
        for(int z=-8;z<=8;z++) for(int x=0;x<38;x++) {
            add(-.76f+x*pitch,.115f,z*pitch,receiver,kFlagPinned);
            for(int y=1;y<8;y++) if(x==0||x==37||std::abs(z)==8)
                add(-.76f+x*pitch,.115f+y*pitch,z*pitch,receiver,kFlagPinned);
        }
    } else {
        for(int z=-7;z<=7;z++) for(int x=0;x<17;x++) {
            add(.47f+x*pitch,.115f,z*pitch,receiver,kFlagPinned);
            for(int y=1;y<7;y++) if(x==16||std::abs(z)==7) add(.47f+x*pitch,.115f+y*pitch,z*pitch,receiver,kFlagPinned);
        }
        if(!transfer) for(int z=-6;z<=6;z++) for(int y=0;y<9;y++)
            add(.52f,.34f+y*pitch,z*pitch,rib,heldBy(1));
    }
    s.groupStart={0};
    for(auto& g:groups) if(!g.empty()) {
        s.links.insert(s.links.end(),g.begin(),g.end());
        s.groupStart.push_back(uint32_t(s.links.size()));
    }
    return s;
}
}
SlingPress::SlingPress(Chamber chamber):chamber_(chamber),scene_(build(chamber)) {
    sim_.load(scene_,true);
    sim_.snapshot(particles_);
    frame_.originalFound=uint32_t(std::count_if(particles_.begin(),particles_.end(),[](const auto& p){return p.source==1&&p.material==payload;}));
}
void SlingPress::reset() {
    sim_.reset();
    frame_={}; draw_=desired_=open_=lift_=desiredLift_=0; held_=flight_=0;
    sim_.snapshot(particles_);
    frame_.originalFound=uint32_t(std::count_if(particles_.begin(),particles_.end(),[](const auto& p){return p.source==1&&p.material==payload;}));
}
void SlingPress::drawBy(float delta) { setDraw(desired_+delta); }
void SlingPress::setDraw(float value) {
    if (frame_.result!=Result::Ready && frame_.result!=Result::Drawing) return;
    desired_=chamber_==Chamber::Transfer?std::clamp(value,0.f,1.f):std::clamp(value,-.20f,1.55f);
    frame_.result=Result::Drawing;
}
std::vector<uint32_t> SlingPress::brokenMask() {
    std::vector<uint32_t> result((scene_.links.size()+31)/32);
    sim_.stageBroken(result.data()); sim_.finish(); return result;
}
Vec3 SlingPress::drawPose(float value) const {
    if(chamber_==Chamber::Bridge) return {.478f+.58f*value,1.10f-.12f*value,0};
    if(chamber_==Chamber::Transfer) return {.478f-.16f*value,1.f-.53f*value,0};
    const float stroke=std::min(value/.92f,1.f);
    return {.478f+.15f*stroke+1.40f*std::max(value-1.16f,0.f),.82f-.59f*stroke,0};
}
void SlingPress::setLift(float value) {
    if(chamber_==Chamber::Transfer && (frame_.result==Result::Ready||frame_.result==Result::Drawing)) {desiredLift_=std::clamp(value,0.f,1.f);frame_.result=Result::Drawing;}
}
Vec3 SlingPress::liftPose(float value) const {return {-.798f+.13f*value,1.f+.43f*value,0};}
uint32_t SlingPress::seamLinks() const {
    uint32_t n=0; for(const auto& l:scene_.links) n+=l.material==seam; return n;
}
void SlingPress::release() {
    if(frame_.result==Result::Ready || frame_.result==Result::Drawing) frame_.result=Result::Released;
}
bool SlingPress::reopen() {
    // Transfer's attempt lock is purely a grip lock, not a physical release.
    // Resume the exact same intact solver state; no reset or repaired links.
    if(chamber_!=Chamber::Transfer || frame_.result!=Result::Missed || frame_.broken!=0) return false;
    frame_.result=Result::Drawing;
    held_=flight_=0;frame_.settleTicks=0;
    return true;
}
void SlingPress::advance() {
    if(frame_.result==Result::Seated||frame_.result==Result::Missed||frame_.result==Result::Torn) return;
    draw_+=std::clamp(desired_-draw_,-.014f,.014f);
    lift_+=std::clamp(desiredLift_-lift_,-.014f,.014f);
    if(frame_.result==Result::Released) {open_=std::min(1.f,open_+.018f); ++flight_;}
    SimParams p; p.boxMin=scene_.boxMin;p.boxMax=scene_.boxMax;
    p.dt=1.f/(60*scene_.substeps); p.sleeping=false; p.reproducible=true;
    const bool bridge=chamber_==Chamber::Bridge;
    p.airDrag=.4f; p.gripCount=bridge?1:2;
    p.grips[0]=scene_.grips[0];p.grips[0].center=drawPose(draw_);
    if(!bridge){ p.grips[1]=scene_.grips[1]; if(chamber_==Chamber::Transfer) p.grips[1].center=liftPose(lift_); else p.grips[1].center.y+=.73f*open_; }
    std::copy_n(scene_.mat,kMaxMaterials,p.mat);
    sim_.step(p,scene_.substeps);
    sim_.snapshot(particles_);
    frame_.broken=sim_.stats().brokenLinks;
    frame_.seamBroken=0;
    if(bridge&&frame_.broken) {
        const auto bits=brokenMask();
        for(size_t i=0;i<scene_.links.size();++i)
            if(scene_.links[i].material==seam&&(bits[i/32]&(1u<<(i%32)))) ++frame_.seamBroken;
    }
    frame_.inside=0;frame_.speed=0;frame_.cargo={};
    unsigned found=0;
    for(const auto& v:particles_) if(v.source==1 && v.material==payload) {
        ++found;
        const auto c=v.position;
        frame_.inside+=bridge?(c.x>-.70f&&c.x<.80f&&c.y>.10f&&c.y<.32f&&std::abs(c.z)<.29f):(c.x>(chamber_==Chamber::Transfer?.47f:.49f)&&c.x<1.16f&&c.y>.10f&&c.y<.31f&&std::abs(c.z)<.27f);
        frame_.speed=std::max(frame_.speed,std::hypot(v.velocity.x,v.velocity.y,v.velocity.z));
        frame_.cargo.x+=c.x/cargoSize;frame_.cargo.y+=c.y/cargoSize;frame_.cargo.z+=c.z/cargoSize;
    }
    frame_.originalFound=found;
    const bool torn=(chamber_==Chamber::Transfer&&frame_.broken>0)||(!bridge&&frame_.broken>12)||(bridge&&frame_.broken>frame_.seamBroken);
    // Report the same physical predicate that gates acceptance, even before lock.
    // Qualifying dwell still accrues ONLY after release/lock.
    frame_.restQualified=!torn&&found==cargoSize&&frame_.inside==cargoSize&&frame_.speed<.18f&&(!bridge||(frame_.seamBroken==seamLinks()&&frame_.broken==frame_.seamBroken));
    if(torn) {frame_.result=Result::Torn;held_=0;}
    else if(frame_.result==Result::Released) {
        held_=frame_.restQualified?held_+1:0;
        if(held_>=requiredSettledTicks) frame_.result=Result::Seated;
        else if(flight_>480) frame_.result=Result::Missed;
    }
    frame_.settleTicks=uint32_t(held_);
}
}
