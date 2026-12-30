#pragma once
#include "sim.h"

namespace tensile {
enum class Chamber { Sling, Bridge, Transfer };
enum class Result { Ready, Drawing, Released, Seated, Torn, Missed };
inline constexpr uint32_t requiredSettledTicks=20;
struct Frame {
    Vec3 cargo{};
    uint32_t inside=0, originalFound=0, broken=0, seamBroken=0, settleTicks=0;
    bool restQualified=false;
    float speed=0;
    Result result=Result::Ready;
};
class SlingPress {
    Chamber chamber_;
    Scene scene_;
    Sim sim_;
    Frame frame_;
    std::vector<ParticleSample> particles_;
    float draw_=0, desired_=0, open_=0;
    float lift_=0, desiredLift_=0;
    int held_=0, flight_=0;
public:
    explicit SlingPress(Chamber chamber=Chamber::Sling);
    void reset();
    void drawBy(float delta);
    void setDraw(float value);
    void release();
    bool reopen();
    void setLift(float value);
    float lift() const {return lift_;}
    float liftTarget() const {return desiredLift_;}
    Vec3 liftPose(float value) const;
    void advance();
    Chamber chamber() const { return chamber_; }
    Vec3 drawPose(float value) const;
    uint32_t seamLinks() const;
    const Frame& frame() const { return frame_; }
    float draw() const { return draw_; }
    float target() const { return desired_; }
    std::vector<uint32_t> brokenMask();
    const auto& particles() const { return particles_; }
    const Scene& scene() const { return scene_; }
    SimStats stats() { return sim_.stats(); }
};
}
