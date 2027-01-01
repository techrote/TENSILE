#include "tensile_press.h"
#include <algorithm>
#include <bit>
#include <array>
#include <fstream>
#include <iomanip>
#include <limits>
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
void validateLiftworks(const RigRecipe& q){
    const auto& a=q.liftSensor;
    require(q.kind==Chamber::Counterweight&&q.interlock,"Not a Liftworks recipe");
    require(std::isfinite(a.payloadMinY)&&std::isfinite(a.payloadCenterY)&&std::isfinite(a.ballastMaxY)&&std::isfinite(a.maxSpeed)&&std::isfinite(a.shelfDistance),"Nonfinite Liftworks fields");
    require(a.payloadMinY>.05f&&a.payloadCenterY>=a.payloadMinY&&a.payloadCenterY<3.5f&&a.ballastMaxY>.05f&&a.ballastMaxY<3.5f,"Lift sensor heights outside physical fixture");
    require(a.maxSpeed>0.f&&a.maxSpeed<=1.f&&a.dwellTicks>=1&&a.dwellTicks<=120,"Lift sensor speed/dwell outside authored range");
    // The outermost shelf particle starts at x=3.612, radius .022, world ends at x=5.2.
    require(a.shelfDistance>0.f&&a.shelfDistance<=1.45f&&a.shelfTicks>=30&&a.shelfTicks<=240,"Shelf travel outside fixture/timing bounds");
    const auto& c=q.liftConstruction;
    const auto& n=c.platenShape;
    // Stock must fit the real upper shelf; guides must stay below its swept plane.
    require(n[0]>=5&&n[0]<=17&&n[1]>=2&&n[1]<=12&&n[2]>=5&&n[2]<=21,"Platen dimensions outside shelf/world clearance");
    require(std::isfinite(c.floorY)&&c.floorY>=.20f&&c.floorY<=1.15f,"Receiver floor outside fixture clearance");
    require(c.guardRows>=1&&c.guardRows<=18&&c.guardMask>=0&&c.guardMask<=3,"Invalid receiver guard layout");
    require(c.floorLayers>=1&&c.floorLayers<=4,"Invalid receiver floor layers");
    const auto& relay=q.liftRelay;
    require(relay.mode>=0&&relay.mode<=5&&relay.width>=5&&relay.width<=17&&relay.height>=2&&relay.height<=12&&relay.dwellTicks>=1&&relay.dwellTicks<=120,"Invalid relay construction or link");
    require(relay.depth>=5&&relay.depth<=21&&relay.guardMask>=0&&relay.guardMask<=3&&relay.floorLayers>=1&&relay.floorLayers<=4&&std::isfinite(relay.floorY)&&relay.floorY>=.20f&&relay.floorY<=1.15f,"Invalid relay receiver geometry");
    require(relay.stockProfile>=0&&relay.stockProfile<=2,"Invalid B stock material profile");
    // Minimum spacing clears the entire A shelf sweep, not merely its initial pose.
    // Elevation bounds retain guide, stock and shelf clearance in the existing world.
    require(std::isfinite(relay.offsetX)&&relay.offsetX>=2.50f&&relay.offsetX<=6.f&&std::isfinite(relay.shelfY)&&relay.shelfY>=1.90f&&relay.shelfY<=2.65f&&relay.shelfY+0.00001f>=relay.floorY+.95f,"B module placement outside physical clearance");
    require(!q.name.empty()&&q.name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_ .")==std::string::npos,"Invalid Liftworks name");
}
void validateReboundLayout(const RigRecipe& q){
    require(q.kind==Chamber::Rebound&&q.reboundMode>=0&&q.reboundMode<=3,"Invalid Rebound mode");
    const auto& c=q.reboundLayout.centers;const auto& m=q.reboundLayout.springMasks;
    require(std::isfinite(c[0])&&std::isfinite(c[1])&&std::abs(c[0])<=3.5f&&std::abs(c[1])<=3.5f&&c[1]-c[0]>=2.30f,"Rebound bay centers overlap or exceed authored range");
    require(m[0]>=0&&m[0]<=63&&m[1]>=0&&m[1]<=63,"Rebound spring mask outside six columns");
    require(q.reboundLayout.couplerRows>=0&&q.reboundLayout.couplerRows<=255,"Rebound coupler mask outside eight rows");
    require(std::isfinite(q.reboundLayout.springStiffness)&&q.reboundLayout.springStiffness>=100000.f&&q.reboundLayout.springStiffness<=1600000.f,"Rebound spring stiffness outside authored range");
    require(q.reboundMode==3||(c==ReboundLayoutRecipe{}.centers&&m==ReboundLayoutRecipe{}.springMasks&&q.reboundLayout.couplerRows==0&&q.reboundLayout.springStiffness==400000.f),"Only split Rebound is layout-editable");
    require(!q.name.empty()&&q.name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_ .")==std::string::npos,"Invalid Rebound name");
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
namespace {
// Stage C fixture with bounded authored placement and spring connections in split mode.
Scene buildRebound(const RigRecipe& q) {
 validateReboundLayout(q);const int mode=q.reboundMode;
 Scene s; s.boxMin={-2.0f,0,-1.1f};s.boxMax={2.2f,1.6f,1.1f};s.substeps=16;s.matCount=8;s.grips={{{-0.66f,.20f,0}}};
 std::array<std::vector<Link>,64> gs; std::vector<uint64_t> used; const float r=.022f,p=.044f;
 auto mat=[&](int i,float density,float stiff,float br,float fric){s.mat[i].density=density;s.mat[i].linkStiffness=stiff;s.mat[i].linkBreak=br;s.mat[i].friction=fric;s.mat[i].linkDamping=.006f;};
 mat(0,1,q.reboundLayout.springStiffness,0,.1f);mat(1,.65f,3e7f,0,.02f);mat(2,1,3e7f,0,.1f);mat(3,1,2e7f,0,.01f);mat(4,.4f,1.5e6f,.035f,.1f);mat(5,1,1e7f,0,.1f);mat(6,1,3e7f,0,.1f);mat(7,1,1.5e6f,0,.1f);
 auto add=[&](float x,float y,float z,int m,uint32_t f=0,uint32_t source=0){uint32_t n=uint32_t(s.pos.size());s.pos.push_back({x,y,z,r});s.vel.push_back({});s.phase.push_back(makePhase(m,f,0));s.source.push_back(source);used.push_back(0);return n;};
 auto link=[&](int a,int b,int m){auto n=std::countr_zero(~(used[a]|used[b]));if(n>=64)throw std::runtime_error("group");used[a]|=1ull<<n;used[b]|=1ull<<n;auto A=s.pos[a],B=s.pos[b];gs[n].push_back({uint32_t(a),uint32_t(b),std::hypot(A.x-B.x,A.y-B.y,A.z-B.z),uint16_t(m)});};
 auto block=[&](int nx,int ny,int nz,float ox,float oy,float oz,int m,uint32_t f,uint32_t source,bool fixedTop=false){auto off=uint32_t(s.pos.size());
 for(int z=0;z<nz;z++)for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)add(ox+x*p,oy+y*p,oz+z*p,m,f|((fixedTop&&y==ny-1)?kFlagPinned:0),source);
 for(int z=0;z<nz;z++)for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)for(int Z=std::max(0,z-1);Z<=std::min(nz-1,z+1);Z++)for(int Y=std::max(0,y-1);Y<=std::min(ny-1,y+1);Y++)for(int X=std::max(0,x-1);X<=std::min(nx-1,x+1);X++){int a=(z*ny+y)*nx+x,b=(Z*ny+Y)*nx+X;if(a<b){int lm=m;if(m==4){auto panel=[](int Y,int Z){return Y<8&&Z>=13&&Z<32;};lm=panel(y,z)!=panel(Y,Z)?4:7;}link(off+a,off+b,lm);}}
 return off;};
 // Material slots also distinguish physically visible components.
 const float colors[8][3]={{.26f,.78f,.70f},{1,.72f,.25f},{.32f,.40f,.50f},{.27f,.63f,.85f},
     {.64f,.44f,.37f},{.72f,.77f,.82f},{.92f,.43f,.17f},{.52f,.47f,.44f}};
 const char* names[]={"Tension banks","Downstream stock","Pinned frame","Linked ram","Frangible target seam","Draw latch","Latch fuses","Curtain structure"};
 for(int i=0;i<8;++i){std::copy_n(colors[i],3,s.mat[i].color);s.matName[i]=names[i];}
 // Suspended elastic banks are native long-stroke tension links to fixed side anchor posts.
 const int ny=8,nz=21,nx=3; auto car=block(nx,ny,nz,-.53f,.03f,-.44f,3,0,2);
 for(int z=0;z<nz;z++)for(int y=0;y<ny;y++){auto end=car+(z*ny+y)*nx; auto lug=add(-.66f,.03f+y*p,-.44f+z*p,5,heldBy(0));link(lug,end,6);}
 for(int z:{0,1,2,18,19,20})for(int y=0;y<ny;y++){auto end=car+(z*ny+y)*nx+2;auto anchor=add(.66f,.03f+y*p,-.44f+z*p,2,kFlagPinned);link(end,anchor,0);}
 block(5,5,11,.10f,.029f,-.22f,1,0,1);
 block(2,24,45,-.32f,.029f,-.968f,4,0,3,true);
 // Pinned frame and wide retaining wall, supports a truly falling target curtain.
 for(int z=0;z<45;z++)for(int y=0;y<3;y++)add(-.32f,1.09f+y*p,-.968f+z*p,2,kFlagPinned);
 for(int x=0;x<55;x++)for(int z:{0,1,43,44})add(-1.8f+x*p,.03f,-.968f+z*p,2,kFlagPinned);
 for(int z=0;z<45;z++)for(int y=0;y<10;y++)add(1.65f,.029f+y*p,-.968f+z*p,2,kFlagPinned);
 s.groupStart={0};for(const auto& g:gs)if(!g.empty()){s.links.insert(s.links.end(),g.begin(),g.end());s.groupStart.push_back(uint32_t(s.links.size()));}
 if(mode) {
    // Two genuine bays with one shared displacement-controlled lug group.
    // Preserve all original material and link rest lengths. Combining disjoint
    // colour groups (rather than concatenating group tables) remains race free.
    const float aZ=q.reboundLayout.centers[0],bZ=q.reboundLayout.centers[1];
    const auto n=uint32_t(s.pos.size());
    const auto basePos=s.pos;const auto baseVel=s.vel;const auto basePhase=s.phase;const auto baseSource=s.source;
    for(auto& pos:s.pos)pos.z+=aZ;
    for(auto pos:basePos){pos.z+=bZ;s.pos.push_back(pos);}
    s.vel.insert(s.vel.end(),baseVel.begin(),baseVel.end());
    s.phase.insert(s.phase.end(),basePhase.begin(),basePhase.end());
    s.source.insert(s.source.end(),baseSource.begin(),baseSource.end());
    if(mode==3){
        s.grips[0].center.z=aZ;
        s.grips.push_back(s.grips[0]);s.grips[1].center.z=bZ;
        for(uint32_t i=n;i<s.phase.size();++i)if((s.phase[i]&255u)==5u)
            s.phase[i]=(s.phase[i]&~(63u<<10))|heldBy(1);
    }
    const auto baseLinks=s.links;const auto baseGroups=s.groupStart;
    // Only links attached to the ram's six spring columns are selectable.
    // The first endpoint is the original ram grain from block(nx,ny,nz).
    auto enabled=[&](const Link& l,unsigned bay){
        if(l.material!=0)return true;
        require(l.a>=car&&l.a<car+uint32_t(nx*ny*nz),"Invalid authored Rebound spring endpoint");
        const int z=int((l.a-car)/(nx*ny));
        const int column=z<3?z:z>=18&&z<=20?z-15:-1;
        require(column>=0,"Invalid authored Rebound spring column");
        return (reboundSpringMask(q,bay)&(1u<<column))!=0;
    };
    s.links.clear();s.groupStart={0};
    for(size_t g=1;g<baseGroups.size();++g){
        for(auto i=baseGroups[g-1];i<baseGroups[g];++i)if(enabled(baseLinks[i],0))s.links.push_back(baseLinks[i]);
        for(auto i=baseGroups[g-1];i<baseGroups[g];++i){
            auto l=baseLinks[i];if(!enabled(l,1))continue;
            l.a+=n;l.b+=n;s.links.push_back(l);
        }
        if(s.groupStart.back()!=s.links.size())s.groupStart.push_back(uint32_t(s.links.size()));
    }
    // Opt-in native shear coupler. Each selected facing-edge height row
    // contributes two crossed diagonal links, between genuinely movable
    // ram grains only. No extra grains, pins or grip assignment. The pairs
    // have unique endpoints and can append one disjoint native colour group.
    if(q.reboundLayout.couplerRows){
        for(int y=0;y<ny;++y)if(q.reboundLayout.couplerRows&(1<<y)){
            for(int x:{0,2}){
                const uint32_t a=car+uint32_t(((nz-1)*ny+y)*nx+x);
                const uint32_t b=n+car+uint32_t(y*nx+(2-x));
                const auto A=s.pos[a],B=s.pos[b];
                // Use existing nonfrangible curtain/structure material 7.
                s.links.push_back({a,b,std::hypot(A.x-B.x,A.y-B.y,A.z-B.z),7});
            }
        }
        s.groupStart.push_back(uint32_t(s.links.size()));
    }
    s.boxMin.z+=aZ;s.boxMax.z+=bZ;
 }
 return s;
}

}
namespace {
// Loadworks is a separate gravity-driven mechanism. Variant changes one material condition or removes the secondary net.
Scene buildCascade(int variant){
 const bool relay=variant>=3, safety=variant!=2; const float rise=relay?.76f:0.f; const float weak=variant==1?0.f:.065f,stiff=1.5e6f,density=2.2f;
 Scene s;s.boxMin={-2.6f,0,-1.2f};s.boxMax={2.6f,3.1f+rise,1.2f};s.substeps=16;s.matCount=8;s.grips={{{-.86f,2.14f+rise,0}},{{.812f,2.14f+rise,0}}};
 constexpr float p=.044f,r=.022f;std::array<std::vector<Link>,64> gs;std::vector<uint64_t> used;
 auto mat=[&](int i,float den,float st,float br,float fr){s.mat[i].density=den;s.mat[i].linkStiffness=st;s.mat[i].linkBreak=br;s.mat[i].friction=fr;s.mat[i].linkDamping=.04f;};
 mat(0,.65f,stiff,.75f,.45f);mat(1,.45f,3e7f,0,.2f);mat(2,density,3e7f,0,.2f);mat(3,1,3e7f,0,.2f);mat(4,1,3e7f,0,.02f);mat(5,1,3e7f,0,.02f);mat(6,.65f,stiff,weak,.45f);mat(7,.65f,relay?1.2e7f:3e6f,0,.65f);
 auto add=[&](float x,float y,float z,int m,uint32_t f=0,uint32_t source=0){uint32_t n=uint32_t(s.pos.size());s.pos.push_back({x,y,z,r});s.vel.push_back({});s.phase.push_back(makePhase(m,f,0));s.source.push_back(source);used.push_back(0);return n;};
 auto link=[&](int a,int b,int m){auto n=std::countr_zero(~(used[a]|used[b]));if(n>=64)throw std::runtime_error("group");used[a]|=1ull<<n;used[b]|=1ull<<n;auto A=s.pos[a],B=s.pos[b];gs[n].push_back({uint32_t(a),uint32_t(b),std::hypot(A.x-B.x,A.y-B.y,A.z-B.z),uint16_t(m)});};
 auto net=[&](int m,float y,float sag,bool weak){constexpr int nx=60,nz=43;auto off=uint32_t(s.pos.size());for(int z=0;z<nz;z++)for(int x=0;x<nx;x++){float t=x/float(nx-1);float Y=y-sag*std::sin(t*3.14159265f);add((x-(nx-1)*.5f)*p,Y,(z-nz/2)*p,m,(x==0||x==nx-1)?kFlagPinned:0);}
 for(auto d:{std::array{1,0},{0,1},{1,1},{1,-1},{2,0},{0,2}})for(int z=0;z<nz;z++)for(int x=0;x<nx;x++){int X=x+d[0],Z=z+d[1];if(X>=0&&X<nx&&Z>=0&&Z<nz)link(off+z*nx+x,off+Z*nx+X,(weak&&((x<30)!=(X<30)))?6:m);}
 };
 auto block=[&](int nx,int ny,int nz,float ox,float oy,float oz,int m,uint32_t source){auto off=uint32_t(s.pos.size());for(int z=0;z<nz;z++)for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)add(ox+x*p,oy+y*p,oz+z*p,m,0,source);
 for(int z=0;z<nz;z++)for(int y=0;y<ny;y++)for(int x=0;x<nx;x++)for(int Z=std::max(0,z-1);Z<=std::min(nz-1,z+1);Z++)for(int Y=std::max(0,y-1);Y<=std::min(ny-1,y+1);Y++)for(int X=std::max(0,x-1);X<=std::min(nx-1,x+1);X++){int a=(z*ny+y)*nx+x,b=(Z*ny+Y)*nx+X;if(a<b)link(off+a,off+b,m);}
 };
 net(0,1.52f+rise,.20f,variant!=4);if(relay)net(0,1.52f,.20f,true);if(safety)net(7,relay?.94f:.76f,relay?.14f:.23f,false);
 block(8,4,10,-.69f,2.19f+rise,-.198f,1,1);
 block(12,8,16,.14f,2.19f+rise,-.33f,2,2);
 // Two physical hinged platforms with separate native pinned-grip poses. No cargo teleport.
 for(int z=0;z<25;z++)for(int x=0;x<15;x++)add(-.86f+x*p,2.14f+rise,(z-12)*p,4,heldBy(0));
 for(int z=0;z<25;z++)for(int x=0;x<19;x++)add(.02f+x*p,2.14f+rise,(z-12)*p,5,heldBy(1));
 // Boundary side walls around receiving zone, not hidden colliders.
 for(int x=0;x<60;x++)for(int y=0;y<(relay?58:40);y++)for(int z:{-22,22})add((x-29.5f)*p,.025f+y*p,z*p,3,kFlagPinned);
 const float colors[8][3]={{.30f,.71f,.76f},{1,.73f,.24f},{.94f,.39f,.22f},{.28f,.36f,.43f},{.25f,.78f,.76f},{.90f,.66f,.28f},{.98f,.50f,.18f},{.43f,.77f,.49f}};
 const char* names[]={"Upper weave","Light stock","Dense stock","Pinned side guards","Light hinge","Dense hinge","Upper sacrificial seam","Safety weave"};
 for(int i=0;i<8;++i){std::copy_n(colors[i],3,s.mat[i].color);s.matName[i]=names[i];}
 s.groupStart={0};for(auto& g:gs)if(!g.empty()){s.links.insert(s.links.end(),g.begin(),g.end());s.groupStart.push_back(uint32_t(s.links.size()));}return s;
}

Scene buildCounterweight(bool light,bool interlock,const LiftConstructionRecipe& c,const LiftRelayRecipe& relay){
 Scene s;s.boxMin={-2.5f,0,-1.0f};s.boxMax={2.5f,3.5f,1.0f};s.substeps=16;s.matCount=5;s.grips={{{-1.60f,1.43f,0}}}; 
  if(interlock){s.boxMax.x=5.2f;s.matCount=7;s.grips.push_back({{3.22f,2.10f,0}});}
  if(interlock&&relay.mode){s.boxMax.x+=relay.offsetX;s.matCount=8;s.grips.push_back({{3.22f+relay.offsetX,relay.shelfY,0}});}
 constexpr int nx=81, ny=7,nz=21;constexpr float p=.044f,r=.022f,cy=1.50f;
 std::array<std::vector<Link>,64> g;std::vector<uint64_t> used;
 auto mat=[&](int i,float d,float st,float fr){s.mat[i].density=d;s.mat[i].linkStiffness=st;s.mat[i].friction=fr;s.mat[i].linkDamping=.08f;s.mat[i].linkBreak=0;};
 mat(0,.8f,1e10f,.3f);mat(1,1.f,1e10f,.3f);mat(2,light?.12f:3.f,1e10f,.3f);mat(3,1,1e10f,.05f);mat(4,1,1e10f,.1f);
 auto add=[&](float x,float y,float z,int m,uint32_t fl=0,uint32_t so=0){auto n=uint32_t(s.pos.size());s.pos.push_back({x,y,z,r});s.vel.push_back({});s.phase.push_back(makePhase(m,fl,0));s.source.push_back(so);used.push_back(0);return n;};
 auto link=[&](uint32_t a,uint32_t b,int m){auto c=std::countr_zero(~(used[a]|used[b]));if(c>=64)throw std::runtime_error("groups");used[a]|=1ull<<c;used[b]|=1ull<<c;auto A=s.pos[a],B=s.pos[b];g[c].push_back({a,b,std::hypot(A.x-B.x,A.y-B.y,A.z-B.z),uint16_t(m)});};
 auto block=[&](int X,int Y,int Z,float ox,float oy,float oz,int m,int so,bool pivot=false){
    uint32_t o=uint32_t(s.pos.size());for(int z=0;z<Z;z++)for(int y=0;y<Y;y++)for(int x=0;x<X;x++)add(ox+x*p,oy+y*p,oz+z*p,m,(pivot&&x==X/2&&y==Y/2)?kFlagPinned:0,so);
    for(int z=0;z<Z;z++)for(int y=0;y<Y;y++)for(int x=0;x<X;x++)for(int Z2=std::max(0,z-1);Z2<=std::min(Z-1,z+1);Z2++)for(int Y2=std::max(0,y-1);Y2<=std::min(Y-1,y+1);Y2++)for(int X2=std::max(0,x-1);X2<=std::min(X-1,x+1);X2++){auto a=(z*Y+y)*X+x,b=(Z2*Y+Y2)*X+X2;if(a<b)link(o+a,o+b,m);}return o;};
 auto beam=block(nx,ny,nz,-40*p,cy-3*p,-10*p,0,3,true);
 // Sparse long truss braces transmit moment across the entire deformable lever.
 auto idx=[&](int x,int y,int z){return beam+(z*ny+y)*nx+x;};
 for(int z=0;z<nz;z++)for(int y : {0,3,6}){
     for(int x : {0,5,10,15,20,25,30,35}) {
         link(idx(x,y,z),idx(80-x,y,z),0);
         if(y!=3)link(idx(x,y,z),idx(80-x,6-y,z),0);
         if(y!=3){link(idx(x,y,z),idx(40,3,z),0);link(idx(80-x,y,z),idx(40,3,z),0);}
     }
 }
 // The counterweight and product are structurally fastened to the beam, not kinematically animated.
 auto attach=[&](int x0,int X,int Y,int material,int source){auto n=block(X,Y,nz,(x0-40)*p,cy+4*p,-10*p,material,source);for(int z=0;z<nz;z++)for(int x=0;x<X;x++){auto a=beam+(z*ny+6)*nx+x0+x,b=n+z*Y*X+x;link(a,b,material);}};
 attach(2,16,11,2,2);attach(64,14,5,1,1);
 // Native movable support lowers from underneath the left beam. Far right stop prevents unwanted reverse drop.
 for(int z=0;z<nz;z++)for(int x=0;x<24;x++)add((-40+x)*p,cy-4*p,-10*p+z*p,3,heldBy(0));
 for(int z=0;z<nz;z++)for(int x=0;x<6;x++)add((33+x)*p,cy-5*p,-10*p+z*p,4,kFlagPinned);
 // Left physical bottom stop below bearing supports final loaded pose.
 for(int z=0;z<nz;z++)for(int x=0;x<25;x++)add((-41+x)*p,.45f,-10*p+z*p,4,kFlagPinned);
 if(interlock){
   mat(5,1.2f,1e10f,.08f);mat(6,1,1e10f,.02f);
   const auto& n=c.platenShape;
   // Keep the block centred on the existing shelf, not directly attached to it.
   block(n[0],n[1],n[2],2.91f+(15-n[0])*.5f*p,2.144f,-9*p+(19-n[2])*.5f*p,5,4);
   for(int z=-11;z<=11;z++)for(int x=0;x<19;x++){
      add(2.82f+x*p,2.10f,z*p,6,heldBy(1));
      add(2.82f+x*p,c.floorY,z*p,4,kFlagPinned);
   }
   // Optional native pin lattice backing; top floor datum and receiver bounds stay unchanged.
   for(int layer=1;layer<c.floorLayers;layer++)
      for(int z=-11;z<=11;z++)for(int x=0;x<19;x++)
         add(2.82f+x*p,c.floorY-layer*p,z*p,4,kFlagPinned);
   for(int z=-11;z<=11;z++)for(int y=0;y<c.guardRows;y++){
      const float Y=.544f+y*p+(c.floorY-.50f);
      if(c.guardMask&1)add(2.78f,Y,z*p,4,kFlagPinned);
      if(c.guardMask&2)add(3.656f,Y,z*p,4,kFlagPinned);
   }
   // Physical upper guide restrains a platen carried sideways by a slowly withdrawing shelf.
   // Its lowest centres clear the shelf sweep; stock is still entirely free to fall.
    if(c.retainer)for(int z=-11;z<=11;z++)for(int y=0;y<13;y++)
       add(3.656f,2.19f+y*p,z*p,4,kFlagPinned);
    // A second module is a distinct stock and native grip, not a painted duplicate.
    // It has its own reinforced floor/guards. The source-4 receiver observation
    // is the only input to the optional source-5 actuator link.
    if(relay.mode){
      const float dx=relay.offsetX, dy=relay.shelfY-2.10f;
      mat(7,1.2f,1e10f,.08f);
      if(relay.stockProfile==1)mat(7,2.4f,6e4f,.18f);
      if(relay.stockProfile==2){mat(7,1.2f,6e4f,.08f);s.mat[7].linkBreak=.10f;}
      block(relay.width,relay.height,relay.depth,dx+2.91f+(15-relay.width)*.5f*p,2.144f+dy,-10*p+(21-relay.depth)*.5f*p,7,5);
      for(int z=-11;z<=11;z++)for(int x=0;x<19;x++){
        add(dx+2.82f+x*p,relay.shelfY,z*p,6,heldBy(2));
        for(int l=0;l<relay.floorLayers;l++)add(dx+2.82f+x*p,relay.floorY-l*p,z*p,4,kFlagPinned);
      }
      // Optional vertical chute is pinned material below the moving shelf envelope.
      // Stay a diameter plus margin below the authored shelf centres.
      int rows=14;
      if(relay.chute)while(relay.floorY+(rows+1)*p<=2.05f+dy)++rows;
      for(int z=-11;z<=11;z++){
        for(int y=0;y<rows;y++){
          const float Y=.544f+y*p+(relay.floorY-.50f);
          if(relay.guardMask&1)add(dx+2.78f,Y,z*p,4,kFlagPinned);
          if(relay.guardMask&2)add(dx+3.656f,Y,z*p,4,kFlagPinned);
        }
        for(int y=0;y<13;y++)add(dx+3.656f,2.19f+y*p+dy,z*p,4,kFlagPinned);
      }
      // Transverse walls sit one pitch outside the original floor and shelf width.
      // Leave side guard choice meaningful: an omitted x wall remains open.
      if(relay.chute)for(int x=0;x<19;x++)for(int y=0;y<rows;y++){
        const float Y=relay.floorY+(y+1)*p;
        add(dx+2.82f+x*p,Y,-12*p,4,kFlagPinned);
        add(dx+2.82f+x*p,Y,12*p,4,kFlagPinned);
      }
    }
  }
 const float colors[8][3]={{.38f,.66f,.72f},{1,.73f,.24f},{.73f,.42f,.32f},{.25f,.84f,.76f},{.35f,.43f,.52f},{.90f,.44f,.22f},{.38f,.83f,.56f},{.86f,.73f,.31f}};
 const char* names[]={"Native truss beam","Fastened payload","Counterweight","Retractable support","Pinned stops","Linked drop platen","Interlocked shelf","Relay drop stock"};
 for(int i=0;i<s.matCount;i++){std::copy_n(colors[i],3,s.mat[i].color);s.matName[i]=names[i];}
 s.groupStart={0};for(auto& a:g)if(!a.empty()){s.links.insert(s.links.end(),a.begin(),a.end());s.groupStart.push_back(uint32_t(s.links.size()));}
 return s;
}


Scene buildCrane(){
 Scene s;s.boxMin={-2.2f,0,-.9f};s.boxMax={2.2f,2.8f,.9f};s.substeps=16;s.matCount=7;s.grips={{{-1.40f,1.0f,0}}};
 std::array<std::vector<Link>,64> gs;std::vector<uint64_t> used;
 auto mat=[&](int i,float d,float k,float fr){s.mat[i].density=d;s.mat[i].linkStiffness=k;s.mat[i].friction=fr;s.mat[i].linkDamping=.09f;s.mat[i].linkBreak=0;};
 mat(0,.5f,3e7f,.25f);mat(1,1.2f,3e7f,.45f);mat(2,1,3e7f,.4f);mat(3,1,3e7f,.65f);mat(4,1,3e7f,.2f);mat(5,1,3e7f,.2f);mat(6,1,3e7f,.2f);
 auto add=[&](float x,float y,float z,int m,uint32_t f=0,uint32_t so=0){auto n=uint32_t(s.pos.size());s.pos.push_back({x,y,z,r});s.vel.push_back({});s.phase.push_back(makePhase(m,f,0));s.source.push_back(so);used.push_back(0);return n;};
 auto link=[&](uint32_t a,uint32_t b,int m){auto n=std::countr_zero(~(used[a]|used[b]));if(n>=64)throw std::runtime_error("crane link groups");used[a]|=1ull<<n;used[b]|=1ull<<n;auto A=s.pos[a],B=s.pos[b];gs[n].push_back({a,b,std::hypot(A.x-B.x,A.y-B.y,A.z-B.z),uint16_t(m)});};
 constexpr int X=9,Y=5,Z=13;auto cargo=uint32_t(s.pos.size());
 for(int z=0;z<Z;z++)for(int y=0;y<Y;y++)for(int x=0;x<X;x++)add(-1.4f+(x-4)*pitch,.28f+y*pitch,(z-6)*pitch,1,0,1);
 auto id=[&](int x,int y,int z){return cargo+(z*Y+y)*X+x;};
 for(int z=0;z<Z;z++)for(int y=0;y<Y;y++)for(int x=0;x<X;x++)for(int zz=std::max(0,z-1);zz<=std::min(Z-1,z+1);zz++)for(int yy=std::max(0,y-1);yy<=std::min(Y-1,y+1);yy++)for(int xx=std::max(0,x-1);xx<=std::min(X-1,x+1);xx++){auto a=id(x,y,z),b=id(xx,yy,zz);if(a<b)link(a,b,1);}
 for(int x:{1,7})for(int z:{1,11}){
  uint32_t prev=add(-1.4f+(x-4)*pitch,1.f,(z-6)*pitch,5,heldBy(0));
  for(int j=1;j<=11;j++){auto a=add(-1.4f+(x-4)*pitch,1.f-j*pitch,(z-6)*pitch,0);link(prev,a,0);prev=a;}
  link(prev,id(x,Y-1,z),6);
 }
 for(int z=-16;z<=16;z++)for(int y=0;y<23;y++)for(int x:{-1,0,1})add(x*pitch,r+y*pitch,z*pitch,2,kFlagPinned);
 for(int z=-10;z<=10;z++)for(int x=0;x<22;x++){add(-1.91f+x*pitch,.10f,z*pitch,3,kFlagPinned);add(.92f+x*pitch,.10f,z*pitch,3,kFlagPinned);}
 const float colors[7][3]={{.3f,.82f,.77f},{.98f,.73f,.28f},{.43f,.46f,.50f},{.35f,.60f,.61f},{.5f,.6f,.7f},{.3f,.88f,.8f},{.96f,.46f,.21f}};
 const char* names[]={"Flexible cable","Suspended cargo","Clearance barrier","Landing decks","Rail","Kinematic hook","Release latch"};
 for(int i=0;i<7;i++){std::copy_n(colors[i],3,s.mat[i].color);s.matName[i]=names[i];}
 s.groupStart={0};for(auto& g:gs)if(!g.empty()){s.links.insert(s.links.end(),g.begin(),g.end());s.groupStart.push_back(uint32_t(s.links.size()));}return s;
}

constexpr uint32_t cascadeLightCount=320,cascadeHeavyCount=1536;
bool isOriginalCargo(const ParticleSample& p,Chamber k){return k==Chamber::Cascade?((p.source==1&&p.material==1)||(p.source==2&&p.material==2)):(p.source==1&&p.material==payload);}
}
RigRecipe cascadeRecipe(int mode){
    if(mode<0||mode>4)throw std::runtime_error("Invalid cascade comparison");
    RigRecipe q;q.kind=Chamber::Cascade;q.cascadeMode=mode;
    q.name=mode==3?"Relay Loadworks - Two staged fractures":mode==4?"Relay Loadworks - Primary reinforced":mode==1?"Cascade Loadworks - Reinforced":mode==2?"Cascade Loadworks - No safety net":"Cascade Loadworks - Weak seam";
    q.boxMin={-2.6f,0,-1.2f};q.boxMax={2.6f,3.1f,1.2f};
    const float rise=mode>=3?.76f:0.f;q.boxMax.y+=rise; q.drawStart={-.86f,2.14f+rise,0};q.drawTravel={0,-.308f,0};q.liftStart={.812f,2.14f+rise,0};q.liftTravel={0,-.396f,0};
    return q;
}
RigRecipe counterweightRecipe(bool light,bool interlock){
    RigRecipe q;q.kind=Chamber::Counterweight;q.lightCounterweight=light;q.interlock=interlock;
    q.name=light?"Balanceworks - Light ballast":"Balanceworks - Dense ballast";
    q.boxMin={-2.5f,0,-1.f};q.boxMax={2.5f,3.5f,1.f};
    if(interlock){q.boxMax.x=5.2f;q.name=light?"Liftworks Interlock - Light control":"Liftworks Interlock - Gravity sequence";}
    q.drawStart={-1.254f,1.324f,0};q.drawTravel={0,-1.05f,0};q.cargoShape={14,5,21};
    return q;
}
RigRecipe builtInRecipe(Chamber kind){
    if(kind==Chamber::Crane){RigRecipe q;q.kind=kind;q.name="Gantry Transfer";q.boxMin={-2.2f,0,-.9f};q.boxMax={2.2f,2.8f,.9f};q.cargoShape={9,5,13};q.drawStart={-1.4f,1.f,0};q.drawTravel={2.8f,0,0};q.liftTravel={0,1.5f,0};q.goalMin={.94f,.10f,-.46f};q.goalMax={1.88f,.48f,.46f};return q;}
    if(kind==Chamber::Counterweight)return counterweightRecipe();
    if(kind==Chamber::Cascade)return cascadeRecipe();
    RigRecipe q;q.kind=kind;
    if(kind==Chamber::Rebound){
        q.name="Rebound Breach Hall"; q.boxMin={-2.f,0,-1.1f};q.boxMax={2.2f,1.6f,1.1f};
        q.drawStart={-.66f,.20f,0};q.drawTravel={-.75f,0,0};
        q.cargoShape={5,5,11};q.goalMin={.35f,.005f,-.75f};q.goalMax={1.65f,.48f,.75f};
        return q;
    }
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
        if(!templ){std::string value,extra;if(key!="template"||!(row>>value)||(row>>extra))fail("expected template sling, bridge, transfer, workshop, liftworks or rebound");
            if(value=="sling")q=builtInRecipe(Chamber::Sling);else if(value=="bridge")q=builtInRecipe(Chamber::Bridge);else if(value=="transfer")q=builtInRecipe(Chamber::Transfer);else if(value=="workshop")q=workshopRecipe();else if(value=="liftworks")q=counterweightRecipe(false,true);else if(value=="rebound")q=reboundRecipe(3);else fail("unknown template");
            templ=true;continue;}
        if(!seen.insert(key).second) fail("duplicate field");
        auto vec=[&](Vec3& a){return bool(row>>a.x>>a.y>>a.z);};
        bool ok=false;
        if(key=="name"){std::getline(row>>std::ws,q.name);ok=!q.name.empty()&&q.name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_ .") == std::string::npos;row.clear();}
        else if(q.kind==Chamber::Rebound){
            if(key=="bay_centers")ok=bool(row>>q.reboundLayout.centers[0]>>q.reboundLayout.centers[1]);
            else if(key=="spring_masks")ok=bool(row>>q.reboundLayout.springMasks[0]>>q.reboundLayout.springMasks[1]);
            else if(key=="coupler_rows")ok=bool(row>>q.reboundLayout.couplerRows);
            else if(key=="spring_stiffness")ok=bool(row>>q.reboundLayout.springStiffness);
            else fail("unsupported Rebound field");
        }
        else if(q.interlock){
            if(key=="ballast"){std::string value;ok=bool(row>>value)&&(value=="dense"||value=="light");q.lightCounterweight=value=="light";}
            else if(key=="sensor"){auto& a=q.liftSensor;ok=bool(row>>a.payloadMinY>>a.payloadCenterY>>a.ballastMaxY>>a.maxSpeed>>a.dwellTicks);}
            else if(key=="shelf"){auto& a=q.liftSensor;ok=bool(row>>a.shelfDistance>>a.shelfTicks);}
            else if(key=="platen"){auto& n=q.liftConstruction.platenShape;ok=bool(row>>n[0]>>n[1]>>n[2]);}
            else if(key=="catcher"){auto& c=q.liftConstruction;ok=bool(row>>c.floorY>>c.guardRows>>c.guardMask);}
            else if(key=="retainer"){int active=0;ok=bool(row>>active)&&(active==0||active==1);q.liftConstruction.retainer=active==1;}
            else if(key=="floor_layers")ok=bool(row>>q.liftConstruction.floorLayers);
            else if(key=="relay"){auto& r=q.liftRelay;ok=bool(row>>r.mode>>r.width>>r.height>>r.dwellTicks);}
            else if(key=="relay_geometry"){auto& r=q.liftRelay;ok=bool(row>>r.depth>>r.floorY>>r.guardMask>>r.floorLayers);}
            else if(key=="relay_stock")ok=bool(row>>q.liftRelay.stockProfile);
            else if(key=="relay_placement")ok=bool(row>>q.liftRelay.offsetX>>q.liftRelay.shelfY);
            else if(key=="relay_chute"){int active=0;ok=bool(row>>active)&&(active==0||active==1);q.liftRelay.chute=active==1;}
            else fail("unsupported Liftworks field");
        }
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
    if(q.kind==Chamber::Rebound){
        validateReboundLayout(q);q.boxMin.z=-1.1f+q.reboundLayout.centers[0];q.boxMax.z=1.1f+q.reboundLayout.centers[1];
    }else if(q.interlock){validateLiftworks(q);if(q.liftRelay.mode)q.boxMax.x=5.2f+q.liftRelay.offsetX;}else validate(q);return q;
}
std::string encodeReboundRecipe(const RigRecipe& q){
    validateReboundLayout(q);
    require(q.reboundMode==3,"Only split Rebound is layout-editable");
    std::ostringstream out;out<<std::setprecision(std::numeric_limits<float>::max_digits10);
    out<<"tensile 1\ntemplate rebound\nname "<<q.name
       <<"\nbay_centers "<<q.reboundLayout.centers[0]<<' '<<q.reboundLayout.centers[1]
       <<"\nspring_masks "<<q.reboundLayout.springMasks[0]<<' '<<q.reboundLayout.springMasks[1]<<'\n';
    if(q.reboundLayout.couplerRows)out<<"coupler_rows "<<q.reboundLayout.couplerRows<<'\n';
    if(q.reboundLayout.springStiffness!=400000.f)out<<"spring_stiffness "<<q.reboundLayout.springStiffness<<'\n';
    return out.str();
}
float reboundBayCenter(const RigRecipe& q,unsigned bay){
    require(bay<2&&(q.reboundMode||bay==0),"Invalid Rebound bay");
    return q.reboundMode?q.reboundLayout.centers[bay]:0.f;
}
unsigned reboundSpringMask(const RigRecipe& q,unsigned bay){
    require(bay<2&&(q.reboundMode||bay==0),"Invalid Rebound bay");
    return q.reboundMode==2&&bay==1?0u:unsigned(q.reboundLayout.springMasks[bay]);
}
bool reboundCouplerLink(const Scene& scene,const Link& l){
    // Only the authored twin coupler creates inter-bank links. Both
    // endpoints carry genuine ram source identity 2 and material 3.
    const auto n=scene.pos.size();
    return l.material==7&&scene.grips.size()==2&&n%2==0&&scene.source.size()==n&&scene.phase.size()==n&&
        l.a<n/2&&l.b>=n/2&&l.b<n&&
        scene.source[l.a]==2&&scene.source[l.b]==2&&
        (scene.phase[l.a]&255u)==3u&&(scene.phase[l.b]&255u)==3u;
}
bool reboundStockInReceiver(const RigRecipe& q,unsigned bay,Vec3 p){
    p.z-=reboundBayCenter(q,bay);
    return inside(p,q.goalMin,q.goalMax);
}
std::string encodeLiftworksRecipe(const RigRecipe& q){
    validateLiftworks(q);
    const auto& a=q.liftSensor;
    std::ostringstream out;
    out<<std::setprecision(std::numeric_limits<float>::max_digits10);
    out<<"tensile 1\ntemplate liftworks\nname "<<q.name<<"\nballast "<<(q.lightCounterweight?"light":"dense")
       <<"\nsensor "<<a.payloadMinY<<' '<<a.payloadCenterY<<' '<<a.ballastMaxY<<' '<<a.maxSpeed<<' '<<a.dwellTicks
       <<"\nshelf "<<a.shelfDistance<<' '<<a.shelfTicks<<'\n';
    const auto& c=q.liftConstruction;
    out<<"platen "<<c.platenShape[0]<<' '<<c.platenShape[1]<<' '<<c.platenShape[2]
       <<"\ncatcher "<<c.floorY<<' '<<c.guardRows<<' '<<c.guardMask<<'\n';
    if(c.retainer)out<<"retainer 1\n";
    if(c.floorLayers!=1)out<<"floor_layers "<<c.floorLayers<<'\n';
    const auto& r=q.liftRelay;
    if(r.mode||r.width!=17||r.height!=10||r.dwellTicks!=25)out<<"relay "<<r.mode<<' '<<r.width<<' '<<r.height<<' '<<r.dwellTicks<<'\n';
    if(r.depth!=21||r.floorY!=.50f||r.guardMask!=3||r.floorLayers!=3)out<<"relay_geometry "<<r.depth<<' '<<r.floorY<<' '<<r.guardMask<<' '<<r.floorLayers<<'\n';
    if(r.stockProfile)out<<"relay_stock "<<r.stockProfile<<'\n';
    if(r.chute)out<<"relay_chute 1\n";
    if(r.offsetX!=liftRelayOffset||r.shelfY!=2.10f)out<<"relay_placement "<<r.offsetX<<' '<<r.shelfY<<'\n';
    return out.str();
}
uint32_t liftPlatenCount(const RigRecipe& q){
    if(!q.interlock)return 0;
    const auto& n=q.liftConstruction.platenShape;
    return uint32_t(n[0])*uint32_t(n[1])*uint32_t(n[2]);
}
bool liftPlatenInReceiver(const RigRecipe& q,Vec3 p){
    const float floor=q.liftConstruction.floorY;
    return p.y>floor&&p.y<1.46f+(floor-.50f)&&p.x>2.70f&&p.x<3.75f&&std::abs(p.z)<.60f;
}
bool liftPlatenSettled(const RigRecipe& q,const Frame& f){
    const auto count=liftPlatenCount(q);
    return count>0&&f.interlockTripped&&f.interlockTravel>=1.f&&f.interlockFound==count&&f.interlockLow==count&&
        f.interlockCenterY<1.f+(q.liftConstruction.floorY-.50f)&&f.interlockSpeed<.18f;
}
uint32_t liftRelayCount(const RigRecipe& q){return q.interlock&&q.liftRelay.mode?uint32_t(q.liftRelay.width*q.liftRelay.height*q.liftRelay.depth):0;}
bool liftRelayInReceiver(const RigRecipe& q,Vec3 p){
    const float floor=q.liftRelay.floorY;
    return p.y>floor&&p.y<1.46f+(floor-.50f)&&p.x>2.70f+q.liftRelay.offsetX&&p.x<3.75f+q.liftRelay.offsetX&&std::abs(p.z)<.60f;
}
bool liftRelaySettled(const RigRecipe& q,const Frame& f){
    const auto n=liftRelayCount(q);
    return n&&f.relayTripped&&f.relayTravel>=1.f&&f.relayFound==n&&f.relayLow==n&&f.relayCenterY<1.f+(q.liftRelay.floorY-.50f)&&f.relaySpeed<.18f;
}
bool liftFreeform(const RigRecipe& q){return q.interlock&&(q.liftRelay.mode==4||q.liftRelay.mode==5);}
bool liftPlatenArrived(const RigRecipe& q,const Frame& f){
    const auto n=liftPlatenCount(q);
    return n&&f.interlockTripped&&f.interlockFound==n&&f.interlockLow>=(n+3)/4;
}
bool liftRelayArrived(const RigRecipe& q,const Frame& f){
    const auto n=liftRelayCount(q);
    return n&&f.relayTripped&&f.relayFound==n&&f.relayLow>=(n+3)/4;
}
void updateLiftReverseLatch(const RigRecipe& q,Frame& f){
    if(q.liftRelay.mode!=5||f.interlockTripped)return;
    if(f.result!=Result::Released||f.broken||!liftRelayArrived(q,f)){
        f.interlockSensorTicks=0;return;
    }
    if(++f.interlockSensorTicks>=q.liftRelay.dwellTicks)f.interlockTripped=true;
}
bool commandLiftDrop(const RigRecipe& q,Frame& f,unsigned module){
    if(!liftFreeform(q)||module>1) return false;
    auto& tripped=module?f.relayTripped:f.interlockTripped;
    auto& manual=module?f.relayManual:f.interlockManual;
    auto& ticks=module?f.relaySensorTicks:f.interlockSensorTicks;
    if(tripped)return false;
    tripped=true;manual=true;ticks=0;return true;
}
void updateLiftRelayLatch(const RigRecipe& q,Frame& f){
    if(f.relayTripped)return;
    const bool observed=q.liftRelay.mode==1?liftPlatenSettled(q,f):(q.liftRelay.mode==3||q.liftRelay.mode==4)&&liftPlatenArrived(q,f);
    if(f.result!=Result::Released||f.broken||!observed){f.relaySensorTicks=0;return;}
    if(++f.relaySensorTicks>=q.liftRelay.dwellTicks)f.relayTripped=true;
}
float advanceLiftRelayTravel(const RigRecipe& q,const Frame& f){
    return (q.liftRelay.mode==1||q.liftRelay.mode==3||liftFreeform(q))&&f.relayTripped?std::min(1.f,f.relayTravel+1.f/75.f):f.relayTravel;
}
bool liftSensorQualified(const RigRecipe& q,const Frame& f,float draw,uint32_t cargoCount){
    const auto a=q.interlock?q.liftSensor:LiftSensorRecipe{};
    return draw>.99f&&f.stockFound[0]==cargoCount&&f.stockFound[1]==3696&&
        f.stockMinY[0]>a.payloadMinY&&f.cargo.y>a.payloadCenterY&&f.stockCenterY[1]<a.ballastMaxY&&
        f.speed<a.maxSpeed&&f.broken==0;
}
void updateLiftSensorLatch(const LiftSensorRecipe& a,Frame& f,bool qualified){
    if(f.interlockTripped)return;
    if(f.result!=Result::Released||!qualified){f.interlockSensorTicks=0;return;}
    if(++f.interlockSensorTicks>=a.dwellTicks)f.interlockTripped=true;
}
float advanceShelfTravel(const LiftSensorRecipe& a,const Frame& f){
    return f.interlockTripped?std::min(1.f,f.interlockTravel+1.f/a.shelfTicks):f.interlockTravel;
}
RigRecipe reboundRecipe(int mode){
    require(mode>=0&&mode<=3,"Invalid Rebound mode");
    auto q=builtInRecipe(Chamber::Rebound);q.reboundMode=mode;
    if(mode){q.name=mode==1?"Twin Rebound - shared draw":mode==2?"Twin Rebound - far bank disconnected":"Twin Rebound - separate preload";q.cargoShape[2]*=2;q.boxMin.z-=1.15f;q.boxMax.z+=1.15f;}
    return q;
}
Scene buildRigScene(const RigRecipe& q){
    if(q.kind==Chamber::Crane) return buildCrane();
    if(q.kind==Chamber::Rebound) return buildRebound(q);
    if(q.kind==Chamber::Cascade) return buildCascade(q.cascadeMode);
    if(q.kind==Chamber::Counterweight){if(q.interlock)validateLiftworks(q);return buildCounterweight(q.lightCounterweight,q.interlock,q.liftConstruction,q.liftRelay);}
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
// CPU contracts compile the production recipe/geometry builder without the CUDA solver methods.
#ifndef TENSILE_RECIPE_ONLY
SlingPress::SlingPress(Chamber chamber):SlingPress(builtInRecipe(chamber)) {}
SlingPress::SlingPress(const RigRecipe& recipe):recipe_(recipe),chamber_(recipe.kind),cargoCount_(recipe.kind==Chamber::Cascade?cascadeLightCount+cascadeHeavyCount:countCargo(recipe)),scene_(buildRigScene(recipe)) {
    if(recipe_.interlock&&recipe_.liftRelay.mode)recipe_.boxMax.x=scene_.boxMax.x;
    if(recipe_.kind==Chamber::Rebound){recipe_.boxMin=scene_.boxMin;recipe_.boxMax=scene_.boxMax;}
    sim_.load(scene_,true);
    sim_.snapshot(particles_);
    frame_.originalFound=uint32_t(std::count_if(particles_.begin(),particles_.end(),[&](const auto& p){return isOriginalCargo(p,chamber_);}));
    if(chamber_==Chamber::Counterweight)sampleCounterweight();
    if(chamber_==Chamber::Crane){craneBlocked_=false;sampleCrane();}
}
void SlingPress::reset() {
    if(craneGrabbed_)sim_.grabEnd();
    craneRecovery_=craneGrabbed_=false;craneGrabCount_=0;grabbedOffset_={};craneGrabIds_.clear();craneGrabCenter_={};
    sim_.reset();
    frame_={}; cascadeFloorSeen_.clear(); draw_=desired_=open_=lift_=desiredLift_=0; held_=flight_=0;
    sim_.snapshot(particles_);
    frame_.originalFound=uint32_t(std::count_if(particles_.begin(),particles_.end(),[&](const auto& p){return isOriginalCargo(p,chamber_);}));
    if(chamber_==Chamber::Counterweight)sampleCounterweight();
    if(chamber_==Chamber::Crane){craneBlocked_=false;sampleCrane();}
}
void SlingPress::drawBy(float delta) { setDraw(desired_+delta); }
void SlingPress::setDraw(float value) {
    if (frame_.result!=Result::Ready && frame_.result!=Result::Drawing && !(liftFreeform(recipe_)&&frame_.result==Result::Released)) return;
    desired_=(chamber_==Chamber::Transfer||chamber_==Chamber::Rebound||chamber_==Chamber::Cascade||chamber_==Chamber::Counterweight||chamber_==Chamber::Crane)?std::clamp(value,0.f,1.f):std::clamp(value,-.20f,1.55f);
    if(frame_.result!=Result::Released)frame_.result=Result::Drawing;
}
std::vector<uint32_t> SlingPress::brokenMask() {
    std::vector<uint32_t> result((scene_.links.size()+31)/32);
    sim_.stageBroken(result.data()); sim_.finish(); return result;
}
Vec3 SlingPress::drawPose(float value) const {
    if(chamber_==Chamber::Crane)return cranePose(value,lift_);
    const auto p=recipe_.drawStart,d=recipe_.drawTravel;
    if(chamber_==Chamber::Cascade){const float a=value*pi*.5f;return {p.x+.308f*std::cos(a),p.y-.308f*std::sin(a),p.z};}
    if(chamber_==Chamber::Rebound&&recipe_.reboundMode==3)return {p.x+d.x*value,p.y+d.y*value,reboundBayCenter(recipe_,0)};
    if(chamber_==Chamber::Bridge||chamber_==Chamber::Transfer||chamber_==Chamber::Rebound||chamber_==Chamber::Counterweight)return {p.x+d.x*value,p.y+d.y*value,p.z+d.z*value};
    const float stroke=std::min(value/recipe_.slingStroke,1.f);
    return {p.x+d.x*stroke+recipe_.overdrawExtra*std::max(value-recipe_.overdrawStart,0.f),p.y+d.y*stroke,p.z+d.z*stroke};
}
void SlingPress::setLift(float value) {
    if((chamber_==Chamber::Transfer||chamber_==Chamber::Cascade||chamber_==Chamber::Crane||(chamber_==Chamber::Rebound&&recipe_.reboundMode==3)) && (frame_.result==Result::Ready||frame_.result==Result::Drawing)) {desiredLift_=std::clamp(value,0.f,1.f);frame_.result=Result::Drawing;}
}
Vec3 SlingPress::liftPose(float value) const {if(chamber_==Chamber::Rebound&&recipe_.reboundMode==3){auto p=drawPose(value);p.z=reboundBayCenter(recipe_,1);return p;}const auto p=recipe_.liftStart,d=recipe_.liftTravel;if(chamber_==Chamber::Cascade){const float a=value*pi*.5f;return {p.x-.396f*std::cos(a),p.y-.396f*std::sin(a),p.z};}return {p.x+d.x*value,p.y+d.y*value,p.z+d.z*value};}
uint32_t SlingPress::seamLinks() const {
    uint32_t n=0; for(const auto& l:scene_.links) n+=l.material==seam; return n;
}
void SlingPress::release() {
    if(frame_.result==Result::Ready || frame_.result==Result::Drawing) {
        if(chamber_==Chamber::Crane&&craneRecovery_){if(!craneGrabbed_)return;sim_.grabEnd();craneGrabbed_=false;craneGrabCount_=0;craneGrabIds_.clear();craneGrabCenter_={};}
        if(chamber_==Chamber::Rebound){desired_=draw_;desiredLift_=lift_;} // both external actuators stop injecting work
        frame_.result=Result::Released;
    }
}
bool SlingPress::reopen() {
    if(chamber_==Chamber::Crane&&frame_.result==Result::Missed&&frame_.broken==4&&frame_.latchBroken==4){
        craneRecovery_=true;craneGrabbed_=false;craneGrabCount_=0;desired_=draw_;desiredLift_=lift_;
        frame_.result=Result::Drawing;held_=flight_=0;frame_.settleTicks=0;return true;
    }
    // Transfer's attempt lock is purely a grip lock, not a physical release.
    // Resume the exact same intact solver state; no reset or repaired links.
    if(chamber_!=Chamber::Transfer || frame_.result!=Result::Missed || frame_.broken!=0) return false;
    frame_.result=Result::Drawing;
    held_=flight_=0;frame_.settleTicks=0;
    return true;
}
void SlingPress::advanceRebound() {
    // Identical native solver; no injected launch impulse, particle teleport or animation.
    // The actuator pulls a left-hand pinned lug. Release freezes that pose and weakens ONLY
    // the sacrificial fuse-link class 6. Native tension snaps those links; stored
    // extension in the two banks of material-0 springs does the work.
    draw_+=std::clamp(desired_-draw_,-1.f/90,1.f/90);
    SimParams p;p.boxMin=scene_.boxMin;p.boxMax=scene_.boxMax;p.dt=1.f/(60*scene_.substeps);
    p.sleeping=false;p.reproducible=true;p.airDrag=.02f;p.wallFriction=.025f;
    p.gripCount=1;p.grips[0]=scene_.grips[0];p.grips[0].center=drawPose(draw_);
    if(recipe_.reboundMode==3){
        lift_+=std::clamp(desiredLift_-lift_,-1.f/90,1.f/90);
        p.gripCount=2;p.grips[1]=scene_.grips[1];p.grips[1].center=liftPose(lift_);
    }
    std::copy_n(scene_.mat,kMaxMaterials,p.mat);
    if(frame_.result==Result::Released){p.mat[6].linkBreak=.0001f;++flight_;}
    sim_.step(p,scene_.substeps);sim_.snapshot(particles_);
    const auto bits=brokenMask();
    frame_.broken=frame_.latchBroken=frame_.targetBroken=0;
    frame_.ramX=frame_.springExtension=frame_.speed=0;frame_.cargo={};frame_.inside=frame_.originalFound=0;
    frame_.stockFound={};frame_.lower={};frame_.ramCenterX={};
    frame_.couplerIntact=0;frame_.couplerMaxAbsStrain=0;
    std::array<unsigned,2> ramByBay{};
    unsigned ramCount=0,springCount=0,latchCount=0,targetCount=0;
    std::vector<const ParticleSample*> byId(scene_.pos.size(),nullptr);
    for(const auto& a:particles_){
        if(a.id>0&&a.id<=byId.size())byId[a.id-1]=&a;
        const float speed=std::hypot(a.velocity.x,a.velocity.y,a.velocity.z);
        if(a.source==2){
            frame_.ramX+=a.position.x;++ramCount;frame_.peakRamSpeed=std::max(frame_.peakRamSpeed,speed);
            const unsigned bay=recipe_.reboundMode&&a.id>scene_.pos.size()/2?1u:0u;
            frame_.ramCenterX[bay]+=a.position.x;++ramByBay[bay];
        }
        if(a.source==1&&a.material==1){
            ++frame_.originalFound;frame_.speed=std::max(frame_.speed,speed);
            frame_.peakCargoSpeed=std::max(frame_.peakCargoSpeed,speed);
            const auto x=a.position;
            const auto bay=recipe_.reboundMode&&a.id>scene_.pos.size()/2?1u:0u;
            const bool caught=reboundStockInReceiver(recipe_,bay,x);
            ++frame_.stockFound[bay];frame_.lower[bay]+=caught;frame_.inside+=caught;
            frame_.cargo.x+=x.x/cargoCount_;frame_.cargo.y+=x.y/cargoCount_;frame_.cargo.z+=x.z/cargoCount_;
        }
    }
    if(ramCount)frame_.ramX/=ramCount;
    for(unsigned z=0;z<2;++z)if(ramByBay[z])frame_.ramCenterX[z]/=ramByBay[z];
    for(size_t i=0;i<scene_.links.size();++i){
        const auto& l=scene_.links[i];const bool snapped=(bits[i/32]&(1u<<(i%32)))!=0;
        frame_.broken+=snapped;
        if(l.material==6){++latchCount;frame_.latchBroken+=snapped;}
        if(l.material==4){++targetCount;frame_.targetBroken+=snapped;}
        if(recipe_.reboundLayout.couplerRows&&reboundCouplerLink(scene_,l)&&!snapped&&byId[l.a]&&byId[l.b]){
            ++frame_.couplerIntact;
            const auto a=byId[l.a]->position,b=byId[l.b]->position;
            const float strain=std::abs(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)/l.rest-1.f);
            frame_.couplerMaxAbsStrain=std::max(frame_.couplerMaxAbsStrain,strain);
        }
        if(l.material==0&&!snapped&&byId[l.a]&&byId[l.b]){
            const auto a=byId[l.a]->position,b=byId[l.b]->position;
            frame_.springExtension+=std::max(0.f,std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)-l.rest);++springCount;
        }
    }
    if(springCount)frame_.springExtension/=springCount;
    // Exact target seam plus all original downstream stock actually resting in
    // the receiving area. Fuse and target breaks are intentional rather than
    // collateral. No victory on release alone or transient pass-through.
    const bool collateral=frame_.broken!=frame_.latchBroken+frame_.targetBroken;
    frame_.restQualified=!collateral&&frame_.latchBroken==latchCount&&frame_.targetBroken==targetCount&&
        frame_.originalFound==cargoCount_&&frame_.inside==cargoCount_&&frame_.speed<.18f;
    if(collateral){frame_.result=Result::Torn;held_=0;}
    else if(frame_.result==Result::Released){
        held_=frame_.restQualified?held_+1:0;
        if(held_>=requiredSettledTicks)frame_.result=Result::Seated;
        else if(flight_>480)frame_.result=Result::Missed;
    }
    frame_.settleTicks=uint32_t(held_);
}
void SlingPress::advanceCascade(){
    draw_+=std::clamp(desired_-draw_,-1.f/55,1.f/55);
    lift_+=std::clamp(desiredLift_-lift_,-1.f/55,1.f/55);
    SimParams p;p.boxMin=scene_.boxMin;p.boxMax=scene_.boxMax;p.dt=1.f/(60*scene_.substeps);
    p.sleeping=false;p.reproducible=true;p.airDrag=.1f;p.gripCount=2;
    p.grips[0]=scene_.grips[0];p.grips[1]=scene_.grips[1];
    // Actual quaternion hinge motion; stock follows only through native contacts and gravity.
    const float a=draw_*pi*.25f,b=lift_*pi*.25f;
    p.grips[0].rotation={0,0,-std::sin(a),std::cos(a)};
    p.grips[1].rotation={0,0,std::sin(b),std::cos(b)};
    std::copy_n(scene_.mat,kMaxMaterials,p.mat);
    sim_.step(p,scene_.substeps);sim_.snapshot(particles_);
    const auto bits=brokenMask();
    const bool relay=recipe_.cascadeMode>=3; frame_.broken=frame_.seamBroken=frame_.primarySeamBroken=frame_.secondarySeamBroken=0;uint32_t seamCount=0;
    for(size_t i=0;i<scene_.links.size();++i){
        const bool b=(bits[i/32]&(1u<<(i%32)))!=0;frame_.broken+=b;
        if(scene_.links[i].material==6){++seamCount;frame_.seamBroken+=b; if(relay&&scene_.pos[scene_.links[i].a].y<1.9f)frame_.secondarySeamBroken+=b;else frame_.primarySeamBroken+=b;}
    }
    frame_.upper={};frame_.lower={};frame_.heldAbove={};frame_.floorContact={};frame_.outside={};frame_.stockFound={};
    frame_.stockMinY={100.f,100.f};frame_.stockSpeed={};frame_.stockCenterY={};
    if(cascadeFloorSeen_.size()!=scene_.pos.size())cascadeFloorSeen_.assign(scene_.pos.size(),0);
    frame_.upperNetMinY=100.f;frame_.lowerNetMinY=100.f;
    frame_.cargo={};frame_.inside=frame_.originalFound=0;frame_.speed=0;
    for(const auto& v:particles_){
        if(v.material==0)frame_.upperNetMinY=std::min(frame_.upperNetMinY,v.position.y);
        if(v.material==7)frame_.lowerNetMinY=std::min(frame_.lowerNetMinY,v.position.y);
        if(!isOriginalCargo(v,chamber_))continue;
        const int n=int(v.source)-1;const auto c=v.position;float speed=std::hypot(v.velocity.x,v.velocity.y,v.velocity.z);
        ++frame_.stockFound[n];++frame_.originalFound;
        frame_.stockCenterY[n]+=c.y;frame_.stockMinY[n]=std::min(frame_.stockMinY[n],c.y);
        frame_.stockSpeed[n]=std::max(frame_.stockSpeed[n],speed);frame_.speed=std::max(frame_.speed,speed);
        frame_.cargo.x+=c.x/cargoCount_;frame_.cargo.y+=c.y/cargoCount_;frame_.cargo.z+=c.z/cargoCount_;
        const bool zone=std::abs(c.x)<=1.31f&&std::abs(c.z)<=1.0f;
        frame_.outside[n]+=!zone;frame_.floorContact[n]+=c.y<.08f;
        if(c.y<.08f&&v.id>0&&v.id<=cascadeFloorSeen_.size()&&!cascadeFloorSeen_[v.id-1]){cascadeFloorSeen_[v.id-1]=1;++frame_.floorEver[n];}
        const float rise=relay?.76f:0.f;frame_.heldAbove[n]+=c.y>=2.f+rise;frame_.upper[n]+=zone&&c.y>=.95f+rise&&c.y<2.f+rise;
        frame_.lower[n]+=zone&&c.y>=.08f&&c.y<(relay?1.3f:.95f);
    }
    for(int i=0;i<2;++i)if(frame_.stockFound[i])frame_.stockCenterY[i]/=frame_.stockFound[i];
    if(frame_.lowerNetMinY==100.f)frame_.lowerNetMinY=0; // no-safety variant has no such particles
    const bool reinforced=(recipe_.cascadeMode==1||recipe_.cascadeMode==4),hasSafety=recipe_.cascadeMode!=2;
    frame_.inside=reinforced?frame_.upper[0]+frame_.upper[1]:frame_.lower[0]+frame_.lower[1];
    const bool collateral=frame_.broken!=frame_.seamBroken;
    frame_.restQualified=hasSafety&&draw_>.99f&&lift_>.99f&&!collateral&&
        frame_.originalFound==cargoCount_&&frame_.inside==cargoCount_&&frame_.speed<.18f&&
        frame_.floorEver[0]+frame_.floorEver[1]==0&&frame_.outside[0]+frame_.outside[1]==0&&
        (reinforced?frame_.seamBroken==0:frame_.seamBroken==seamCount);
    if(collateral){frame_.result=Result::Torn;held_=0;}
    else if(frame_.result==Result::Released){
        ++flight_;held_=frame_.restQualified?held_+1:0;
        if(held_>=requiredSettledTicks)frame_.result=Result::Seated;
        else if(flight_>720)frame_.result=Result::Missed;
    }
    frame_.settleTicks=uint32_t(held_);
}

void SlingPress::sampleCounterweight(){
    frame_.cargo={};frame_.originalFound=frame_.inside=0;frame_.stockFound={};
    frame_.stockCenterY={};frame_.stockSpeed={};frame_.stockMinY={100.f,100.f};
    frame_.interlockFound=frame_.interlockLow=0;frame_.interlockCenterY=frame_.interlockSpeed=0;
    frame_.relayFound=frame_.relayLow=0;frame_.relayCenterY=frame_.relaySpeed=0;
    for(const auto& v:particles_){
        if(recipe_.interlock&&v.source==4&&v.material==5){++frame_.interlockFound;frame_.interlockCenterY+=v.position.y;frame_.interlockLow+=liftPlatenInReceiver(recipe_,v.position);frame_.interlockSpeed=std::max(frame_.interlockSpeed,std::hypot(v.velocity.x,v.velocity.y,v.velocity.z));continue;}
        if(recipe_.interlock&&recipe_.liftRelay.mode&&v.source==5&&v.material==7){
            ++frame_.relayFound;frame_.relayCenterY+=v.position.y;
            frame_.relayLow+=liftRelayInReceiver(recipe_,v.position);
            frame_.relaySpeed=std::max(frame_.relaySpeed,std::hypot(v.velocity.x,v.velocity.y,v.velocity.z));continue;
        }
        if(v.source!=1&&v.source!=2)continue;
        const unsigned n=v.source-1;const auto c=v.position;
        ++frame_.stockFound[n];frame_.stockCenterY[n]+=c.y;
        frame_.stockSpeed[n]=std::max(frame_.stockSpeed[n],std::hypot(v.velocity.x,v.velocity.y,v.velocity.z));
        frame_.stockMinY[n]=std::min(frame_.stockMinY[n],c.y);
        if(n==0){++frame_.originalFound;frame_.cargo.x+=c.x/cargoCount_;frame_.cargo.y+=c.y/cargoCount_;frame_.cargo.z+=c.z/cargoCount_;frame_.inside+=c.y>2.0f;}
    }
    for(unsigned i=0;i<2;i++)if(frame_.stockFound[i])frame_.stockCenterY[i]/=frame_.stockFound[i];
    if(frame_.interlockFound)frame_.interlockCenterY/=frame_.interlockFound;
    if(frame_.relayFound)frame_.relayCenterY/=frame_.relayFound;
    frame_.speed=std::max(frame_.stockSpeed[0],frame_.stockSpeed[1]);
}
void SlingPress::advanceCounterweight(){
    draw_+=std::clamp(desired_-draw_,-1.f/180,1.f/180);
    SimParams p;p.boxMin=scene_.boxMin;p.boxMax=scene_.boxMax;p.dt=1.f/(60*scene_.substeps);
    p.sleeping=false;p.reproducible=true;p.airDrag=.6f;p.gripCount=1;
    p.grips[0]=scene_.grips[0];p.grips[0].center.y-=1.05f*draw_;
    if(recipe_.interlock){p.gripCount=2;p.grips[1]=scene_.grips[1];frame_.interlockTravel=advanceShelfTravel(recipe_.liftSensor,frame_);p.grips[1].center.x+=recipe_.liftSensor.shelfDistance*frame_.interlockTravel;
        if(recipe_.liftRelay.mode){p.gripCount=3;p.grips[2]=scene_.grips[2];frame_.relayTravel=advanceLiftRelayTravel(recipe_,frame_);p.grips[2].center.x+=1.12f*frame_.relayTravel;}
    }
    std::copy_n(scene_.mat,kMaxMaterials,p.mat);
    sim_.step(p,scene_.substeps);sim_.snapshot(particles_);
    frame_.broken=sim_.stats().brokenLinks;
    sampleCounterweight();
    // Goal requires original stock actually raised by gravity-driven rotation of linked beam.
    // Lowering the support itself does not move either stock directly.
    frame_.restQualified=liftSensorQualified(recipe_,frame_,draw_,cargoCount_);
    if(recipe_.interlock){
        if(recipe_.liftRelay.mode==5)updateLiftReverseLatch(recipe_,frame_);
        else updateLiftSensorLatch(recipe_.liftSensor,frame_,frame_.restQualified);
        frame_.restQualified=frame_.restQualified&&liftPlatenSettled(recipe_,frame_);
        if(recipe_.liftRelay.mode){updateLiftRelayLatch(recipe_,frame_);frame_.restQualified=frame_.restQualified&&liftRelaySettled(recipe_,frame_);}
    }
    if(liftFreeform(recipe_)){frame_.restQualified=false;frame_.settleTicks=0;held_=0;return;}
    if(frame_.broken){frame_.result=Result::Torn;held_=0;}
    else if(frame_.result==Result::Released){
        ++flight_;held_=frame_.restQualified?held_+1:0;
        if(held_>=requiredSettledTicks)frame_.result=Result::Seated;
        else if(flight_>(recipe_.liftRelay.mode?1200:720))frame_.result=Result::Missed;
    }
    frame_.settleTicks=uint32_t(held_);
}


Vec3 SlingPress::cranePose(float horizontal,float rise) const{return {-1.4f+2.8f*horizontal,1.f+1.50f*rise,0};}
Vec3 SlingPress::recoveryJaw() const {
 const auto hook=cranePose(draw_,lift_);
 return {hook.x,hook.y-.67f,0};
}
bool SlingPress::craneGrab(){
 if(chamber_!=Chamber::Crane||!craneRecovery_||craneGrabbed_||frame_.result!=Result::Drawing||frame_.broken!=4)return false;
 // The downward recovery jaw only reaches cargo at the current carriage X/Y.
 // The finite downward ray excludes non-cargo tags (floor, wall, tether).
 const auto jaw=recoveryJaw();const Vec3 origin{jaw.x,jaw.y,0},dir{0,-1,0};
 Vec3 hit{};if(!sim_.pick(origin,dir,&hit)||jaw.y-hit.y>.23f)return false;
 constexpr float radius=.135f;
 std::vector<uint32_t> ids;
 for(const auto& a:particles_){auto p=a.position;if(std::hypot(p.x-hit.x,p.y-hit.y,p.z-hit.z)<radius){
    if(!isOriginalCargo(a,chamber_))return false;
    ids.push_back(a.id);
 }}
 if(ids.size()<4)return false;
 Vec3 actual{};if(!sim_.grabBegin(origin,dir,radius,&actual))return false;
 // Native grab spring follows the carriage delta, with the exact initial hit offset.
 grabbedOffset_={actual.x-jaw.x,actual.y-jaw.y,actual.z-jaw.z};
 std::sort(ids.begin(),ids.end());craneGrabIds_=std::move(ids);craneGrabCount_=uint32_t(craneGrabIds_.size());craneGrabbed_=true;sampleCrane();return true;
}
void SlingPress::sampleCrane(){
 frame_.originalFound=frame_.inside=0;frame_.cargo={};frame_.speed=0;frame_.stockMinY[0]=100;craneGrabCenter_={};
 for(auto& a:particles_)if(isOriginalCargo(a,chamber_)){auto p=a.position;++frame_.originalFound;frame_.inside+=inside(p,recipe_.goalMin,recipe_.goalMax);frame_.cargo.x+=p.x/cargoCount_;frame_.cargo.y+=p.y/cargoCount_;frame_.cargo.z+=p.z/cargoCount_;frame_.stockMinY[0]=std::min(frame_.stockMinY[0],p.y);frame_.speed=std::max(frame_.speed,std::hypot(a.velocity.x,a.velocity.y,a.velocity.z));if(craneGrabbed_&&std::binary_search(craneGrabIds_.begin(),craneGrabIds_.end(),a.id)){craneGrabCenter_.x+=p.x/craneGrabCount_;craneGrabCenter_.y+=p.y/craneGrabCount_;craneGrabCenter_.z+=p.z/craneGrabCount_;}}
}
void SlingPress::advanceCrane(){
 craneBlocked_=false;
 if(frame_.result!=Result::Released){
  float next=draw_+std::clamp(desired_-draw_,-.008f,.008f),rise=lift_+std::clamp(desiredLift_-lift_,-.012f,.012f);
  const bool inCorridor=std::abs(cranePose(draw_,lift_).x)<.63f;
  if((!craneRecovery_||craneGrabbed_)&&std::abs(cranePose(next,lift_).x)<.63f&&frame_.stockMinY[0]<1.10f&&std::abs(cranePose(next,lift_).x)<std::abs(cranePose(draw_,lift_).x)){next=draw_;craneBlocked_=true;}
  if((!craneRecovery_||craneGrabbed_)&&inCorridor&&rise<lift_&&frame_.stockMinY[0]<1.17f){rise=lift_;craneBlocked_=true;}
  draw_=next;lift_=rise;
 } else ++flight_;
 SimParams p;p.boxMin=scene_.boxMin;p.boxMax=scene_.boxMax;p.dt=1.f/(60*scene_.substeps);p.sleeping=false;p.reproducible=true;p.airDrag=.45f;p.gripCount=1;p.grips[0]=scene_.grips[0];p.grips[0].center=cranePose(draw_,lift_);
 std::copy_n(scene_.mat,kMaxMaterials,p.mat);
 if(frame_.result==Result::Released)p.mat[6].linkBreak=.0001f;
 if(craneGrabbed_){auto jaw=recoveryJaw();p.grabbing=true;p.grabStrength=2.f;p.grabPoint={jaw.x+grabbedOffset_.x,jaw.y+grabbedOffset_.y,jaw.z+grabbedOffset_.z};}
 sim_.step(p,scene_.substeps);sim_.snapshot(particles_);sampleCrane();
 const auto bits=brokenMask();frame_.broken=frame_.latchBroken=0;
 for(size_t i=0;i<scene_.links.size();i++)if(bits[i/32]&(1u<<(i%32))){++frame_.broken;if(scene_.links[i].material==6)++frame_.latchBroken;}
 frame_.restQualified=frame_.originalFound==cargoCount_&&frame_.inside==cargoCount_&&frame_.speed<.18f&&frame_.latchBroken==4&&frame_.broken==4;
 if(frame_.broken!=frame_.latchBroken){frame_.result=Result::Torn;held_=0;}
 else if(frame_.result==Result::Released){held_=frame_.restQualified?held_+1:0;if(held_>=requiredSettledTicks)frame_.result=Result::Seated;else if(flight_>720)frame_.result=Result::Missed;}
 frame_.settleTicks=uint32_t(held_);
}

void SlingPress::advance() {
    if(chamber_==Chamber::Crane){if(frame_.result!=Result::Seated&&frame_.result!=Result::Torn&&frame_.result!=Result::Missed)advanceCrane();return;}
    if(chamber_==Chamber::Counterweight){
        if(frame_.result!=Result::Seated&&frame_.result!=Result::Torn&&frame_.result!=Result::Missed)advanceCounterweight();
        return;
    }
    if(chamber_==Chamber::Cascade){
        if(frame_.result!=Result::Seated&&frame_.result!=Result::Torn&&frame_.result!=Result::Missed)advanceCascade();
        return;
    }
    if(chamber_==Chamber::Rebound){
        if(frame_.result!=Result::Seated&&frame_.result!=Result::Torn&&frame_.result!=Result::Missed)advanceRebound();
        return;
    }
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
#endif // TENSILE_RECIPE_ONLY
}
