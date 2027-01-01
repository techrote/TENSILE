#pragma once
#include "tensile_first_repair.h"
#include "tensile_relay_repair.h"
namespace tensile {
// Pure presentation policy only: never changes recipe, native controls or score.
struct RepairPrimaryCue {
    wchar_t const* label;
    int key; // 0 means a waiting/hold-controls instruction rather than a click action.
};
inline RepairPrimaryCue repairPrimary(FirstRepairStage s){
    using S=FirstRepairStage;
    switch(s){
        case S::Repair:return {L"FIX SPRINGS (B)",'B'};
        case S::Preload:return {L"LOAD A/B (E/D)",0};
        case S::Release:return {L"RELEASE (SPACE)",' '};
        case S::Settling:return {L"STOCK MOVING...",0};
        case S::Retry:return {L"TRY AGAIN (R)",'R'};
        case S::Complete:return {L"NEXT REPAIR (N)",'N'};
    }
    return {L"WAIT",0};
}
inline RepairPrimaryCue repairPrimary(RelayRepairStage s){
    using S=RelayRepairStage;
    switch(s){
        case S::Wire:return {L"FIX WIRING (B)",'B'};
        case S::Lower:return {L"LOWER (S)",0};
        case S::Assess:return {L"ASSESS (SPACE)",' '};
        case S::Retry:return {L"TRY AGAIN (R)",'R'};
        case S::Complete:return {L"LINE RESTORED",0};
        default:return {L"LINE RUNNING...",0};
    }
}
// Highlight an existing ordinary +/- field, not an invented edit or automatic solve.
struct RepairWorkshopCue { int field=-1; int delta=0; bool apply=false; };
inline RepairWorkshopCue repairWorkshopCue(const RigRecipe& q,bool first,bool relay){
    if(first&&q.kind==Chamber::Rebound&&q.reboundMode==3){
        if(reboundSpringMask(q,1)==63)return {-1,0,true};
        if(reboundSpringMask(q,0)==63)return {int(ReboundField::CopySprings),1,false};
        for(int i=0;i<6;i++)
            if(!(reboundSpringMask(q,1)&(1<<i)))return {int(ReboundField::B1)+i,1,false};
    }
    if(relay&&q.kind==Chamber::Counterweight&&q.interlock){
        if(q.liftRelay.mode!=1)return {int(LiftField::RelayMode),q.liftRelay.mode<1?1:-1,false};
        if(liftPlatenCount(q)==2280&&liftRelayCount(q)==3570)return {-1,0,true};
    }
    return {};
}
}
