#pragma once
#include "tensile_workshop.h"
namespace tensile {
// Second repair brief uses the already-qualified scored linked/isolated pair.
// Initial geometry and stock remain identical; only A-to-B wiring is open.
inline RigRecipe relayRepairRecipe(){
    auto q=liftWorkshopStarter();
    q.name="Relay Repair - Restart the Line";
    q.liftRelay.mode=2;
    return q;
}
enum class RelayRepairStage { Wire, Lower, Assess, LiftWait, ATravel, ADwell, BTravel, FinalDwell, Retry, Complete };
inline RelayRepairStage relayRepairStatus(const RigRecipe& q,const Frame& f,float draw){
    using S=RelayRepairStage;
    const bool linked=q.kind==Chamber::Counterweight&&q.interlock&&q.liftRelay.mode==1;
    const bool exactStock=liftPlatenCount(q)==2280&&liftRelayCount(q)==3570;
    if(f.result==Result::Missed||f.result==Result::Torn)return S::Retry;
    if(f.result==Result::Seated){
        // The existing native score is authoritative; the campaign additionally
        // requires the original stock and the automatic rest-linked mechanism.
        return linked&&exactStock&&!f.interlockManual&&!f.relayManual&&f.broken==0&&
            liftPlatenSettled(q,f)&&liftRelaySettled(q,f)&&f.restQualified&&
            f.interlockSensorTicks>=q.liftSensor.dwellTicks&&f.relaySensorTicks>=q.liftRelay.dwellTicks&&
            f.settleTicks>=requiredSettledTicks ? S::Complete:S::Retry;
    }
    if(!linked||!exactStock)return S::Wire;
    if(f.result!=Result::Released){
        const auto cargo=uint32_t(q.cargoShape[0]*q.cargoShape[1]*q.cargoShape[2]);
        return liftSensorQualified(q,f,draw,cargo)?S::Assess:S::Lower;
    }
    if(!f.interlockTripped)return S::LiftWait;
    if(!liftPlatenSettled(q,f)&&!f.relayTripped)return S::ATravel;
    if(!f.relayTripped)return S::ADwell;
    if(!liftRelaySettled(q,f))return S::BTravel;
    return S::FinalDwell;
}
}
