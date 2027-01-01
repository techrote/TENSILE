#include "tensile_repair_guidance.h"
#include <iostream>
#include <stdexcept>
using namespace tensile;
void check(bool b,const char* m){if(!b)throw std::runtime_error(m);}
int main()try{
    auto q=firstRepairRecipe();
    // Exact ordinary initial recipe and actual Workshop edit, not a replay of
    // latch/score matrices. The cue cannot release the broken machine.
    Frame f;
    auto cue=repairPrimary(firstRepairStatus(q,f,0,0).stage);
    check(cue.key=='B',"broken startup primary opens Workshop");
    LiftWorkshop w(q);
    auto field=repairWorkshopCue(w.recipe(),true,false);
    check(field.field==int(ReboundField::CopySprings)&&field.delta==1&&!field.apply,"highlight actual A>B");
    check(w.adjust(ReboundField(field.field),field.delta)&&w.undoCount()==1,"ordinary workshop edit");
    check(repairWorkshopCue(w.recipe(),true,false).apply,"highlight Apply only after planned repair");
    check(reboundSpringMask(q,1)==0,"draft edit never mutates live recipe");
    auto hold=repairPrimary(firstRepairStatus(w.recipe(),f,0,0).stage);
    check(hold.key==0,"preload help is not release");
    check(repairPrimary(firstRepairStatus(w.recipe(),f,.65f,.85f).stage).key==' ',"ready CTA offers manual release");
    auto relay=relayRepairRecipe();
    auto relayCue=repairPrimary(relayRepairStatus(relay,f,0));
    check(relayCue.key=='B',"isolated relay primary opens Workshop");
    LiftWorkshop rw(relay);
    auto rc=repairWorkshopCue(rw.recipe(),false,true);
    check(rc.field==int(LiftField::RelayMode)&&rc.delta==-1,"highlight actual minus wiring");
    check(rw.adjust(LiftField(rc.field),rc.delta)&&repairWorkshopCue(rw.recipe(),false,true).apply,"actual linked draft prompts Apply");
    check(repairPrimary(relayRepairStatus(rw.recipe(),f,0)).key==0,"lower support cue does not assess");
    check(relay.liftRelay.mode==2,"relay live construction unchanged");
    check(repairWorkshopCue(w.recipe(),false,false).field==-1&&!repairWorkshopCue(w.recipe(),false,false).apply,"sandbox gets no tutorial cue");
    std::cout<<"Repair guidance PASS: ordinary B / A>B / Apply and Relay minus / Apply, manual load/assess gates, draft-only changes, sandbox unaffected.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
