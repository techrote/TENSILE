#include "tensile_relay_repair.h"
#include <iostream>
#include <stdexcept>
using namespace tensile;
using S=RelayRepairStage;
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
static void equalScene(const Scene& a,const Scene& b){
 check(a.pos.size()==b.pos.size()&&a.links.size()==b.links.size()&&a.phase==b.phase&&a.source==b.source&&a.groupStart==b.groupStart,"native topology and finite stocks");
 for(size_t i=0;i<a.pos.size();++i){auto x=a.pos[i],y=b.pos[i];check(x.x==y.x&&x.y==y.y&&x.z==y.z&&x.w==y.w,"actual initial positions");}
 for(size_t i=0;i<a.links.size();++i){auto x=a.links[i],y=b.links[i];check(x.a==y.a&&x.b==y.b&&x.material==y.material&&x.rest==y.rest&&x.weaker==y.weaker,"actual native links");}
}
int main()try{
 auto q=relayRepairRecipe();
 const auto isolated=loadRecipe("examples/tensile/liftworks-isolated-relay.tensile");
 const auto linked=loadRecipe("examples/tensile/liftworks-linked-relay.tensile");
 LiftWorkshop work(q);auto before=work.preview();
 equalScene(before,buildRigScene(isolated));
 check(q.liftRelay.mode==2&&liftPlatenCount(q)==2280&&liftRelayCount(q)==3570,"authored broken line with original stock");
 Frame f;check(relayRepairStatus(q,f,0)==S::Wire,"wiring goal");
 check(work.adjust(LiftField::RelayMode,-1),"real workshop reconnects by one field");
 const auto repaired=work.recipe();const auto& after=work.preview();
 check(repaired.liftRelay.mode==1&&work.undoCount()==1,"one undoable edit");
 equalScene(after,buildRigScene(linked));equalScene(before,after);
 auto qExpected=linked;qExpected.name=repaired.name;
 check(encodeLiftworksRecipe(repaired)==encodeLiftworksRecipe(qExpected),"exact qualified recipe except display name");
 check(relayRepairStatus(repaired,f,0)==S::Lower,"lower support goal");
 const auto cargo=uint32_t(repaired.cargoShape[0]*repaired.cargoShape[1]*repaired.cargoShape[2]);
 f.result=Result::Drawing;f.stockFound={cargo,3696};f.stockMinY[0]=2.1f;f.cargo.y=2.5f;f.stockCenterY[1]=1.05f;f.speed=.1f;
 check(!f.restQualified&&relayRepairStatus(repaired,f,1)==S::Assess,"assess uses actual lift sensor, not impossible pre-release complete score");
 check(relayRepairStatus(repaired,f,.98f)==S::Lower,"insufficient draw refuses assess guidance");
 f.result=Result::Released;
 check(relayRepairStatus(repaired,f,1)==S::LiftWait,"released but A still locked");
 for(unsigned i=0;i<repaired.liftSensor.dwellTicks-1;++i)updateLiftSensorLatch(repaired.liftSensor,f,true);
 check(!f.interlockTripped,"no premature A trigger");
 updateLiftSensorLatch(repaired.liftSensor,f,true);
 check(f.interlockTripped&&relayRepairStatus(repaired,f,1)==S::ATravel,"A real native latch opens");
 f.interlockTravel=1;f.interlockFound=2280;f.interlockLow=2280;f.interlockCenterY=.8f;f.interlockSpeed=.1f;
 check(relayRepairStatus(repaired,f,1)==S::ADwell,"A actual settled observation");
 Frame negative=f;
 for(unsigned i=0;i<repaired.liftRelay.dwellTicks+1;++i)updateLiftRelayLatch(q,negative);
 check(!negative.relayTripped&&negative.relayTravel==0,"isolated wiring negative: identical A cannot trigger B");
 for(unsigned i=0;i<repaired.liftRelay.dwellTicks-1;++i)updateLiftRelayLatch(repaired,f);
 check(!f.relayTripped,"no early B");
 updateLiftRelayLatch(repaired,f);
 check(f.relayTripped&&relayRepairStatus(repaired,f,1)==S::BTravel,"real existing rest-linked latch");
 f.relayTravel=1;f.relayFound=3570;f.relayLow=3570;f.relayCenterY=.8f;f.relaySpeed=.1f;
 check(relayRepairStatus(repaired,f,1)==S::FinalDwell,"both actual stock predicates, not yet native completion");
 f.result=Result::Seated;f.restQualified=true;f.settleTicks=requiredSettledTicks-1;
 check(relayRepairStatus(repaired,f,1)==S::Retry,"partial dwell rejected");
 ++f.settleTicks;
 check(relayRepairStatus(repaired,f,1)==S::Complete,"complete automatic original stock native receipt");
 check(relayRepairStatus(q,f,1)==S::Retry,"isolated cannot award");
 --f.relayLow;check(relayRepairStatus(repaired,f,1)==S::Retry,"one absent stock not victory");
 ++f.relayLow;f.relayManual=true;check(relayRepairStatus(repaired,f,1)==S::Retry,"manual bypass cannot award");
 f.relayManual=false;f.broken=1;check(relayRepairStatus(repaired,f,1)==S::Retry,"collateral break cannot award");
 check(work.undo()&&work.recipe().liftRelay.mode==2,"undo restores disconnected starting configuration");
 std::cout<<"Relay repair PASS: "<<after.pos.size()<<" native grains, "<<after.links.size()<<" real links, original A/B stocks 2280/3570, exact linked fixture and native automatic latch/negative controls.\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
