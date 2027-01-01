#pragma once
#include "tensile_workshop.h"
#include <bit>

namespace tensile {
// A playable repair of the previously qualified spaced twin-bank fixture.
// Only the B restoring links are missing; the original finite stock stays.
inline RigRecipe firstRepairRecipe(){
    auto q=reboundWorkshopStarter();
    q.name="First Repair - Twin Catchers";
    q.reboundLayout.centers={-1.5f,1.65f};
    q.reboundLayout.springMasks={63,0};
    return q;
}
enum class FirstRepairStage { Repair, Preload, Release, Settling, Retry, Complete };
struct FirstRepairStatus { FirstRepairStage stage; unsigned restored; };
inline FirstRepairStatus firstRepairStatus(const RigRecipe& q,const Frame& f,
                                           float a,float b){
    const unsigned restored=std::popcount(reboundSpringMask(q,1));
    if(f.result==Result::Missed||f.result==Result::Torn)
        return {FirstRepairStage::Retry,restored};
    if(f.result==Result::Seated){
        // Never award this extra repair brief from a partial/synthetic count,
        // a different stock configuration, or merely the construction preview.
        const bool complete=restored==6&&f.originalFound==550&&f.inside==550&&
            f.stockFound[0]==275&&f.stockFound[1]==275&&f.lower[0]==275&&f.lower[1]==275&&
            f.restQualified&&f.settleTicks>=requiredSettledTicks;
        return {complete?FirstRepairStage::Complete:FirstRepairStage::Retry,restored};
    }
    if(f.result==Result::Released)return {FirstRepairStage::Settling,restored};
    if(restored!=6)return {FirstRepairStage::Repair,restored};
    // Guidance only: this does not constrain player input or native scoring.
    return {a>=.64f&&b>=.84f?FirstRepairStage::Release:FirstRepairStage::Preload,restored};
}
}
