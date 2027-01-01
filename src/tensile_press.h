#pragma once
#include "sim.h"
#include <filesystem>
#include <string>
#include <array>

namespace tensile {
enum class Chamber { Sling, Bridge, Transfer, Rebound, Cascade, Counterweight, Crane };
enum class Result { Ready, Drawing, Released, Seated, Torn, Missed };
inline constexpr uint32_t requiredSettledTicks=20;
// A native-observation sensor feeding a bounded kinematic shelf, not a force sensor.
struct LiftSensorRecipe {
    float payloadMinY=2.f, payloadCenterY=2.40f, ballastMaxY=1.15f, maxSpeed=.18f;
    uint32_t dwellTicks=1;
    float shelfDistance=1.12f;
    uint32_t shelfTicks=45;
};
// Authored geometry, constraints, stock and receiver contracts. Positions are metres;
// spacing and sphere radius currently use the native legacy lattice.
struct LiftConstructionRecipe {
    std::array<int,3> platenShape{15,8,19};
    float floorY=.50f;
    int guardRows=14, guardMask=3; // 1: left, 2: right, 3: both; 0: open tray
    bool retainer=false; // optional upper pinned guide; the moving shelf clears below it
    int floorLayers=1; // support stock below the authored top floor plane
};
// Optional second physical drop module; mode 0 absent, 1 rest-linked, 2 isolated, 3 arrival-linked, 4 unscored forward playground, 5 unscored reverse playground.
inline constexpr float liftRelayOffset=3.1f; // legacy B placement
struct LiftRelayRecipe {
    int mode=0, width=17, height=10;
    uint32_t dwellTicks=25;
    // Independent B construction, with defaults matching every existing relay.
    int depth=21, guardMask=3, floorLayers=3;
    float floorY=.50f;
    int stockProfile=0; // 0 legacy rigid, 1 compliant heavy, 2 brittle
    bool chute=false; // optional floor-to-shelf guides; never moves original stock
    float offsetX=liftRelayOffset, shelfY=2.10f; // independent B placement, in metres
};
// The split Rebound fixture has two independently placeable banks and six
// actual spring columns per bank (bits 0..5 map to local columns 0,1,2,18,19,20).
// A disconnected column keeps its anchor stock; it has no restoring link.
struct ReboundLayoutRecipe {
    std::array<float,2> centers{-1.15f,1.15f};
    std::array<int,2> springMasks{63,63};
    // Eight optional inner-edge row pairs of actual crossed ram-to-ram links.
    int couplerRows=0;
    float springStiffness=400000.f; // optional authored material setting, no solver override
};
struct RigRecipe {
    std::string name="Sling Press";
    Chamber kind=Chamber::Sling;
    Vec3 boxMin{-1.05f,0,-.55f},boxMax{1.45f,1.7f,.55f};
    int substeps=16,clothX=30,clothZ=13;
    Vec3 drawStart{.478f,.82f,0},liftStart{-.798f,1.f,0};
    Vec3 drawTravel{.15f,-.59f,0},liftTravel{.13f,.43f,0};
    float sag=.24f,crown=.105f,slingStroke=.92f,overdrawStart=1.16f,overdrawExtra=1.40f;
    int seamColumn=15,frameRows=16;
    Vec3 cargoOrigin{-.292f,.67f,0}; // z is centre of stock
    std::array<int,3> cargoShape{3,3,3};
    float weaveStiffness=6e5f,weaveBreak=.47f,seamBreak=.16f,cargoDensity=.85f;
    int allowedBreaks=12;
    float catcherX=.47f,catcherY=.115f,catcherZ=0;
    int catcherColumns=17,catcherHalfRows=7,catcherWallRows=7;
    bool catcherLeftWall=false;
    Vec3 goalMin{.49f,.10f,-.27f},goalMax{1.16f,.31f,.27f};
    Vec3 ribOrigin{.52f,.34f,0},ribGripStart{.52f,.61f,0};
    float ribTravel=.73f;
    // Built-in Cascade Loadworks comparison: weak, reinforced, no safety net, two-stage relay, relay control.
    int cascadeMode=0;
    int reboundMode=0; // 0 legacy, 1 dual coupled draw, 2 disconnected far spring bank, 3 separate preload
    ReboundLayoutRecipe reboundLayout{};
    bool lightCounterweight=false, interlock=false;
    LiftSensorRecipe liftSensor{};
    LiftConstructionRecipe liftConstruction{};
    LiftRelayRecipe liftRelay{};
    // Optional secondary deformable catcher, actually pinned/linked by solver.
    bool catchNet=false;
    Vec3 netOrigin{.51f,.42f,0};
    int netX=14,netZ=13;
    float netSag=.10f,netStiffness=8e5f,netBreak=.92f;
};
RigRecipe builtInRecipe(Chamber kind);
RigRecipe workshopRecipe();
RigRecipe cascadeRecipe(int mode=0);
RigRecipe reboundRecipe(int mode=0);
RigRecipe counterweightRecipe(bool light=false,bool interlock=false);
RigRecipe loadRecipe(const std::filesystem::path& file);
std::string encodeLiftworksRecipe(const RigRecipe& recipe);
std::string encodeReboundRecipe(const RigRecipe& recipe);
float reboundBayCenter(const RigRecipe&,unsigned bay);
unsigned reboundSpringMask(const RigRecipe&,unsigned bay);
bool reboundCouplerLink(const Scene&,const Link&);
bool reboundStockInReceiver(const RigRecipe&,unsigned bay,Vec3);
Scene buildRigScene(const RigRecipe& recipe);
struct Frame {
    Vec3 cargo{};
    uint32_t inside=0, originalFound=0, broken=0, seamBroken=0, settleTicks=0;
    bool restQualified=false;
    float speed=0;
    // Rebound chamber telemetry from actual native snapshot/links, never a scripted event.
    uint32_t latchBroken=0, targetBroken=0;
    uint32_t primarySeamBroken=0,secondarySeamBroken=0;
    float ramX=0, springExtension=0, peakRamSpeed=0, peakCargoSpeed=0;
    std::array<float,2> ramCenterX{};
    uint32_t couplerIntact=0;
    float couplerMaxAbsStrain=0;
    // Cascade: census from actual original stock samples, grouped by identity.
    std::array<uint32_t,2> upper{}, lower{}, heldAbove{}, floorContact{}, floorEver{}, outside{}, stockFound{};
    std::array<float,2> stockMinY{},stockSpeed{},stockCenterY{};
    float upperNetMinY=0, lowerNetMinY=0;
    bool interlockTripped=false;
    uint32_t interlockSensorTicks=0;
    float interlockTravel=0, interlockCenterY=0, interlockSpeed=0;
    uint32_t interlockFound=0, interlockLow=0;
    bool relayTripped=false;
    bool interlockManual=false,relayManual=false;
    uint32_t relaySensorTicks=0,relayFound=0,relayLow=0;
    float relayTravel=0,relayCenterY=0,relaySpeed=0;
    Result result=Result::Ready;
};
// These are used by the production native frame path and the CPU contract.
uint32_t liftPlatenCount(const RigRecipe&);
bool liftPlatenInReceiver(const RigRecipe&,Vec3);
bool liftPlatenSettled(const RigRecipe&,const Frame&);
uint32_t liftRelayCount(const RigRecipe&);
bool liftRelayInReceiver(const RigRecipe&,Vec3);
bool liftRelaySettled(const RigRecipe&,const Frame&);
bool liftFreeform(const RigRecipe&);
bool liftPlatenArrived(const RigRecipe&,const Frame&);
bool liftRelayArrived(const RigRecipe&,const Frame&);
void updateLiftReverseLatch(const RigRecipe&,Frame&);
bool commandLiftDrop(const RigRecipe&,Frame&,unsigned module);
void updateLiftRelayLatch(const RigRecipe&,Frame&);
float advanceLiftRelayTravel(const RigRecipe&,const Frame&);
bool liftSensorQualified(const RigRecipe&,const Frame&,float draw,uint32_t cargoCount);
void updateLiftSensorLatch(const LiftSensorRecipe&,Frame&,bool qualified);
float advanceShelfTravel(const LiftSensorRecipe&,const Frame&);
class SlingPress {
    RigRecipe recipe_;
    Chamber chamber_;
    uint32_t cargoCount_;
    Scene scene_;
    Sim sim_;
    Frame frame_;
    std::vector<ParticleSample> particles_;
    std::vector<uint8_t> cascadeFloorSeen_;
    float draw_=0, desired_=0, open_=0;
    float lift_=0, desiredLift_=0;
    int held_=0, flight_=0;
    bool craneBlocked_=false, craneRecovery_=false, craneGrabbed_=false;
    Vec3 grabbedOffset_{},craneGrabCenter_{};
    std::vector<uint32_t> craneGrabIds_;
    uint32_t craneGrabCount_=0;
    void advanceRebound();
    void advanceCascade();
    void advanceCounterweight();
    void sampleCounterweight();
    void advanceCrane();
    void sampleCrane();
public:
    explicit SlingPress(Chamber chamber=Chamber::Sling);
    explicit SlingPress(const RigRecipe& recipe);
    void reset();
    void drawBy(float delta);
    void setDraw(float value);
    bool manualLiftDrop(unsigned module){return commandLiftDrop(recipe_,frame_,module);}
    void release();
    bool reopen();
    void setLift(float value);
    float lift() const {return lift_;}
    float liftTarget() const {return desiredLift_;}
    Vec3 liftPose(float value) const;
    void advance();
    Chamber chamber() const { return chamber_; }
    Vec3 drawPose(float value) const;
    Vec3 cranePose(float horizontal,float rise) const;
    bool craneBlocked() const {return craneBlocked_;}
    bool craneRecovery() const {return craneRecovery_;}
    bool craneGrabbed() const {return craneGrabbed_;}
    uint32_t craneGrabCount() const {return craneGrabCount_;}
    Vec3 recoveryJaw() const;
    Vec3 craneGrabCenter() const {return craneGrabCenter_;}
    bool craneGrab();
    uint32_t seamLinks() const;
    const Frame& frame() const { return frame_; }
    float draw() const { return draw_; }
    float target() const { return desired_; }
    std::vector<uint32_t> brokenMask();
    const auto& particles() const { return particles_; }
    const Scene& scene() const { return scene_; }
    const RigRecipe& recipe() const {return recipe_;}
    uint32_t cargoCount() const {return cargoCount_;}
    SimStats stats() { return sim_.stats(); }
};
}
