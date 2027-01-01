#include "tensile_workshop.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace tensile;
static void check(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
static bool close(float a,float b){return std::abs(a-b)<2e-6f;}
int main()try{
    // Minimum-gap authored pair, deliberately asymmetric spring topology and
    // selected crossed links. No GPU scene or live stock.
    auto q=reboundWorkshopStarter();
    q.reboundLayout.springMasks={21,42};
    q.reboundLayout.couplerRows=85;
    q.reboundLayout.springStiffness=500000.f;
    LiftWorkshop w(q);
    const auto original=w.encoded();
    const auto before=w.preview();
    const auto centers=w.recipe().reboundLayout.centers;
    check(w.translateReboundPair(1)&&w.undoCount()==1,"minimum gap translation");
    const auto shifted=w.encoded();
    const auto after=w.preview();
    const auto c=w.recipe().reboundLayout.centers;
    check(close(c[0],centers[0]+.10f)&&close(c[1],centers[1]+.10f)&&
        close(c[1]-c[0],centers[1]-centers[0])&&c[1]-c[0]>=2.30f,"paired displacement and native clearance");
    check(w.recipe().reboundLayout.springMasks==q.reboundLayout.springMasks&&
        w.recipe().reboundLayout.couplerRows==85&&w.recipe().reboundLayout.springStiffness==500000.f,
        "retain independent restoring and cross settings");
    check(after.pos.size()==before.pos.size()&&after.source==before.source&&
        after.phase==before.phase&&after.links.size()==before.links.size()&&
        after.groupStart==before.groupStart,"finite stock, phases and race-free grouping");
    for(size_t i=0;i<before.pos.size();++i){
        const auto a=before.pos[i],b=after.pos[i];
        check(a.x==b.x&&a.y==b.y&&a.w==b.w&&close(a.z+.10f,b.z),"native grain displacement");
    }
    for(size_t i=0;i<before.links.size();++i){
        const auto a=before.links[i],b=after.links[i];
        check(a.a==b.a&&a.b==b.b&&a.material==b.material&&a.weaker==b.weaker&&
            close(a.rest,b.rest),"native link identity and rest");
    }
    check(close(after.grips[0].center.z,before.grips[0].center.z+.10f)&&
        close(after.grips[1].center.z,before.grips[1].center.z+.10f)&&
        close(after.boxMin.z,before.boxMin.z+.10f)&&close(after.boxMax.z,before.boxMax.z+.10f),
        "native grips and world bounds move together");
    check(w.undo()&&w.encoded()==original&&w.redoCount()==1,"one undo restores pair");
    check(!w.translateReboundPair(0)&&w.redoCount()==1,"invalid direction preserves redo");
    check(w.redo()&&w.encoded()==shifted,"one redo restores pair");
    check(w.undo()&&w.translateReboundPair(-1)&&w.redoCount()==0,"left direction and history fork");
    check(close(w.recipe().reboundLayout.centers[0],centers[0]-.10f)&&
        close(w.recipe().reboundLayout.centers[1],centers[1]-.10f),"left shifts both");
    auto nearZero=q;nearZero.reboundLayout.centers={-2.4f,.0f};
    LiftWorkshop zero(nearZero);
    check(zero.translateReboundPair(-1)&&close(zero.recipe().reboundLayout.centers[1],-.10f),
        "valid pair can cross zero");
    auto edge=q;edge.reboundLayout.centers={0.f,3.45f};
    LiftWorkshop boundary(edge);
    const auto edgeStart=boundary.encoded();
    check(!boundary.translateReboundPair(1)&&boundary.encoded()==edgeStart&&boundary.undoCount()==0,
        "blocked right refuses both banks, no clipping or history");
    check(boundary.translateReboundPair(-1)&&boundary.undo()&&boundary.redoCount()==1,"left from right edge and undo");
    check(!boundary.translateReboundPair(1)&&boundary.encoded()==edgeStart&&boundary.redoCount()==1,
        "blocked step retains redo");
    edge.reboundLayout.centers={-3.45f,0.f};
    LiftWorkshop left(edge);
    check(!left.translateReboundPair(-1)&&left.undoCount()==0,"blocked left refuses pair");
    LiftWorkshop other(liftWorkshopStarter());
    check(!other.translateReboundPair(1)&&other.undoCount()==0,"other workshop unaffected");
    const auto path=std::filesystem::path("pair-placement-witness.tensile");
    {std::ofstream f(path);f<<shifted;check(bool(f),"write authored recipe");}
    auto reloaded=loadRecipe(path);std::filesystem::remove(path);
    check(encodeReboundRecipe(reloaded)==shifted,"exact native recipe reopen");
    std::cout<<"Paired Rebound placement PASS: "<<after.pos.size()<<" finite grains, "<<after.links.size()
        <<" actual native links, both directions, exact one-step history and blocked-pair controls.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}
