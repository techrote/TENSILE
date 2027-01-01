#include "tensile_first_repair.h"
#include <iostream>
#include <stdexcept>
using namespace tensile;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
int main()try{
 auto q=firstRepairRecipe();
 LiftWorkshop w(q);
 const auto initial=w.preview();
 const auto canon=loadRecipe("examples/tensile/rebound-layout.tensile");
 const auto expected=buildRigScene(canon);
 check(q.reboundLayout.centers==canon.reboundLayout.centers,"qualified fixture placement");
 check(initial.pos.size()==7920&&initial.phase==expected.phase&&initial.source==expected.source,"identical native stock");
 check(expected.links.size()==initial.links.size()+48,"six missing B columns, eight actual links each");
 check(std::count(initial.source.begin(),initial.source.end(),1u)==550,"all original cargo present");
 Frame f;
 check(firstRepairStatus(q,f,0,0).stage==FirstRepairStage::Repair,"first goal repair");
 check(w.adjust(ReboundField::CopySprings,1),"actual A>B repair");
 const auto repaired=w.recipe();const auto& actual=w.preview();
 check(w.undoCount()==1&&repaired.reboundLayout.springMasks==canon.reboundLayout.springMasks,"one reversible construction");
 check(actual.pos.size()==expected.pos.size()&&actual.links.size()==expected.links.size()&&actual.groupStart==expected.groupStart,"native parity");
 for(size_t i=0;i<actual.pos.size();++i){auto a=actual.pos[i],b=expected.pos[i];check(a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w,"all original locations identical");}
 for(size_t i=0;i<actual.links.size();++i){auto a=actual.links[i],b=expected.links[i];check(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.rest==b.rest&&a.weaker==b.weaker,"actual qualified link restored");}
 check(firstRepairStatus(repaired,f,0,0).stage==FirstRepairStage::Preload,"preload guidance");
 check(firstRepairStatus(repaired,f,.65f,.83f).stage==FirstRepairStage::Preload,"B not yet ready guidance");
 check(firstRepairStatus(repaired,f,.65f,.85f).stage==FirstRepairStage::Release,"release guidance");
 f.result=Result::Released;
 check(firstRepairStatus(repaired,f,.65f,.85f).stage==FirstRepairStage::Settling,"release isn't victory");
 f.result=Result::Seated;f.originalFound=550;f.inside=550;f.stockFound={275,275};f.lower={275,275};f.restQualified=true;f.settleTicks=requiredSettledTicks-1;
 check(firstRepairStatus(repaired,f,.65f,.85f).stage==FirstRepairStage::Retry,"incomplete native dwell not victory");
 ++f.settleTicks;
 check(firstRepairStatus(repaired,f,.65f,.85f).stage==FirstRepairStage::Complete,"only full qualified receipt");
 check(firstRepairStatus(q,f,.65f,.85f).stage==FirstRepairStage::Retry,"broken topology cannot award");
 --f.lower[1];
 check(firstRepairStatus(repaired,f,.65f,.85f).stage==FirstRepairStage::Retry,"missing stock not victory");
 f.result=Result::Torn;
 check(firstRepairStatus(repaired,f,.65f,.85f).stage==FirstRepairStage::Retry,"native torn failure");
 check(w.undo()&&w.recipe().reboundLayout.springMasks==q.reboundLayout.springMasks,"undo restores broken fixture");
 std::cout<<"First repair PASS: "<<initial.pos.size()<<" particles, "<<initial.links.size()<<" -> "<<expected.links.size()<<" actual native links; all positions and links equal qualified fixture. Guidance/negative receipt checks passed.\n";
 return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
