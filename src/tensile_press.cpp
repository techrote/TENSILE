#include "tensile_press.h"
#include <algorithm>
#include <bit>
#include <array>
#include <fstream>
#include <sstream>
#include <set>
#include <stdexcept>

namespace tensile {
namespace {
constexpr float r=.022f, pitch=2*r;
constexpr uint32_t weave=0,payload=1,frame=2,receiver=3,rib=4,lug=5,seam=6,net=7;
constexpr float pi=3.14159265f;
bool finite(Vec3 v) {return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
bool inside(Vec3 v,Vec3 a,Vec3 b) {return v.x>=a.x&&v.x<=b.x&&v.y>=a.y&&v.y<=b.y&&v.z>=a.z&&v.z<=b.z;}
void require(bool condition,const char* message){if(!condition) throw std::runtime_error(message);}
uint32_t countCargo(const RigRecipe& q){
    uint64_t count=1;for(int n:q.cargoShape){require(n>0&&uint32_t(n)<=kMaxParticles,"Invalid cargo shape");count*=uint64_t(n);require(count<=kMaxParticles,"Cargo exceeds native scene particle limit");}
    return uint32_t(count);
}
void validate(const RigRecipe& q){
    require(q.clothX>=3&&q.clothZ>=3&&q.clothX<=int(kMaxParticles)&&q.clothZ<=int(kMaxParticles)&&uint64_t(q.clothX)*q.clothZ<=kMaxParticles,"Invalid cloth dimensions");
    require(q.substeps>0&&q.substeps<=kMaxSubsteps,"Substeps outside native range");
    require(finite(q.boxMin)&&finite(q.boxMax)&&q.boxMin.x<q.boxMax.x&&q.boxMin.y<q.boxMax.y&&q.boxMin.z<q.boxMax.z,"Invalid world bounds");
    require(finite(q.drawStart)&&finite(q.drawTravel)&&finite(q.liftStart)&&finite(q.liftTravel)&&finite(q.cargoOrigin)&&finite(q.goalMin)&&finite(q.goalMax)&&finite(q.ribOrigin)&&finite(q.ribGripStart),"Nonfinite authored position or travel");
    require(q.goalMin.x<q.goalMax.x&&q.goalMin.y<q.goalMax.y&&q.goalMin.z<q.goalMax.z&&inside(q.goalMin,q.boxMin,q.boxMax)&&inside(q.goalMax,q.boxMin,q.boxMax),"Invalid receiver goal volume");
    require(q.catcherColumns>=2&&q.catcherColumns<=int(kMaxParticles)&&q.catcherHalfRows>=1&&q.catcherHalfRows<1000000&&q.catcherWallRows>=1&&q.catcherWallRows<=int(kMaxParticles)&&q.frameRows>=0&&q.frameRows<=int(kMaxParticles),"Invalid fixture dimensions");
    require(std::isfinite(q.catcherX)&&std::isfinite(q.catcherY)&&std::isfinite(q.catcherZ)&&std::isfinite(q.sag)&&std::isfinite(q.crown)&&std::isfinite(q.slingStroke)&&q.slingStroke>0&&std::isfinite(q.overdrawStart)&&std::isfinite(q.overdrawExtra)&&std::isfinite(q.ribTravel),"Invalid authored geometry");
    require(std::isfinite(q.weaveStiffness)&&q.weaveStiffness>0&&std::isfinite(q.weaveBreak)&&q.weaveBreak>0&&std::isfinite(q.seamBreak)&&q.seamBreak>0&&std::isfinite(q.cargoDensity)&&q.cargoDensity>0&&q.allowedBreaks>=0,"Invalid material or fracture contract");
    if(q.kind==Chamber::Bridge) require(q.seamColumn>0&&q.seamColumn<q.clothX,"Seam must cross cloth interior");
    if(q.catchNet) require(finite(q.netOrigin)&&q.netX>=3&&q.netZ>=3&&uint64_t(q.netX)*q.netZ<=kMaxParticles&&std::isfinite(q.netSag)&&std::isfinite(q.netStiffness)&&q.netStiffness>0&&std::isfinite(q.netBreak)&&q.netBreak>0,"Invalid secondary catch net");
    const uint64_t rows=2ull*q.catcherHalfRows+1,cols=q.catcherColumns,wallRows=q.catcherWallRows-1;
    // Exact upper bound for floor + all configured walls; not an invented performance cap.
    const uint64_t catcher=rows*cols+wallRows*(2*cols+(rows-2)*(q.catcherLeftWall?2:1));
    const uint64_t total=uint64_t(q.clothX)*q.clothZ+countCargo(q)+catcher+(q.catchNet?uint64_t(q.netX)*q.netZ:0)+(q.kind!=Chamber::Transfer?uint64_t(q.frameRows)*q.clothZ:0)+(q.kind==Chamber::Sling?9ull*q.clothZ:0);
    require(total<=kMaxParticles,"Authored scene exceeds native particle limit");
}
}
RigRecipe builtInRecipe(Chamber kind){
    RigRecipe q;q.kind=kind;
    if(kind==Chamber::Bridge){
        q.name="Fracture Bridge"; q.drawStart={.478f,1.10f,0};q.drawTravel={.58f,-.12f,0};q.sag=.025f;q.crown=0;
        q.cargoOrigin={-.204f,1.145f,0};q.weaveBreak=.92f;q.frameRows=23;
        q.catcherX=-.76f;q.catcherColumns=38;q.catcherHalfRows=8;q.catcherWallRows=8;q.catcherLeftWall=true;
        q.goalMin={-.70f,.10f,-.29f};q.goalMax={.80f,.32f,.29f};
    } else if(kind==Chamber::Transfer){
        q.name="Twin-Grip Transfer";q.drawStart={.478f,1.0f,0};q.drawTravel={-.16f,-.53f,0};q.sag=.070f;q.crown=0;
        q.cargoOrigin={-.204f,.99f,0};q.weaveBreak=.92f;q.goalMin.x=.47f;q.allowedBreaks=0;
    }
    return q;
}
RigRecipe workshopRecipe(){
    RigRecipe q=builtInRecipe(Chamber::Transfer);q.name="Twin-Net Catchworks";
    q.boxMin={-1.2f,0,-.80f};q.boxMax={1.9f,2.05f,.80f};
    q.clothX=36;q.clothZ=25;q.drawStart={.68f,1.28f,0};q.liftStart={-.86f,1.28f,0};
    q.drawTravel={-.12f,-.66f,0};q.liftTravel={.13f,.45f,0};q.sag=.09f;
    q.cargoOrigin={-.17f,1.26f,0};q.cargoShape={4,4,4};
    q.catcherX=.68f;q.catcherColumns=24;q.catcherHalfRows=14;q.catcherWallRows=10;
    q.goalMin={.68f,.10f,-.58f};q.goalMax={1.66f,.75f,.58f};
    q.catchNet=true;q.netOrigin={.70f,.49f,0};q.netX=22;q.netZ=25;q.netSag=.10f;
    return q;
}
RigRecipe loadRecipe(const std::filesystem::path& file){
    std::ifstream input(file);if(!input) throw std::runtime_error("Cannot open TENSILE recipe");
    RigRecipe q;std::string line;bool header=false,templ=false;unsigned lineNumber=0; std::set<std::string> seen;
    while(std::getline(input,line)){
        ++lineNumber;auto comment=line.find('#');if(comment!=std::string::npos)line.resize(comment);
        std::istringstream row(line);std::string key;if(!(row>>key))continue;
        auto fail=[&](const char* why){throw std::runtime_error("Recipe line "+std::to_string(lineNumber)+": "+why);};
        if(!header){int version=0;std::string extra;if(key!="tensile"||!(row>>version)||version!=1||(row>>extra))fail("expected tensile 1");header=true;continue;}
        if(!templ){std::string value,extra;if(key!="template"||!(row>>value)||(row>>extra))fail("expected template sling, bridge, transfer or workshop");
            if(value=="sling")q=builtInRecipe(Chamber::Sling);else if(value=="bridge")q=builtInRecipe(Chamber::Bridge);else if(value=="transfer")q=builtInRecipe(Chamber::Transfer);else if(value=="workshop")q=workshopRecipe();else fail("unknown template");
            templ=true;continue;}
        if(!seen.insert(key).second) fail("duplicate field");
        auto vec=[&](Vec3& a){return bool(row>>a.x>>a.y>>a.z);};
        bool ok=false;
        if(key=="name"){std::getline(row>>std::ws,q.name);ok=!q.name.empty()&&q.name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_ .") == std::string::npos;row.clear();}
        else if(key=="bounds")ok=vec(q.boxMin)&&vec(q.boxMax);
        else if(key=="substeps")ok=bool(row>>q.substeps);
        else if(key=="cloth")ok=bool(row>>q.clothX>>q.clothZ>>q.sag>>q.crown);
        else if(key=="draw_start")ok=vec(q.drawStart);
        else if(key=="draw_travel")ok=vec(q.drawTravel);
        else if(key=="lift_start")ok=vec(q.liftStart);
        else if(key=="lift_travel")ok=vec(q.liftTravel);
        else if(key=="sling_stroke")ok=bool(row>>q.slingStroke>>q.overdrawStart>>q.overdrawExtra);
        else if(key=="seam_column")ok=bool(row>>q.seamColumn);
        else if(key=="frame_rows")ok=bool(row>>q.frameRows);
        else if(key=="cargo_origin")ok=vec(q.cargoOrigin);
        else if(key=="cargo_shape")ok=bool(row>>q.cargoShape[0]>>q.cargoShape[1]>>q.cargoShape[2]);
        else if(key=="material")ok=bool(row>>q.weaveStiffness>>q.weaveBreak>>q.seamBreak>>q.cargoDensity>>q.allowedBreaks);
        else if(key=="receiver"){int left=0;ok=bool(row>>q.catcherX>>q.catcherY>>q.catcherZ>>q.catcherColumns>>q.catcherHalfRows>>q.catcherWallRows>>left)&&(left==0||left==1);q.catcherLeftWall=left==1;}
        else if(key=="goal")ok=vec(q.goalMin)&&vec(q.goalMax);
        else if(key=="rib")ok=vec(q.ribOrigin)&&vec(q.ribGripStart)&&bool(row>>q.ribTravel);
        else if(key=="catch_net"){int active=0;ok=bool(row>>active)&&(active==0||active==1);q.catchNet=active==1;if(ok&&q.catchNet)ok=vec(q.netOrigin)&&bool(row>>q.netX>>q.netZ>>q.netSag>>q.netStiffness>>q.netBreak);}
        else fail("unknown field");
        std::string extra;if(!ok||(row>>extra))fail("invalid field values");
    }
    require(header&&templ,"Recipe is missing version or template");
    validate(q);return q;
}
Scene buildRigScene(const RigRecipe& q){
    validate(q);
    const bool bridge=q.kind==Chamber::Bridge,transfer=q.kind==Chamber::Transfer;
    const Vec3 end=q.drawStart;
    Scene s;s.boxMin=q.boxMin;s.boxMax=q.boxMax;s.substeps=q.substeps;s.matCount=q.catchNet?8:(bridge||transfer?7:6);
    auto material=[&](uint32_t id,const char* name,float red,float green,float blue,float friction,float mass,float stiff,float strain) {
        auto& m=s.mat[id];m.color[0]=red;m.color[1]=green;m.color[2]=blue;
        m.friction=friction;m.density=mass;m.linkStiffness=stiff;m.linkBreak=strain;s.matName[id]=name;
    };
    material(weave,"Woven sling",.19f,.69f,.72f,.31f,.65f,q.weaveStiffness,q.weaveBreak);
    material(payload,"Sealed cargo",1,.72f,.25f,.31f,q.cargoDensity,3e7f,0);
    material(frame,"Steel anchor",.37f,.40f,.47f,.38f,1,1e7f,0);
    material(receiver,"Catcher",.30f,.65f,.43f,.67f,1,1e7f,0);
    material(rib,"Interlock rib",.78f,.29f,.22f,.56f,1,1e7f,0);
    material(lug,"Draw bar",.55f,.77f,.78f,.30f,1,1e7f,0);
    if(bridge){material(seam,"Sacrificial seam",.86f,.42f,.18f,.31f,.65f,q.weaveStiffness,q.seamBreak);s.grips={{end}};}
    else if(transfer){material(seam,"Lift bar",.88f,.57f,.25f,.30f,1,1e7f,0);s.grips={{end},{q.liftStart}};}
    else s.grips={{end},{q.ribGripStart}};
    if(q.catchNet)material(net,"Catch weave",.45f,.75f,.57f,.60f,.65f,q.netStiffness,q.netBreak);
    std::array<std::vector<Link>,64> groups;std::vector<uint64_t> used;
    auto add=[&](float x,float y,float z,uint32_t m,uint32_t flags=0) {
        require(inside({x,y,z},s.boxMin,s.boxMax),"Geometry outside authored world bounds");
        require(s.pos.size()<kMaxParticles,"Native particle limit exceeded");
        uint32_t id=uint32_t(s.pos.size());s.pos.push_back({x,y,z,r});s.vel.push_back({});s.phase.push_back(makePhase(m,flags,0));
        s.source.push_back(m==payload?1:0);used.push_back(0);return id;
    };
    auto link=[&](uint32_t a,uint32_t b,uint16_t m) {
        unsigned g=std::countr_zero(~(used[a]|used[b]));
        require(g<groups.size(),"Invalid link colouring for authored topology");
        used[a]|=1ull<<g;used[b]|=1ull<<g;const auto p=s.pos[a],q=s.pos[b];
        groups[g].push_back({a,b,std::hypot(p.x-q.x,p.y-q.y,p.z-q.z),m});
    };
    const int nx=q.clothX,nz=q.clothZ,zmid=nz/2;
    for(int z=0;z<nz;z++)for(int x=0;x<nx;x++){
        const float t=x/float(nx-1),wave=std::sin(t*pi);
        const float y=end.y-q.sag*wave+q.crown*wave*float(z-zmid)*float(z-zmid)/(float(zmid)*float(zmid));
        add(end.x+(x-nx+1)*pitch,y,end.z+(z-zmid)*pitch,x==nx-1?lug:(transfer&&x==0?seam:weave),x==0?(transfer?heldBy(1):kFlagPinned):x==nx-1?heldBy(0):0);
    }
    auto weaveLinks=[&](uint32_t offset,int sx,int sz,bool weak,uint16_t fabric) {
        for(auto d:{std::array{1,0},{0,1},{1,1},{1,-1},{2,0},{0,2}})
            for(int z=0;z<sz;z++)for(int x=0;x<sx;x++){
                int X=x+d[0],Z=z+d[1];
                if(X>=0&&X<sx&&Z>=0&&Z<sz)link(offset+z*sx+x,offset+Z*sx+X,(weak&&((x<q.seamColumn)!=(X<q.seamColumn)))?seam:fabric);
            }
    };
    weaveLinks(0,nx,nz,bridge,weave);
    const auto cargoStart=uint32_t(s.pos.size());
    const int cx=q.cargoShape[0],cy=q.cargoShape[1],cz=q.cargoShape[2];
    for(int z=0;z<cz;z++)for(int y=0;y<cy;y++)for(int x=0;x<cx;x++)
        add(q.cargoOrigin.x+x*pitch,q.cargoOrigin.y+y*pitch,q.cargoOrigin.z+(z-cz/2)*pitch,payload);
    // Enumerate neighbours in the same ascending ID order as legacy all-pairs,
    // but O(n) for a large authored cargo grid instead of quadratic pair searches.
    for(int z=0;z<cz;z++)for(int y=0;y<cy;y++)for(int x=0;x<cx;x++){
        const uint32_t i=uint32_t((z*cy+y)*cx+x);std::array<uint32_t,26> neighbours{};int count=0;
        for(int Z=std::max(0,z-1);Z<=std::min(cz-1,z+1);Z++)
            for(int Y=std::max(0,y-1);Y<=std::min(cy-1,y+1);Y++)
                for(int X=std::max(0,x-1);X<=std::min(cx-1,x+1);X++){
                    uint32_t j=uint32_t((Z*cy+Y)*cx+X);if(j>i)neighbours[count++]=j;
                }
        for(int k=0;k<count;k++){
            const auto j=neighbours[k];const auto a=s.pos[cargoStart+i],b=s.pos[cargoStart+j];
            if(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)<pitch*1.75f)link(cargoStart+i,cargoStart+j,payload);
        }
    }
    if(!transfer)for(int z=-zmid;z<=nz-zmid-1;z++)for(int y=0;y<q.frameRows;y++)
        add(end.x-(nx-1)*pitch,.13f+y*pitch,end.z+z*pitch,frame,kFlagPinned);
    for(int z=-q.catcherHalfRows;z<=q.catcherHalfRows;z++)for(int x=0;x<q.catcherColumns;x++){
        add(q.catcherX+x*pitch,q.catcherY,q.catcherZ+z*pitch,receiver,kFlagPinned);
        for(int y=1;y<q.catcherWallRows;y++)if((q.catcherLeftWall&&x==0)||x==q.catcherColumns-1||std::abs(z)==q.catcherHalfRows)
            add(q.catcherX+x*pitch,q.catcherY+y*pitch,q.catcherZ+z*pitch,receiver,kFlagPinned);
    }
    if(!transfer&&!bridge)for(int z=-zmid;z<=nz-zmid-1;z++)for(int y=0;y<9;y++)
        add(q.ribOrigin.x,q.ribOrigin.y+y*pitch,q.ribOrigin.z+z*pitch,rib,heldBy(1));
    if(q.catchNet){
        const auto offset=uint32_t(s.pos.size());
        for(int z=0;z<q.netZ;z++)for(int x=0;x<q.netX;x++)
            add(q.netOrigin.x+x*pitch,q.netOrigin.y-q.netSag*std::sin(x/float(q.netX-1)*pi),q.netOrigin.z+(z-q.netZ/2)*pitch,net,(x==0||x==q.netX-1)?kFlagPinned:0);
        weaveLinks(offset,q.netX,q.netZ,false,net);
    }
    s.groupStart={0};for(auto& g:groups)if(!g.empty()){s.links.insert(s.links.end(),g.begin(),g.end());s.groupStart.push_back(uint32_t(s.links.size()));}
    return s;
}
SlingPress::SlingPress(Chamber chamber):SlingPress(builtInRecipe(chamber)) {}
SlingPress::SlingPress(const RigRecipe& recipe):recipe_(recipe),chamber_(recipe.kind),cargoCount_(countCargo(recipe)),scene_(buildRigScene(recipe)) {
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
    const auto p=recipe_.drawStart,d=recipe_.drawTravel;
    if(chamber_==Chamber::Bridge||chamber_==Chamber::Transfer)return {p.x+d.x*value,p.y+d.y*value,p.z+d.z*value};
    const float stroke=std::min(value/recipe_.slingStroke,1.f);
    return {p.x+d.x*stroke+recipe_.overdrawExtra*std::max(value-recipe_.overdrawStart,0.f),p.y+d.y*stroke,p.z+d.z*stroke};
}
void SlingPress::setLift(float value) {
    if(chamber_==Chamber::Transfer && (frame_.result==Result::Ready||frame_.result==Result::Drawing)) {desiredLift_=std::clamp(value,0.f,1.f);frame_.result=Result::Drawing;}
}
Vec3 SlingPress::liftPose(float value) const {const auto p=recipe_.liftStart,d=recipe_.liftTravel;return {p.x+d.x*value,p.y+d.y*value,p.z+d.z*value};}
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
    if(!bridge){ p.grips[1]=scene_.grips[1]; if(chamber_==Chamber::Transfer) p.grips[1].center=liftPose(lift_); else p.grips[1].center.y+=recipe_.ribTravel*open_; }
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
        const auto a=recipe_.goalMin,b=recipe_.goalMax;
        frame_.inside+=c.x>a.x&&c.x<b.x&&c.y>a.y&&c.y<b.y&&c.z>a.z&&c.z<b.z;
        frame_.speed=std::max(frame_.speed,std::hypot(v.velocity.x,v.velocity.y,v.velocity.z));
        frame_.cargo.x+=c.x/cargoCount_;frame_.cargo.y+=c.y/cargoCount_;frame_.cargo.z+=c.z/cargoCount_;
    }
    frame_.originalFound=found;
    const bool torn=bridge?frame_.broken>frame_.seamBroken:frame_.broken>uint32_t(recipe_.allowedBreaks);
    // Report the same physical predicate that gates acceptance, even before lock.
    // Qualifying dwell still accrues ONLY after release/lock.
    frame_.restQualified=!torn&&found==cargoCount_&&frame_.inside==cargoCount_&&frame_.speed<.18f&&(!bridge||(frame_.seamBroken==seamLinks()&&frame_.broken==frame_.seamBroken));
    if(torn) {frame_.result=Result::Torn;held_=0;}
    else if(frame_.result==Result::Released) {
        held_=frame_.restQualified?held_+1:0;
        if(held_>=requiredSettledTicks) frame_.result=Result::Seated;
        else if(flight_>480) frame_.result=Result::Missed;
    }
    frame_.settleTicks=uint32_t(held_);
}
}
