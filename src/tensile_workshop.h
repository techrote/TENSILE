#pragma once
#include "tensile_press.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace tensile {
// Construction is a separate initial recipe and CPU-native scene, never a live
// GPU state mutation. The same validated recipe is used for preview and launch.
enum class LiftField { Ballast, MinHeight, CentreHeight, MaxBallastHeight,
    MaxSpeed, Dwell, ShelfTravel, ShelfTicks, Width, Height, Depth,
    Floor, GuardRows, GuardMask, Retainer, FloorLayers, RelayMode, RelayWidth, RelayHeight, RelayDwell, RelayDepth, RelayFloor, RelayGuardMask, RelayFloorLayers, RelayChute, RelayStock, RelayOffset, RelayShelfY, Count };

inline RigRecipe liftWorkshopStarter(){
    auto q=counterweightRecipe(false,true);
    q.name="Liftworks Workshop";
    q.liftSensor.dwellTicks=45;
    q.liftSensor.shelfTicks=75;
    q.liftConstruction.retainer=true;
    q.liftConstruction.floorLayers=3;
    return q;
}

enum class LiftSection { Front, Plan };
inline float sectionPlane(const Scene& scene,LiftSection axis,float plane){
    const auto low=axis==LiftSection::Front?scene.boxMin.z:scene.boxMin.y;
    const auto high=axis==LiftSection::Front?scene.boxMax.z:scene.boxMax.y;
    return std::clamp(plane,low,high);
}
inline float sectionRadius(const Vec4& p,LiftSection axis,float plane){
    const float d=(axis==LiftSection::Front?p.z:p.y)-plane;
    return d*d<p.w*p.w?std::sqrt(p.w*p.w-d*d):0.f;
}
struct SectionCount { size_t grains=0,pinned=0; };
inline SectionCount sectionCount(const Scene& scene,LiftSection axis,float plane){
    SectionCount count;
    for(size_t i=0;i<scene.pos.size();++i)if(sectionRadius(scene.pos[i],axis,plane)>0){
        ++count.grains;if(scene.phase[i]&kFlagPinned)++count.pinned;
    }
    return count;
}
class LiftWorkshop {
    RigRecipe q_;
    Scene preview_;
    size_t active_=0;
    std::vector<RigRecipe> undo_,redo_;
    static constexpr size_t historyLimit_=32;
    static void push(std::vector<RigRecipe>& stack,RigRecipe q){
        if(stack.size()==historyLimit_)stack.erase(stack.begin());
        stack.push_back(std::move(q));
    }
    void write(const RigRecipe& q){
        if(!q.interlock||q.kind!=Chamber::Counterweight)
            throw std::runtime_error("Workshop only opens Liftworks construction recipes");
        // Encoder and native builder validate before replacing any previous draft.
        (void)encodeLiftworksRecipe(q);
        auto next=buildRigScene(q);
        size_t active=std::count_if(next.phase.begin(),next.phase.end(),
            [](uint32_t phase){return (phase&kFlagPinned)==0;});
        q_=q;q_.boxMax.x=next.boxMax.x;preview_=std::move(next);active_=active;
    }
public:
    explicit LiftWorkshop(const RigRecipe& q){undo_.reserve(historyLimit_);redo_.reserve(historyLimit_);write(q);}
    const RigRecipe& recipe() const {return q_;}
    const Scene& preview() const {return preview_;}
    size_t active() const {return active_;}
    size_t undoCount() const {return undo_.size();}
    size_t redoCount() const {return redo_.size();}
    bool replace(const RigRecipe& q){
        if(!q.interlock||q.kind!=Chamber::Counterweight)
            throw std::runtime_error("Workshop only opens Liftworks construction recipes");
        if(encodeLiftworksRecipe(q)==encoded())return false;
        auto previous=q_;
        write(q);
        push(undo_,std::move(previous));redo_.clear();
        return true;
    }
    bool undo(){
        if(undo_.empty())return false;
        auto previous=q_;
        write(undo_.back());undo_.pop_back();push(redo_,std::move(previous));
        return true;
    }
    bool redo(){
        if(redo_.empty())return false;
        auto previous=q_;
        write(redo_.back());redo_.pop_back();push(undo_,std::move(previous));
        return true;
    }
    std::string encoded() const {return encodeLiftworksRecipe(q_);}
    bool adjust(LiftField field,int direction){
        if(direction!=1&&direction!=-1) return false;
        auto next=q_;
        auto& a=next.liftSensor;
        auto& c=next.liftConstruction;
        auto integer=[&](auto& v,int low,int high,int step=1){
            v=std::clamp(int(v)+direction*step,low,high);
        };
        auto decimal=[&](float& v,int low,int high,int step){
            if(low>high) return;
            int old=int(std::round(v*100.f));
            int n=std::clamp(old+direction*step,low,high);
            // Preserve an imported value exactly if blocked at a bound.
            if(n!=old && (direction>0?float(n)/100.f>v:float(n)/100.f<v)) v=float(n)/100.f;
        };
        switch(field){
        case LiftField::Ballast: next.lightCounterweight=direction<0;break;
        case LiftField::MinHeight:
            decimal(a.payloadMinY,6,std::min(349,int(std::floor(a.payloadCenterY*100.f+.0001f))),5);break;
        case LiftField::CentreHeight:
            decimal(a.payloadCenterY,std::max(6,int(std::ceil(a.payloadMinY*100.f-.0001f))),349,5);break;
        case LiftField::MaxBallastHeight:decimal(a.ballastMaxY,6,349,5);break;
        case LiftField::MaxSpeed:decimal(a.maxSpeed,1,100,1);break;
        case LiftField::Dwell:integer(a.dwellTicks,1,120,5);break;
        case LiftField::ShelfTravel:decimal(a.shelfDistance,1,145,5);break;
        case LiftField::ShelfTicks:integer(a.shelfTicks,30,240,5);break;
        case LiftField::Width:integer(c.platenShape[0],5,17);break;
        case LiftField::Height:integer(c.platenShape[1],2,12);break;
        case LiftField::Depth:integer(c.platenShape[2],5,21);break;
        case LiftField::Floor:decimal(c.floorY,20,115,5);break;
        case LiftField::GuardRows:integer(c.guardRows,1,18);break;
        case LiftField::GuardMask:integer(c.guardMask,0,3);break;
        case LiftField::Retainer:c.retainer=direction>0;break;
        case LiftField::FloorLayers:integer(c.floorLayers,1,4);break;
        case LiftField::RelayMode:integer(next.liftRelay.mode,0,5);break;
        case LiftField::RelayWidth:integer(next.liftRelay.width,5,17);break;
        case LiftField::RelayHeight:integer(next.liftRelay.height,2,12);break;
        case LiftField::RelayDwell:integer(next.liftRelay.dwellTicks,1,120,5);break;
        case LiftField::RelayDepth:integer(next.liftRelay.depth,5,21);break;
        case LiftField::RelayFloor:decimal(next.liftRelay.floorY,20,std::min(115,int(std::floor((next.liftRelay.shelfY-.95f)*100.f+.001f))),5);break;
        case LiftField::RelayGuardMask:integer(next.liftRelay.guardMask,0,3);break;
        case LiftField::RelayFloorLayers:integer(next.liftRelay.floorLayers,1,4);break;
        case LiftField::RelayStock:integer(next.liftRelay.stockProfile,0,2);break;
        case LiftField::RelayChute:next.liftRelay.chute=direction>0;break;
        case LiftField::RelayOffset:decimal(next.liftRelay.offsetX,250,600,20);break;
        case LiftField::RelayShelfY:decimal(next.liftRelay.shelfY,std::max(190,int(std::ceil((next.liftRelay.floorY+.95f)*100.f-.001f))),265,10);break;
        default:return false;
        }
        return replace(next);
    }
};
}
