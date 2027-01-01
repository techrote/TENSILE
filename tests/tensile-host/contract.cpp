// CPU-only contract of production TENSILE authored geometry, not a solver witness.
#include "tensile_press.h"
#include "tensile_workshop.h"
#include <chrono>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <set>

using namespace tensile;
namespace {
void require(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
size_t stock(const Scene& s,uint32_t id) {return std::count(s.source.begin(),s.source.end(),id);}
void sceneContract(const RigRecipe& q,size_t cargo,size_t second=0) {
    Scene s=buildRigScene(q);
    require(!s.pos.empty() && s.pos.size()<=kMaxParticles,"particle count");
    require(s.pos.size()==s.vel.size()&&s.vel.size()==s.phase.size()&&s.phase.size()==s.source.size(),"particle arrays");
    require(stock(s,1)==cargo&&stock(s,2)==second,"stock identity census");
    require(s.matCount>0 && s.matCount<=kMaxMaterials,"material count");
    require(s.substeps>0 && s.substeps<=kMaxSubsteps,"substeps");
    require(!s.groupStart.empty()&&s.groupStart.front()==0&&s.groupStart.back()==s.links.size(),"colour group coverage");
    require(s.grips.size()<=kMaxGrips,"grip count");
    for(size_t i=0;i<s.pos.size();++i) {
        auto p=s.pos[i];auto v=s.vel[i];auto phase=s.phase[i];
        require(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&p.w>0&&std::isfinite(p.w),"finite geometry");
        require(p.x>=s.boxMin.x&&p.x<=s.boxMax.x&&p.y>=s.boxMin.y&&p.y<=s.boxMax.y&&p.z>=s.boxMin.z&&p.z<=s.boxMax.z,"geometry within fixture");
        require(v.x==0&&v.y==0&&v.z==0&&v.w==0,"initial velocity");
        require((phase&255u)<static_cast<uint32_t>(s.matCount),"particle material");
        auto grip=(phase>>10)&63u;
        require(!grip||((phase&kFlagPinned)&&grip<=s.grips.size()),"grip membership");
    }
    std::set<std::pair<uint32_t,uint32_t>> edges;
    for(size_t g=1;g<s.groupStart.size();++g) {
        require(s.groupStart[g]>s.groupStart[g-1]&&s.groupStart[g]<=s.links.size(),"nonempty group");
        std::vector<bool> used(s.pos.size(),false);
        for(auto i=s.groupStart[g-1];i<s.groupStart[g];++i) {
            auto l=s.links[i];
            require(l.a<s.pos.size()&&l.b<s.pos.size()&&l.a!=l.b,"valid link indices");
            require(l.material<s.matCount&&std::isfinite(l.rest)&&l.rest>0,"valid link material/rest");
            require(!used[l.a]&&!used[l.b],"disjoint colour group");
            used[l.a]=used[l.b]=true;
            require(edges.emplace(std::min(l.a,l.b),std::max(l.a,l.b)).second,"unique link");
            auto a=s.pos[l.a],b=s.pos[l.b];float d=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
            require(std::abs(l.rest-d)<1e-5f,"rest length matches geometry");
        }
    }
    std::cout<<q.name<<": "<<s.pos.size()<<" particles, "<<s.links.size()<<" links\n";
}
void invalidRecipe(const std::filesystem::path& p,const std::string& content) {
    {std::ofstream out(p);out<<content;require(bool(out),"write test recipe");}
    bool rejected=false;
    try {auto q=loadRecipe(p);(void)buildRigScene(q);} catch(const std::runtime_error&) {rejected=true;}
    require(rejected,"invalid recipe accepted");
    std::filesystem::remove(p);
}
}
int main(int argc,char** argv) try {
    require(argc==2,"usage: tensile-host-contract <authored recipe>");
    sceneContract(builtInRecipe(Chamber::Sling),27);
    sceneContract(builtInRecipe(Chamber::Bridge),27);
    sceneContract(builtInRecipe(Chamber::Transfer),27);
    auto authored=loadRecipe(argv[1]);require(authored.catchNet&&authored.name=="Twin-Net Catchworks","authored fixture");
    sceneContract(authored,64);
    sceneContract(builtInRecipe(Chamber::Rebound),275,504);
    sceneContract(reboundRecipe(1),550,1008);sceneContract(reboundRecipe(2),550,1008);
    const auto twin=buildRigScene(reboundRecipe(1)),cutBank=buildRigScene(reboundRecipe(2));
    require(twin.pos.size()==7920&&twin.links.size()==49366&&twin.grips.size()==1,"twin spring banks have independent stock with one shared draw grip");
    require(twin.phase==cutBank.phase&&twin.source==cutBank.source&&twin.pos.size()==cutBank.pos.size()&&twin.links.size()-cutBank.links.size()==48,"disconnected bay removes exactly its 48 restoring springs, not its stock");
    for(size_t i=0;i<twin.pos.size();++i)require(twin.pos[i].x==cutBank.pos[i].x&&twin.pos[i].y==cutBank.pos[i].y&&twin.pos[i].z==cutBank.pos[i].z,"matched physical twin geometry");
    const auto half=twin.pos.size()/2;
    for(auto l:twin.links)require((l.a<half)==(l.b<half),"no accidental cross-bay links");
    sceneContract(reboundRecipe(3),550,1008);
    const auto independent=buildRigScene(reboundRecipe(3));
    require(independent.grips.size()==2&&independent.source==twin.source&&independent.groupStart==twin.groupStart&&independent.links.size()==twin.links.size(),"split actuators preserve physical stock and topology");
    unsigned assigned=0;
    for(size_t i=0;i<twin.pos.size();++i){
        require(independent.pos[i].x==twin.pos[i].x&&independent.pos[i].y==twin.pos[i].y&&independent.pos[i].z==twin.pos[i].z,"split actuator exact initial geometry");
        const bool farLatch=i>=half&&(twin.phase[i]&255u)==5u;
        require(independent.phase[i]==(farLatch?((twin.phase[i]&~(63u<<10))|heldBy(1)):twin.phase[i]),"only far latch assigned to independent grip");assigned+=farLatch;
    }
    require(assigned==168&&independent.grips[0].center.z==-1.15f&&independent.grips[1].center.z==1.15f,"exact split grip pivots and latch count");
    for(size_t i=0;i<twin.links.size();++i){const auto a=twin.links[i],b=independent.links[i];require(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.rest==b.rest,"all native links exact");}
    for(int i=0;i<5;++i)sceneContract(cascadeRecipe(i),320,1536);
    for(bool light:{false,true})sceneContract(counterweightRecipe(light),1470,3696);
    sceneContract(builtInRecipe(Chamber::Crane),585);
    auto crane=buildRigScene(builtInRecipe(Chamber::Crane));
    require(crane.pos.size()==3834&&crane.links.size()==5768&&std::count_if(crane.links.begin(),crane.links.end(),[](Link l){return l.material==6;})==4,"gantry topology and four latch links");
    auto weak=buildRigScene(cascadeRecipe(0)),strong=buildRigScene(cascadeRecipe(1)),noNet=buildRigScene(cascadeRecipe(2));
    require(weak.pos.size()==strong.pos.size()&&weak.links.size()==strong.links.size()&&weak.mat[6].linkBreak>0&&strong.mat[6].linkBreak==0,"cascade fracture comparison");
    require(weak.pos.size()-noNet.pos.size()==2580 && weak.links.size()>noNet.links.size(),"actual safety weave removed");
    auto relay=buildRigScene(cascadeRecipe(3)),blocked=buildRigScene(cascadeRecipe(4));
    require(relay.pos.size()==17406&&relay.links.size()==64257&&relay.pos.size()==blocked.pos.size()&&relay.links.size()==blocked.links.size(),"relay geometry and matched control");
    unsigned primary=0,secondary=0,blockedPrimary=0,blockedSecondary=0;
    auto stages=[](const Scene& s,unsigned& p,unsigned& q){for(auto l:s.links)if(l.material==6){if(s.pos[l.a].y<1.9f)++q;else ++p;}};
    stages(relay,primary,secondary);stages(blocked,blockedPrimary,blockedSecondary);
    require(primary==213&&secondary==213&&blockedPrimary==0&&blockedSecondary==213,"independent relay stage seams with primary-only reinforced control");
    auto dense=buildRigScene(counterweightRecipe(false)),light=buildRigScene(counterweightRecipe(true));
    require(dense.pos.size()==18228&&dense.links.size()==192618&&dense.pos.size()==light.pos.size()&&dense.links.size()==light.links.size()&&dense.mat[2].density>light.mat[2].density,"counterweight comparison");
    for(bool lightVariant:{false,true})sceneContract(counterweightRecipe(lightVariant,true),1470,3696);
    auto lock=buildRigScene(counterweightRecipe(false,true)),lockLight=buildRigScene(counterweightRecipe(true,true));
    require(lock.pos.size()==22026&&lock.links.size()==217493&&stock(lock,4)==2280&&lock.grips.size()==2,"native interlock topology");
    require(lock.pos.size()==lockLight.pos.size()&&lock.links.size()==lockLight.links.size()&&lock.phase==lockLight.phase&&lock.source==lockLight.source&&lock.groupStart==lockLight.groupStart&&lock.mat[2].density>lockLight.mat[2].density,"interlock matched control topology");

    const auto exampleDir=std::filesystem::path(argv[1]).parent_path();
    auto delayed=loadRecipe(exampleDir/"liftworks-delayed.tensile");
    auto blockedRecipe=loadRecipe(exampleDir/"liftworks-held.tensile");
    require(delayed.interlock&&!delayed.lightCounterweight&&delayed.liftSensor.dwellTicks==45&&delayed.liftSensor.shelfTicks==75,"delayed authored Liftworks parsed");
    require(blockedRecipe.interlock&&blockedRecipe.liftSensor.payloadCenterY==3.30f,"held authored Liftworks parsed");
    sceneContract(delayed,1470,3696);sceneContract(blockedRecipe,1470,3696);
    auto authoredLock=buildRigScene(delayed),authoredHeld=buildRigScene(blockedRecipe);
    require(delayed.liftConstruction.retainer&&blockedRecipe.liftConstruction.retainer&&delayed.liftConstruction.floorLayers==3&&blockedRecipe.liftConstruction.floorLayers==3,"authored slow shelf retention and backing are explicit");
    auto bare=delayed;bare.liftConstruction.retainer=false;bare.liftConstruction.floorLayers=1;
    auto bareScene=buildRigScene(bare);
    require(bareScene.pos.size()==lock.pos.size()&&bareScene.links.size()==lock.links.size()&&bareScene.source==lock.source&&bareScene.phase==lock.phase&&bareScene.groupStart==lock.groupStart,"missing optional fields preserve built-in native topology");
    for(size_t i=0;i<lock.pos.size();++i){auto a=lock.pos[i],b=bareScene.pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"bare layout exact legacy geometry");}
    for(size_t i=0;i<lock.links.size();++i){auto a=lock.links[i],b=bareScene.links[i];require(a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material,"bare layout exact legacy links");}
    constexpr size_t addedPins=13*23+2*19*23;
    require(authoredLock.pos.size()==lock.pos.size()+addedPins&&authoredLock.links.size()==lock.links.size(),"optional retainer and backing are actual additional pins, not links or moved stock");
    require(authoredLock.pos.size()==authoredHeld.pos.size()&&authoredLock.links.size()==authoredHeld.links.size()&&authoredLock.source==authoredHeld.source&&authoredLock.phase==authoredHeld.phase&&authoredLock.groupStart==authoredHeld.groupStart,"matched high-threshold control retains exact construction");
    for(size_t i=0;i<authoredLock.pos.size();++i){auto a=authoredLock.pos[i],b=authoredHeld.pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"matched authored native geometry");}
    for(size_t i=0;i<authoredLock.links.size();++i){auto a=authoredLock.links[i],b=authoredHeld.links[i];require(a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material,"matched authored native links");}
    auto noRetainer=delayed;noRetainer.liftConstruction.retainer=false;
    auto noRetainerScene=buildRigScene(noRetainer);
    require(authoredLock.pos.size()-noRetainerScene.pos.size()==13*23&&authoredLock.links.size()==noRetainerScene.links.size(),"retainer independently omittable");
    auto singleFloor=delayed;singleFloor.liftConstruction.floorLayers=1;
    auto singleFloorScene=buildRigScene(singleFloor);
    require(authoredLock.pos.size()-singleFloorScene.pos.size()==2*19*23&&authoredLock.links.size()==singleFloorScene.links.size(),"backing independently omittable");
    unsigned upperGuide=0,backing=0;for(size_t i=0;i<authoredLock.pos.size();++i){
        auto p=authoredLock.pos[i];if(!(authoredLock.phase[i]&kFlagPinned))continue;
        if(p.x==3.656f&&p.y>=2.19f)++upperGuide;
        if(p.x>=2.82f&&p.x<=3.613f&&p.y<delayed.liftConstruction.floorY)++backing;
    }
    require(upperGuide==13*23&&backing==2*19*23,"real pinned upper retention and below-datum backing census");
    // Actual construction, not a decorative occupancy target. The original lever
    // and shelf stay fixed; a different linked block and pinned tray really exist.
    auto raised=loadRecipe(exampleDir/"liftworks-raised.tensile");
    auto raisedHeld=loadRecipe(exampleDir/"liftworks-raised-held.tensile");
    sceneContract(raised,1470,3696);sceneContract(raisedHeld,1470,3696);
    auto raisedScene=buildRigScene(raised),heldScene=buildRigScene(raisedHeld);
    const auto raisedCount=liftPlatenCount(raised);
    require(raisedCount==1734&&stock(raisedScene,4)==raisedCount&&stock(heldScene,4)==raisedCount,"edited linked platen stock");
    require(raisedScene.pos.size()==lock.pos.size()-2280+raisedCount+addedPins&&raisedScene.links.size()!=lock.links.size(),"edited stock changes native geometry and links");
    require(raisedScene.pos.size()==heldScene.pos.size()&&raisedScene.links.size()==heldScene.links.size()&&raisedScene.phase==heldScene.phase&&raisedScene.source==heldScene.source,"raised sensor contrast retains exact construction");
    for(size_t i=0;i<raisedScene.pos.size();++i){auto a=raisedScene.pos[i],b=heldScene.pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"matched raised geometry");}
    for(size_t i=0;i<raisedScene.links.size();++i){auto a=raisedScene.links[i],b=heldScene.links[i];require(a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material,"matched raised topology");}
    // All original lever geometry/link records preceding the new authored annex
    // are unchanged; the same original two linked stocks survive exactly.
    const auto leverEnd=18228u;
    for(size_t i=0;i<leverEnd;++i){auto a=lock.pos[i],b=raisedScene.pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w&&lock.phase[i]==raisedScene.phase[i]&&lock.source[i]==raisedScene.source[i],"original lever unchanged");}
    auto openTray=raised;openTray.liftConstruction.guardMask=0;openTray.liftConstruction.guardRows=8;
    auto noGuard=buildRigScene(openTray);
    require(raisedScene.pos.size()-noGuard.pos.size()==2*23*14&&raisedScene.links.size()==noGuard.links.size(),"removing guides removes 644 physical pinned particles, not just their visuals");
    auto halfTray=raised;halfTray.liftConstruction.guardMask=1;
    auto oneGuard=buildRigScene(halfTray);
    require(raisedScene.pos.size()-oneGuard.pos.size()==23*14,"one independently omitted guard");
    unsigned floorCells=0;
    for(size_t i=leverEnd;i<raisedScene.pos.size();++i){auto p=raisedScene.pos[i];if(p.y==raised.liftConstruction.floorY&&(raisedScene.phase[i]&kFlagPinned))++floorCells;}
    require(floorCells==19*23,"raised floor is real pinned stock");
    require(liftPlatenInReceiver(raised,{3.2f,.96f,0})&&!liftPlatenInReceiver(raised,{3.2f,.55f,0})&&
            !liftPlatenInReceiver(raised,{3.8f,.96f,0})&&!liftPlatenInReceiver(raised,{3.2f,1.80f,0}),"goal follows actual floor, refuses misplaced and falling stock");
    Frame rest;rest.interlockTripped=true;rest.interlockTravel=1;rest.interlockFound=rest.interlockLow=raisedCount;
    rest.interlockCenterY=1.12f;rest.interlockSpeed=.10f;
    require(liftPlatenSettled(raised,rest),"edited stock count and shifted rest envelope");
    --rest.interlockLow;require(!liftPlatenSettled(raised,rest),"one lost stock fails goal");
    ++rest.interlockLow;rest.interlockFound=2280;require(!liftPlatenSettled(raised,rest),"old stock count cannot accidentally pass");
    rest.interlockFound=raisedCount;rest.interlockSpeed=.18f;require(!liftPlatenSettled(raised,rest),"moving stock fails");
    const auto saved=std::filesystem::current_path()/"roundtrip-liftworks.tensile";
    {std::ofstream out(saved);out<<encodeLiftworksRecipe(delayed);require(bool(out),"write Liftworks recipe");}
    auto restored=loadRecipe(saved);std::filesystem::remove(saved);
    require(encodeLiftworksRecipe(delayed)==encodeLiftworksRecipe(restored),"canonical authored recipe save and reopen");
    {std::ofstream out(saved);out<<encodeLiftworksRecipe(raised);require(bool(out),"write constructed recipe");}
    restored=loadRecipe(saved);std::filesystem::remove(saved);
    require(encodeLiftworksRecipe(raised)==encodeLiftworksRecipe(restored),"physical construction canonical save/reopen");
    auto reopened=buildRigScene(restored);
    require(reopened.pos.size()==raisedScene.pos.size()&&reopened.links.size()==raisedScene.links.size()&&reopened.phase==raisedScene.phase&&reopened.source==raisedScene.source&&reopened.groupStart==raisedScene.groupStart,"reopened scene matches construction");
    for(size_t i=0;i<reopened.pos.size();++i){auto a=reopened.pos[i],b=raisedScene.pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"reopened exact geometry");}
    for(size_t i=0;i<reopened.links.size();++i){auto a=reopened.links[i],b=raisedScene.links[i];require(a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material,"reopened exact linked geometry");}
    Frame witness;witness.stockFound={1470,3696};witness.stockMinY[0]=2.256f;
    witness.cargo.y=2.513f;witness.stockCenterY[1]=.926f;witness.speed=.075f;witness.inside=1470;
    // Representative prior native observation envelope, not a freshly simulated output.
    require(liftSensorQualified(counterweightRecipe(false,true),witness,1,1470),"default sensor preserves prior qualified envelope");
    require(liftSensorQualified(delayed,witness,1,1470)&&!liftSensorQualified(blockedRecipe,witness,1,1470),"edited threshold changes physical observation decision");
    require(!liftSensorQualified(delayed,witness,.80f,1470),"support movement alone is not a lift");
    auto incomplete=witness;--incomplete.stockFound[0];require(!liftSensorQualified(delayed,incomplete,1,1470),"missing original stock cannot qualify");
    incomplete=witness;incomplete.speed=.18f;require(!liftSensorQualified(delayed,incomplete,1,1470),"moving stock cannot qualify");
    incomplete=witness;incomplete.broken=1;require(!liftSensorQualified(delayed,incomplete,1,1470),"broken lever cannot qualify");
    incomplete=witness;incomplete.stockMinY[0]=2.f;require(!liftSensorQualified(delayed,incomplete,1,1470),"one low payload grain cannot qualify");
    auto defaultFrame=witness;defaultFrame.result=Result::Released;
    updateLiftSensorLatch(counterweightRecipe(false,true).liftSensor,defaultFrame,true);
    require(defaultFrame.interlockTripped&&defaultFrame.interlockSensorTicks==1,"legacy one-tick latch unchanged");
    for(int t=0;t<80;++t)updateLiftSensorLatch(delayed.liftSensor,witness,true);
    require(!witness.interlockTripped&&witness.interlockSensorTicks==0&&advanceShelfTravel(delayed.liftSensor,witness)==0,"unassessed lift never actuates");
    witness.result=Result::Released;
    for(int t=0;t<30;++t)updateLiftSensorLatch(delayed.liftSensor,witness,true);
    updateLiftSensorLatch(delayed.liftSensor,witness,false);
    require(witness.interlockSensorTicks==0&&!witness.interlockTripped,"dwell resets on interrupted physical observation");
    for(int t=0;t<44;++t)updateLiftSensorLatch(delayed.liftSensor,witness,true);
    require(!witness.interlockTripped&&witness.interlockSensorTicks==44&&advanceShelfTravel(delayed.liftSensor,witness)==0,"44/45 does not release shelf");
    updateLiftSensorLatch(delayed.liftSensor,witness,true);
    require(witness.interlockTripped&&witness.interlockSensorTicks==45&&std::abs(advanceShelfTravel(delayed.liftSensor,witness)-1.f/75)<1e-6f,"45th consecutive assessed tick latches");
    updateLiftSensorLatch(delayed.liftSensor,witness,false);
    require(witness.interlockTripped&&witness.interlockSensorTicks==45,"trigger is one-way until reset");
    for(int t=0;t<75;++t)witness.interlockTravel=advanceShelfTravel(delayed.liftSensor,witness);
    require(std::abs(witness.interlockTravel-1)<1e-5f,"authored actuator duration");
    witness={};require(!witness.interlockTripped&&witness.interlockSensorTicks==0&&advanceShelfTravel(delayed.liftSensor,witness)==0,"fresh frame resets linkage");
    const auto bad=std::filesystem::current_path()/"invalid-tensile-host-recipe.tensile";
    // G6: use an ordinary saved recipe, and prove that construction edits
    // change exactly the chosen real spring links and bay locations, not stock.
    const auto layout=loadRecipe(std::filesystem::path(argv[1]).parent_path()/"rebound-layout.tensile");
    require(layout.kind==Chamber::Rebound&&layout.reboundMode==3&&layout.name=="Rebound Workshop - Spaced Banks","authored Rebound layout");
    sceneContract(layout,550,1008);
    const auto movedTwin=buildRigScene(layout);
    require(movedTwin.pos.size()==7920&&movedTwin.links.size()==49366&&movedTwin.grips.size()==2&&movedTwin.phase==independent.phase&&movedTwin.source==independent.source&&movedTwin.groupStart==independent.groupStart,"moved banks retain full stock, groups and grip assignments");
    require(movedTwin.boxMin.z==layout.boxMin.z&&movedTwin.boxMax.z==layout.boxMax.z&&movedTwin.grips[0].center.z==-1.50f&&movedTwin.grips[1].center.z==1.65f,"moved world and native grip centers");
    for(size_t i=0;i<independent.pos.size();++i){
        const auto a=independent.pos[i], b=movedTwin.pos[i];
        const auto bank=i<half?0u:1u;
        require(a.x==b.x&&a.y==b.y&&a.w==b.w&&std::abs(b.z-(a.z-reboundBayCenter(reboundRecipe(3),bank)+reboundBayCenter(layout,bank)))<1e-5f,"only complete native bank translates");
    }
    for(size_t i=0;i<independent.links.size();++i){
        const auto a=independent.links[i],b=movedTwin.links[i];
        require(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.rest==b.rest,"moved bank exact link and rest length");
    }
    for(unsigned bank=0;bank<2;++bank){
        const float cz=reboundBayCenter(layout,bank),other=reboundBayCenter(layout,1-bank);
        require(reboundStockInReceiver(layout,bank,{.75f,.20f,cz})&&reboundStockInReceiver(layout,bank,{.75f,.20f,cz-.74f})&&!reboundStockInReceiver(layout,bank,{.75f,.20f,cz-.76f})&&!reboundStockInReceiver(layout,bank,{.75f,.20f,other}),"receiver follows bank center; wrong bank and outside edge refused");
    }
    auto masked=layout;masked.name="Rebound alternating columns";masked.reboundLayout.springMasks={21,42};
    const auto maskScene=buildRigScene(masked);sceneContract(masked,550,1008);
    require(maskScene.pos.size()==movedTwin.pos.size()&&maskScene.source==movedTwin.source&&maskScene.phase==movedTwin.phase&&maskScene.links.size()==movedTwin.links.size()-48,"exactly 48 spring links removed; all stock and grips retained");
    for(size_t i=0;i<maskScene.pos.size();++i){auto a=maskScene.pos[i],b=movedTwin.pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"mask only edits links");}
    std::array<std::array<int,6>,2> counts{};
    size_t nonSprings=0,allNonSprings=0;
    for(auto l:movedTwin.links)if(l.material!=0)++allNonSprings;
    for(auto l:maskScene.links){
        require((l.a<half)==(l.b<half),"no authored cross-bank link");
        if(l.material!=0){++nonSprings;continue;}
        const unsigned bank=l.a<half?0:1;
        const unsigned z=unsigned((l.a-bank*half)/24);
        require(z<3||(z>=18&&z<=20),"column comes from real ram endpoint");
        ++counts[bank][z<3?z:z-15];
    }
    require(nonSprings==allNonSprings,"no fuse, seam, ram or curtain link removed");
    for(unsigned bank=0;bank<2;++bank)for(unsigned col=0;col<6;++col)
        require(counts[bank][col]==((unsigned(masked.reboundLayout.springMasks[bank])&(1u<<col))?8:0),"exact selected column contains eight links");
    auto emptyBanks=masked;emptyBanks.reboundLayout.springMasks={0,0};
    const auto noSprings=buildRigScene(emptyBanks);sceneContract(emptyBanks,550,1008);
    require(noSprings.links.size()+96==movedTwin.links.size()&&noSprings.source==movedTwin.source,"matched zero-spring control retains stock and all other links");
    const auto encodedRebound=encodeReboundRecipe(masked);
    {std::ofstream f(bad);f<<encodedRebound;require(bool(f),"write authored Rebound recipe");}
    const auto reopenedRebound=loadRecipe(bad);std::filesystem::remove(bad);
    require(encodeReboundRecipe(reopenedRebound)==encodedRebound&&reopenedRebound.reboundLayout.centers==masked.reboundLayout.centers&&reopenedRebound.reboundLayout.springMasks==masked.reboundLayout.springMasks,"exact Rebound recipe roundtrip");
    for(const auto* field:{"bay_centers -1.0 1.0","bay_centers 1.8 -1.8","bay_centers -3.51 1.65","bay_centers nan 1.65","spring_masks -1 63","spring_masks 64 63","spring_masks 63 63 extra","spring_masks 63 63\nspring_masks 0 0","cargo_shape 5 5 5"})
        invalidRecipe(bad,std::string("tensile 1\ntemplate rebound\n")+field+"\n");
    bool rejectedSharedLayout=false;try{auto shared=reboundRecipe(1);shared.reboundLayout.springMasks[0]=31;(void)buildRigScene(shared);}catch(const std::runtime_error&){rejectedSharedLayout=true;}
    require(rejectedSharedLayout,"cannot silently edit retained shared fixture");
    std::cout<<"Rebound authorship: 7,920 grains retained; full 49,366, alternating 49,318, disconnected 49,270 real links; exact translated grips/receivers, six column graph, roundtrip and invalid recipes.\n";
    // G7: the actual authored cross-bank coupler, with matched unlinked
    // world and a deliberately spring-disconnected B bank. Preserve every
    // prior local link (including colour ordering), particle and actuator.
    const auto coupler=loadRecipe(exampleDir/"rebound-coupled.tensile");
    require(coupler.reboundLayout.couplerRows==85&&reboundSpringMask(coupler,0)==63&&reboundSpringMask(coupler,1)==0,"authored inter-bank connection and local spring independence");
    auto openCoupler=coupler;openCoupler.reboundLayout.couplerRows=0;
    const auto openScene=buildRigScene(openCoupler),connected=buildRigScene(coupler);
    sceneContract(coupler,550,1008);
    require(connected.links.size()==openScene.links.size()+8&&connected.pos.size()==7920&&connected.phase==openScene.phase&&connected.source==openScene.source&&connected.grips.size()==2,"only eight links added to matched scene");
    for(size_t i=0;i<connected.pos.size();++i){
        const auto a=connected.pos[i],b=openScene.pos[i];
        require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"coupler leaves every grain in place");
    }
    require(connected.groupStart.size()==openScene.groupStart.size()+1&&std::equal(openScene.groupStart.begin(),openScene.groupStart.end(),connected.groupStart.begin()),"old local colour-group boundaries retained");
    for(size_t i=0;i<openScene.links.size();++i){
        const auto a=openScene.links[i],b=connected.links[i];
        require(a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material&&a.weaker==b.weaker&&!reboundCouplerLink(connected,b),"every local link exact and not an inter-bank coupler");
    }
    std::array<unsigned,8> rows{};
    for(size_t i=openScene.links.size();i<connected.links.size();++i){
        const auto l=connected.links[i];
        require(reboundCouplerLink(connected,l)&&l.a<half&&l.b>=half&&!(connected.phase[l.a]&kFlagPinned)&&!(connected.phase[l.b]&kFlagPinned),"crossed pair links actual unpinned ram stock only");
        const size_t a=l.a,b=l.b-half;
        require(a/24==20&&b/24==0&&a%3+b%3==2&&a%3!=1&&a%24/3==b%24/3,"eight facing-edge row endpoints, crossed x indices");
        ++rows[a%24/3];
    }
    for(unsigned row=0;row<8;++row)require(rows[row]==((85u&(1u<<row))?2u:0u),"only selected row pairs connected");
    require(connected.mat[7].linkBreak==0.f&&connected.mat[7].linkStiffness==openScene.mat[7].linkStiffness,"native nonfrangible structural material unchanged");
    auto fullCoupler=coupler;fullCoupler.reboundLayout.couplerRows=255;
    const auto fullCouplerScene=buildRigScene(fullCoupler);sceneContract(fullCoupler,550,1008);
    require(fullCouplerScene.links.size()==openScene.links.size()+16,"full coupler is sixteen physical links");
    const auto couplerText=encodeReboundRecipe(coupler);
    {std::ofstream f(bad);f<<couplerText;require(bool(f),"write coupled Rebound recipe");}
    const auto reopenedCoupler=loadRecipe(bad);std::filesystem::remove(bad);
    require(encodeReboundRecipe(reopenedCoupler)==couplerText&&reopenedCoupler.reboundLayout.couplerRows==85,"actual coupler saved and reopened");
    require(encodeReboundRecipe(openCoupler).find("coupler_rows")==std::string::npos,"absent coupler canonical old recipe syntax");
    for(const auto* field:{"coupler_rows -1","coupler_rows 256","coupler_rows 1.5","coupler_rows 1 extra","coupler_rows 5\ncoupler_rows 0"})
        invalidRecipe(bad,std::string("tensile 1\ntemplate rebound\n")+field+"\n");
    bool rejectedCoupledShared=false;try{auto shared=reboundRecipe(1);shared.reboundLayout.couplerRows=1;(void)buildRigScene(shared);}catch(const std::runtime_error&){rejectedCoupledShared=true;}
    require(rejectedCoupledShared,"cannot silently connect retained shared fixture");
    std::cout<<"Rebound cross-bank coupler: matched 49,318 local links, +8 alternating or +16 full crossed native movable-ram links, canonical open and strict controls.\n";
    { // Material authoring is isolated from geometry, topology and score.
    const auto soft=loadRecipe(exampleDir/"rebound-elastic-soft.tensile");
    const auto stiff=loadRecipe(exampleDir/"rebound-elastic-stiff.tensile");
    for(const auto& q:{soft,stiff}){
        sceneContract(q,550,1008);
        const auto s=buildRigScene(q);
        require(q.reboundLayout.springStiffness==s.mat[0].linkStiffness&&s.mat[0].linkStiffness!=fullCouplerScene.mat[0].linkStiffness,"authored spring material applied");
        require(s.pos.size()==fullCouplerScene.pos.size()&&s.links.size()==fullCouplerScene.links.size()&&s.phase==fullCouplerScene.phase&&s.source==fullCouplerScene.source&&s.groupStart==fullCouplerScene.groupStart,"material variant preserves stock and topology");
        for(size_t i=0;i<s.pos.size();++i){const auto a=s.pos[i],b=fullCouplerScene.pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"material variant unchanged positions");}
        for(size_t i=0;i<s.links.size();++i){const auto a=s.links[i],b=fullCouplerScene.links[i];require(a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material&&a.weaker==b.weaker,"material variant unchanged physical bonds");}
        for(int i=1;i<s.matCount;++i)require(s.mat[i].linkStiffness==fullCouplerScene.mat[i].linkStiffness&&s.mat[i].linkBreak==fullCouplerScene.mat[i].linkBreak,"other stock material unchanged");
        const auto encoded=encodeReboundRecipe(q);
        {std::ofstream f(bad);f<<encoded;require(bool(f),"write material recipe");}
        require(encodeReboundRecipe(loadRecipe(bad))==encoded,"material recipe round trip");std::filesystem::remove(bad);
    }
    require(soft.reboundLayout.springStiffness==200000.f&&stiff.reboundLayout.springStiffness==800000.f,"distinct soft/stiff authored materials");
    require(encodeReboundRecipe(fullCoupler).find("spring_stiffness")==std::string::npos,"old default canonical syntax");
    for(const auto* field:{"spring_stiffness 0","spring_stiffness -1","spring_stiffness 99999","spring_stiffness 1600001","spring_stiffness nan","spring_stiffness 800000 junk","spring_stiffness 200000\nspring_stiffness 800000"})
        invalidRecipe(bad,std::string("tensile 1\ntemplate rebound\n")+field+"\n");
    bool rejectedSharedMaterial=false;try{auto shared=reboundRecipe(1);shared.reboundLayout.springStiffness=200000.f;(void)buildRigScene(shared);}catch(const std::runtime_error&){rejectedSharedMaterial=true;}
    require(rejectedSharedMaterial,"legacy shared fixture cannot change its retained material");
    std::cout<<"Rebound authored spring material: soft/stiff physical stiffness, exact topology and stock, roundtrip and rejected invalid controls.\n";
    }
    invalidRecipe(bad,"tensile 2\ntemplate sling\n");
    invalidRecipe(bad,"tensile 1\ntemplate unknown\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\nsubsteps 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\ncargo_shape 4000000 4000000 2\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\nsubsteps 2\nsubsteps 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\nreceiver 0.47 0.115 0 17 7 7 2\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\ncloth 30 13 0.24 0.1 trailing\n");
    invalidRecipe(bad,"tensile 1\ntemplate bridge\nseam_column 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nballast helium\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nsensor 2 2.4 1.15 .18 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nsensor 2 1.4 1.15 .18 1\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nsensor 2 2.4 1.15 .18 -1\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nshelf 1.8 75\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nshelf 1.0 1\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\ncloth 50 30 0 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate workshop\nshelf 1.0 75\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nballast dense\nballast light\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nplaten 19 5 19\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nplaten 5 0 19\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\ncatcher 1.8 14 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\ncatcher .5 50 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\ncatcher .5 14 4\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nplaten 10 4 10\nplaten 15 8 19\n");
    invalidRecipe(bad,"tensile 1\ntemplate workshop\nplaten 10 4 10\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nretainer 2\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nfloor_layers 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nfloor_layers 5\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nretainer 1\nretainer 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate workshop\nretainer 1\n");
    // The graphical Rebound workshop uses the real native builder, including each
    // independently selectable native spring column and cross pair.
    LiftWorkshop reboundEdit(reboundWorkshopStarter());
    const auto rebBase=reboundEdit.encoded();
    const auto rebInitial=reboundEdit.preview();
    require(reboundEdit.isRebound()&&rebInitial.pos.size()==7920&&rebInitial.links.size()==49366,"split Rebound workshop initial graph");
    require(!reboundEdit.adjust(ReboundField::CenterA,1)&&!reboundEdit.adjust(ReboundField::CenterB,-1)&&reboundEdit.undoCount()==0,"reject overlap without history");
    require(reboundEdit.adjust(ReboundField::CenterA,-1)&&reboundEdit.adjust(ReboundField::CenterB,1),"independent bay positions");
    require(reboundEdit.preview().grips[0].center.z==reboundEdit.recipe().reboundLayout.centers[0]&&reboundEdit.preview().grips[1].center.z==reboundEdit.recipe().reboundLayout.centers[1],"staged native grip placements");
    require(reboundEdit.adjust(ReboundField::A2,-1)&&reboundEdit.preview().links.size()==49358,"remove exactly eight real A restoring links");
    require(reboundEdit.adjust(ReboundField::B5,-1)&&reboundEdit.preview().links.size()==49350,"remove independently eight real B restoring links");
    require(reboundEdit.adjust(ReboundField::Coupler3,1)&&reboundEdit.preview().links.size()==49352,"add one crossed native pair");
    require(reboundEdit.adjust(ReboundField::Stiffness,1)&&reboundEdit.preview().mat[0].linkStiffness==500000.f&&reboundEdit.preview().links.size()==49352,"material edit preserves topology");
    const auto rebEdit=reboundEdit.encoded();
    const auto rebPreview=reboundEdit.preview();
    require(rebPreview.phase==rebInitial.phase&&rebPreview.source==rebInitial.source&&reboundEdit.active()==size_t(std::count_if(rebPreview.phase.begin(),rebPreview.phase.end(),[](auto p){return !(p&kFlagPinned);})),"all original identities and pin bits retained");
    require(reboundEdit.undo()&&reboundEdit.preview().mat[0].linkStiffness==400000.f&&reboundEdit.redoCount()==1,"undo independent stiffness");
    require(!reboundEdit.adjust(ReboundField::Coupler3,1)&&!reboundEdit.adjust(LiftField::Width,1)&&reboundEdit.redoCount()==1,"no-op and wrong workshop field preserve redo");
    bool rebWrong=false;try{reboundEdit.replace(liftWorkshopStarter());}catch(const std::runtime_error&){rebWrong=true;}
    require(rebWrong&&reboundEdit.redoCount()==1,"cross-family open refused without history mutation");
    require(reboundEdit.redo()&&reboundEdit.encoded()==rebEdit,"redo exact staged authored recipe");
    {std::ofstream f(bad);f<<rebEdit;require(bool(f),"save Rebound workshop recipe");}
    LiftWorkshop rebLoaded(loadRecipe(bad));std::filesystem::remove(bad);
    require(rebLoaded.encoded()==rebEdit&&rebLoaded.preview().phase==rebPreview.phase&&rebLoaded.preview().source==rebPreview.source,"reopen preserves native identities");
    require(rebLoaded.preview().pos.size()==rebPreview.pos.size()&&rebLoaded.preview().links.size()==rebPreview.links.size(),"reopen counts exact");
    for(size_t i=0;i<rebPreview.pos.size();++i){auto a=rebPreview.pos[i],b=rebLoaded.preview().pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"reopened Rebound preview positions");}
    for(size_t i=0;i<rebPreview.links.size();++i){auto a=rebPreview.links[i],b=rebLoaded.preview().links[i];require(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.rest==b.rest,"reopened Rebound native links");}
    // Match banks in a single history transaction, retaining all other authored fields.
    const auto preCopy=reboundEdit.encoded();
    const auto preCopyUndo=reboundEdit.undoCount();
    const auto maskA=reboundEdit.recipe().reboundLayout.springMasks[0];
    const auto maskB=reboundEdit.recipe().reboundLayout.springMasks[1];
    require(maskA!=maskB&&reboundEdit.adjust(ReboundField::CopySprings,1),"A to B copies selected physical columns");
    const auto copied=reboundEdit.recipe();const auto copyScene=reboundEdit.preview();
    require(copied.reboundLayout.springMasks[0]==maskA&&copied.reboundLayout.springMasks[1]==maskA&&reboundEdit.undoCount()==preCopyUndo+1,"atomic A to B history");
    require(copyScene.source==rebPreview.source&&copyScene.phase==rebPreview.phase&&copyScene.links.size()==rebPreview.links.size()&&copied.reboundLayout.couplerRows==rebLoaded.recipe().reboundLayout.couplerRows,"copy retains finite stock and link count");
    auto expected=rebLoaded.recipe();expected.reboundLayout.springMasks[1]=maskA;
    require(reboundEdit.encoded()==encodeReboundRecipe(expected),"copy changes only destination mask");
    auto expectedScene=buildRigScene(expected);
    for(size_t i=0;i<copyScene.links.size();++i){auto a=copyScene.links[i],b=expectedScene.links[i];require(a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material,"copied real native endpoints");}
    require(!reboundEdit.adjust(ReboundField::CopySprings,1)&&reboundEdit.undoCount()==preCopyUndo+1,"matched copy is no-op");
    require(reboundEdit.undo()&&reboundEdit.encoded()==preCopy&&reboundEdit.redoCount()==1,"one undo restores asymmetric graph");
    require(reboundEdit.redo()&&reboundEdit.encoded()==encodeReboundRecipe(expected),"one redo restores copy");
    require(reboundEdit.undo()&&reboundEdit.adjust(ReboundField::CopySprings,-1),"B to A copies in opposite direction");
    expected=rebLoaded.recipe();expected.reboundLayout.springMasks[0]=maskB;
    require(reboundEdit.encoded()==encodeReboundRecipe(expected)&&reboundEdit.redoCount()==0,"reverse copy forks history only once");
    require(!reboundEdit.adjust(ReboundField::CopySprings,0),"invalid copy direction refused");
    std::cout<<"Rebound spring-layout copy: real endpoint match, two directions, atomic history, no-op and stock retained.\n";
    require(reboundEdit.replace(reboundWorkshopStarter())&&reboundEdit.encoded()==rebBase&&reboundEdit.preview().links.size()==49366,"restore exact split fixture");
    std::cout<<"Rebound graphical construction model: 7920 grains, 49366 -> 49352 real links, exact positions and identities, undo/redo and validated save/reopen.\n";
    // Actual model used by the graphical workshop: independent staged recipe,
    // exact native preview, physically changed stock and unchanged previous draft
    // on invalid open. No GPU solver is called by staging.
    const auto started=std::chrono::steady_clock::now();
    LiftWorkshop workshop(liftWorkshopStarter());
    const auto startEncoded=workshop.encoded();
    const auto initialCount=workshop.preview().pos.size(),initialLinks=workshop.preview().links.size();
    const auto initialActive=workshop.active();
    require(initialCount==authoredLock.pos.size()&&initialLinks==authoredLock.links.size(),"workshop starter exact qualified construction");
    require(initialActive==size_t(std::count_if(workshop.preview().phase.begin(),workshop.preview().phase.end(),[](auto p){return !(p&kFlagPinned);})),"measured unpinned count");
    require(workshop.adjust(LiftField::Width,1)&&workshop.adjust(LiftField::Height,-1)&&workshop.adjust(LiftField::Depth,1),"workshop independent linked-stock dimensions");
    require(liftPlatenCount(workshop.recipe())==16*7*20&&stock(workshop.preview(),4)==16*7*20,"workshop real stock census");
    require(workshop.preview().links.size()!=initialLinks&&workshop.active()==initialActive-2280+16*7*20,"edited live-topology preview, not extra drawing");
    auto withoutRight=workshop.preview().pos.size();
    require(workshop.adjust(LiftField::GuardMask,-1)&&withoutRight-workshop.preview().pos.size()==14*23,"workshop removes actual left guard first (mask 2)");
    auto withRetainer=workshop.preview().pos.size();
    require(workshop.adjust(LiftField::Retainer,-1)&&withRetainer-workshop.preview().pos.size()==13*23,"workshop removes actual retainer");
    auto backedCount=workshop.preview().pos.size();
    require(workshop.adjust(LiftField::FloorLayers,1)&&workshop.preview().pos.size()-backedCount==19*23,"add actual backing");
    auto oldFloor=workshop.recipe().liftConstruction.floorY;
    require(workshop.adjust(LiftField::Floor,1)&&workshop.recipe().liftConstruction.floorY>oldFloor,"shift actual receiver floor");
    const auto committed=workshop.encoded();
    auto badDraft=workshop.recipe();badDraft.liftConstruction.platenShape[0]=100;
    bool rejected=false;try{workshop.replace(badDraft);}catch(const std::runtime_error&){rejected=true;}
    require(rejected&&workshop.encoded()==committed,"invalid staged geometry leaves preceding draft intact");
    rejected=false;try{workshop.replace(builtInRecipe(Chamber::Sling));}catch(const std::runtime_error&){rejected=true;}
    require(rejected&&workshop.encoded()==committed,"other template cannot silently replace editor state");
    const auto file=std::filesystem::current_path()/"workshop-host-roundtrip.tensile";
    {std::ofstream output(file);output<<committed;require(bool(output),"save authored workshop draft");}
    LiftWorkshop reloaded(loadRecipe(file));std::filesystem::remove(file);
    require(reloaded.encoded()==committed&&reloaded.preview().pos.size()==workshop.preview().pos.size()&&reloaded.preview().links.size()==workshop.preview().links.size()&&reloaded.preview().phase==workshop.preview().phase&&reloaded.preview().source==workshop.preview().source,"exact preview-to-save-reload contract");
    for(size_t i=0;i<reloaded.preview().pos.size();++i){auto a=reloaded.preview().pos[i],b=workshop.preview().pos[i];require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"reloaded preview positions exact");}
    for(size_t i=0;i<reloaded.preview().links.size();++i){auto a=reloaded.preview().links[i],b=workshop.preview().links[i];require(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.rest==b.rest,"reloaded preview links exact");}
    auto sensorOnly=workshop.recipe();auto oldSource=workshop.preview().source;
    require(workshop.adjust(LiftField::Dwell,1)&&workshop.adjust(LiftField::ShelfTicks,1),"staged authored sensor and actuator parameters");
    require(workshop.preview().source==oldSource&&workshop.recipe().liftSensor.dwellTicks==sensorOnly.liftSensor.dwellTicks+5&&workshop.recipe().liftSensor.shelfTicks==sensorOnly.liftSensor.shelfTicks+5,"sensor edit does not alter stock identities");
    // Relay module uses distinct finite stock, links and grip, with geometry-identical disconnected control.
    auto linked=liftWorkshopStarter();linked.liftRelay.mode=1;
    auto split=linked;split.liftRelay.mode=2;
    auto ls=buildRigScene(linked),ns=buildRigScene(split);
    require(liftRelayCount(linked)==3570&&stock(ls,5)==3570&&ls.grips.size()==3&&ls.matCount==8,"independent relay stock, shelf and material");
    require(ls.pos.size()==ns.pos.size()&&ls.phase==ns.phase&&ls.source==ns.source&&ls.groupStart==ns.groupStart&&ls.links.size()==ns.links.size(),"matched isolated relay geometry");
    for(size_t i=0;i<ls.pos.size();++i)require(ls.pos[i].x==ns.pos[i].x&&ls.pos[i].y==ns.pos[i].y&&ls.pos[i].z==ns.pos[i].z&&ls.pos[i].w==ns.pos[i].w,"matched positions");
    for(size_t i=0;i<ls.links.size();++i){const auto a=ls.links[i],b=ns.links[i];require(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.rest==b.rest,"matched exact links");}
    sceneContract(linked,1470,3696);
    auto fl=Frame{};fl.result=Result::Released;fl.interlockTripped=true;fl.interlockTravel=1;fl.interlockFound=2280;fl.interlockLow=2280;fl.interlockCenterY=.84f;fl.interlockSpeed=.01f;
    for(int i=0;i<24;++i)updateLiftRelayLatch(linked,fl);
    require(!fl.relayTripped&&fl.relaySensorTicks==24,"B cannot trigger before complete A rest dwell");
    fl.interlockLow--;updateLiftRelayLatch(linked,fl);require(fl.relaySensorTicks==0,"one missing A grain clears B dwell");fl.interlockLow++;
    for(int i=0;i<25;++i)updateLiftRelayLatch(split,fl);require(!fl.relayTripped&&fl.relaySensorTicks==0&&advanceLiftRelayTravel(split,fl)==0,"disconnected module never actuates");
    for(int i=0;i<25;++i)updateLiftRelayLatch(linked,fl);require(fl.relayTripped&&advanceLiftRelayTravel(linked,fl)>0,"B qualified by original A rest");
    require(!liftRelaySettled(linked,fl),"relay trip alone cannot pass");
    fl.relayTravel=1;fl.relayFound=fl.relayLow=3570;fl.relayCenterY=.84f;fl.relaySpeed=.03f;require(liftRelaySettled(linked,fl),"B own native rest required");
    fl.relayFound--;require(!liftRelaySettled(linked,fl),"missing B stock cannot complete");
    workshop.replace(linked);auto linkedCount=workshop.preview().pos.size();auto linkedLinks=workshop.preview().links.size();
    require(workshop.adjust(LiftField::RelayHeight,1)&&workshop.preview().pos.size()==linkedCount+17*21&&workshop.preview().links.size()>linkedLinks,"B width and height are actual native construction");
    const auto relayEncoded=workshop.encoded();{std::ofstream out(file);out<<relayEncoded;}
    auto relayReopened=loadRecipe(file);std::filesystem::remove(file);require(encodeLiftworksRecipe(relayReopened)==relayEncoded&&liftRelayCount(relayReopened)==17*11*21,"relay recipe roundtrip");
    auto arrival=linked;arrival.liftRelay.mode=3;
    auto freeform=linked;freeform.liftRelay.mode=4;
    require(liftFreeform(freeform)&&!liftFreeform(arrival),"only explicit playground is unscored");
    workshop.replace(arrival);
    require(workshop.preview().source==ls.source&&workshop.preview().links.size()==ls.links.size(),"arrival uses identical physical stock");
    require(workshop.adjust(LiftField::RelayMode,1)&&workshop.recipe().liftRelay.mode==4&&workshop.preview().source==ls.source,"playground selectable without replacing native topology");
    auto fm=Frame{};fm.result=Result::Released;fm.interlockTripped=true;fm.interlockFound=liftPlatenCount(arrival);fm.interlockLow=(fm.interlockFound+3)/4-1;
    for(int i=0;i<30;++i)updateLiftRelayLatch(arrival,fm);
    require(!fm.relayTripped&&fm.relaySensorTicks==0,"below-quarter arrival cannot fire");
    fm.interlockLow++;for(int i=0;i<24;++i)updateLiftRelayLatch(arrival,fm);
    require(!fm.relayTripped&&fm.relaySensorTicks==24&&!liftPlatenSettled(arrival,fm),"moving arrival accrues distinct physical dwell");
    fm.interlockFound--;updateLiftRelayLatch(arrival,fm);require(fm.relaySensorTicks==0,"incomplete A census cancels arrival dwell");
    fm.interlockFound++;for(int i=0;i<25;++i)updateLiftRelayLatch(arrival,fm);
    require(fm.relayTripped&&advanceLiftRelayTravel(arrival,fm)>0&&!liftPlatenSettled(arrival,fm),"arrival triggers B before A rests");
    auto sandbox=Frame{};require(!commandLiftDrop(arrival,sandbox,0)&&!commandLiftDrop(freeform,sandbox,2),"manual actuator limited to playground and valid module");
    require(commandLiftDrop(freeform,sandbox,1)&&sandbox.relayManual&&!sandbox.interlockTripped&&sandbox.relaySensorTicks==0&&advanceLiftRelayTravel(freeform,sandbox)>0,"manual B first with no fabricated observations");
    require(!commandLiftDrop(freeform,sandbox,1)&&commandLiftDrop(freeform,sandbox,0)&&sandbox.interlockManual&&advanceShelfTravel(freeform.liftSensor,sandbox)>0,"independent one-shot manual A and B");
    sandbox=Frame{};sandbox.interlockTripped=true;sandbox.interlockFound=liftPlatenCount(freeform);sandbox.interlockLow=sandbox.interlockFound;
    for(int i=0;i<30;++i)updateLiftRelayLatch(freeform,sandbox);
    require(!sandbox.relayTripped,"playground automatic link remains disarmed");
    sandbox.result=Result::Released;for(int i=0;i<25;++i)updateLiftRelayLatch(freeform,sandbox);
    require(sandbox.relayTripped&&!sandbox.relayManual,"armed playground can automatically cascade");
    const auto freeEncoded=workshop.encoded();{std::ofstream out(file);out<<freeEncoded;}
    auto freeReopen=loadRecipe(file);std::filesystem::remove(file);require(liftFreeform(freeReopen)&&encodeLiftworksRecipe(freeReopen)==freeEncoded,"playground recipe persists");
    std::cout<<"Arrival / freeform: exact physical stocks, early threshold, census/dwell negatives, manual overrides, arming and save roundtrip passed.\n";
    auto reverse=freeform;reverse.liftRelay.mode=5;
    workshop.replace(freeform);
    require(workshop.adjust(LiftField::RelayMode,1)&&workshop.recipe().liftRelay.mode==5
        &&workshop.preview().source==ls.source&&workshop.preview().phase==ls.phase
        &&workshop.preview().links.size()==ls.links.size(),"reverse wiring preserves physical stock");
    Frame rev{};rev.relayFound=liftRelayCount(reverse);rev.relayLow=rev.relayFound;
    for(int i=0;i<30;++i)updateLiftReverseLatch(reverse,rev);
    require(!rev.interlockTripped&&!rev.interlockSensorTicks,"reverse link requires arming and source command");
    rev.result=Result::Released;
    for(int i=0;i<30;++i)updateLiftReverseLatch(reverse,rev);
    require(!rev.interlockTripped,"unreleased B stock cannot fire A");
    require(commandLiftDrop(reverse,rev,1)&&advanceLiftRelayTravel(reverse,rev)>0,"B manual command moves its own shelf");
    rev.relayLow=(rev.relayFound+3)/4-1;
    for(int i=0;i<30;++i)updateLiftReverseLatch(reverse,rev);
    require(!rev.interlockTripped&&!rev.interlockSensorTicks,"reverse link refuses below-quarter B arrival");
    ++rev.relayLow;
    for(int i=0;i<24;++i)updateLiftReverseLatch(reverse,rev);
    require(!rev.interlockTripped&&rev.interlockSensorTicks==24,"reverse link observes full authored dwell");
    --rev.relayFound;updateLiftReverseLatch(reverse,rev);
    require(!rev.interlockSensorTicks,"reverse link rejects incomplete B census");
    ++rev.relayFound;rev.broken=1;updateLiftReverseLatch(reverse,rev);
    require(!rev.interlockSensorTicks,"reverse link rejects fractured stock");
    rev.broken=0;
    for(int i=0;i<25;++i)updateLiftReverseLatch(reverse,rev);
    require(rev.interlockTripped&&!rev.interlockManual&&advanceShelfTravel(reverse.liftSensor,rev)>0
         &&!liftRelaySettled(reverse,rev),"reverse sensor trips A without lever qualification or settled B");
    const auto reverseEncoded=workshop.encoded();{std::ofstream out(file);out<<reverseEncoded;}
    auto reverseReopen=loadRecipe(file);std::filesystem::remove(file);
    require(liftFreeform(reverseReopen)&&encodeLiftworksRecipe(reverseReopen)==reverseEncoded,"reverse wiring roundtrips");
    // F6: independently editable B geometry uses the same production builder,
    // and the original A stock and native fixture are unchanged.
    auto bStart=freeform; LiftWorkshop bWorkshop(bStart);
    require(bWorkshop.preview().pos.size()==ls.pos.size()&&bWorkshop.preview().links.size()==ls.links.size(),"default B topology retained");
    require(bWorkshop.encoded().find("relay_geometry")==std::string::npos,"default B recipe remains legacy-compatible");
    const auto oldBCount=bWorkshop.preview().pos.size(),oldBLinks=bWorkshop.preview().links.size();
    require(bWorkshop.adjust(LiftField::RelayDepth,-1)&&stock(bWorkshop.preview(),5)==17*10*20
        &&bWorkshop.preview().pos.size()==oldBCount-17*10&&bWorkshop.preview().links.size()<oldBLinks,"B depth changes native linked stock");
    const auto beforeGuard=bWorkshop.preview().pos.size();
    require(bWorkshop.adjust(LiftField::RelayGuardMask,-1)&&bWorkshop.preview().pos.size()==beforeGuard-14*23,"B removes actual left pin wall");
    const auto beforeBack=bWorkshop.preview().pos.size();
    require(bWorkshop.adjust(LiftField::RelayFloorLayers,1)&&bWorkshop.preview().pos.size()==beforeBack+19*23,"B adds actual pinned backing");
    require(bWorkshop.adjust(LiftField::RelayFloor,1)&&std::abs(bWorkshop.recipe().liftRelay.floorY-.55f)<1e-6f,"B floor moves independently");
    auto changed=bWorkshop.recipe();auto changedScene=buildRigScene(changed);
    require(stock(changedScene,4)==stock(ls,4)&&liftPlatenCount(changed)==2280,"A stock unchanged by all B edits");
    for(size_t i=0;i<ls.pos.size()&&ls.pos[i].x<5.2f;++i) {
        auto a=ls.pos[i],b=changedScene.pos[i];
        require(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w&&ls.phase[i]==changedScene.phase[i]&&ls.source[i]==changedScene.source[i],"A-side particle positions and identities unchanged");
    }
    const auto x=3.2f+liftRelayOffset;
    require(liftRelayInReceiver(bStart,{x,.525f,0})&&!liftRelayInReceiver(changed,{x,.525f,0}),"raised B rejects stock below authored floor");
    require(liftRelayInReceiver(changed,{x,.65f,0})&&!liftRelayInReceiver(changed,{x,.65f,.61f})&&!liftRelayInReceiver(changed,{x-2.f,.65f,0}),"receiver bounds follow actual B position");
    Frame bObserved{};bObserved.relayTripped=true;bObserved.relayTravel=1;bObserved.relayFound=bObserved.relayLow=liftRelayCount(changed);bObserved.relayCenterY=1.025f;bObserved.relaySpeed=.01f;
    auto lowSameStock=changed;lowSameStock.liftRelay.floorY=.50f;
    require(liftRelaySettled(changed,bObserved)&&!liftRelaySettled(lowSameStock,bObserved),"same edited stock must satisfy independently authored rest height");
    require(!liftRelaySettled(bStart,bObserved),"legacy census does not match edited B geometry");
    bObserved.relayFound--;require(!liftRelaySettled(changed,bObserved),"missing edited B stock does not settle");
    auto opened=loadRecipe(exampleDir/"liftworks-raised-b.tensile");auto openedScene=buildRigScene(opened);
    require(liftRelayCount(opened)==12*7*13&&stock(openedScene,5)==12*7*13&&opened.liftRelay.guardMask==1&&opened.liftRelay.floorLayers==4,"new asymmetric starter from editable file");
    auto savedB=encodeLiftworksRecipe(opened);{std::ofstream out(file);out<<savedB;}
    const auto reopenedB=loadRecipe(file);std::filesystem::remove(file);
    require(encodeLiftworksRecipe(reopenedB)==savedB&&buildRigScene(reopenedB).source==openedScene.source,"B geometry exact canonical roundtrip");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_geometry 22 .5 3 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_geometry 21 1.2 3 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_geometry 21 .5 4 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_geometry 21 .5 3 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_geometry 21 .5 3 3\nrelay_geometry 21 .6 2 4\n");
    auto contained=loadRecipe(exampleDir/"liftworks-contained-b.tensile");
    require(contained.liftRelay.chute && contained.liftRelay.mode==5 && contained.liftRelay.guardMask==3,"editable chute starter");
    LiftWorkshop chute(contained); auto enclosed=chute.preview(); const auto chuteRecipe=chute.encoded();
    require(chute.adjust(LiftField::RelayChute,-1) && !chute.recipe().liftRelay.chute,"chute can be disabled");
    const auto shortScene=chute.preview();
    require(enclosed.pos.size()>shortScene.pos.size() && enclosed.links.size()==shortScene.links.size() && stock(enclosed,5)==stock(shortScene,5),"chute adds real fixed geometry, no extra cargo or links");
    size_t pinCount=0;
    for(size_t n=0;n<enclosed.pos.size();++n)if(enclosed.pos[n].x>5.2f && enclosed.pos[n].y>1.3661f && enclosed.pos[n].y<=2.0501f && enclosed.source[n]==0 && (enclosed.phase[n]&kFlagPinned))++pinCount;
    require(pinCount>500,"chute extends physical walls into gap beneath shelf");
    require(chute.adjust(LiftField::RelayChute,1) && chute.encoded()==chuteRecipe,"chute toggles roundtrip");
    {std::ofstream out(file);out<<chuteRecipe;}
    auto reopenedChute=loadRecipe(file);std::filesystem::remove(file);
    require(reopenedChute.liftRelay.chute && encodeLiftworksRecipe(reopenedChute)==chuteRecipe,"chute persists in ordinary recipe");
    require(!opened.liftRelay.chute,"historical asymmetric recipe remains open");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_chute 2\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_chute 1\nrelay_chute 0\n");
    // Material profiles change actual solver input, never stock geometry, source identity or constraints.
    auto rigidB=contained;rigidB.liftRelay.mode=4;
    LiftWorkshop material(rigidB);auto original=material.preview();
    require(material.adjust(LiftField::RelayStock,1),"edit B heavy soft");
    auto soft=material.preview();
    require(soft.mat[7].density==2.4f&&soft.mat[7].linkStiffness==6e4f&&!soft.mat[7].linkBreak,"physical B density and compliance");
    require(material.adjust(LiftField::RelayStock,1),"edit B brittle");
    auto brittle=material.preview();
    require(brittle.mat[7].linkBreak==.10f&&brittle.mat[7].linkStiffness==6e4f,"physical B fracture setting");
    require(brittle.pos.size()==original.pos.size()&&brittle.links.size()==original.links.size()&&brittle.source==original.source&&brittle.phase==original.phase&&soft.source==original.source,"material edit preserves every stock and link identity");
    for(int i=0;i<7;++i)require(brittle.mat[i].density==original.mat[i].density&&brittle.mat[i].linkStiffness==original.mat[i].linkStiffness&&brittle.mat[i].linkBreak==original.mat[i].linkBreak,"only B material changes");
    auto brittleEncoded=material.encoded();
    {std::ofstream out(file);out<<brittleEncoded;}
    auto reopenedMaterial=loadRecipe(file);std::filesystem::remove(file);
    require(reopenedMaterial.liftRelay.stockProfile==2&&encodeLiftworksRecipe(reopenedMaterial)==brittleEncoded,"material profile survives exact save/reopen");
    require(!material.adjust(LiftField::RelayStock,1)&&material.adjust(LiftField::RelayStock,-1)&&material.adjust(LiftField::RelayStock,-1)&&material.encoded()==encodeLiftworksRecipe(rigidB),"bounded material edits revert canonical legacy recipe");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_stock 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_stock 1\nrelay_stock 2\n");
    std::cout<<"B stock material edit: independent native density, compliance, break threshold, same finite stock and link count.\n";
    std::cout<<"Contained B: "<<enclosed.pos.size()<<" grains versus "<<shortScene.pos.size()<<" without tall chute; "<<pinCount<<" high guide pins.\n";
    std::cout<<"Independent B authored geometry: "<<openedScene.pos.size()<<" grains / "<<openedScene.links.size()<<" links; asymmetric stock, guard, backing, floor-relative receiver and strict roundtrip passed.\n";
    std::cout<<"Reverse freeform: native scene identity, armed B-arrival -> A, missing census/fracture/dwell negatives and save roundtrip passed.\n";
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay 6 17 10 25\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay 1 18 10 25\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay 1 17 10 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate workshop\nrelay 1 17 10 25\n");
    std::cout<<"Relay A+B: "<<linkedCount<<" particles / "<<linkedLinks<<" links / 3570 distinct B stock; exact isolated control.\n";
    auto minBound=workshop.recipe();minBound.liftSensor.payloadMinY=minBound.liftSensor.payloadCenterY=2.401f;
    workshop.replace(minBound);require(!workshop.adjust(LiftField::MinHeight,1)&&!workshop.adjust(LiftField::CentreHeight,-1),"imported non-centimetre coupled sensor bounds refuse impossible edit");
    auto extreme=liftWorkshopStarter();extreme.liftConstruction.platenShape={17,12,21};extreme.liftConstruction.floorLayers=4;extreme.liftConstruction.guardRows=18;
    workshop.replace(extreme);require(!workshop.adjust(LiftField::Width,1)&&!workshop.adjust(LiftField::Height,1)&&!workshop.adjust(LiftField::Depth,1),"actual construction fit bounds");
    const auto largeCount=workshop.preview().pos.size(),largeLinks=workshop.preview().links.size(),largeActive=workshop.active();
    sceneContract(workshop.recipe(),1470,3696);
    workshop.replace(liftWorkshopStarter());
    require(workshop.encoded()==startEncoded&&workshop.preview().pos.size()==initialCount&&workshop.preview().links.size()==initialLinks,"restore exact initial authored state");
    LiftWorkshop history(liftWorkshopStarter());
    const auto baseline=history.encoded();const auto baselineCount=history.preview().pos.size();
    require(!history.undo()&&!history.redo(),"fresh history empty");
    require(history.adjust(LiftField::Width,1),"history records width");
    auto alternate=history.encoded();auto alternateCount=history.preview().pos.size(),alternateLinks=history.preview().links.size();
    require(history.undo()&&history.encoded()==baseline&&history.preview().pos.size()==baselineCount,"undo restores canonical recipe and native geometry");
    require(!history.replace(history.recipe())&&history.redoCount()==1,"no-op preserves redo");
    bool historyRejected=false;try{history.replace(workshopRecipe());}catch(const std::exception&){historyRejected=true;}
    require(historyRejected&&history.redoCount()==1&&history.encoded()==baseline,"invalid import preserves history");
    require(history.redo()&&history.encoded()==alternate&&history.preview().pos.size()==alternateCount&&history.preview().links.size()==alternateLinks,"redo restores exact native topology");
    require(history.undo()&&history.adjust(LiftField::Height,1)&&!history.redo(),"new edit invalidates abandoned redo");
    for(int i=0;i<40;i++)require(history.adjust(LiftField::Ballast,i%2?1:-1),"history capacity edits");
    require(history.undoCount()==32,"bounded history stores only last 32");
    for(int i=0;i<32;i++)require(history.undo(),"history capacity undo");
    require(!history.undo()&&history.redoCount()==32,"bounded undo exhausted");
    for(int i=0;i<32;i++)require(history.redo(),"history capacity redo");
    require(!history.redo()&&history.undoCount()==32,"bounded redo exhausted");
    auto place=liftWorkshopStarter();place.liftRelay.mode=5;place.liftRelay.chute=true;
    const Scene placementOriginal=buildRigScene(place);
    auto without=place;without.liftRelay.mode=0;
    const auto prefix=buildRigScene(without).pos.size();
    LiftWorkshop position(place);
    require(position.encoded().find("relay_placement")==std::string::npos,"legacy placement canonical encoding");
    require(position.adjust(LiftField::RelayOffset,1)&&position.adjust(LiftField::RelayShelfY,1),"independent B controls");
    const auto placed=position.recipe();const auto& moved=position.preview();
    require(std::abs(moved.boxMax.x-placementOriginal.boxMax.x-.20f)<1e-5f&&std::abs(moved.grips[2].center.x-placementOriginal.grips[2].center.x-.20f)<1e-5f&&std::abs(moved.grips[2].center.y-placementOriginal.grips[2].center.y-.10f)<1e-5f,"native B moved grip and world bounds");
    require(moved.pos.size()>placementOriginal.pos.size()&&moved.links.size()==placementOriginal.links.size()&&stock(moved,5)==stock(placementOriginal,5),"raised chute adds only physical guide stock");
    for(size_t i=0;i<prefix;i++)require(moved.pos[i].x==placementOriginal.pos[i].x&&moved.pos[i].y==placementOriginal.pos[i].y&&moved.pos[i].z==placementOriginal.pos[i].z&&moved.phase[i]==placementOriginal.phase[i]&&moved.source[i]==placementOriginal.source[i],"A and lever prefix unchanged");
    for(size_t i=prefix;i<prefix+stock(placementOriginal,5);i++)require(moved.source[i]==5&&std::abs(moved.pos[i].x-placementOriginal.pos[i].x-.20f)<1e-5f&&std::abs(moved.pos[i].y-placementOriginal.pos[i].y-.10f)<1e-5f&&moved.pos[i].z==placementOriginal.pos[i].z,"placementOriginal B linked stock translates with shelf");
    require(!liftRelayInReceiver(placed,{2.71f+liftRelayOffset,.75f,0})&&liftRelayInReceiver(place,{2.71f+liftRelayOffset,.75f,0}),"receiver follows placement, stale left strip rejected");
    const auto placementRecipe=position.encoded();
    {std::ofstream f(bad);f<<placementRecipe;}
    require(encodeLiftworksRecipe(loadRecipe(bad))==placementRecipe,"placement file exact roundtrip");
    require(position.undo()&&position.recipe().liftRelay.shelfY==2.10f&&position.redo()&&position.encoded()==placementRecipe,"placement undo/redo");
    sceneContract(placed,1470,3696);
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_placement 2.49 2.1\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_placement 6.01 2.1\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_placement 3.1 2.66\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_geometry 21 1.15 3 3\nrelay_placement 3.1 1.9\n");
    invalidRecipe(bad,"tensile 1\ntemplate liftworks\nrelay_placement 3.1 2.1\nrelay_placement 4 2.5\n");
    auto coupled=place;coupled.liftRelay.floorY=1.15f;LiftWorkshop collisionBound(coupled);
    require(!collisionBound.adjust(LiftField::RelayShelfY,-1),"shelf cannot intrude receiver band");
    std::cout<<"B placement: independent grip/stock/chute/receiver translation, matched A prefix, strict clearance, save and history passed.\n";
    const auto draft=history.encoded();const auto count=history.preview().pos.size(),historyDepth=history.undoCount();
    const auto& sectionScene=history.preview();
    Vec4 sphere{};sphere.w=.10f;
    require(std::abs(sectionRadius(sphere,LiftSection::Front,.06f)-.08f)<.00001f&&sectionRadius(sphere,LiftSection::Plan,.10f)==0.f,"exact radial cross section and tangent");
    require(sectionPlane(sectionScene,LiftSection::Front,-100.f)==sectionScene.boxMin.z&&sectionPlane(sectionScene,LiftSection::Plan,100.f)==sectionScene.boxMax.y,"section bounds");
    const auto front=sectionCount(sectionScene,LiftSection::Front,0.f);
    const auto plan=sectionCount(sectionScene,LiftSection::Plan,history.recipe().liftConstruction.floorY);
    require(front.grains>0&&plan.grains>0&&front.pinned<=front.grains&&plan.pinned<=plan.grains,"native front and plan census");
    require(history.encoded()==draft&&history.preview().pos.size()==count&&history.undoCount()==historyDepth,"section inspection cannot change staging or history");
    std::cout<<"Workshop sections: front "<<front.grains<<" / "<<front.pinned<<" pinned; plan "<<plan.grains<<" / "<<plan.pinned<<" pinned.\n";
    std::cout<<"Workshop history: bounded 32-step undo/redo, invalid and no-op edits preserve redo, native previews restored.\n";
    std::cout<<"Workshop actual preview: starter "<<initialCount<<" particles / "<<initialActive<<" active / "<<initialLinks<<" links; high-stock authored "<<largeCount<<" / "<<largeActive<<" / "<<largeLinks<<". CPU staging plus contracts "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-started).count()<<" ms total (not solver timing).\n";
    std::cout<<"Constructed raised tray, independent guide removal, exact linked reopen, changed stock census and goal negatives passed.\n";
    std::cout<<"Liftworks authored save/reopen, exact linked geometry, delayed and held observation criteria, interrupted dwell, latched travel and strict variants passed.\n";
    std::cout<<"TENSILE production scene/recipe CPU contracts passed; solver and gameplay NOT executed.\n";
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}

