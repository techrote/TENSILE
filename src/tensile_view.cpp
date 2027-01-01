#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <bit>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include "tensile_press.h"
#include "tensile_workshop.h"
#include "tensile_first_repair.h"
#include "tensile_relay_repair.h"
#include "tensile_repair_guidance.h"
#include "fatal.h"

namespace {
using tensile::Result;
using tensile::Chamber;
constexpr COLORREF bg=RGB(16,21,26), muted=RGB(164,180,184), pale=RGB(227,231,229), teal=RGB(80,202,194), amber=RGB(244,188,80);
enum class UiAction { Primary, Pause, View, Cutaway, Strain, Retry };
struct Layout {
    int hudTop;
    std::array<RECT,8> tabs;
    std::array<RECT,6> buttons;
};
Layout layout(int w,int h) {
    Layout l{};l.hudTop=std::max(200,h-184);
    const int tabWidth=std::min(154,(w-36-7*8)/8);
    for(int i=0;i<8;i++) l.tabs[i]={18+i*(tabWidth+8),35,18+i*(tabWidth+8)+tabWidth,64};
    const int top=h-42,bottom=h-10,gap=6,primary=std::max(135,w/5);
    l.buttons[0]={18,top,18+primary,bottom};
    const int start=18+primary+gap,rest=w-18-start-4*gap;
    for(int i=0;i<5;i++) l.buttons[i+1]={start+i*gap+i*rest/5,top,start+i*gap+(i+1)*rest/5,bottom};
    return l;
}
bool contains(RECT r,int x,int y) {return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
using tensile::LiftField;
using tensile::ReboundField;
struct WorkshopLayout {
    RECT preview,undo,redo,open,save,restore,cancel,apply;
    std::array<RECT,int(LiftField::Count)> rows,minus,plus;
};
RECT workshopButton(int w){return {w-164,5,w-18,32};}
WorkshopLayout workshopLayout(int w,int h,int count=int(LiftField::Count)){
    WorkshopLayout l{};
    const int gap=8, margin=18, rows=(count+3)/4, controlsY=std::max(135,h-303-(rows-5)*44);
    l.preview={margin,46,w-margin,controlsY-7};
    const int width=(w-2*margin-3*gap)/4,rowH=(h-72-controlsY-(rows-1)*gap)/rows;
    for(int i=0;i<count;i++){
        int x=margin+(i%4)*(width+gap),y=controlsY+(i/4)*(rowH+gap);
        l.rows[i]={x,y,x+width,y+rowH};
        l.minus[i]={x+2,y+rowH-20,x+29,y+rowH-2};
        l.plus[i]={x+width-29,y+rowH-20,x+width-2,y+rowH-2};
    }
    const int footer=h-38,bw=(w-2*margin-6*gap)/7;
    auto b=[&](int i){return RECT{margin+i*(bw+gap),footer,margin+i*(bw+gap)+bw,h-8};};
    l.undo=b(0);l.redo=b(1);l.open=b(2);l.save=b(3);l.restore=b(4);l.cancel=b(5);l.apply=b(6);
    return l;
}
using tensile::LiftSection;
struct InspectorLayout { RECT back,front,plan,zminus,zplus,yminus,yplus; };
InspectorLayout inspectorLayout(int w,int h){
    const int half=(h-60)/2;
    return {{w-146,5,w-18,32},{18,42,w-18,42+half},{18,48+half,w-18,h-12},
        {w-100,47,w-69,72},{w-61,47,w-30,72},
        {w-100,53+half,w-69,78+half},{w-61,53+half,w-30,78+half}};
}
RECT inspectorButton(int w){return {w-146,5,w-18,24};}
struct View {
    std::unique_ptr<tensile::SlingPress> game;
    tensile::RigRecipe authored=tensile::workshopRecipe();
    std::optional<tensile::LiftWorkshop> workshop;
    std::optional<tensile::RigRecipe> workshopStart;
    bool workshopWasPaused=false,inspecting=false,firstRepair=false,relayRepair=false;
    float frontZ=0,planY=0;
    void openInspector(){
        const auto& s=workshop->preview();
        frontZ=tensile::sectionPlane(s,LiftSection::Front,workshop->isRebound()?workshop->recipe().reboundLayout.centers[0]:0.f);
        planY=tensile::sectionPlane(s,LiftSection::Plan,workshop->isRebound()?.20f:workshop->recipe().liftConstruction.floorY);
        inspecting=true;
    }
    void moveSection(LiftSection axis,int d){
        auto& v=axis==LiftSection::Front?frontZ:planY;
        v=tensile::sectionPlane(workshop->preview(),axis,v+.01f*d);
    }
    std::wstring workshopStatus;
    int selectedTab=0,cascadeMode=0,reboundMode=0;
    bool lightCounterweight=false;
    bool interlock=false;
    bool dragging=false, paused=false, up=false, down=false, liftUp=false, liftDown=false, lowerUp=false, lowerDown=false, fine=false, showStrain=true, cutaway=true;
    int originX=0, originY=0, camera=2;
    float originTarget=0,originRise=0, dragScale=1, scale=1, zoom=1;
    POINT handle{}, liftHandle{}, pointer{-10000,-10000};
    bool liftSelected=false, handleVisible=false, liftVisible=false;
    int gripRadius() const { return std::max(20,int(scale*.06f)); }
    double carry=0;
    std::chrono::steady_clock::time_point last=std::chrono::steady_clock::now();
    bool transfer() const {return game->chamber()==Chamber::Transfer;}
    bool cascade() const {return game->chamber()==Chamber::Cascade;}
    bool counterweight() const {return game->chamber()==Chamber::Counterweight;}
    bool crane() const {return game->chamber()==Chamber::Crane;}
    bool splitRebound() const {return game->chamber()==Chamber::Rebound&&game->recipe().reboundMode==3;}
    bool twoGrip() const {return transfer()||cascade()||splitRebound();}
    float target() const {return twoGrip()&&liftSelected?game->liftTarget():game->target();}
    void setTarget(float value) {if(twoGrip()&&liftSelected)game->setLift(value);else game->setDraw(value); }
    bool bridge() const {return game->chamber()==Chamber::Bridge;}
    bool rebound() const {return game->chamber()==Chamber::Rebound;}
    void openWorkshop(){
        if(workshop) return;
        auto q=rebound()?(splitRebound()?game->recipe():tensile::reboundWorkshopStarter()):
            game->recipe().interlock?game->recipe():
            authored.interlock?authored:tensile::liftWorkshopStarter();
        workshop.emplace(q);workshopStart=q;workshopWasPaused=paused;
        stopInput();carry=0;workshopStatus=relayRepair?L"Restore Relay wiring: click minus from Isolated to Linked. Keep both original platens. Apply.":firstRepair?L"Repair B: turn its six spring columns On, or use A>B in Copy spring layout. Apply.":L"Draft only. Apply builds a fresh native rig; Cancel retains the current attempt.";
    }
    void cancelWorkshop(){
        if(!workshop)return;
        workshop.reset();workshopStart.reset();paused=workshopWasPaused;carry=0;stopInput();
    }
    void applyWorkshop(){
        if(!workshop)return;
        auto q=workshop->recipe();
        workshop.reset();workshopStart.reset();authored=std::move(q);
        selectTab(3);
    }
    void workshopError(const std::exception& e){
        std::string msg=e.what();workshopStatus=std::wstring(msg.begin(),msg.end());
    }
    bool loadWorkshopFrom(const std::filesystem::path& path){
        if(!workshop)return false;
        try{workshop->replace(tensile::loadRecipe(path));workshopStatus=L"Opened saved initial construction; live attempt untouched.";return true;}
        catch(const std::exception& e){workshopError(e);return false;}
    }
    bool saveWorkshopTo(const std::filesystem::path& path){
        if(!workshop)return false;
        try{
            const auto raw=workshop->encoded();
            // Saving is explicitly an independent copy. Windows CREATE_NEW also
            // guards against a concurrent creator after the file dialog returns.
            HANDLE file=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(file==INVALID_HANDLE_VALUE){workshopStatus=L"Could not create a new recipe copy; existing files were not overwritten.";return false;}
            DWORD written=0;
            bool ok=WriteFile(file,raw.data(),DWORD(raw.size()),&written,nullptr)&&written==raw.size()&&FlushFileBuffers(file);
            if(!CloseHandle(file))ok=false;
            if(!ok){workshopStatus=L"Recipe write failed; inspect the incomplete new copy before reuse.";return false;}
            workshopStatus=L"Saved initial construction copy. Live state and source template untouched.";return true;
        }catch(const std::exception& e){workshopError(e);return false;}
    }
    void workshopFile(HWND hwnd,bool save){
        if(!hwnd)return;
        wchar_t path[2048]{};
        OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=hwnd;
        ofn.lpstrFilter=L"TENSILE recipe (*.tensile)\0*.tensile\0All files\0*.*\0\0";
        ofn.lpstrFile=path;ofn.nMaxFile=2048;ofn.lpstrDefExt=L"tensile";
        ofn.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
        if(save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn)){
            if(save)saveWorkshopTo(path);else loadWorkshopFrom(path);
        }
    }
    void stepWorkshopHistory(bool redo){
        try{
            const bool changed=redo?workshop->redo():workshop->undo();
            workshopStatus=changed?L"Restored staged construction; live attempt untouched.":L"No further history in that direction.";
        }catch(const std::exception& e){workshopError(e);}
    }
    bool clickWorkshop(int x,int y,int w,int h,HWND hwnd){
        if(inspecting){
            const auto q=inspectorLayout(w,h);
            if(contains(q.back,x,y))inspecting=false;
            else if(contains(q.zminus,x,y))moveSection(LiftSection::Front,-1);
            else if(contains(q.zplus,x,y))moveSection(LiftSection::Front,1);
            else if(contains(q.yminus,x,y))moveSection(LiftSection::Plan,-1);
            else if(contains(q.yplus,x,y))moveSection(LiftSection::Plan,1);
            return true;
        }
        if(contains(inspectorButton(w),x,y)){openInspector();return true;}
        const bool reb=workshop->isRebound();
        const int count=reb?int(ReboundField::Count):int(LiftField::Count);
        const auto l=workshopLayout(w,h,count);
        for(int i=0;i<count;++i){
            const int delta=contains(l.minus[i],x,y)?-1:contains(l.plus[i],x,y)?1:0;
            if(delta){
                try{
                    const bool changed=reb?workshop->adjust(ReboundField(i),delta):workshop->adjust(LiftField(i),delta);
                    workshopStatus=!changed?L"Already at the valid authored limit.":
                        tensile::repairWorkshopCue(workshop->recipe(),firstRepair,relayRepair).apply?
                        L"Repair staged. Apply builds a fresh rig; Cancel retains the live attempt.":
                        L"Staged construction; inspect actual native start geometry before Apply.";
                }
                catch(const std::exception& e){workshopError(e);}
                return true;
            }
        }
        if(contains(l.cancel,x,y))cancelWorkshop();
        else if(contains(l.apply,x,y))applyWorkshop();
        else if(contains(l.undo,x,y))stepWorkshopHistory(false);
        else if(contains(l.redo,x,y))stepWorkshopHistory(true);
        else if(contains(l.open,x,y))workshopFile(hwnd,false);
        else if(contains(l.save,x,y))workshopFile(hwnd,true);
        else if(contains(l.restore,x,y)){
            try{workshop->replace(*workshopStart);workshopStatus=L"Draft restored to its starting recipe."; }catch(const std::exception& e){workshopError(e);}
        }
        return true; // Never pass a workshop click into the live scene.
    }
    void startFirstRepair(){
        firstRepair=true;relayRepair=false;authored=tensile::firstRepairRecipe();selectTab(3);
    }
    void startRelayRepair(){
        relayRepair=true;firstRepair=false;authored=tensile::relayRepairRecipe();selectTab(3);
    }
    bool firstRepairComplete() const{
        return firstRepair&&splitRebound()&&tensile::firstRepairStatus(game->recipe(),game->frame(),game->draw(),game->lift()).stage==tensile::FirstRepairStage::Complete;
    }
    void selectTab(int tab) {
        if(tab!=3){firstRepair=false;relayRepair=false;}
        stopInput();game.reset();
        game=tab==7?std::make_unique<tensile::SlingPress>(Chamber::Crane):tab==6?std::make_unique<tensile::SlingPress>(tensile::counterweightRecipe(lightCounterweight,interlock)):tab==3?std::make_unique<tensile::SlingPress>(authored):tab==5?std::make_unique<tensile::SlingPress>(tensile::cascadeRecipe(cascadeMode)):tab==4?std::make_unique<tensile::SlingPress>(tensile::reboundRecipe(reboundMode)):std::make_unique<tensile::SlingPress>(Chamber(tab));
        selectedTab=tab;paused=false;carry=0;camera=rebound()&&game->recipe().reboundMode?0:tab>=6||counterweight()?1:2;liftSelected=false;zoom=1;handleVisible=liftVisible=false;
    }
    bool canDraw() const {return game->frame().result==Result::Ready||game->frame().result==Result::Drawing||(tensile::liftFreeform(game->recipe())&&game->frame().result==Result::Released);}
    void stopInput() { dragging=false; up=down=liftUp=liftDown=lowerUp=lowerDown=fine=false; }
    void focusLost() {stopInput();paused=true;carry=0;}
    int hitGrip(int x,int y) const {
        if(workshop||paused||!canDraw()) return -1;
        auto dist=[&](POINT p){return std::hypot(float(x-p.x),float(y-p.y));};
        const float a=handleVisible?dist(handle):1e9f,b=twoGrip()&&liftVisible?dist(liftHandle):1e9f;
        const float limit=float(gripRadius()+3);
        if(std::min(a,b)>limit) return -1;
        // If both projected rings overlap, Tab explicitly picks the desired grip.
        if(a<=limit&&b<=limit&&std::abs(a-b)<6.f) return liftSelected?1:0;
        return b<a?1:0;
    }
    std::optional<tensile::RepairPrimaryCue> repairPrimaryCue() const {
        if(firstRepair&&splitRebound())
            return tensile::repairPrimary(tensile::firstRepairStatus(game->recipe(),game->frame(),game->draw(),game->lift()).stage);
        if(relayRepair&&counterweight())
            return tensile::repairPrimary(tensile::relayRepairStatus(game->recipe(),game->frame(),game->draw()));
        return std::nullopt;
    }
    bool primaryEnabled() const {
        if(paused)return true;
        if(auto cue=repairPrimaryCue())return cue->key!=0;
        return firstRepairComplete()||canDraw()||(crane()&&game->frame().result==Result::Missed)||(transfer()&&game->frame().result==Result::Missed&&game->frame().broken==0);
    }
    const wchar_t* primaryLabel() const {
        if(paused) return L"RESUME (P)";
        if(auto cue=repairPrimaryCue())return cue->label;
        if(firstRepairComplete())return L"NEXT REPAIR (N)";
        if(canDraw()&&tensile::liftFreeform(game->recipe()))return game->frame().result==Result::Released?L"LINK ARMED":L"ARM LINK (SPACE)";
        if(canDraw()) return crane()?(game->craneRecovery()?(game->craneGrabbed()?L"RELEASE (SPACE)":L"CATCH (G)"):L"UNLATCH (SPACE)"):counterweight()?L"ASSESS (SPACE)":cascade()?L"ASSESS (SPACE)":rebound()?L"RELEASE (SPACE)":bridge()||transfer()?L"LOCK (SPACE)":L"OPEN RIB (SPACE)";
        if(crane()&&game->frame().result==Result::Missed) return L"RECOVER (U)";
        if(transfer()&&game->frame().result==Result::Missed&&game->frame().broken==0) return L"REOPEN (U)";
        if(game->frame().result==Result::Released) return rebound()?L"REBOUND...":L"SETTLING...";
        if(game->frame().result==Result::Seated&&relayRepair&&counterweight())return tensile::relayRepairStatus(game->recipe(),game->frame(),game->draw())==tensile::RelayRepairStage::Complete?L"LINE RESTORED":L"ATTEMPT ENDED";
        if(game->frame().result==Result::Seated) return firstRepair&&splitRebound()&&tensile::firstRepairStatus(game->recipe(),game->frame(),game->draw(),game->lift()).stage!=tensile::FirstRepairStage::Complete?L"ATTEMPT ENDED":L"COMPLETE";
        return L"ATTEMPT ENDED";
    }
    bool clickUi(int x,int y,int w,int h,HWND hwnd=nullptr) {
        if(workshop)return clickWorkshop(x,y,w,h,hwnd);
        if(contains(workshopButton(w),x,y)){openWorkshop();return true;}
        const auto l=layout(w,h);
        for(int i=0;i<8;i++) if(contains(l.tabs[i],x,y)) {
            if(selectedTab!=i) selectTab(i);
            return true;
        }
        for(int i=0;i<int(l.buttons.size());i++) if(contains(l.buttons[i],x,y)) {
            switch(UiAction(i)) {
            case UiAction::Primary:
                if(paused)key('P',true);
                else if(auto cue=repairPrimaryCue()){if(cue->key)key(cue->key,true);}
                else if(primaryEnabled())key(firstRepairComplete()?'N':canDraw()?(crane()&&game->craneRecovery()&&!game->craneGrabbed()?'G':VK_SPACE):'U',true);
                break;
            case UiAction::Pause:key('P',true);break;
            case UiAction::View:key('C',true);break;
            case UiAction::Cutaway:key((cascade()||counterweight())?'M':'X',true);break;
            case UiAction::Strain:key('T',true);break;
            case UiAction::Retry:key('R',true);break;
            }
            return true;
        }
        // Header/footer are UI, not world interaction.
        return y<98||y>=l.hudTop-(counterweight()&&game->recipe().liftRelay.mode?16:0);
    }
    void zoomBy(int delta) {
        if(workshop)return;
        stopInput();zoom=std::clamp(zoom*(delta>0?1.12f:1.f/1.12f),.72f,1.55f);
        handleVisible=liftVisible=false;
    }
    bool beginDrag(int x,int y) {
        const int pick=hitGrip(x,y);
        if(pick<0) return false;
        stopInput();liftSelected=pick==1;
        dragging=true;originRise=game->liftTarget();originX=x;originY=y;originTarget=target();const auto& q=game->recipe();dragScale=std::abs(rebound()?q.drawTravel.x:twoGrip()&&liftSelected?q.liftTravel.y:bridge()?q.drawTravel.x:q.drawTravel.y)*scale;return true;
    }
    void moveDrag(int x,int y) {
        if(dragging&&!paused&&crane()){game->setDraw(originTarget+(x-originX)/(2.8f*scale));game->setLift(originRise+(originY-y)/(1.5f*scale));return;}
        if(dragging && !paused) setTarget(originTarget+(rebound()?originX-x:bridge()?x-originX:transfer()&&liftSelected?originY-y:y-originY)/std::max(1.f,dragScale));
    }
    void endDrag() {if(crane())stopInput();else dragging=false;}
    void key(UINT k,bool press,bool repeat=false) {
        if(workshop){
            if(press&&!repeat){
                if(inspecting){
                    if(k==VK_ESCAPE||k=='I'||k=='B')inspecting=false;
                    else if(k==VK_LEFT)moveSection(LiftSection::Front,-1);
                    else if(k==VK_RIGHT)moveSection(LiftSection::Front,1);
                    else if(k==VK_DOWN)moveSection(LiftSection::Plan,-1);
                    else if(k==VK_UP)moveSection(LiftSection::Plan,1);
                    else if(k=='C')openInspector();
                    return;
                }
                if(k=='I')openInspector();
                else if(k==VK_ESCAPE||k=='B')cancelWorkshop();
                else if(k==VK_RETURN)applyWorkshop();
                else if(k=='Z')stepWorkshopHistory(false);
                else if(k=='Y')stepWorkshopHistory(true);
                else if(workshop->isRebound()&&(k==VK_LEFT||k==VK_RIGHT)){
                    try{workshopStatus=workshop->translateReboundPair(k==VK_LEFT?-1:1)?
                        L"Both banks shifted; coupling and clearance retained.":L"Pair at authored limit; neither bank moved.";}
                    catch(const std::exception& e){workshopError(e);}
                }
            }
            return;
        }
        if(k=='H'&&press&&!repeat){startFirstRepair();return;}
        if(k=='N'&&press&&!repeat){startRelayRepair();return;}
        if(k=='B'&&press&&!repeat){openWorkshop();return;}
        if(k==VK_UP||k=='W') {up=press;return;}
        if(k==VK_DOWN||k=='S') {down=press;return;}
        if((twoGrip()||crane())&&k=='A') {liftUp=press;return;}
        if((twoGrip()||crane())&&k=='D') {liftDown=press;return;}
        if(twoGrip()&&k=='Q') {lowerUp=press;return;}
        if(twoGrip()&&k=='E') {lowerDown=press;return;}
        if(k==VK_SHIFT) {fine=press;return;}
        if(!press||repeat) return;
        if(k=='1'||k==VK_F1) {selectTab(0);return;}
        if(k=='2'||k==VK_F2) {selectTab(1);return;}
        if(k=='3'||k==VK_F3) {selectTab(2);return;}
        if(k=='4'||k==VK_F4) {selectTab(3);return;}
        if(k=='5'||k==VK_F5) {selectTab(4);return;}
        if(k=='6'||k==VK_F6) {selectTab(5);return;}
        if(k=='8'||k==VK_F8) {selectTab(7);return;}
        if(k=='7'||k==VK_F7) {selectTab(6);return;}
        if(k=='M'&&counterweight()&&selectedTab==3&&authored.interlock){authored.lightCounterweight=!authored.lightCounterweight;selectTab(3);return;}
        if(k=='M'&&counterweight()) {if(lightCounterweight)interlock=!interlock;lightCounterweight=!lightCounterweight;selectTab(6);return;}
        if(k=='M'&&rebound()&&selectedTab==4) {reboundMode=(reboundMode+1)%4;selectTab(4);return;}
        if(k=='M'&&cascade()) {cascadeMode=(cascadeMode+1)%5;selectTab(5);return;}
        if(k==VK_TAB&&twoGrip()) {stopInput();liftSelected=!liftSelected;return;}
        if(k=='R') {stopInput();game->reset();paused=false;carry=0;}
        if(k=='P'||k==VK_ESCAPE) {paused=!paused;stopInput();carry=0;}
        if(k=='C') {stopInput();camera=(camera+1)%3;handleVisible=liftVisible=false;}
        if(k=='T') showStrain=!showStrain;
        if(k=='X') cutaway=!cutaway;
        if(k=='U'&&!paused&&game->reopen()) stopInput();
        if(!paused&&(k=='J'||k=='K')&&tensile::liftFreeform(game->recipe())){game->manualLiftDrop(k=='K'?1:0);return;}
        if(k=='G'&&!paused&&crane()) {stopInput();game->craneGrab();}
        if(k==VK_SPACE&&!paused) {stopInput();game->release();}
    }
    void step() {
        if(workshop||paused) return;
        if(!dragging && canDraw()) {
            const float rate=fine?.003f:.010f;
            if(crane()) {if(liftUp!=liftDown)game->setDraw(game->target()+rate*(liftDown?1:-1));if(up!=down)game->setLift(game->liftTarget()+rate*(up?1:-1));}
            else if(cascade()) {
                const int light=int(liftUp||(!liftSelected&&down))-int(liftDown||(!liftSelected&&up));
                const int heavy=int(lowerDown||(liftSelected&&down))-int(lowerUp||(liftSelected&&up));
                if(light)game->setDraw(game->target()+rate*light);
                if(heavy)game->setLift(game->liftTarget()+rate*heavy);
            } else if(splitRebound()) {
                const int nearInput=int(lowerDown||(!liftSelected&&down))-int(lowerUp||(!liftSelected&&up));
                const int farInput=int(liftDown||(liftSelected&&down))-int(liftUp||(liftSelected&&up));
                if(nearInput)game->setDraw(game->target()+rate*nearInput);
                if(farInput)game->setLift(game->liftTarget()+rate*farInput);
            } else if(transfer()) {
                const int liftInput=int(liftUp || (liftSelected&&up))-int(liftDown || (liftSelected&&down));
                const int lowerInput=int(lowerDown || (!liftSelected&&down))-int(lowerUp || (!liftSelected&&up));
                if(liftInput) game->setLift(game->liftTarget()+rate*liftInput);
                if(lowerInput) game->setDraw(game->target()+rate*lowerInput);
            } else if(down!=up) setTarget(target()+(down?rate:-rate));
        }
        game->advance();
    }
    void renderInspector(HDC dc,int w,int h){
        const auto l=inspectorLayout(w,h);const auto& s=workshop->preview();
        auto solid=[&](RECT r,COLORREF c){auto b=CreateSolidBrush(c);FillRect(dc,&r,b);DeleteObject(b);};
        auto label=[&](RECT r,const std::wstring& t,COLORREF c,UINT a=DT_LEFT|DT_VCENTER){
            SetTextColor(dc,c);DrawTextW(dc,t.c_str(),-1,&r,a|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        };
        auto button=[&](RECT r,const wchar_t* t){solid(r,RGB(42,70,76));label(r,t,pale,DT_CENTER|DT_VCENTER);};
        solid({0,0,w,h},bg);SetBkMode(dc,TRANSPARENT);
        HFONT f=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
        auto old=SelectObject(dc,f);
        label({18,5,w-150,32},L"CONSTRUCTION INSPECTOR / actual staged grains / C resets planes",pale);
        button(l.back,L"BACK (I / Esc)");
        HBRUSH brushes[kMaxMaterials]{};
        for(int i=0;i<s.matCount;i++){auto c=s.mat[i].color;brushes[i]=CreateSolidBrush(RGB(c[0]*255,c[1]*255,c[2]*255));}
        auto pane=[&](RECT r,LiftSection axis,float plane,RECT minus,RECT plus){
            const bool front=axis==LiftSection::Front;
            const float low=front?s.boxMin.y:s.boxMin.z,high=front?s.boxMax.y:s.boxMax.z;
            solid(r,RGB(24,34,39));
            const float scale=std::min((r.right-r.left-24)/(s.boxMax.x-s.boxMin.x),(r.bottom-r.top-60)/(high-low));
            const float x0=(r.left+r.right-scale*(s.boxMin.x+s.boxMax.x))*.5f;
            const float y0=(r.top+36+r.bottom-20+scale*(low+high))*.5f;
            int clip=SaveDC(dc);IntersectClipRect(dc,r.left+5,r.top+34,r.right-5,r.bottom-20);
            for(size_t i=0;i<s.pos.size();++i){
                const auto a=s.pos[i];const float radius=tensile::sectionRadius(a,axis,plane);
                if(radius<=0)continue;
                const int x=int(x0+scale*a.x),y=int(y0-scale*(front?a.y:a.z)),rad=std::max(1,int(scale*radius+.5f));
                RECT cell{x-rad,y-rad,x+rad+1,y+rad+1};
                FillRect(dc,&cell,brushes[s.phase[i]&255u]);
            }
            RestoreDC(dc,clip);
            auto n=tensile::sectionCount(s,axis,plane);std::wostringstream t;
            t<<(front?L"FRONT X/Y | Z = ":L"PLAN X/Z | Y = ")<<std::fixed<<std::setprecision(2)<<plane<<L" m | "<<n.grains<<L" grains / "<<n.pinned<<L" pinned";
            label({r.left+8,r.top+3,minus.left-5,r.top+31},t.str(),teal);
            button(minus,L"-");button(plus,L"+");
            label({r.left+8,r.bottom-20,r.right-6,r.bottom-2},front?L"Depth: left/right | 1 cm per step":L"Height: down/up | 1 cm per step",muted);
        };
        pane(l.front,LiftSection::Front,frontZ,l.zminus,l.zplus);
        pane(l.plan,LiftSection::Plan,planY,l.yminus,l.yplus);
        for(auto b:brushes)if(b)DeleteObject(b);
        SelectObject(dc,old);DeleteObject(f);
    }
    void renderWorkshop(HDC dc,int w,int h){
        const bool reb=workshop->isRebound();
        const int count=reb?int(ReboundField::Count):int(LiftField::Count);
        const auto l=workshopLayout(w,h,count);
        const auto& q=workshop->recipe();const auto& scene=workshop->preview();
        const auto repairCue=tensile::repairWorkshopCue(q,firstRepair,relayRepair);
        auto solid=[&](RECT r,COLORREF color){auto brush=CreateSolidBrush(color);FillRect(dc,&r,brush);DeleteObject(brush);};
        auto label=[&](RECT r,const std::wstring& text,COLORREF c,UINT format=DT_LEFT|DT_VCENTER){
            SetTextColor(dc,c);DrawTextW(dc,text.c_str(),-1,&r,format|DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS);
        };
        auto button=[&](RECT r,const wchar_t* text,bool active=false){solid(r,active?RGB(34,97,93):contains(r,pointer.x,pointer.y)?RGB(57,80,88):RGB(42,57,64));label(r,text,pale,DT_CENTER|DT_VCENTER);};
        solid({0,0,w,h},bg);SetBkMode(dc,TRANSPARENT);
        HFONT f=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
        auto prior=SelectObject(dc,f);
        label({18,3,w-150,24},reb?L"REBOUND WORKSHOP  /  LEFT/RIGHT shift pair":L"LIFTWORKS WORKSHOP  /  native initial construction",pale);button(inspectorButton(w),L"INSPECT (I)",true);
        label({18,24,w-18,44},std::to_wstring(scene.pos.size())+L" grains  |  "+std::to_wstring(workshop->active())+L" unpinned  |  "+std::to_wstring(scene.links.size())+L" links  |  "+(reb?L"A/B 275 stock each, independent grips":std::to_wstring(tensile::liftPlatenCount(q))+L" platen A  |  "+std::to_wstring(tensile::liftRelayCount(q))+L" platen B"),teal);
        solid(l.preview,RGB(24,34,39));
        // The preview is the actual generated CPU scene, projected at its centre
        // slice, not a cartoon of what the editable values might represent.
        const float low=reb?scene.boxMin.z:scene.boxMin.y,high=reb?scene.boxMax.z:scene.boxMax.y;
        const float scale=std::min((l.preview.right-l.preview.left-20)/(scene.boxMax.x-scene.boxMin.x),
            (l.preview.bottom-l.preview.top-29)/(high-low));
        const float x0=(l.preview.left+l.preview.right-scale*(scene.boxMax.x+scene.boxMin.x))*.5f;
        const float y0=float(l.preview.bottom-6)+scale*low;
        HBRUSH brushes[kMaxMaterials]{};
        for(int i=0;i<scene.matCount;i++){auto c=scene.mat[i].color;brushes[i]=CreateSolidBrush(RGB(c[0]*255,c[1]*255,c[2]*255));}
        if(reb){
            // Show only actual enabled links intersecting the plan slice, behind grains.
            const auto spring=CreatePen(PS_SOLID,1,RGB(75,170,155));
            const auto cross=CreatePen(PS_SOLID,1,RGB(239,190,65));
            auto priorPen=SelectObject(dc,spring);
            const int clip=SaveDC(dc);IntersectClipRect(dc,l.preview.left,l.preview.top+23,l.preview.right,l.preview.bottom);
            for(const auto& link:scene.links){
                const bool coupled=tensile::reboundCouplerLink(scene,link);
                if(link.material!=0&&!coupled)continue;
                const auto a=scene.pos[link.a],b=scene.pos[link.b];
                if(tensile::sectionRadius(a,LiftSection::Plan,.20f)<=0||tensile::sectionRadius(b,LiftSection::Plan,.20f)<=0)continue;
                SelectObject(dc,coupled?cross:spring);
                MoveToEx(dc,int(x0+scale*a.x),int(y0-scale*a.z),nullptr);
                LineTo(dc,int(x0+scale*b.x),int(y0-scale*b.z));
            }
            RestoreDC(dc,clip);SelectObject(dc,priorPen);DeleteObject(spring);DeleteObject(cross);
        }
        for(size_t i=0;i<scene.pos.size();i++){
            auto a=scene.pos[i];const float radius=tensile::sectionRadius(a,reb?LiftSection::Plan:LiftSection::Front,reb?.20f:0.f);
            if(reb?radius<=0:std::abs(a.z)>.023f)continue;
            int x=int(x0+scale*a.x),y=int(y0-scale*(reb?a.z:a.y)),rad=std::max(1,int(scale*(reb?radius:a.w)+.5f));
            // The centre slice can be sub-pixel at compact widths. GDI's tiny
            // ellipse with a null pen may draw nothing; solid pixel cells keep
            // the generated slice legible without inventing geometry.
            RECT cell{x-rad,y-rad,x+rad+1,y+rad+1};
            FillRect(dc,&cell,brushes[scene.phase[i]&255u]);
        }
        for(auto b:brushes)if(b)DeleteObject(b);
        label({l.preview.left+7,l.preview.top+2,l.preview.right-5,l.preview.top+23},reb?L"Plan Y=.20 m: green springs | gold cross links | blue ram | amber stock":L"Centre slice: teal lever | amber payload | terracotta ballast / platen | green shelf",muted);
        const auto& a=q.liftSensor;const auto& c=q.liftConstruction;
        auto d=[](float v){std::wostringstream out;out<<std::fixed<<std::setprecision(2)<<v;return out.str();};
        const std::array<const wchar_t*,int(LiftField::Count)> names={L"Ballast",L"Min payload Y (m)",L"Centre payload Y (m)",L"Max ballast Y (m)",L"Max speed (m/s)",L"Dwell (ticks)",L"Shelf travel (m)",L"Shelf duration (ticks)",L"Platen width",L"Platen height",L"Platen depth",L"Catch floor (m)",L"Guard rows",L"Side guards",L"Upper retainer",L"Floor layers",L"Relay wiring",L"B width",L"B height",L"Relay dwell (ticks)",L"B depth",L"B catch floor (m)",L"B side guards",L"B floor layers",L"B tall chute",L"B stock material",L"B offset X (m)",L"B shelf Y (m)"};
        const wchar_t* guards[]={L"None",L"Left",L"Right",L"Both"};
        const wchar_t* relayModes[]={L"Absent",L"Linked",L"Isolated",L"Arrival",L"Freeform",L"Reverse (B->A)"};
        const std::array<std::wstring,int(LiftField::Count)> values={q.lightCounterweight?L"Light":L"Dense",d(a.payloadMinY),d(a.payloadCenterY),d(a.ballastMaxY),d(a.maxSpeed),std::to_wstring(a.dwellTicks),d(a.shelfDistance),std::to_wstring(a.shelfTicks),std::to_wstring(c.platenShape[0]),std::to_wstring(c.platenShape[1]),std::to_wstring(c.platenShape[2]),d(c.floorY),std::to_wstring(c.guardRows),guards[c.guardMask],c.retainer?L"On":L"Off",std::to_wstring(c.floorLayers),relayModes[q.liftRelay.mode],std::to_wstring(q.liftRelay.width),std::to_wstring(q.liftRelay.height),std::to_wstring(q.liftRelay.dwellTicks),std::to_wstring(q.liftRelay.depth),d(q.liftRelay.floorY),guards[q.liftRelay.guardMask],std::to_wstring(q.liftRelay.floorLayers),q.liftRelay.chute?L"On":L"Off",q.liftRelay.stockProfile==0?L"Rigid":q.liftRelay.stockProfile==1?L"Heavy soft":L"Brittle",d(q.liftRelay.offsetX),d(q.liftRelay.shelfY)};
        for(int i=0;i<count;i++){
            std::wstring name=names[i],value=values[i];
            if(reb){
                const auto& v=q.reboundLayout;
                if(i==int(ReboundField::CenterA)||i==int(ReboundField::CenterB)){
                    name=i==0?L"A centre Z (m)":L"B centre Z (m)";value=d(v.centers[i]);
                }else if(i==int(ReboundField::Stiffness)){
                    name=L"Spring stiffness (k)";value=d(v.springStiffness/1000.f);
                }else if(i<int(ReboundField::Coupler1)){
                    const int k=i-int(ReboundField::A1);
                    name=(k<6?L"A spring ":L"B spring ")+std::to_wstring(k%6+1);
                    value=(v.springMasks[k/6]&(1<<(k%6)))?L"On":L"Off";
                }else if(i==int(ReboundField::CopySprings)){
                    name=L"Copy spring layout";value=v.springMasks[0]==v.springMasks[1]?L"Matched":L"Different";
                }else{
                    const int k=i-int(ReboundField::Coupler1);
                    name=L"Cross row "+std::to_wstring(k+1);
                    value=(v.couplerRows&(1<<k))?L"On":L"Off";
                }
            }
            auto r=l.rows[i];const bool suggested=repairCue.field==i;
            solid(r,suggested?RGB(77,63,35):RGB(29,40,46));
            label({r.left+4,r.top,r.right-4,r.bottom-20},name,suggested?amber:muted);
            label({r.left+32,r.bottom-20,r.right-32,r.bottom-2},value,pale,DT_CENTER|DT_VCENTER);
            const bool copy=reb&&i==int(ReboundField::CopySprings);
            button(l.minus[i],copy?L"B>A":L"-",suggested&&repairCue.delta<0);
            button(l.plus[i],copy?L"A>B":L"+",suggested&&repairCue.delta>0);
        }
        label({18,h-65,w-18,h-40},workshopStatus,muted);
        auto historyButton=[&](RECT r,const std::wstring& title,size_t count){
            if(count){button(r,title.c_str());}
            else{solid(r,RGB(25,35,40));label(r,title,muted,DT_CENTER|DT_VCENTER);}
        };
        historyButton(l.undo,L"Undo Z ("+std::to_wstring(workshop->undoCount())+L")",workshop->undoCount());
        historyButton(l.redo,L"Redo Y ("+std::to_wstring(workshop->redoCount())+L")",workshop->redoCount());
        button(l.open,L"OPEN");button(l.save,L"SAVE COPY");button(l.restore,L"RESTORE");button(l.cancel,L"CANCEL");button(l.apply,L"APPLY",repairCue.apply||(!firstRepair&&!relayRepair));
        SelectObject(dc,prior);DeleteObject(f);
    }
    void render(HDC buf,int w,int h) {
        if(workshop){if(inspecting)renderInspector(buf,w,h);else renderWorkshop(buf,w,h);return;}
        auto solid=[&](RECT q,COLORREF c) {
            HBRUSH b=CreateSolidBrush(c); FillRect(buf,&q,b); DeleteObject(b);
        };
        solid({0,0,w,h},bg);
        const auto l=layout(w,h);const bool expandedRelayHud=counterweight()&&game->recipe().liftRelay.mode;const int hudTop=l.hudTop-(expandedRelayHud?16:0);
        float skew=camera==1?0.f:camera==2?-.62f:.50f, tilt=camera==1?0.f:.24f;
        const auto& recipe=game->recipe();
        const float xExtent=recipe.boxMax.x-recipe.boxMin.x,zExtent=recipe.boxMax.z-recipe.boxMin.z,yExtent=recipe.boxMax.y-recipe.boxMin.y;
        const float centerX=selectedTab>=3?(recipe.boxMax.x+recipe.boxMin.x)*.5f:0.f;
        const float centerZ=selectedTab>=3?(recipe.boxMax.z+recipe.boxMin.z)*.5f:0.f;
        scale=std::max(1.f,std::min((w-80)/(selectedTab>=3?xExtent+std::abs(skew)*zExtent+.15f:3.2f),(hudTop-116)/(selectedTab>=3?yExtent+std::abs(tilt)*zExtent+.06f:1.76f))*zoom);
        const float cy=hudTop-24+(zoom-1.f)*scale*.65f-(recipe.reboundMode?std::abs(tilt)*zExtent*.5f*scale:0.f);
        auto project=[&](Vec3 p)->POINT {
            return {LONG(w*(selectedTab>=3?.5f:.45f)+scale*(p.x-centerX+skew*(p.z-centerZ))),LONG(cy-scale*(p.y-recipe.boxMin.y-tilt*(p.z-centerZ)))};
        };
        auto line=[&](POINT a,POINT b,COLORREF c,int thickness=1) {
            HPEN pen=CreatePen(PS_SOLID,thickness,c);
            auto previous=SelectObject(buf,pen);MoveToEx(buf,a.x,a.y,nullptr);LineTo(buf,b.x,b.y);
            SelectObject(buf,previous);DeleteObject(pen);
        };
        auto label=[&](int x,int y,const std::wstring& s,COLORREF c) {
            SetTextColor(buf,c);TextOutW(buf,x,y,s.c_str(),int(s.size()));
        };
        auto ring=[&](POINT p,int r,COLORREF c) {
            HPEN pen=CreatePen(PS_SOLID,2,c);auto oldp=SelectObject(buf,pen);
            auto oldb=SelectObject(buf,GetStockObject(HOLLOW_BRUSH));
            Ellipse(buf,p.x-r,p.y-r,p.x+r,p.y+r);SelectObject(buf,oldb);SelectObject(buf,oldp);DeleteObject(pen);
        };
        SetBkMode(buf,TRANSPARENT);
        HFONT font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
        auto normalFont=SelectObject(buf,font);
        const float minX=selectedTab>=3?recipe.boxMin.x:-1.04f,maxX=selectedTab>=3?recipe.boxMax.x:1.43f,minZ=recipe.boxMin.z,maxZ=recipe.boxMax.z,ground=recipe.boxMin.y;
        const Vec3 topRight{selectedTab>=3?recipe.boxMax.x-.2f:1.18f,selectedTab>=3?recipe.boxMax.y-.25f:1.42f,minZ+.20f};
        const Vec3 topLeft{selectedTab>=3?recipe.boxMin.x+.2f:-.85f,topRight.y,topRight.z};
        for(int i=0;i<=12;i++) {
            const float x=minX+i*(maxX-minX)/12;
            line(project({x,ground,minZ}),project({x,ground,maxZ}),RGB(38,49,56));
        }
        for(int i=0;i<=10;i++) {
            float z=minZ+i*(maxZ-minZ)/10;
            line(project({minX,ground,z}),project({maxX,ground,z}),RGB(38,49,56));
        }
        if(!rebound()&&!cascade()&&!counterweight()&&!crane()){
            line(project({topRight.x,ground,topRight.z}),project(topRight),RGB(67,77,89),7);
            line(project(topRight),project(topLeft),RGB(67,77,89),7);
        }
        const auto& particles=game->particles();const auto& scene=game->scene();
        std::vector<const ParticleSample*> byId(scene.pos.size(),nullptr), ordered;
        ordered.reserve(particles.size());
        Vec3 bar{}, lift{}; unsigned bars=0,lifts=0;
        for(auto& p:particles) {
            ordered.push_back(&p);
            if(p.id>0 && p.id<=byId.size()) byId[p.id-1]=&p;
            if(splitRebound()&&p.material==5){if(p.id<=scene.pos.size()/2){bar.x+=p.position.x;bar.y+=p.position.y;bar.z+=p.position.z;++bars;}else{lift.x+=p.position.x;lift.y+=p.position.y;lift.z+=p.position.z;++lifts;}}
            else if(p.material==(counterweight()?3:cascade()?4:5)) {bar.x+=p.position.x;bar.y+=p.position.y;bar.z+=p.position.z;++bars;}
            if(twoGrip()&&!splitRebound()&&p.material==(cascade()?5:6)){lift.x+=p.position.x;lift.y+=p.position.y;lift.z+=p.position.z;++lifts;}
        }
        handleVisible=bars>0;liftVisible=lifts>0;
        if(bars) {bar.x/=bars;bar.y/=bars;bar.z/=bars;handle=project(bar);}
        if(lifts){lift.x/=lifts;lift.y/=lifts;lift.z/=lifts;liftHandle=project(lift);}
        std::stable_sort(ordered.begin(),ordered.end(),[&](auto a,auto b) {
            return (camera==2?-1.f:1.f)*a->position.z-.25f*a->position.x+.20f*a->position.y <
                   (camera==2?-1.f:1.f)*b->position.z-.25f*b->position.x+.20f*b->position.y;
        });
        const auto broken=game->brokenMask();
        float peak=0;unsigned latchTotal=0,targetTotal=0;
        for(size_t i=0;i<scene.links.size();++i) {
            const auto& l=scene.links[i];
            if(rebound()){latchTotal+=l.material==6;targetTotal+=l.material==4;}
            if((rebound()?(l.material!=0&&l.material!=6&&l.material!=4):(l.material!=0&&l.material!=6&&l.material!=7)) || (broken[i/32]&(1u<<(i%32)))) continue;
            if(!byId[l.a]||!byId[l.b]) continue;
            Vec3 a=byId[l.a]->position,b=byId[l.b]->position;
            float strain=std::max(0.f,std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)/l.rest-1.f);
            float tension=rebound()?(l.material==0?strain/.75f:l.material==4?strain/.035f:strain/.20f):(counterweight()||crane())?strain/.25f:cascade()?strain/(scene.mat[l.material].linkBreak>0?scene.mat[l.material].linkBreak:.25f):strain/scene.mat[l.material].linkBreak;
            peak=std::max(tension,peak);
            if(!rebound()&&l.rest>.056f&&(!counterweight()||l.rest<.40f)) continue; // show only nearest warp/weft, not redundant support links
            COLORREF c=l.material==6?RGB(222,121,50):l.material==4?RGB(239,161,77):l.material==7?RGB(94,155,116):RGB(54,128,134);
            if(showStrain) c=tension>.72f?RGB(244,106,52):tension>.38f?RGB(216,183,76):c;
            line(project(a),project(b),c,l.material==6?3:2);
        }
        std::array<HBRUSH,kMaxMaterials> brushes{};
        for(int i=0;i<scene.matCount;i++) {
            auto c=scene.mat[i].color;
            brushes[i]=CreateSolidBrush(RGB(c[0]*255,c[1]*255,c[2]*255));
        }
        auto normalPen=SelectObject(buf,GetStockObject(NULL_PEN));
        auto normalBrush=GetCurrentObject(buf,OBJ_BRUSH);
        const float rimZ=recipe.catcherHalfRows*.044f,catchZ=recipe.catcherZ;
        const float nearZ=catchZ+(camera==2?-rimZ:rimZ);
        const float catchLeft=recipe.catcherX,catchRight=recipe.catcherX+(recipe.catcherColumns-1)*.044f;
        const float catchHeight=recipe.catcherY+(recipe.catcherWallRows-1)*.044f;
        auto isCatchCargo=[&](const ParticleSample* p){
            return !rebound()&&!cascade()&&!counterweight()&&!crane()&&p->material==1&&p->position.x>catchLeft&&p->position.x<catchRight&&p->position.y<catchHeight&&std::abs(p->position.z-catchZ)<rimZ;
        };
        // The inspection cutaway renders the original solver particles, not a proxy payload.
        // The front wall remains physical; its outline is drawn below.
        auto particle=[&](const ParticleSample* p) {
            // View-only cutaway of the near catcher face. Native contacts stay intact.
            if(!rebound()&&!cascade()&&!counterweight()&&!crane()&&cutaway&&p->material==3&&p->position.y>recipe.catcherY+.03f&&std::abs(p->position.z-nearZ)<.015f) return;
            if(cascade()&&cutaway&&p->material==3&&p->position.z*(camera==2?-1.f:1.f)>.94f) return;
            if(rebound()&&cutaway&&p->material==2&&p->position.x>1.60f&&p->position.z*(camera==2?-1.f:1.f)>.48f) return;
            auto q=project(p->position); int radius=std::max(2,int(scale*p->radius+(p->material==1?1.3f:.4f)));
            if(!counterweight()&&(p->material==0||p->material==7)) radius=std::max(2,radius/2);
            SelectObject(buf,brushes[p->material]);Ellipse(buf,q.x-radius,q.y-radius,q.x+radius+1,q.y+radius+1);
        };
        for(const auto* p:ordered) if(!cutaway||!isCatchCargo(p)) particle(p);
        if(cutaway) for(const auto* p:ordered) if(isCatchCargo(p)) particle(p);
        SelectObject(buf,normalBrush);SelectObject(buf,normalPen);
        for(auto b:brushes) if(b) DeleteObject(b);
        if(cutaway&&!rebound()&&!cascade()&&!counterweight()&&!crane()) {
            line(project({catchLeft,catchHeight,nearZ}),project({catchRight,catchHeight,nearZ}),RGB(76,124,96),1);
            line(project({catchLeft,recipe.catcherY,nearZ}),project({catchLeft,catchHeight,nearZ}),RGB(76,124,96),1);
            line(project({catchRight,recipe.catcherY,nearZ}),project({catchRight,catchHeight,nearZ}),RGB(76,124,96),1);
        }
        if(bridge()||rebound()||cascade()) {
            // Draw actual intact visible weak links on top of the lattice to locate the seam.
            for(size_t i=0;i<scene.links.size();++i) {
                const auto& l=scene.links[i];
                if(l.material!=(rebound()?4:6)||l.rest>.056f||(broken[i/32]&(1u<<(i%32)))||!byId[l.a]||!byId[l.b]) continue;
                line(project(byId[l.a]->position),project(byId[l.b]->position),RGB(241,141,57),3);
            }
        }
        // Read the real native inter-bank links and particle positions, not
        // a schematic straight line pretending disconnected rams are joined.
        unsigned drawnCouplers=0;
        if(rebound()&&recipe.reboundLayout.couplerRows){
            for(size_t i=0;i<scene.links.size();++i){
                const auto& l=scene.links[i];
                if(!tensile::reboundCouplerLink(scene,l)||(broken[i/32]&(1u<<(i%32)))||!byId[l.a]||!byId[l.b])continue;
                line(project(byId[l.a]->position),project(byId[l.b]->position),teal,2);++drawnCouplers;
            }
        }
        if(!rebound()&&!cascade()&&!counterweight()&&!crane())line(project(topRight),handle,RGB(132,128,102));
        auto cueArrow=[&](POINT p,int dx,int dy,const wchar_t* name,COLORREF colour) {
            const int r=gripRadius();
            POINT a{p.x+dx*(r+6),p.y+dy*(r+6)},b{p.x+dx*(r+28),p.y+dy*(r+28)};
            line(a,b,colour,2);
            POINT h1{b.x-dx*7-dy*5,b.y-dy*7+dx*5},h2{b.x-dx*7+dy*5,b.y-dy*7-dx*5};
            line(h1,b,colour,2);line(h2,b,colour,2);
            label(dx<0?b.x-76:dx?b.x+4:b.x+7,dy<0?b.y-14:b.y+5,name,colour);
        };
        if(rebound()){
            auto labelWorld=[&](Vec3 p,const wchar_t* n,COLORREF c){const auto s=project(p);label(s.x,s.y,n,c);};
            if(recipe.reboundMode){
                const auto bankLabel=[&](unsigned bank){
                    const auto columns=std::popcount(tensile::reboundSpringMask(recipe,bank));
                    return std::wstring(bank?L"BAY B / ":L"BAY A / ")+std::to_wstring(columns*8)+L" SPRINGS";
                };
                labelWorld({-.36f,1.30f,tensile::reboundBayCenter(recipe,0)},bankLabel(0).c_str(),amber);
                labelWorld({-.36f,1.30f,tensile::reboundBayCenter(recipe,1)},bankLabel(1).c_str(),amber);
                if(!splitRebound())labelWorld({-1.65f,.65f,0},L"SHARED DRAW",teal);
                if(recipe.reboundLayout.couplerRows){
                    const auto live=drawnCouplers;
                    auto readout=L"COUPLER "+std::to_wstring(live)+L"/"+std::to_wstring(std::popcount(unsigned(recipe.reboundLayout.couplerRows))*2);
                    labelWorld({-.85f,.85f,(tensile::reboundBayCenter(recipe,0)+tensile::reboundBayCenter(recipe,1))*.5f},readout.c_str(),teal);
                }
            }else{
                labelWorld({-.36f,1.30f,0},L"BREAKAWAY CURTAIN",amber);
                labelWorld({.72f,.64f,.38f},L"RECOVERY BAY",teal);
                labelWorld({-1.65f,.65f,.42f},L"TENSION BANKS",teal);
            }
        }
        if(crane()&&game->craneRecovery()){auto jaw=project(game->recoveryJaw());ring(jaw,10,game->craneGrabbed()?amber:teal);line(project(game->cranePose(game->draw(),game->lift())),jaw,teal,2);if(game->craneGrabbed()){auto center=project(game->craneGrabCenter());line(jaw,center,amber,2);ring(center,5,amber);}}
        if(crane()) {auto hook=project(game->cranePose(game->draw(),game->lift()));line(project({-1.4f,2.62f,0}),project({1.4f,2.62f,0}),muted,4);line(project({game->cranePose(game->draw(),game->lift()).x,2.62f,0}),hook,teal,3);ring(hook,gripRadius(),teal);auto a=project({.95f,.10f,0}),b=project({1.87f,.10f,0});line({a.x,a.y+4},{b.x,b.y+4},amber,2);if(w>=850){label(a.x,a.y-22,L"RECEIVER",amber);auto wall=project({.0f,1.04f,0});label(wall.x+8,wall.y-14,L"CLEARANCE",muted);}if(canDraw()){handle=hook;handleVisible=true;}label(18,105,L"RAIL / HOIST  |  kinematic actuator, flexible native suspension",muted);}
        if(counterweight()&&w>=850){
            auto loc=[&](Vec3 p,const wchar_t* n,COLORREF c){const auto s=project(p);label(s.x,s.y,n,c);};
            loc({-2.20f,game->frame().stockCenterY[1]+.42f,0},lightCounterweight?L"LIGHT BALLAST":L"DENSE BALLAST",amber);
            loc({.65f,game->frame().stockCenterY[0]+.24f,0},L"FASTENED PAYLOAD",amber);
            ring(project({0,1.5f,0}),8,pale);loc({-.18f,1.29f,-.55f},L"PIN AXIS",muted);
            loc({-2.30f,.42f,0},L"LOWER STOP",muted);
            line(project({.30f,2.0f,0}),project({2.f,2.0f,0}),RGB(89,117,86),1);loc({2.03f,2.05f,0},L"2m",muted);
            if(recipe.interlock){loc({2.85f,2.72f,0},L"PLATEN A",amber);loc({2.8f,recipe.liftConstruction.floorY-.06f,0},L"BOTTOM STOP",muted);loc({3.f+recipe.liftSensor.shelfDistance*game->frame().interlockTravel,1.94f,0},L"SHELF A",teal);
                if(recipe.liftRelay.mode){const float dx=recipe.liftRelay.offsetX,dy=recipe.liftRelay.shelfY-2.10f;loc({2.85f+dx,2.86f+dy,0},L"PLATEN B",amber);loc({3.f+dx+1.12f*game->frame().relayTravel,1.94f+dy,0},L"SHELF B",teal);line(project({3.7f,1.14f,0}),project({2.7f+dx,1.14f,0}),recipe.liftRelay.mode!=2?teal:muted,2);loc({(3.7f+2.7f+dx)*.5f,1.12f,0},recipe.liftRelay.mode==1?L"A REST -> B":recipe.liftRelay.mode==2?L"LINK OPEN":recipe.liftRelay.mode==5?L"B ARRIVAL -> A":L"A ARRIVAL -> B",muted);}
            }
        }
        if(cascade()&&w>=850){
            auto loc=[&](Vec3 p,const wchar_t* n,COLORREF c){const auto s=project(p);label(s.x,s.y,n,c);};
            loc({-1.28f,2.63f+(cascadeMode>=3?.76f:0.f),0},L"LIGHT / 320",teal);
            loc({.15f,2.78f+(cascadeMode>=3?.76f:0.f),0},L"DENSE / 1536",amber);
            // Leader labels align with actual pinned edges; don't obscure moving stock.
            auto tier=[&](float y,const wchar_t* name,COLORREF col){
                auto a=project({-1.30f,y,-.924f}),b=project({-1.30f,y,.924f});
                const auto edge=a.x<b.x?a:b;const int left=std::max(18,int(edge.x)-174);
                label(left,edge.y-18,name,col);line({edge.x-36,edge.y-7},edge,col);
            };
            tier(cascadeMode>=3?2.28f:1.52f,L"PRIMARY NET",teal);if(cascadeMode>=3)tier(1.52f,L"RELAY NET",amber);
            tier(cascadeMode>=3?.94f:.76f,cascadeMode==2?L"SAFETY NET ABSENT":L"SAFETY NET",RGB(111,198,137));
        }
        const int hovered=hitGrip(pointer.x,pointer.y);
        if(canDraw()&&handleVisible) {
            ring(handle,gripRadius(),hovered==0?pale:teal);
            POINT ghost=project(crane()?game->cranePose(game->target(),game->liftTarget()):game->drawPose(game->target()));
            if(std::abs(game->draw()-game->target())>.025f||(crane()&&std::abs(game->lift()-game->liftTarget())>.025f)) {line(handle,ghost,teal);ring(ghost,8,teal);}
            if(!paused&&!dragging&&!crane()) cueArrow(handle,rebound()?-1:bridge()?1:0,(bridge()||rebound())?0:1,counterweight()?L"LOWER":rebound()?L"PRELOAD":bridge()?L"PULL":cascade()?L"":transfer()?L"LOWER":L"DRAW",teal);
        }
        if(twoGrip()) {
            if(!cascade()&&!splitRebound())line(project(topLeft),liftHandle,RGB(132,128,102),2);
            if(canDraw()&&liftVisible){ring(liftHandle,gripRadius(),hovered==1?pale:amber);
                POINT ghost=project(game->liftPose(game->liftTarget()));
                if(std::abs(game->lift()-game->liftTarget())>.025f){line(liftHandle,ghost,amber);ring(ghost,8,amber);}
                if(!paused&&!dragging) cueArrow(liftHandle,splitRebound()?-1:0,splitRebound()?0:cascade()?1:-1,splitRebound()?L"PRELOAD B":cascade()?L"":L"LIFT",amber);
                ring(liftSelected?liftHandle:handle,gripRadius()+5,pale);
            }
        }
        const auto f=game->frame();
        const wchar_t* status=L"READY";
        const wchar_t* advice=L"Choose the grip and draw the sling.";
        switch(f.result) {
            case Result::Ready: advice=bridge()?L"Pull the teal ring to tear the orange seam.":transfer()?L"Lift amber, then lower teal to transfer cargo.":advice;break;
            case Result::Drawing:
                status=(bridge()||transfer())&&f.restQualified?L"IN CATCHER - NOT LOCKED":L"DRAWING";
                advice=bridge()||transfer()?(f.restQualified?L"All cargo at rest. Lock the attempt to qualify.":L"Adjust the grips; lock when ready."):L"Draw the sling, then open the rib to release cargo.";
                break;
            case Result::Released:
                status=bridge()||transfer()?L"ATTEMPT LOCKED":L"RIB OPENING / CARGO IN MOTION";
                advice=f.restQualified?L"Qualifying consecutive resting ticks...":L"Wait for original cargo to settle inside the catcher.";
                break;
            case Result::Seated:status=L"CARGO SEATED - COMPLETE";advice=L"Resting dwell qualified. Retry or choose another chamber.";break;
            case Result::Torn:status=L"WEAVE TORN";advice=L"Native links broke outside the allowed range. Retry.";break;
            case Result::Missed:
                status=L"CATCH MISSED";
                advice=transfer()&&f.broken==0?L"Reopen intact grips; continue with the same physical cargo.":L"Cargo did not qualify before the attempt ended. Retry.";
                break;
        }
        if(rebound()){
            if(f.result==Result::Ready){status=L"READY";advice=splitRebound()?L"Draw each bay independently. Release both together; both stocks must settle.":recipe.reboundMode?L"Draw both bays together; try 65% or 85%. Too much energy can spill stock.":L"Draw the latch ring left to tension the banks, then release.";}
            if(f.result==Result::Drawing){status=L"ELASTIC BANKS LOADING";advice=L"Observe actual stretch; release when ready.";}
            if(f.result==Result::Released){status=L"LATCH RELEASED / NATIVE REBOUND";advice=L"Ram opens the seam; the original stock must come to rest past the curtain.";}
            if(f.result==Result::Seated){status=L"BREACH AND RECOVERY - COMPLETE";advice=L"Seam severed; original stock at rest. Retry to compare tension.";}
            if(f.result==Result::Missed){status=L"BREACH INCOMPLETE";advice=recipe.reboundMode?L"Breach does not guarantee recovery. Watch each bay; retry with a different draw.":L"Latch may snap without enough stored tension to deliver stock. Retry.";}
            if(f.result==Result::Torn)advice=L"Unexpected collateral fracture. Retry.";
        }
        if(crane()){status=f.result==Result::Seated?L"GANTRY TRANSFER COMPLETE":f.result==Result::Missed?L"RECEIVER MISSED":f.result==Result::Released?(game->craneRecovery()?L"RECOVERY SPRING RELEASE":L"NATIVE LATCH RELEASE"):game->craneBlocked()?L"CLEARANCE INTERLOCK":(game->craneRecovery()?(game->craneGrabbed()?L"RECOVERY JAW / NATIVE SPRING":L"RECOVERY JAW / EMPTY"):L"GANTRY / SUSPENDED LOAD");advice=f.result==Result::Seated?L"All original stock settled; R retries.":f.result==Result::Missed?L"U: recover in the same world; broken latches stay broken.":f.result==Result::Released?L"Allow the actual cargo to settle in the receiver.":game->craneRecovery()?(game->craneGrabbed()?L"Raise the recovered load above the wall, traverse and release.":L"Align jaw ring on original cargo; G grabs within reach."):L"Lift above the barrier; traverse, lower, then unlatch over the right deck.";}
        if(counterweight()){
            if(f.result==Result::Ready){status=L"READY / BALLAST HELD";advice=L"Lower teal support to let dense ballast turn the truss and raise the payload.";}
            if(f.result==Result::Drawing){status=L"NATIVE GRAVITY TRANSFER";advice=L"Compare actual payload height and ballast travel; assess when ready.";}
            if(f.result==Result::Released){status=L"ASSESSING NATIVE LIFT";advice=L"Original payload must be raised, with both stocks resting.";}
            if(f.result==Result::Seated){status=L"GRAVITY TRANSFER COMPLETE";advice=L"Heavy ballast raised the fastened payload. Retry or compare M.";}
            if(f.result==Result::Missed){status=L"LIFT NOT QUALIFIED";advice=L"Light ballast cannot raise the load; M swaps the ballast in a fresh rig.";}
            if(recipe.interlock){if(f.result==Result::Released){status=f.interlockTripped?L"INTERLOCK / NATIVE PLATEN DESCENT":L"INTERLOCK / WAITING FOR LIFT";advice=L"The shelf moves only after the loaded lever reaches its rest envelope.";}if(f.result==Result::Seated){status=L"INTERLOCK COMPLETE";advice=L"Linked platen seated on its physical stop after the gravity-driven lift.";}if(f.result==Result::Missed){status=f.interlockTripped?L"PLATEN NOT SEATED":L"INTERLOCK HELD";advice=f.interlockTripped?L"Sensor tripped, but the platen did not qualify at the stop.":L"The authored lift condition never qualified.";}}
        }
        if(counterweight()&&recipe.liftRelay.mode){
            if(f.result==Result::Released){status=f.relayTripped?L"RELAY B DESCENDING":f.interlockTripped?L"A DESCENDING / B WAITING":L"WAITING FOR LEVER";advice=recipe.liftRelay.mode==2?L"B is isolated: A can descend but cannot command B.":recipe.liftRelay.mode==1?L"B shelf moves after all original A stock rests in its receiver.":L"B shelf moves after 25% of original A arrives in its receiver.";}
            if(f.result==Result::Seated){status=L"RELAY COMPLETE";advice=L"Both original linked stocks seated after the observed A-to-B sequence.";}
            if(f.result==Result::Missed){status=recipe.liftRelay.mode==2?L"B LINK OPEN / HELD":L"RELAY NOT QUALIFIED";advice=L"Inspect both source counts, shelf travels and rest dwell. B never moves solely on elapsed time.";}
        }
        if(tensile::liftFreeform(recipe)){
            status=f.result==Result::Released?L"FREEFORM / LINK ARMED":L"FREEFORM / LINK DISARMED";
            advice=recipe.liftRelay.mode==5?L"K starts B; Space arms B-arrival -> A. J overrides A; R resets.":L"J drops A; K drops B. Space arms A-arrival link. Move support freely; R resets.";
        }
        if(cascade()){
            if(f.result==Result::Ready){status=L"READY";advice=L"Drag the light gate down; dense stock is held until its own gate opens.";}
            if(f.result==Result::Drawing){status=f.seamBroken==game->seamLinks()?L"PRIMARY SEAM OPEN":f.seamBroken?L"PRIMARY NET FRACTURING":L"GRAVITY LOAD / FREE EXPERIMENT";
                advice=f.upper[0]==320&&game->lift()<.05f?L"Light stock in primary zone. Drop dense stock to compare response.":L"Open each physical gate; assess after watching both loads.";}
            if(f.result==Result::Released){status=L"ASSESSING NATIVE LOADS";advice=cascadeMode==1?L"Reinforced control: both loads must remain on the upper net.":cascadeMode==2?L"No safety net: expect floor impact, not recovery.":L"Both loads must rest in the safety zone, clear of the floor band.";}
            if(f.result==Result::Seated){status=cascadeMode==1?L"REINFORCED / PRIMARY HOLDS":L"OVERLOAD / SAFETY NET RECOVERY";advice=L"Both original loads at rest. R retry or M compare another native rig.";}
            if(f.result==Result::Missed){status=cascadeMode==2?L"NO SAFETY / FLOOR IMPACT":L"RECOVERY NOT QUALIFIED";advice=L"Compare load order, gate motion, or M for a fresh rig.";}
            if(cascadeMode>=3&&f.result!=Result::Torn){advice=L"Relay: watch the primary and secondary nets fracture in sequence. M compares rig."; status=f.result==Result::Seated?(cascadeMode==4?L"PRIMARY HOLDS / RELAY IDLE":L"RELAY / RECOVERY COMPLETE"):f.secondarySeamBroken?L"SECONDARY FRACTURE":f.primarySeamBroken?L"PRIMARY FRACTURE":L"RELAY / PRIMARY HELD";}
            if(f.result==Result::Torn){status=L"COLLATERAL NET DAMAGE";advice=L"Unexpected fracture outside sacrificial seam. Retry.";}
        }
        bool firstRepairFailed=false;
        if(firstRepair&&splitRebound()){
            using tensile::FirstRepairStage;
            const auto repair=tensile::firstRepairStatus(recipe,f,game->draw(),game->lift());
            firstRepairFailed=repair.stage==FirstRepairStage::Retry;
            switch(repair.stage){
            case FirstRepairStage::Repair: status=L"JOB 1 / RESTORE B'S SIX SPRINGS";advice=L"Fix Springs opens Workshop; use highlighted control, then Apply.";break;
            case FirstRepairStage::Preload:status=L"JOB 2 / LOAD BOTH REPAIRED BANKS";advice=L"Hold E to 65% A, D to 85% B. Release keys; let rings settle.";break;
            case FirstRepairStage::Release:status=L"JOB 3 / RECOVER BOTH STOCKS";advice=L"Space releases both. Goal: 275 pieces in each catcher at rest.";break;
            case FirstRepairStage::Settling:status=L"RECOVERY IN PROGRESS";advice=L"Watch actual caught stock and rest dwell; release alone is not a win.";break;
            case FirstRepairStage::Retry:status=L"REPAIR NOT QUALIFIED";advice=L"R retries this construction; B edits it; H starts the broken rig again.";break;
            case FirstRepairStage::Complete:status=L"REPAIR COMPLETE / BOTH CATCHERS FILLED";advice=L"550 original pieces recovered. N starts the relay repair; H restarts this one.";break;
            }
        }
        if(relayRepair&&counterweight()){
            using S=tensile::RelayRepairStage;
            const auto stage=tensile::relayRepairStatus(recipe,f,game->draw());
            firstRepairFailed=stage==S::Retry;
            switch(stage){
            case S::Wire:status=L"RELAY REPAIR / RECONNECT THE FACTORY LINE";advice=L"Fix Wiring opens Workshop: reconnect Linked and retain original A/B stock.";break;
            case S::Lower:status=L"RELAY REPAIR / RELEASE THE BALLAST SUPPORT";advice=L"Hold S to lower support fully (100%); wait for payload to rise and settle.";break;
            case S::Assess:status=L"RELAY REPAIR / START THE AUTOMATIC SEQUENCE";advice=L"Space assesses the lift; A must rest before it can command B.";break;
            case S::LiftWait:status=L"WAITING FOR THE NATIVE LIFT SENSOR";advice=L"Full lift and rest condition must hold for A to release.";break;
            case S::ATravel:status=L"A DESCENDING / B STILL LOCKED";advice=L"All 2,280 original A particles must reach the lower receiver and rest.";break;
            case S::ADwell:status=L"A AT REST / RELAY DWELL";advice=L"B moves only after the real A rest condition persists.";break;
            case S::BTravel:status=L"B RELEASED BY A / DESCENDING";advice=L"All 3,570 original B particles must reach the lower receiver and rest.";break;
            case S::FinalDwell:status=L"BOTH STOCKS AT REST / FINAL DWELL";advice=L"Wait for the existing complete native acceptance.";break;
            case S::Retry:status=L"FACTORY LINE NOT QUALIFIED";advice=L"R retries the construction, B edits it, N restores its broken start.";break;
            case S::Complete:status=L"FACTORY LINE RESTORED / BOTH PLATENS SEATED";advice=L"5,850 original particles recovered by the linked sequence. H or N to replay.";break;
            }
        }
        COLORREF result=firstRepairFailed?RGB(244,120,78):f.result==Result::Seated?teal:(f.result==Result::Torn||f.result==Result::Missed?RGB(244,120,78):amber);
        auto button=[&](RECT r,const wchar_t* text,bool enabled=true,bool active=false) {
            const bool hot=enabled&&contains(r,pointer.x,pointer.y);
            solid(r,active?RGB(34,97,93):hot?RGB(57,80,88):enabled?RGB(42,57,64):RGB(30,39,44));
            SetTextColor(buf,enabled?pale:muted);
            DrawTextW(buf,text,-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);
        };
        solid({0,0,w,98},RGB(22,30,35));
        const std::wstring title(recipe.name.begin(),recipe.name.end());
        label(18,9,L"TENSILE  /  "+title,pale);
        if(w>=900) label(w-340,10,std::wstring(camera==1?L"SIDE":camera==2?L"REVERSE":L"OBLIQUE")+L"  /  "+std::to_wstring(int(zoom*100))+L"%",muted);
        button(workshopButton(w),L"WORKSHOP (B)");
        static constexpr const wchar_t* tabNames[]={L"1  Sling",L"2  Bridge",L"3  Transfer",L"4  Authored",L"5  Rebound",L"6  Cascade",L"7  Balance",L"8  Gantry"};
        for(int i=0;i<8;i++) button(l.tabs[i],tabNames[i],true,selectedTab==i);
        label(18,75,relayRepair&&counterweight()?L"RELAY REPAIR | B repair wiring, S lower support, Space assess, N restart, H spring repair.":firstRepair&&splitRebound()?L"FIRST REPAIR | B build, E preload A, D preload B, Space release, H restart, tabs explore.":crane()?L"A/D trolley, W/S hoist or drag. Space release. U recover missed load; G catch.":counterweight()?(tensile::liftFreeform(recipe)?L"W/S support; J drop A; K drop B. Space arms link; R reset.":selectedTab==3?L"Drag support down or W/S. M: compare ballast in this authored rig. Space: assess.":L"Drag support down or W/S. M: dense/light and Interlock variants. Space: assess."):cascade()?L"A/D light gate; E/Q dense gate. Tab W/S. M: fresh rig. Space: assess.":rebound()?(splitRebound()?(selectedTab==3?L"Drag either ring. Tab picks W/S; Q/E A, A/D B. Space releases both; 5 built-ins.":L"Drag either ring. Tab picks W/S; Q/E A, A/D B. Space releases both. M next."):L"Drag left or S preload; W ease. Space releases. M: compare / separate preload."):transfer()?L"Drag the rings; A/D lift, E/Q lower. Tab selects W/S. Shift fine."
                    :bridge()?L"Drag teal ring right; W/S or arrows. Orange links form the seam. Shift fine."
                               :L"Drag teal ring down; W/S or arrows. Shift fine. Wheel zoom.",muted);
        solid({0,hudTop,w,h},RGB(23,31,37));
        label(18,hudTop+6,paused?L"PAUSED  /  P or Esc to resume":status,result);
        label(18,hudTop+25,paused?L"State retained; movement input cleared.":advice,muted);
        // Occupancy is not a success claim. The exact existing native acceptance
        // predicate and consecutive tick count remain authoritative.
        const auto cargoCount=std::to_wstring(game->cargoCount());
        if(crane())label(18,hudTop+46,L"IN RECEIVER "+std::to_wstring(f.inside)+L"/"+cargoCount+L"  | clearance "+std::to_wstring(int(f.stockMinY[0]*100))+L" cm  | latches "+std::to_wstring(f.latchBroken)+L"/4"+(game->craneRecovery()?L"  | jaw "+std::to_wstring(game->craneGrabCount()):L""),pale);
        else if(counterweight())label(18,hudTop+46,L"PAYLOAD ABOVE 2m "+std::to_wstring(f.inside)+L"/"+cargoCount+L"  |  payload / ballast Y "+std::to_wstring(int(f.stockCenterY[0]*100))+L"/"+std::to_wstring(int(f.stockCenterY[1]*100))+L" cm",pale);
        else if(cascade()&&cascadeMode>=3)label(18,hudTop+46,L"PRIMARY "+std::to_wstring(f.primarySeamBroken)+L"/213  | SECONDARY "+std::to_wstring(f.secondarySeamBroken)+L"/213  | CAUGHT "+std::to_wstring(f.lower[0]+f.lower[1])+L"  | FLOOR "+std::to_wstring(f.floorEver[0]+f.floorEver[1]),pale);
        else if(cascade())label(18,hudTop+46,L"UP ZONE "+std::to_wstring(f.upper[0])+L"/"+std::to_wstring(f.upper[1])+L"  |  LOW ZONE "+std::to_wstring(f.lower[0])+L"/"+std::to_wstring(f.lower[1])+L"  |  SEAM "+std::to_wstring(f.seamBroken)+L"/"+std::to_wstring(game->seamLinks())+L"  |  FLOOR BAND EVER "+std::to_wstring(f.floorEver[0]+f.floorEver[1]),pale);
        else if(rebound()&&recipe.reboundMode)label(18,hudTop+46,L"A "+std::to_wstring(f.lower[0])+L"/275 | B "+std::to_wstring(f.lower[1])+L"/275 | FUSES "+std::to_wstring(f.latchBroken)+L"/"+std::to_wstring(latchTotal)+L" | SEAMS "+std::to_wstring(f.targetBroken)+L"/"+std::to_wstring(targetTotal),pale);
        else if(rebound())label(18,hudTop+46,L"FUSES "+std::to_wstring(f.latchBroken)+L"/"+std::to_wstring(latchTotal)+L"  |  SEAM "+std::to_wstring(f.targetBroken)+L"/"+std::to_wstring(targetTotal)+L"  |  RECOVERY ZONE "+std::to_wstring(f.inside)+L"/"+cargoCount,pale);
        else label(18,hudTop+46,L"IN CATCHER "+std::to_wstring(f.inside)+L"/"+cargoCount+L"  |  original "+std::to_wstring(f.originalFound)+L"/"+cargoCount+L"  |  "+(bridge()?L"seam "+std::to_wstring(f.seamBroken)+L"/"+std::to_wstring(game->seamLinks()):L"broken "+std::to_wstring(f.broken))+L"  |  strain "+std::to_wstring(int(peak*100))+L"%",pale);
        const int left=18,barW=std::max(72,std::min(260,w/3));
        const auto pos=[&](float x){return left+int(std::clamp((x+((twoGrip()||rebound()||counterweight()||crane())?0.f:.20f))/((twoGrip()||rebound()||counterweight()||crane())?1.f:1.75f),0.f,1.f)*barW);};
        auto meter=[&](int y,float actual,float desired,COLORREF colour,const wchar_t* name) {
            solid({left,y,left+barW,y+8},RGB(49,63,70));
            if(twoGrip()||rebound()||counterweight()||crane()) solid({left,y,pos(actual),y+8},colour);
            else if(!bridge()&&selectedTab<3) {
                solid({pos(.95f),y,pos(1.07f),y+8},RGB(69,137,93));
                solid({pos(1.16f),y,left+barW,y+8},RGB(103,50,39));
            } else if(bridge()&&selectedTab<3) solid({pos(.40f),y,pos(1.3f),y+8},RGB(91,81,58));
            line({pos(actual),y-4},{pos(actual),y+12},pale,3);line({pos(desired),y-3},{pos(desired),y+11},colour,1);
            label(left+barW+12,y-6,std::wstring(name)+L" "+std::to_wstring(int(actual*100+.5f))+L"%  / target "+std::to_wstring(int(desired*100+.5f))+L"%",colour);
        };
        meter(hudTop+76,game->draw(),game->target(),teal,crane()?L"TROLLEY":counterweight()?L"SUPPORT":rebound()?(splitRebound()?L"PRELOAD A":L"PRELOAD"):cascade()?L"LIGHT GATE":transfer()?L"LOWER":L"DRAW");
        if(counterweight()&&recipe.interlock)label(18,hudTop+95,std::wstring(recipe.liftRelay.mode==5?L"B->A":recipe.lightCounterweight?L"LIGHT":L"DENSE")+L" | sensor "+std::to_wstring(f.interlockSensorTicks)+L"/"+std::to_wstring(recipe.liftRelay.mode==5?recipe.liftRelay.dwellTicks:recipe.liftSensor.dwellTicks)+(f.interlockManual?L" MANUAL":f.interlockTripped?L" TRIPPED":L" WAITING")+L" | shelf "+std::to_wstring(int(f.interlockTravel*100))+L"% | platen "+std::to_wstring(f.interlockLow)+L"/"+std::to_wstring(tensile::liftPlatenCount(recipe)),muted);
        else if(counterweight())label(18,hudTop+95,L"Native truss / stocks: "+std::to_wstring(f.originalFound)+L" payload; "+std::to_wstring(f.stockFound[1])+L" ballast; "+std::to_wstring(f.broken)+L" broken links",muted);
        if(counterweight()&&recipe.liftRelay.mode)label(18,hudTop+110,L"B | "+std::wstring(recipe.liftRelay.mode==2?L"ISOLATED":f.relayManual?L"MANUAL":f.relayTripped?L"TRIPPED":L"WAITING")+L" "+(recipe.liftRelay.mode==5?L"MANUAL START":std::to_wstring(f.relaySensorTicks)+L"/"+std::to_wstring(recipe.liftRelay.dwellTicks))+L" | shelf "+std::to_wstring(int(f.relayTravel*100))+L"% | stock "+std::to_wstring(f.relayLow)+L"/"+std::to_wstring(tensile::liftRelayCount(recipe)),muted);
        if(rebound()&&!splitRebound())label(18,hudTop+95,L"Actual spring extension "+std::to_wstring(int(f.springExtension*1000))+L" mm  |  peak ram/stock "+std::to_wstring(int(f.peakRamSpeed*100))+L"/"+std::to_wstring(int(f.peakCargoSpeed*100))+L" cm/s",muted);
        if(crane()) meter(hudTop+101,game->lift(),game->liftTarget(),amber,L"HOIST");
        if(twoGrip()) meter(hudTop+101,game->lift(),game->liftTarget(),amber,splitRebound()?L"PRELOAD B":cascade()?L"DENSE GATE":L"LIFT");
        const int dwellY=hudTop+(expandedRelayHud?138:126);
        const int dwellW=barW;
        solid({left,dwellY,left+dwellW,dwellY+7},RGB(49,63,70));
        const int filled=int(dwellW*std::min(f.settleTicks,tensile::requiredSettledTicks)/tensile::requiredSettledTicks);
        solid({left,dwellY,left+filled,dwellY+7},teal);
        label(left+dwellW+12,dwellY-6,tensile::liftFreeform(recipe)?L"UNSCORED / manual reset | B "+std::wstring(recipe.liftRelay.stockProfile==0?L"rigid":recipe.liftRelay.stockProfile==1?L"heavy soft":L"brittle")+L" | broken links "+std::to_wstring(f.broken):L"REST DWELL "+std::to_wstring(f.settleTicks)+L"/"+std::to_wstring(tensile::requiredSettledTicks)+(canDraw()?L"  (not started)":L""),muted);
        button(l.buttons[0],primaryLabel(),primaryEnabled(),primaryEnabled());
        button(l.buttons[1],paused?L"RESUME":L"PAUSE");
        button(l.buttons[2],L"VIEW (C)");
        button(l.buttons[3],crane()?L"FIXED WALL":(cascade()||counterweight())?L"RIG (M)":L"CUT (X)",!crane(),(cascade()||counterweight()||crane())?false:cutaway);
        button(l.buttons[4],L"STRAIN (T)",true,showStrain);
        button(l.buttons[5],L"RETRY (R)");
        SelectObject(buf,normalFont);DeleteObject(font);
    }
    void paint(HWND hwnd) {
        RECT rect;GetClientRect(hwnd,&rect);PAINTSTRUCT ps;HDC dc=BeginPaint(hwnd,&ps);
        int w=rect.right,h=rect.bottom;if(w<=0||h<=0){EndPaint(hwnd,&ps);return;}
        HDC buf=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,w,h);
        auto old=SelectObject(buf,bitmap);render(buf,w,h);BitBlt(dc,0,0,w,h,buf,0,0,SRCCOPY);
        SelectObject(buf,old);DeleteObject(bitmap);DeleteDC(buf);EndPaint(hwnd,&ps);
    }
    bool capture(const std::filesystem::path& file,int w=1120,int h=780) {
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
        bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        HDC dc=CreateCompatibleDC(nullptr);void* bits=nullptr;HBITMAP bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
        if(!dc||!bm||!bits) return false;
        auto old=SelectObject(dc,bm);render(dc,w,h);GdiFlush();
        BITMAPFILEHEADER hd{};hd.bfType=0x4d42;hd.bfOffBits=sizeof(hd)+sizeof(BITMAPINFOHEADER);hd.bfSize=hd.bfOffBits+w*h*4;
        FILE* f=_wfopen(file.c_str(),L"wb");bool ok=false;
        if(f){ok=fwrite(&hd,sizeof hd,1,f)==1 && fwrite(&bi.bmiHeader,sizeof bi.bmiHeader,1,f)==1 && fwrite(bits,4,w*h,f)==size_t(w*h);fclose(f);}
        SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);return ok;
    }
};
LRESULT CALLBACK handle(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    if(message==WM_NCCREATE) SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    auto* v=reinterpret_cast<View*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(!v) return DefWindowProcW(hwnd,message,wp,lp);
    try {
        switch(message) {
        case WM_PAINT:v->paint(hwnd);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_GETMINMAXINFO: reinterpret_cast<MINMAXINFO*>(lp)->ptMinTrackSize={720,530};return 0;
        case WM_TIMER: {
            const auto now=std::chrono::steady_clock::now();
            v->carry+=std::min(.075,std::chrono::duration<double>(now-v->last).count());v->last=now;
            for(int i=0;i<4&&v->carry>=1./60;i++,v->carry-=1./60) v->step();
            v->carry=std::clamp(v->carry,0.,.025);InvalidateRect(hwnd,nullptr,FALSE);return 0;
        }
        case WM_KEYDOWN:
            v->key(UINT(wp),true,(lp&(1LL<<30))!=0); if(!v->dragging&&GetCapture()==hwnd) ReleaseCapture(); return 0;
        case WM_KEYUP:v->key(UINT(wp),false);return 0;
        case WM_LBUTTONDOWN: {
            RECT r{};GetClientRect(hwnd,&r);int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
            if(v->clickUi(x,y,r.right,r.bottom,hwnd)){if(GetCapture()==hwnd) ReleaseCapture();return 0;}
            if(v->beginDrag(x,y)) SetCapture(hwnd);return 0;
        }
        case WM_MOUSEMOVE:
            v->pointer={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            v->moveDrag(v->pointer.x,v->pointer.y);{TRACKMOUSEEVENT t{sizeof(TRACKMOUSEEVENT),TME_LEAVE,hwnd,0};TrackMouseEvent(&t);}return 0;
        case WM_MOUSELEAVE:v->pointer={-10000,-10000};return 0;
        case WM_MOUSEWHEEL:
            v->zoomBy(GET_WHEEL_DELTA_WPARAM(wp));if(GetCapture()==hwnd) ReleaseCapture();return 0;
        case WM_SETCURSOR:
            if(LOWORD(lp)==HTCLIENT){
                POINT p{};GetCursorPos(&p);ScreenToClient(hwnd,&p);
                RECT r{};GetClientRect(hwnd,&r);auto l=layout(r.right,r.bottom);
                bool clickable=v->hitGrip(p.x,p.y)>=0||contains(workshopButton(r.right),p.x,p.y);
                if(v->workshop){const int count=v->workshop->isRebound()?int(ReboundField::Count):int(LiftField::Count);const auto wl=workshopLayout(r.right,r.bottom,count);
                    clickable=contains(wl.open,p.x,p.y)||contains(wl.save,p.x,p.y)||contains(wl.restore,p.x,p.y)||contains(wl.cancel,p.x,p.y)||contains(wl.apply,p.x,p.y);
                    for(int i=0;i<count;++i)clickable|=contains(wl.minus[i],p.x,p.y)||contains(wl.plus[i],p.x,p.y);
                    SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(clickable?32649:32512)));return TRUE;
                }
                for(auto b:l.tabs) clickable|=contains(b,p.x,p.y);
                for(int i=0;i<int(l.buttons.size());i++) clickable|=contains(l.buttons[i],p.x,p.y)&&(i!=0||v->primaryEnabled());
                SetCursor(LoadCursorW(nullptr,MAKEINTRESOURCEW(clickable?32649:32512)));return TRUE;
            }break;
        case WM_LBUTTONUP:v->endDrag();if(GetCapture()==hwnd) ReleaseCapture();return 0;
        case WM_CAPTURECHANGED:v->endDrag();return 0;
        case WM_KILLFOCUS:v->focusLost();if(GetCapture()==hwnd) ReleaseCapture();return 0;
        case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;
        }
    } catch(const std::exception& e) {MessageBoxA(hwnd,e.what(),"TENSILE runtime error",MB_OK|MB_ICONERROR);DestroyWindow(hwnd);return 0;}
    return DefWindowProcW(hwnd,message,wp,lp);
}
int witness(View& v,const std::filesystem::path& out) {
    std::filesystem::create_directories(out);bool pass=true;
    auto check=[&](bool x,const char* label){std::printf("%s %s\n",x?"PASS":"FAIL",label);pass &= x;};
    auto tick=[&](int n){while(n--)v.step();};
    auto cap=[&](const wchar_t* s){check(v.capture(out/s),"actual offscreen renderer capture");};
    auto click=[&](UiAction action,int w=1120,int h=780){const auto b=layout(w,h).buttons[int(action)];return v.clickUi((b.left+b.right)/2,(b.top+b.bottom)/2,w,h);};
    cap(L"01-start.bmp");
    check(v.game->frame().originalFound==27&&v.game->frame().settleTicks==0,"fresh actual original stock and zero dwell");
    check(!v.beginDrag(v.handle.x+v.gripRadius()+5,v.handle.y),"pick radius matches visible ring");
    auto resetZoom=v.zoom;v.zoomBy(120);check(v.zoom>resetZoom&&!v.handleVisible,"zoom invalidates stale screen grip");v.zoom=resetZoom;
    check(v.capture(out/L"01b-compact.bmp",704,491),"compact first-play layout captured");
    cap(L"01c-start-1120.bmp");
    check(click(UiAction::Pause)&&v.paused,"visible Pause button pauses");
    check(click(UiAction::Primary)&&!v.paused,"visible primary resume button");
    check(!v.beginDrag(1,1),"outside handle rejected");
    tick(70);cap(L"02-settled.bmp");
    check(v.beginDrag(v.handle.x,v.handle.y),"physical on-screen handle picked");
    int y=v.originY;v.moveDrag(v.originX,y+int(v.dragScale*1.0f+.5f));v.endDrag();
    tick(240);check(std::abs(v.game->draw()-1)<.01f&&v.game->frame().inside==0&&v.game->frame().cargo.x>.27f&&v.game->frame().cargo.x<.52f,"absolute drag draws and holds cargo at interlock");
    cap(L"03-drawn.bmp");
    v.key('C',true);cap(L"04-oblique.bmp");v.key('C',true);cap(L"05-side.bmp");v.key('C',true);
    v.key(VK_SPACE,true);tick(490);check(v.game->frame().result==Result::Seated&&v.game->frame().inside==27,"release through real physical rib and seated goal");cap(L"06-seated.bmp");
    v.key('R',true);check(v.game->draw()==0&&v.game->frame().inside==0&&v.game->frame().result==Result::Ready,"retry exact starting goal state");
    tick(70);v.key(VK_DOWN,true);tick(40);v.key(VK_SHIFT,true);tick(20);v.key(VK_DOWN,false);v.key(VK_SHIFT,false);tick(80);
    check(std::abs(v.game->draw()-.46f)<.01f,"held normal + fine keyboard rate");
    const float before=v.game->draw();v.key(VK_DOWN,true);v.focusLost();tick(120);
    check(v.paused&&v.game->draw()==before&&!v.down&&!v.dragging,"focus loss pauses and clears held input");cap(L"07-paused.bmp");
    check(std::wstring(v.primaryLabel())==L"RESUME (P)","paused primary action is explicit");
    v.key(VK_ESCAPE,true);tick(90);check(!v.paused&&v.game->draw()==before,"Escape resumes without stale input");
    v.key(VK_ESCAPE,true);check(v.paused,"Escape pauses instead of closing");
    check(click(UiAction::Primary)&&!v.paused,"resume keeps exact attempt");
    v.key('R',true);tick(70);cap(L"08-reset.bmp");check(v.beginDrag(v.handle.x,v.handle.y),"handle picks after camera and retry");v.moveDrag(v.originX,v.originY+int(v.dragScale*1.55f+.5f));v.endDrag();tick(260);
    check(v.game->frame().result==Result::Torn&&v.game->frame().broken>12,"overdraw physically tears weave");cap(L"09-torn.bmp");
    { unsigned torn=0; for(auto b:v.game->brokenMask()) torn+=std::popcount(b); check(torn==v.game->frame().broken&&torn>12,"actual broken-link mask matches solver broken count"); }
    check(v.game->stats().badParticles==0,"no numerically bad particles");
    {auto b=layout(1120,780).tabs[1];check(v.clickUi((b.left+b.right)/2,(b.top+b.bottom)/2,1120,780)&&v.bridge()&&v.game->frame().result==Result::Ready&&v.game->seamLinks()==63,"clickable chamber tab selects distinct fracture bridge");}
    tick(70);cap(L"10-bridge-start.bmp");check(v.game->frame().seamBroken==0&&v.game->frame().cargo.y>1.f,"bridge initially supports cargo");
    check(v.beginDrag(v.handle.x,v.handle.y),"bridge horizontal drag picks rendered handle");
    v.moveDrag(v.originX+int(v.dragScale*.15f+.5f),v.originY);v.endDrag();tick(220);
    check(v.game->frame().seamBroken==0&&v.game->frame().cargo.y>1.f,"underdraw leaves physical bridge intact");
    check(click(UiAction::Primary),"lock button accepts the attempt without granting success");tick(490);
    check(v.game->frame().result==Result::Missed&&v.game->frame().inside==0&&v.game->frame().settleTicks==0&&!v.game->frame().restQualified,"underdraw remains missed and zero qualifying dwell");cap(L"11-bridge-missed.bmp");
    v.key('R',true);tick(70);cap(L"12-bridge-reset.bmp");
    check(v.beginDrag(v.handle.x,v.handle.y),"bridge drag after reset");v.moveDrag(v.originX+int(v.dragScale*.65f+.5f),v.originY);v.endDrag();tick(50);cap(L"13-bridge-fracture.bmp");tick(170);
    check(v.game->frame().seamBroken==63&&v.game->frame().broken==63&&v.game->frame().inside==27,"seam alone fractures and lowers actual cargo");
    check(v.game->frame().result==Result::Drawing&&v.game->frame().restQualified&&v.game->frame().settleTicks==0&&std::wstring(v.primaryLabel())==L"LOCK (SPACE)","27/27 at rest before lock is occupancy not completion");
    cap(L"13b-in-catcher-not-locked.bmp");
    check(click(UiAction::Primary)&&v.game->frame().result==Result::Released,"visible lock starts actual acceptance");
    tick(1);check(v.game->frame().settleTicks==1&&v.game->frame().result==Result::Released,"one qualifying tick cannot complete");
    cap(L"13c-locked-settling.bmp");
    tick(19);check(v.game->frame().result==Result::Seated&&v.game->frame().speed<.18f&&v.game->frame().settleTicks==tensile::requiredSettledTicks,"stable lower catch qualified only after 20 ticks");cap(L"14-bridge-seated.bmp");
    v.key('C',true);cap(L"15-bridge-angle.bmp");
    check(v.game->stats().badParticles==0,"bridge native particles finite");
    v.key('1',true);check(!v.bridge()&&v.game->frame().result==Result::Ready&&v.game->scene().pos.size()==1279,"original sling exact scene restored on switch");
    v.key('2',true);check(v.bridge()&&v.game->frame().seamBroken==0&&v.game->frame().inside==0&&v.game->scene().pos.size()==2104,"bridge exact starting state restored on switch");
    v.key('3',true);check(v.transfer(),"third chamber selected");
    tick(70);cap(L"16-transfer-start.bmp");
    check(!v.beginDrag(1,1)&&!v.liftSelected,"missed pointer does not change selected grip");
    v.key('A',true);v.key('E',true);tick(24);v.key('A',false);v.key('E',false);tick(25);
    check(v.game->lift()>.20f&&v.game->draw()>.20f,"dedicated held keys move both real grips simultaneously");
    v.key(VK_SHIFT,true);v.key('D',true);v.key('Q',true);tick(20);v.key('D',false);v.key('Q',false);v.key(VK_SHIFT,false);tick(25);
    check(v.game->lift()>.15f&&v.game->lift()<.20f&&v.game->draw()>.15f&&v.game->draw()<.20f,"fine direct reverse control");
    v.key('A',true);v.key('E',true);v.focusLost();v.key('P',true);tick(30);
    check(!v.liftUp&&!v.lowerDown&&v.game->liftTarget()<.20f&&v.game->target()<.20f,"focus loss clears both held channels");
    v.key('R',true);tick(70);cap(L"16b-transfer-reset.bmp");
    check(v.beginDrag(v.liftHandle.x,v.liftHandle.y),"actual independent lift handle");
    v.moveDrag(v.originX,v.originY-int(v.dragScale+1));v.endDrag();tick(100);
    check(v.game->lift()>.99f&&v.game->draw()==0&&v.game->frame().inside==0,"lift alone retains upper cargo");
    cap(L"17-transfer-lift.bmp");
    v.key(VK_SPACE,true);tick(490);
    check(v.game->frame().result==Result::Missed&&v.game->frame().broken==0,"single grip fails without tearing");
    const auto stuck=v.game->frame();const auto frozen=v.game->particles();
    check(std::wstring(v.primaryLabel())==L"REOPEN (U)"&&click(UiAction::Primary),"visible reopen action available after intact miss");
    const auto& reopened=v.game->particles();
    bool exact=frozen.size()==reopened.size();
    for(size_t i=0;i<frozen.size()&&exact;++i)
        exact=frozen[i].id==reopened[i].id&&frozen[i].position.x==reopened[i].position.x&&frozen[i].position.y==reopened[i].position.y&&frozen[i].position.z==reopened[i].position.z;
    check(v.game->frame().result==Result::Drawing&&exact&&v.game->lift()>.99f&&v.game->draw()==0&&v.game->frame().broken==stuck.broken,"intact miss reopens exact native state without reset");
    v.key('E',true);tick(100);v.key('E',false);tick(160);v.key(VK_SPACE,true);tick(100);
    check(v.game->frame().result==Result::Seated&&v.game->frame().inside==27&&v.game->frame().broken==0,"recovered missed attempt using direct lower grip");
    cap(L"17b-transfer-recovered.bmp");
    check(!v.primaryEnabled()&&click(UiAction::Primary)&&v.game->frame().result==Result::Seated,"completed transfer primary disabled");
    v.key('U',true);check(v.game->frame().result==Result::Seated,"completed transfer cannot reopen");
    v.key('R',true);tick(70);cap(L"18-transfer-reset.bmp");
    check(v.game->lift()==0&&v.game->draw()==0,"both grips reset");
    check(v.beginDrag(v.liftHandle.x,v.liftHandle.y),"lift picks after retry");
    v.moveDrag(v.originX,v.originY-int(v.dragScale+1));v.endDrag();tick(100);
    cap(L"19-transfer-staged.bmp");
    check(v.beginDrag(v.handle.x,v.handle.y),"independent lower grip picks");
    v.moveDrag(v.originX,v.originY+int(v.dragScale+1));v.endDrag();tick(35);cap(L"20-transfer-falling.bmp");tick(125);
    v.key(VK_SPACE,true);tick(100);
    check(v.game->frame().result==Result::Seated&&v.game->frame().inside==27&&v.game->frame().broken==0,"both physical grips convey intact cargo to lower catch");
    check(v.game->stats().badParticles==0,"transfer native particles finite");
    cap(L"21-transfer-seated.bmp");
    const auto seated=v.game->frame();
    v.key('X',true);cap(L"22-transfer-full-wall.bmp");v.key('X',true);v.key('C',true);cap(L"23-transfer-cutaway-angle.bmp");
    check(v.cutaway&&v.game->frame().inside==seated.inside&&v.game->frame().broken==seated.broken&&v.game->frame().result==seated.result,"cutaway and camera are view-only");
    return pass?0:1;
}
int coupledRecipeViewWitness(View& v,const std::filesystem::path& out) {
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* label){std::printf("%s %s\n",yes?"PASS":"FAIL",label);ok&=yes;};
    auto& q=*v.game;const auto initial=q.particles();
    const auto rows=q.recipe().reboundLayout.couplerRows;
    const unsigned count=2*std::popcount(unsigned(rows));
    auto actualIntact=[&](){const auto bits=q.brokenMask();const auto& scene=q.scene();unsigned live=0;
        for(size_t i=0;i<scene.links.size();++i)if(tensile::reboundCouplerLink(scene,scene.links[i])&&!(bits[i/32]&(1u<<(i%32))))++live;return live;};
    check(v.splitRebound()&&rows==85&&tensile::reboundSpringMask(q.recipe(),1)==0&&actualIntact()==count,
        "authored split Rebound and eight real couplers loaded");
    check(v.capture(out/L"01-authored-coupler.bmp",1120,780),"actual native authored coupler capture");
    v.key('S',true);for(int i=0;i<65;++i)v.step();v.key('S',false);
    for(int i=0;i<120;++i)v.step();const auto before=q.frame();
    check(std::abs(q.draw()-.65f)<.002f&&q.lift()==0&&before.couplerIntact==count&&!before.broken,
        "ordinary A draw with B not driven and couplers intact");
    check(v.capture(out/L"02-coupler-draw.bmp",1120,780),"actual held coupler capture");
    v.key(VK_SPACE,true);float excursion=0;
    for(int i=0;i<535;++i){v.step();excursion=std::max(excursion,std::abs(q.frame().ramCenterX[1]-before.ramCenterX[1]));if(int(q.frame().result)>=int(Result::Seated))break;}
    const auto f=q.frame();
    std::printf("view B excursion=%.6f caught=%u/%u couplers=%u bad=%u\n",excursion,f.lower[0],f.lower[1],f.couplerIntact,q.stats().badParticles);
    check(excursion>.25f&&f.couplerIntact==count&&!q.stats().badParticles&&f.originalFound==550&&q.lift()==0,
        "physical movement reaches undriven B; not a stock-recovery claim");
    check(v.capture(out/L"03-coupler-result.bmp",1120,780),"actual native result capture");
    v.key('R',true);const auto& reset=q.particles();bool exact=reset.size()==initial.size();
    for(size_t i=0;i<reset.size()&&exact;++i)exact=reset[i].id==initial[i].id&&reset[i].position.x==initial[i].position.x&&reset[i].position.y==initial[i].position.y&&reset[i].position.z==initial[i].position.z;
    check(exact&&q.draw()==0&&q.lift()==0&&actualIntact()==count&&!q.frame().broken,"exact authored reset");
    return ok?0:1;
}
int recipeWitness(View& v,const std::filesystem::path& out) {
    if(v.rebound())return coupledRecipeViewWitness(v,out);
    std::filesystem::create_directories(out);
    bool pass=true;auto check=[&](bool x,const char* label){std::printf("%s %s\n",x?"PASS":"FAIL",label);pass &=x;};
    auto show=[&](const char* phase){const auto& f=v.game->frame();std::printf("%s state=%d cargo=%u/%u xyz=(%.3f %.3f %.3f) links=%u depth=%u speed=%.3f gpu_ms=%.3f\n",phase,int(f.result),f.inside,v.game->cargoCount(),f.cargo.x,f.cargo.y,f.cargo.z,f.broken,f.settleTicks,f.speed,v.game->stats().gpuMs);};
    auto tick=[&](int n){while(n--)v.step();};
    auto cap=[&](const wchar_t* name){check(v.capture(out/name),"actual authored scene capture");};
    auto minNet=[&](){float y=1000;for(const auto& p:v.game->particles())if(p.material==7)y=std::min(y,p.position.y);return y;};
    const auto& q=v.game->recipe();const auto& s=v.game->scene();const uint32_t goal=v.game->cargoCount();
    std::printf("recipe=%s particles=%zu links=%zu cargo=%u native_second_net=%d substeps=%d\n",q.name.c_str(),s.pos.size(),s.links.size(),goal,q.catchNet,s.substeps);
    // This particular witness qualifies the authored transfer/catch fixture in the repo.
    check(q.kind==Chamber::Transfer&&q.catchNet&&goal==64,"file loaded the enlarged dual-net transfer recipe");
    const auto initial=v.game->particles();
    unsigned netCount=0;for(const auto& p:initial)if(p.material==7)++netCount;
    check(netCount==unsigned(q.netX*q.netZ)&&s.links.size()>2285,"actual secondary pinned/linked net and larger physical stock");
    cap(L"01-authored-initial.bmp");
    tick(70);const float emptyNetY=minNet();show("settled empty net");
    v.key('A',true);tick(100);v.key('A',false);tick(160);
    show("lift-only before lock");
    v.key(VK_SPACE,true);tick(500);
    show("lift-only locked");
    check(v.game->frame().result==Result::Missed&&v.game->frame().inside==0&&v.game->frame().settleTicks==0&&v.game->frame().broken==0,"negative: one actual grip does not deliver cargo");
    cap(L"02-authored-missed.bmp");
    v.key('R',true);
    const auto& reset=v.game->particles();
    bool exact=reset.size()==initial.size();
    for(size_t i=0;i<reset.size()&&exact;i++)exact=reset[i].id==initial[i].id&&reset[i].position.x==initial[i].position.x&&reset[i].position.y==initial[i].position.y&&reset[i].position.z==initial[i].position.z;
    check(exact&&v.game->frame().originalFound==goal&&v.game->frame().broken==0,"reset restores exact authored particle positions/IDs and original stock");
    tick(70);v.key('A',true);tick(100);v.key('A',false);tick(40);
    v.key('E',true);tick(100);v.key('E',false);tick(35);cap(L"03-authored-moving.bmp");tick(180);
    show("two grips pre-lock");cap(L"04-authored-prelock.bmp");
    v.key(VK_SPACE,true);tick(500);
    show("two grips locked");
    std::printf("receiver net min y empty %.4f loaded %.4f\n",emptyNetY,minNet());
    check(v.game->frame().inside==goal&&v.game->frame().result==Result::Seated&&v.game->frame().broken==0&&v.game->frame().settleTicks==tensile::requiredSettledTicks,"positive: real larger stock rests in authored catch after lock");
    check(minNet()<emptyNetY-.002f,"receiving net deflects under actual delivered load");
    check(v.game->stats().badParticles==0,"authored native solver has no numerically bad particles");
    cap(L"05-authored-finished.bmp");
    return pass?0:1;
}
int reboundWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool x,const char* n){std::printf("%s %s\n",x?"PASS":"FAIL",n);ok&=x;};
    std::vector<float> gpuMs,wallMs;
    auto tick=[&](int n){while(n--){
        const bool active=v.game->frame().result==Result::Released;
        const auto t0=std::chrono::steady_clock::now();v.step();
        if(active){wallMs.push_back(std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-t0).count());gpuMs.push_back(v.game->stats().gpuMs);}
    }};
    auto cap=[&](const wchar_t* n){check(v.capture(out/n),"actual rebound native renderer capture");};
    auto show=[&](const char* name){const auto& f=v.game->frame();std::printf("%s result=%d ram_x=%.3f spring_extension=%.3f fuses=%u seam=%u stock_x=%.3f in=%u speed=%.3f peak_cargo=%.3f dwell=%u bad=%u gpu_ms=%.3f\n",name,int(f.result),f.ramX,f.springExtension,f.latchBroken,f.targetBroken,f.cargo.x,f.inside,f.speed,f.peakCargoSpeed,f.settleTicks,v.game->stats().badParticles,v.game->stats().gpuMs);};
    v.selectTab(0);const auto tab=layout(704,491).tabs[4];
    check(v.clickUi((tab.left+tab.right)/2,(tab.top+tab.bottom)/2,704,491)&&v.rebound(),"compact fifth tab selects actual rebound chamber");
    check(v.capture(out/L"00-rebound-compact.bmp",704,491),"compact rebound controls and scene captured");
    const auto& s=v.game->scene();const auto initial=v.game->particles();
    const auto dynamicCount=std::count_if(s.phase.begin(),s.phase.end(),[](uint32_t p){return (p&kFlagPinned)==0;});
    std::printf("free dynamic particles=%zu of %zu (pinned includes driven latch)\n",size_t(dynamicCount),s.pos.size());
    std::printf("rebound particles=%zu links=%zu substeps=%d stock=%u\n",s.pos.size(),s.links.size(),s.substeps,v.game->cargoCount());
    check(v.rebound()&&s.pos.size()==3960&&s.links.size()==24683&&v.game->cargoCount()==275,"actual full-sized native fixture");
    cap(L"01-rebound-start.bmp");
    v.game->setDraw(1);tick(120);show("held full");cap(L"02-rebound-preloaded.bmp");
    const auto pre=v.game->frame();tick(200);show("held full no release");
    check(pre.springExtension>.45f&&v.game->frame().springExtension>.45f&&v.game->frame().broken==0&&std::abs(v.game->frame().ramX-pre.ramX)<.01f&&std::abs(v.game->frame().cargo.x-pre.cargo.x)<.01f,"held contrast: stored extension, no release, no tear or transferred stock");
    v.key('R',true);const auto& reset=v.game->particles();
    bool exact=reset.size()==initial.size();for(size_t i=0;i<reset.size()&&exact;i++)exact=reset[i].id==initial[i].id&&reset[i].position.x==initial[i].position.x&&reset[i].position.y==initial[i].position.y&&reset[i].position.z==initial[i].position.z;
    check(exact&&v.game->frame().broken==0,"reset restores exact native initial scene");
    v.game->setDraw(.20f/.75f);tick(120);v.key(VK_SPACE,true);tick(500);show("short draw");
    check(v.game->frame().result==Result::Missed&&v.game->frame().latchBroken==168&&v.game->frame().targetBroken<404&&v.game->frame().inside==0&&v.game->frame().settleTicks==0,"short draw opens latch but cannot cause complete breach/recovery");cap(L"03-rebound-short.bmp");
    v.key('R',true);cap(L"04-rebound-retry.bmp");
    check(v.beginDrag(v.handle.x,v.handle.y),"actual left-directed latch handle picks");
    v.moveDrag(v.originX-int(v.dragScale+1.f),v.originY);v.endDrag();
    tick(120);show("full drag");check(v.game->draw()>.99f&&v.game->frame().broken==0,"full UI drag builds tension without early failure");cap(L"05-rebound-full.bmp");
    gpuMs.clear();wallMs.clear();
    const auto before=v.game->frame();const auto button=layout(1120,780).buttons[0];
    check(v.clickUi((button.left+button.right)/2,(button.top+button.bottom)/2,1120,780)&&v.game->frame().result==Result::Released,"primary action releases strained native latch");
    tick(1);show("release+1");const auto first=v.game->frame();
    check(first.latchBroken==168&&first.targetBroken==0&&first.ramX>before.ramX+.20f&&first.springExtension<before.springExtension,"latch snaps first; real elastic relaxation accelerates ram before seam fracture");
    tick(3);show("release+4");check(v.game->frame().targetBroken>0,"seam fracture follows real ram movement");cap(L"06-rebound-impact.bmp");
    tick(30);show("release+34");check(v.game->frame().targetBroken==404&&v.game->frame().peakCargoSpeed>.5f,"all sacrificial seam links sever and stock accelerates by physical contacts");cap(L"07-rebound-breach.bmp");
    tick(500);show("release finished");
    check(v.game->frame().result==Result::Seated&&v.game->frame().originalFound==275&&v.game->frame().inside==275&&v.game->frame().settleTicks==tensile::requiredSettledTicks&&v.game->frame().broken==572&&v.game->stats().badParticles==0,"successful full breach recovers all original stock with actual resting dwell, zero collateral and finite particles");
    auto quantile=[](std::vector<float> v,float q){std::sort(v.begin(),v.end());return v.empty()?0.f:v[size_t((v.size()-1)*q)];};
    std::printf("released active ticks=%zu solver_ms_p50=%.3f solver_ms_p95=%.3f native_step_wall_ms_p50=%.3f native_step_wall_ms_p95=%.3f (not renderer FPS)\n",gpuMs.size(),quantile(gpuMs,.5f),quantile(gpuMs,.95f),quantile(wallMs,.5f),quantile(wallMs,.95f));
    cap(L"08-rebound-complete.bmp");
    return ok?0:1;
}
int twinReboundWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool x,const char* n){std::printf("%s %s\n",x?"PASS":"FAIL",n);ok&=x;};
    auto run=[&](int mode,float stroke){
        check(v.game->recipe().reboundMode==mode&&v.game->cargoCount()==550&&v.game->scene().pos.size()==7920,
              "M selects actual dual-sized rig");
        check(v.capture(out/(mode==1?(stroke<.99f?L"01-twin-start.bmp":L"03-overdraw-start.bmp"):(stroke<.99f?L"05-isolated-start.bmp":L"07-isolated-full-start.bmp")),1120,780),"dual chamber native capture");
        if(mode==1&&stroke<.99f)check(v.capture(out/L"00-twin-compact.bmp",704,491),"compact shared draw chamber capture");
        auto initial=v.game->particles();
        v.game->setDraw(stroke);for(int i=0;i<120;++i)v.step();
        check(std::abs(v.game->draw()-stroke)<.001f&&v.game->frame().broken==0,"full shared draw, no premature break");
        check(v.game->frame().stockFound[0]==275&&v.game->frame().stockFound[1]==275,"both separate original inventories retained");
        v.key(VK_SPACE,true);
        for(int i=0;i<535;++i)v.step();
        const auto f=v.game->frame();
        for(unsigned b=0;b<2;++b){float x=0,y=0,z=0;unsigned n=0;for(auto a:v.game->particles())if(a.source==1&&a.material==1&&unsigned(a.id>3960)==b){x+=a.position.x;y+=a.position.y;z+=a.position.z;++n;}std::printf("stroke=%.2f bay=%u mean=(%.3f %.3f %.3f) count=%u\n",stroke,b,x/n,y/n,z/n,n);}
        std::printf("mode=%d result=%d bays=%u/%u fuses=%u seams=%u broken=%u stock=%u ramPeak=%.3f cargoPeak=%.3f bad=%u dwell=%u\n",mode,int(f.result),f.lower[0],f.lower[1],f.latchBroken,f.targetBroken,f.broken,f.originalFound,f.peakRamSpeed,f.peakCargoSpeed,v.game->stats().badParticles,f.settleTicks);
        check(f.originalFound==550&&v.game->stats().badParticles==0,"all finite original stock survives");
        if(mode==1&&stroke<.99f||mode==2&&stroke>=.99f)check(f.lower[0]==275,"near powered bay physically receives all stock");
        if(mode==2&&stroke<.99f)check(f.lower[0]>0&&f.lower[0]<275,"matched disconnected draw still moves near stock but spills some");
        if(mode==1&&stroke<.99f)check(f.result==Result::Seated&&f.lower[1]==275&&f.targetBroken==808&&f.latchBroken==336&&f.broken==1144&&f.settleTicks==tensile::requiredSettledTicks,"both powered bays complete; no collateral fracture");
        else if(mode==1)check(f.result==Result::Missed&&f.inside<550&&f.targetBroken==808,"overdraw can breach both curtains but spill original stock");
        else check(f.result==Result::Missed&&f.lower[1]==0&&f.targetBroken==404&&f.broken==f.targetBroken+f.latchBroken,"disconnected far bank remains empty; only powered seam fractures");
        check(v.capture(out/(mode==1?(stroke<.99f?L"02-twin-complete.bmp":L"04-overdraw-result.bmp"):(stroke<.99f?L"06-isolated-result.bmp":L"08-isolated-full-result.bmp")),1120,780),"dual result native capture");
        v.key('R',true);const auto& reset=v.game->particles();
        bool exact=reset.size()==initial.size();for(size_t i=0;i<reset.size()&&exact;i++)exact=reset[i].id==initial[i].id&&reset[i].position.x==initial[i].position.x&&reset[i].position.y==initial[i].position.y&&reset[i].position.z==initial[i].position.z;
        check(exact&&v.game->frame().broken==0,"reset restores exact dual topology");
    };
    v.selectTab(4);v.key('M',true);run(1,.85f);run(1,1.f);v.key('M',true);run(2,.85f);run(2,1.f);
    v.key('M',true);check(v.game->recipe().reboundMode==3&&v.game->scene().grips.size()==2,"independent mode available");v.key('M',true);check(v.game->recipe().reboundMode==0&&v.game->scene().pos.size()==3960,"original Rebound still selectable via M");
    return ok?0:1;
}
int splitReboundWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* msg){std::printf("%s %s\n",yes?"PASS":"FAIL",msg);ok&=yes;};
    v.selectTab(4);v.key('M',true);v.key('M',true);v.key('M',true);
    check(v.splitRebound()&&v.game->scene().grips.size()==2,"fourth mode selects genuine separate actuators");
    auto initial=v.game->particles();
    auto run=[&](float a,float b,const wchar_t* tag,bool both){
        if(a>0)v.key('S',true);for(int i=0;i<65;++i)v.step();v.key('S',false);
        check(std::abs(v.game->target()-a)<.002f&&v.game->liftTarget()==0,"normal input changes A only");
        v.key(VK_TAB,true);v.key('S',true);for(int i=0;i<int(b*100+.5f);++i)v.step();v.key('S',false);
        for(int i=0;i<120;i++)v.step();
        auto& q=*v.game;
        check(std::abs(q.draw()-a)<.002f&&std::abs(q.lift()-b)<.002f&&q.frame().broken==0,"independent actual preload without premature break");
        float ax=0,bx=0;unsigned an=0,bn=0;
        for(auto x:q.particles())if(x.material==5){if(x.id<=3960){ax+=x.position.x;++an;}else{bx+=x.position.x;++bn;}}
        check(an==168&&bn==168&&std::abs(ax/an-bx/bn-(b-a)*.75f)<.002f,"actual separate native lug displacement");
        check(v.capture(out/(std::wstring(tag)+L"-draw.bmp"),704,491),"compact separate controls native capture");
        check(v.hitGrip(v.handle.x,v.handle.y)==0&&v.hitGrip(v.liftHandle.x,v.liftHandle.y)==1,"both actual grip rings individually pickable");
        const auto pick=v.liftHandle;const float original=q.liftTarget();
        const bool grabbed=v.beginDrag(pick.x,pick.y);v.moveDrag(pick.x-8,pick.y);
        check(grabbed&&q.liftTarget()>original&&std::abs(q.target()-a)<.002f,"mouse drag only changes matching B target");
        v.moveDrag(pick.x,pick.y);v.endDrag();check(q.liftTarget()==original,"same mouse position restores target before any solver tick");
        v.key(VK_SPACE,true);v.key('W',true);for(int i=0;i<535;++i)v.step();v.key('W',false);
        const auto f=q.frame();
        std::printf("A=%.2f B=%.2f result=%d A/B=%u/%u fuses=%u seams=%u bad=%u dwell=%u\n",a,b,int(f.result),f.lower[0],f.lower[1],f.latchBroken,f.targetBroken,q.stats().badParticles,f.settleTicks);
        check(q.draw()==q.target()&&q.lift()==q.liftTarget()&&std::abs(q.draw()-a)<.002f&&std::abs(q.lift()-b)<.002f,"common release freezes both actuators despite later input");
        check(f.originalFound==550&&f.stockFound[0]==275&&f.stockFound[1]==275&&q.stats().badParticles==0,"all original stock retained");
        if(both)check(f.result==Result::Seated&&f.lower[0]==275&&f.lower[1]==275&&f.targetBroken==808&&f.broken==1144&&f.settleTicks==20,"different independent draw values physically recover both stocks");
        else check(f.result==Result::Missed&&f.lower[0]==0&&f.lower[1]==275&&f.targetBroken>=404&&f.targetBroken<808,"unloaded A misses while B physically succeeds");
        check(v.capture(out/(std::wstring(tag)+L"-result.bmp"),1120,780),"result native capture");
        v.key('R',true);v.liftSelected=false;
        const auto& reset=q.particles();bool exact=reset.size()==initial.size();
        for(size_t i=0;i<reset.size()&&exact;i++)exact=reset[i].id==initial[i].id&&reset[i].position.x==initial[i].position.x&&reset[i].position.y==initial[i].position.y&&reset[i].position.z==initial[i].position.z;
        check(exact&&q.draw()==0&&q.lift()==0&&q.frame().broken==0,"reset restores both actuators and all native positions");
    };
    run(.65f,.85f,L"01-split",true);run(0.f,.85f,L"02-unloaded",false);
    return ok?0:1;
}
int cascadeWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool x,const char* n){std::printf("%s %s\n",x?"PASS":"FAIL",n);ok&=x;};
    std::vector<float> gpuMs,wallMs;bool measure=false;
    auto tick=[&](int n){while(n--){
        const bool active=measure&&v.game->frame().result!=Result::Seated&&v.game->frame().result!=Result::Missed&&v.game->frame().result!=Result::Torn;
        const auto t0=std::chrono::steady_clock::now();v.step();
        if(active){wallMs.push_back(std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-t0).count());gpuMs.push_back(v.game->stats().gpuMs);}
    }};
    auto cap=[&](const wchar_t* n){check(v.capture(out/n),"actual cascade native renderer capture");};
    auto show=[&](const char* n){const auto& f=v.game->frame();std::printf("%s state=%d gates=%.3f/%.3f up=%u/%u low=%u/%u held=%u/%u floorEver=%u/%u out=%u/%u minY=%.3f/%.3f centerY=%.3f/%.3f nets=%.3f/%.3f seam=%u broken=%u speed=%.3f dwell=%u bad=%u gpu_ms=%.3f\n",n,int(f.result),v.game->draw(),v.game->lift(),f.upper[0],f.upper[1],f.lower[0],f.lower[1],f.heldAbove[0],f.heldAbove[1],f.floorEver[0],f.floorEver[1],f.outside[0],f.outside[1],f.stockMinY[0],f.stockMinY[1],f.stockCenterY[0],f.stockCenterY[1],f.upperNetMinY,f.lowerNetMinY,f.seamBroken,f.broken,f.speed,f.settleTicks,v.game->stats().badParticles,v.game->stats().gpuMs);};
    v.selectTab(0);const auto tab=layout(704,491).tabs[5];check(v.clickUi((tab.left+tab.right)/2,(tab.top+tab.bottom)/2,704,491)&&v.cascade(),"compact sixth tab selects actual cascade chamber");
    check(v.capture(out/L"00-cascade-compact.bmp",704,491),"compact actual world and all controls");
    const auto scenePos=v.game->scene().pos;const auto sceneLinks=v.game->scene().links;const auto sceneGroups=v.game->scene().groupStart;const auto original=v.game->particles();
    const auto& s=v.game->scene();const auto dynamicCount=std::count_if(s.phase.begin(),s.phase.end(),[](uint32_t p){return (p&kFlagPinned)==0;});
    std::printf("cascade particles=%zu unpinned=%zu links=%zu groups=%zu seams=%u stock=%u\n",s.pos.size(),size_t(dynamicCount),s.links.size(),s.groupStart.size()-1,v.game->seamLinks(),v.game->cargoCount());
    check(s.pos.size()==12666&&s.links.size()==49290&&v.game->seamLinks()==213&&v.game->cargoCount()==1856,"actual dual large woven nets and independent original stocks");cap(L"01-cascade-start.bmp");
    tick(70);show("both held");check(v.game->frame().heldAbove[0]==320&&v.game->frame().heldAbove[1]==1536&&v.game->frame().broken==0,"closed physical gates hold both loads above both nets");
    check(v.beginDrag(v.handle.x,v.handle.y),"light gate visible grip selected");
    v.moveDrag(v.originX,v.originY+int(v.dragScale+1.f));v.endDrag();tick(220);show("light only");cap(L"02-light-upper-intact.bmp");
    auto light=v.game->frame();
    check(light.upper[0]==320&&light.heldAbove[1]==1536&&light.seamBroken==0&&light.floorEver[0]==0&&v.game->draw()>.99f&&v.game->lift()<.01f,"only light gate retracted: primary retains all 320, second stock still held, no seam fracture");
    const float netBefore=light.lowerNetMinY;
    check(v.beginDrag(v.liftHandle.x,v.liftHandle.y)&&v.liftSelected,"independent dense gate selected");v.moveDrag(v.originX,v.originY+int(v.dragScale+1.f));v.endDrag();measure=true;
    tick(40);show("dense release / impending failure");cap(L"03-cascade-failure.bmp");tick(15);
    check(v.game->frame().seamBroken>0&&v.game->frame().originalFound==1856,"real heavy gravity load causes sacrificial seam fracture; no stock deleted");
    const auto ac=layout(1120,780).buttons[0];check(v.clickUi((ac.left+ac.right)/2,(ac.top+ac.bottom)/2,1120,780)&&v.game->frame().result==Result::Released,"visible assess starts actual qualification");
    tick(100);show("safety catch moving");cap(L"04-safety-catch.bmp");tick(740);measure=false;show("safety catch final");cap(L"05-safety-settled.bmp");
    auto fin=v.game->frame();
    check(fin.seamBroken==213&&fin.broken==213&&fin.lower[0]==320&&fin.lower[1]==1536&&fin.floorEver[0]+fin.floorEver[1]==0&&fin.outside[0]+fin.outside[1]==0&&fin.originalFound==1856&&fin.result==Result::Seated&&fin.settleTicks==tensile::requiredSettledTicks,"full overload parts weak seam, both original loads recover in lower net without entering 8cm floor band and settle");
    check(fin.lowerNetMinY<netBefore-.06f&&v.game->stats().badParticles==0,"real receiving net deflects under load; no numerical failures");
    auto quantile=[](std::vector<float> v,float q){std::sort(v.begin(),v.end());return v.empty()?0.f:v[size_t((v.size()-1)*q)];};
    std::printf("overload measured active ticks=%zu solver_p50_ms=%.3f solver_p95_ms=%.3f native_wall_p50_ms=%.3f native_wall_p95_ms=%.3f (not renderer FPS)\n",gpuMs.size(),quantile(gpuMs,.5f),quantile(gpuMs,.95f),quantile(wallMs,.5f),quantile(wallMs,.95f));
    v.key('R',true);const auto& reset=v.game->particles();
    bool exact=reset.size()==original.size();for(size_t i=0;i<reset.size()&&exact;i++)exact=reset[i].id==original[i].id&&reset[i].position.x==original[i].position.x&&reset[i].position.y==original[i].position.y&&reset[i].position.z==original[i].position.z;
    const auto resetMask=v.game->brokenMask();const bool allLinksIntact=std::all_of(resetMask.begin(),resetMask.end(),[](uint32_t bit){return bit==0;});
    check(exact&&allLinksIntact&&v.game->frame().broken==0&&v.game->frame().floorEver[0]+v.game->frame().floorEver[1]==0,"exact original particles, IDs, actual linkage and floor-band history reset");
    // Matched geometry control, same independently timed gate commands; only the native seam material differs.
    const auto rig=layout(1120,780).buttons[3];check(v.clickUi((rig.left+rig.right)/2,(rig.top+rig.bottom)/2,1120,780)&&v.cascadeMode==1,"visible comparison control selects fresh reinforced rig");
    const auto& reinforced=v.game->scene();bool sameGeometry=reinforced.pos.size()==scenePos.size();
    for(size_t i=0;i<scenePos.size()&&sameGeometry;i++){const auto a=scenePos[i],b=reinforced.pos[i];sameGeometry=a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w;}
    bool sameTopology=reinforced.links.size()==sceneLinks.size()&&reinforced.groupStart==sceneGroups;
    for(size_t i=0;i<sceneLinks.size()&&sameTopology;++i){const auto a=sceneLinks[i],b=reinforced.links[i];sameTopology=a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material&&a.weaker==b.weaker;}
    check(sameGeometry&&sameTopology&&reinforced.mat[6].linkBreak==0,"reinforced control exact geometry/link topology, native nonbreaking seam");
    tick(70);v.game->setDraw(1);tick(220);v.game->setLift(1);tick(55);v.key(VK_SPACE,true);tick(740);show("reinforced final");cap(L"06-reinforced-upper.bmp");
    const auto strong=v.game->frame();
    check(strong.result==Result::Seated&&strong.upper[0]==320&&strong.upper[1]==1536&&strong.lower[0]+strong.lower[1]==0&&strong.seamBroken==0&&strong.broken==0&&strong.floorEver[0]+strong.floorEver[1]==0&&strong.settleTicks==20,"same heavy load on reinforced control remains supported above, no seam break or entry into floor band");
    check(std::abs(strong.lowerNetMinY-netBefore)<.06f,"reinforced control does not load the secondary net");
    v.key('M',true);check(v.cascadeMode==2&&v.game->scene().pos.size()==12666-2580,"missing safety net comparison truly removes its native particles");
    tick(70);v.game->setDraw(1);tick(220);v.game->setLift(1);tick(55);v.key(VK_SPACE,true);tick(740);show("no safety final");cap(L"07-no-net-floor.bmp");
    const auto missing=v.game->frame();
    check(missing.result==Result::Missed&&missing.seamBroken==213&&missing.floorEver[0]+missing.floorEver[1]>0&&missing.stockMinY[0]<.03f&&missing.stockMinY[1]<.03f&&missing.settleTicks==0&&missing.originalFound==1856&&v.game->stats().badParticles==0,"same overload with no secondary net reaches actual floor, no false recovery");
    return ok?0:1;
}
int counterweightWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;bool measuring=false;std::vector<float> gpu,wall;
    auto check=[&](bool x,const char* msg){std::printf("%s %s\n",x?"PASS":"FAIL",msg);ok&=x;};
    auto tick=[&](int n){while(n--){bool active=measuring&&int(v.game->frame().result)<int(Result::Seated);auto t=std::chrono::steady_clock::now();v.step();
        if(active){wall.push_back(std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-t).count());gpu.push_back(v.game->stats().gpuMs);}}};
    auto cap=[&](const wchar_t* f){check(v.capture(out/f),"actual offscreen native player render");};
    auto show=[&](const char* n){auto f=v.game->frame();std::printf("%s state=%d support=%.3f count=%u/%u above=%u loadY=%.3f ballastY=%.3f minY=%.3f/%.3f maxSpeed=%.3f broken=%u dwell=%u gpu=%.3f bad=%u\n",n,int(f.result),v.game->draw(),f.stockFound[0],f.stockFound[1],f.inside,f.stockCenterY[0],f.stockCenterY[1],f.stockMinY[0],f.stockMinY[1],f.speed,f.broken,f.settleTicks,v.game->stats().gpuMs,v.game->stats().badParticles);};
    auto layout7=layout(704,491).tabs[6];
    v.selectTab(0);check(v.clickUi((layout7.left+layout7.right)/2,(layout7.top+layout7.bottom)/2,704,491)&&v.counterweight(),"seventh compact tab selects native Balanceworks");
    check(layout7.right<=704&&v.capture(out/L"00-compact.bmp",704,491),"full seven-tab control fits compact viewport");
    auto orig=v.game->particles();auto geom=v.game->scene().pos;auto phase=v.game->scene().phase;auto links=v.game->scene().links;auto groups=v.game->scene().groupStart;
    auto free=std::count_if(phase.begin(),phase.end(),[](uint32_t p){return !(p&kFlagPinned);});
    std::printf("particles=%zu unpinned=%zu links=%zu groups=%zu\n",orig.size(),size_t(free),links.size(),groups.size()-1);
    check(orig.size()==18228&&links.size()==192618&&v.game->cargoCount()==1470&&v.game->frame().stockFound[0]==1470&&v.game->frame().stockFound[1]==3696,"actual high-link-count two-stock native scene and initial census");
    tick(80);show("held start");cap(L"01-held.bmp");const auto held=v.game->frame();tick(280);show("held 280");
    check(v.game->frame().stockFound[0]==1470&&v.game->frame().stockFound[1]==3696&&std::abs(v.game->frame().cargo.y-held.cargo.y)<.04f&&v.game->frame().inside==0&&v.game->frame().broken==0,"dense ballast cannot lift while physical support remains held");
    v.key('R',true);auto reset=v.game->particles();bool exact=orig.size()==reset.size();
    for(size_t i=0;i<orig.size()&&exact;i++) exact=orig[i].id==reset[i].id&&orig[i].position.x==reset[i].position.x&&orig[i].position.y==reset[i].position.y&&orig[i].position.z==reset[i].position.z;
    check(exact,"reset restores original native particle identities and positions");
    tick(80);cap(L"02-heavy-start.bmp");
    check(v.beginDrag(v.handle.x,v.handle.y),"native support ring directly draggable");
    v.moveDrag(v.originX,v.originY+int(v.dragScale+1));v.endDrag();measuring=true;
    tick(100);show("support lowering");cap(L"03-moving.bmp");
    check(v.game->frame().cargo.y>held.cargo.y+.25f&&v.game->frame().stockCenterY[1]<held.stockCenterY[1]-.25f&&v.game->frame().originalFound==1470,"gravity lowers heavy stock and raises original payload through linked native truss");
    tick(80);auto button=layout(1120,780).buttons[0];check(v.clickUi((button.left+button.right)/2,(button.top+button.bottom)/2,1120,780)&&v.game->frame().result==Result::Released&&v.game->frame().settleTicks==0,"visible assess starts dwell; lift alone does not complete");
    tick(740);measuring=false;show("dense settled");cap(L"04-dense-raised.bmp");auto dense=v.game->frame();
    check(dense.result==Result::Seated&&dense.originalFound==1470&&dense.stockFound[1]==3696&&dense.inside==1470&&dense.stockCenterY[0]>2.4f&&dense.stockCenterY[1]<1.15f&&dense.settleTicks==20&&dense.broken==0&&v.game->stats().badParticles==0,"all original fastened cargo raised above 2m and both stocks dwell at rest without any fracture or nonfinite");
    auto q=[](std::vector<float> v,float n){std::sort(v.begin(),v.end());return v.empty()?0.f:v[size_t((v.size()-1)*n)];};
    std::printf("active_ticks=%zu solver_ms_p50=%.3f solver_ms_p95=%.3f step_wall_p50=%.3f step_wall_p95=%.3f (not renderer FPS)\n",gpu.size(),q(gpu,.5f),q(gpu,.95f),q(wall,.5f),q(wall,.95f));
    auto rig=layout(1120,780).buttons[3];check(v.clickUi((rig.left+rig.right)/2,(rig.top+rig.bottom)/2,1120,780)&&v.lightCounterweight,"visible RIG control resets to light ballast");
    auto& s=v.game->scene();bool same=s.pos.size()==geom.size()&&s.phase==phase&&s.links.size()==links.size()&&s.groupStart==groups;
    for(size_t i=0;i<geom.size()&&same;i++){auto a=geom[i],b=s.pos[i];same=a.x==b.x&&a.y==b.y&&a.z==b.z&&a.w==b.w;}
    for(size_t i=0;i<links.size()&&same;i++){auto a=links[i],b=s.links[i];same=a.a==b.a&&a.b==b.b&&a.rest==b.rest&&a.material==b.material&&a.weaker==b.weaker;}
    check(same&&s.mat[2].density==.12f,"matched control identical geometry, phase, topology, groups; only ballast density differs");
    tick(80);v.game->setDraw(1);tick(180);v.key(VK_SPACE,true);tick(740);show("light settled");cap(L"05-light-miss.bmp");auto light=v.game->frame();
    check(light.result==Result::Missed&&light.inside==0&&light.originalFound==1470&&light.stockFound[1]==3696&&light.stockCenterY[0]<1.85f&&light.stockCenterY[1]>1.75f&&light.settleTicks==0&&light.broken==0&&v.game->stats().badParticles==0,"same fully lowered support cannot raise payload with light ballast");
    return ok?0:1;
}

}

int craneWitness(View& v,const std::filesystem::path& out){
 std::filesystem::create_directories(out);bool ok=true;
 auto check=[&](bool x,const char* msg){std::printf("%s %s\n",x?"PASS":"FAIL",msg);ok&=x;};
 auto tick=[&](int n){while(n--)v.step();};
 auto show=[&](const char* n){auto f=v.game->frame();std::printf("%s state=%d trolley=%.3f lift=%.3f blocked=%d count=%u inside=%u pos=%.3f,%.3f,%.3f minY=%.3f speed=%.3f broken=%u latch=%u dwell=%u gpu=%.3f bad=%u\n",n,int(f.result),v.game->draw(),v.game->lift(),v.game->craneBlocked(),f.originalFound,f.inside,f.cargo.x,f.cargo.y,f.cargo.z,f.stockMinY[0],f.speed,f.broken,f.latchBroken,f.settleTicks,v.game->stats().gpuMs,v.game->stats().badParticles);};
 auto capture=[&](const wchar_t* n){check(v.capture(out/n),"native offscreen render");};
 auto tab=layout(704,491).tabs[7];v.selectTab(0);check(v.clickUi((tab.left+tab.right)/2,(tab.top+tab.bottom)/2,704,491)&&v.crane(),"8th compact tab opens Gantry");
 std::printf("particles=%zu links=%zu groups=%zu\n",v.game->scene().pos.size(),v.game->scene().links.size(),v.game->scene().groupStart.size()-1);
 tick(90);show("start");capture(L"01-start.bmp");
 v.key('D',true);tick(200);v.key('D',false);tick(40);show("low reach denied");capture(L"02-blocked.bmp");
 check(v.game->craneBlocked()&&v.game->draw()<.40f&&v.game->frame().inside==0,"low trolley cannot pass actual clearance barrier");
 v.key(VK_SPACE,true);tick(750);show("wrong-side release");capture(L"03-miss.bmp");
 check(v.game->frame().result==Result::Missed&&v.game->frame().latchBroken==4&&v.game->frame().inside==0&&v.game->stats().badParticles==0,"wrong-side latch opens physically, not a false delivery");
 // Same world: recover an irreversibly released load with the solver's spring grab.
  auto missedParticles=v.game->particles();const auto missedLinks=v.game->brokenMask();
 auto exactPose=[&](const auto& before,const auto& after){
   if(before.size()!=after.size())return false;
   for(size_t i=0;i<before.size();i++){const auto& a=before[i];const auto& b=after[i];
     if(a.id!=b.id||a.source!=b.source||a.material!=b.material||a.radius!=b.radius||a.position.x!=b.position.x||a.position.y!=b.position.y||a.position.z!=b.position.z||a.velocity.x!=b.velocity.x||a.velocity.y!=b.velocity.y||a.velocity.z!=b.velocity.z)return false;
   }return true;
 };
 v.key('U',true);check(v.game->craneRecovery()&&v.game->frame().broken==4&&exactPose(missedParticles,v.game->particles())&&missedLinks==v.game->brokenMask(),"recover opens exact failed state without repairing latches or relocating any grain");
 v.key('G',true);check(!v.game->craneGrabbed()&&exactPose(missedParticles,v.game->particles()),"jaw cannot remotely grab from outside the cargo or alter any grain");
 v.key(VK_SPACE,true);check(v.game->frame().result==Result::Drawing&&!v.game->craneGrabbed(),"empty recovery jaw cannot release");
 v.key('D',true);tick(10);v.key('D',false);tick(35);
 show("regrasp approach");v.key('G',true);
 check(v.game->craneGrabbed()&&v.game->craneGrabCount()>0,"jaw grips actual original cargo within reach");
 auto gripCount=v.game->craneGrabCount();std::printf("native jaw candidates=%u\n",gripCount);v.key('G',true);check(v.game->craneGrabbed()&&v.game->craneGrabCount()==gripCount,"repeat catch retains existing native grip");
 capture(L"12-jaw-grabbed.bmp");check(v.beginDrag(v.handle.x,v.handle.y),"direct drag can control the same recovery hoist");v.moveDrag(v.originX,v.originY-int(1.5f*v.scale+1));v.endDrag();tick(340);show("regrasp lift");capture(L"10-regrasp-lift.bmp");
 check(v.game->craneGrabbed()&&v.game->frame().stockMinY[0]>1.10f&&v.game->frame().broken==4&&v.game->frame().originalFound==585,"native spring grip lifts original cargo clear while latches remain broken");
 v.key('D',true);tick(150);v.key('D',false);tick(220);show("regrasp cross");
 v.key('S',true);tick(140);v.key('S',false);tick(180);show("regrasp lower");
 v.key(VK_SPACE,true);tick(750);show("regrasp delivered");capture(L"11-regrasp-delivered.bmp");
 check(v.game->frame().result==Result::Seated&&v.game->frame().inside==585&&v.game->frame().broken==4&&v.game->stats().badParticles==0,"regrasp delivers all original cargo without reset");
 v.key('U',true);check(v.game->frame().result==Result::Seated,"completed delivery cannot reopen");
 v.key('R',true);tick(90);check(!v.game->craneRecovery()&&!v.game->craneGrabbed()&&v.game->frame().broken==0,"retry clears recovery controls and restores original rig");capture(L"04-reset.bmp");
 check(v.beginDrag(v.handle.x,v.handle.y),"direct manipulation selects same hook as embodied trolley");
 v.moveDrag(v.originX,v.originY-int(1.5f*v.scale+1));v.endDrag();tick(240);show("lift by drag");capture(L"05-lifted.bmp");
 check(v.game->lift()>.99f&&v.game->frame().stockMinY[0]>1.10f,"direct hook raises actual suspended original load above wall");
 v.key('D',true);tick(180);v.key('D',false);tick(180);show("embodied traverse");capture(L"06-crossed.bmp");
 check(v.game->draw()>.99f&&v.game->frame().cargo.x>1.0f,"embodied trolley traverses after clearance, real cargo follows");
 v.key('S',true);tick(120);v.key('S',false);tick(180);show("lower");capture(L"07-lowered.bmp");
 v.key(VK_SPACE,true);tick(750);show("delivery");capture(L"08-delivered.bmp");
 check(v.game->frame().result==Result::Seated&&v.game->frame().inside==585&&v.game->frame().broken==4&&v.game->frame().settleTicks==20&&v.game->stats().badParticles==0,"all original cargo settles on far deck after actual native latch separation");
 v.key('R',true);tick(90);v.key('D',true);tick(200);v.key('D',false);tick(40);
 check(v.game->craneBlocked(),"blocked approach reproduced on intact reset");
 // Recover in place; raise without resetting the native suspended cargo.
 v.key('W',true);tick(120);v.key('W',false);tick(440);show("recovered intact approach");
 check(v.game->draw()>.99f&&v.game->lift()>.99f&&v.game->frame().originalFound==585&&v.game->frame().broken==0,"raising the live cargo clears the blocked commanded distance");
 v.key('S',true);tick(120);v.key('S',false);tick(180);v.key(VK_SPACE,true);tick(750);
 show("keyboard recovery delivered");capture(L"09-recovered.bmp");
 check(v.game->frame().result==Result::Seated&&v.game->frame().inside==585&&v.game->frame().broken==4&&v.game->stats().badParticles==0,"embodied-only path recovers from failed reach without reset and physically delivers");

 return ok?0:1;
}
int relayWitness(View& v,const std::filesystem::path& out){
 std::filesystem::create_directories(out);v.selectTab(5);for(int i=0;i<3;i++)v.key('M',true);if(v.cascadeMode!=3)return 1;
 if(!v.capture(out/L"00-relay-compact.bmp",704,491))return 1;
 for(int i=0;i<70;i++)v.step();v.game->setDraw(1);for(int i=0;i<220;i++)v.step();
 if(!v.capture(out/L"01-primary-held.bmp"))return 1;
 v.game->setLift(1);v.key(VK_SPACE,true);int a=-1,b=-1;
 for(int i=0;i<720;i++){v.step();auto f=v.game->frame();if(a<0&&f.primarySeamBroken){a=i;if(!v.capture(out/L"02-primary-break.bmp"))return 1;}if(b<0&&f.secondarySeamBroken){b=i;if(!v.capture(out/L"03-secondary-break.bmp"))return 1;}if(f.result==Result::Seated)break;}
 auto f=v.game->frame();return !(a>=0&&b>a&&f.result==Result::Seated&&f.floorEver[0]+f.floorEver[1]==0&&v.capture(out/L"04-recovered.bmp"));
}
int workshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool condition,const char* msg){std::printf("%s %s\n",condition?"PASS":"FAIL",msg);ok&=condition;};
    const int w=704,h=491;
    auto click=[&](RECT b){return v.clickUi((b.left+b.right)/2,(b.top+b.bottom)/2,w,h);};
    const auto layout=workshopLayout(w,h);
    const auto old=v.game->particles();const auto oldMask=v.game->brokenMask();
    auto unchanged=[&](){
        const auto& current=v.game->particles();
        return current.size()==old.size()&&v.game->brokenMask()==oldMask&&
            std::equal(old.begin(),old.end(),current.begin(),[](const auto& a,const auto& b){
                return a.id==b.id&&a.source==b.source&&a.material==b.material&&a.radius==b.radius&&
                   a.position.x==b.position.x&&a.position.y==b.position.y&&a.position.z==b.position.z&&
                   a.velocity.x==b.velocity.x&&a.velocity.y==b.velocity.y&&a.velocity.z==b.velocity.z;
            });
    };
    check(click(workshopButton(w))&&v.workshop.has_value(),"open workshop from ordinary chamber");
    check(v.capture(out/L"01-workshop.bmp",w,h),"native workshop initial layout capture");
    auto start=v.workshop->encoded();
    check(click(layout.plus[int(LiftField::Width)])&&v.workshop->encoded()!=start,"click edits real construction draft");
    const auto edited=v.workshop->preview().pos.size();
    v.key('S',true);for(int i=0;i<30;++i)v.step();v.key(VK_SPACE,true);
    check(unchanged()&&v.game->draw()==0,"staged edits cannot actuate live world");
    check(click(layout.restore)&&v.workshop->encoded()==start,"restore draft without live mutation");
    click(layout.plus[int(LiftField::Width)]);click(layout.minus[int(LiftField::Height)]);
    click(layout.plus[int(LiftField::Floor)]);
    const auto bothGuards=v.workshop->preview().pos.size();
    click(layout.minus[int(LiftField::GuardMask)]);
    check(v.workshop->preview().pos.size()==bothGuards-322,"click removes real pinned guard");
    click(layout.plus[int(LiftField::GuardMask)]);
    check(v.workshop->preview().pos.size()==bothGuards,"click restores real pinned guard");
    const auto savedRecipe=v.workshop->encoded();const auto newCount=v.workshop->preview().pos.size();
    const auto newLinks=v.workshop->preview().links.size();
    const auto path=out/(L"authored-copy-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(std::chrono::steady_clock::now().time_since_epoch().count())+L".tensile");
    check(v.saveWorkshopTo(path),"save fresh recipe copy");
    check(!v.saveWorkshopTo(path)&&tensile::encodeLiftworksRecipe(tensile::loadRecipe(path))==savedRecipe,"existing recipe cannot be overwritten");
    click(layout.restore);
    check(v.loadWorkshopFrom(path)&&v.workshop->encoded()==savedRecipe,"reopen exact authored recipe draft");
    check(!v.loadWorkshopFrom(out/L"missing.tensile")&&v.workshop->encoded()==savedRecipe,"failed open preserves draft");
    check(v.capture(out/L"02-workshop-edited.bmp",w,h),"edited physical geometry preview");
    check(click(layout.cancel)&&!v.workshop&&unchanged(),"cancel retains native original attempt");
    click(workshopButton(w));check(v.loadWorkshopFrom(path),"reopen same independent recipe");
    check(click(layout.apply)&&!v.workshop&&v.selectedTab==3&&v.game->scene().pos.size()==newCount&&v.game->scene().links.size()==newLinks&&tensile::encodeLiftworksRecipe(v.game->recipe())==savedRecipe,"apply uses exact preview native construction");
    check(v.capture(out/L"03-workshop-applied.bmp"),"actual applied native scene capture");
    check(newCount!=old.size()&&newCount!=edited&&v.game->recipe().liftConstruction.platenShape[0]==16,"real modified stock and fixture census");
    auto play=[&](){
        for(int i=0;i<70;++i)v.step();
        v.key('S',true);for(int i=0;i<105;++i)v.step();v.key('S',false);
        for(int i=0;i<165;++i)v.step();
        v.key(VK_SPACE,true);
        for(int i=0;i<720&&v.game->frame().result!=Result::Seated;++i)v.step();
        auto f=v.game->frame();
        std::printf("native edited run: result=%d trip=%d travel=%.3f stock=%u/%u total=%u broken=%u dwell=%u bad=%u\n",int(f.result),f.interlockTripped,f.interlockTravel,f.interlockLow,tensile::liftPlatenCount(v.game->recipe()),f.interlockFound,f.broken,f.settleTicks,v.game->stats().badParticles);
        return f;
    };
    auto delivered=play();
    check(delivered.result==Result::Seated&&delivered.interlockLow==tensile::liftPlatenCount(v.game->recipe())&&delivered.settleTicks==20&&v.game->stats().badParticles==0,"real edited native stock settles after sensor-triggered shelf");
    check(v.capture(out/L"04-workshop-native-drop.bmp"),"native edited drop capture");
    v.key('R',true);check(v.game->scene().pos.size()==newCount&&v.game->scene().links.size()==newLinks&&v.game->frame().interlockLow==0,"reset reproduces authored geometry");
    click(workshopButton(w));for(int i=0;i<21;++i)click(layout.plus[int(LiftField::CentreHeight)]);
    check(v.workshop->preview().pos.size()==newCount&&v.workshop->preview().links.size()==newLinks,"sensor-only comparison preserves physical topology");
    click(layout.apply);auto held=play();
    check(!held.interlockTripped&&held.interlockLow==0&&held.interlockFound==tensile::liftPlatenCount(v.game->recipe())&&v.game->stats().badParticles==0,"edited higher threshold holds all same native stock");
    check(v.capture(out/L"05-workshop-native-held.bmp"),"native controlled non-release capture");
    return ok?0:1;
}
int linkedRelayWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto layout=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    const auto initial=v.game->scene().pos.size();
    check(click(workshopButton(w))&&v.workshop.has_value(),"open workshop");
    check(click(layout.plus[int(LiftField::RelayMode)])&&v.workshop->recipe().liftRelay.mode==1,"link separate native relay");
    check(v.workshop->preview().pos.size()>29000&&v.game->scene().pos.size()==initial,"stage high stock without mutating live world");
    const auto count=v.workshop->preview().pos.size(),links=v.workshop->preview().links.size();
    check(v.capture(out/L"01-linked-preview.bmp",w,h),"compact authored relay preview");
    check(click(layout.apply)&&v.game->scene().pos.size()==count&&v.game->scene().links.size()==links,"apply exact native A+B setup");
    auto run=[&](bool linked){
        for(int t=0;t<70;++t)v.step();v.game->setDraw(1);for(int t=0;t<270;++t)v.step();
        auto f=v.game->frame();check(!f.interlockTripped&&!f.relayTripped&&!f.relayLow,"no actuator fires before assess");
        v.key(VK_SPACE,true);int at=-1,afull=-1,bt=-1,blow=-1;
        for(int t=0;t<1210;++t){v.step();f=v.game->frame();if(at<0&&f.interlockTripped)at=t;if(afull<0&&f.interlockLow==tensile::liftPlatenCount(v.game->recipe()))afull=t;
            if(bt<0&&f.relayTripped){bt=t;check(tensile::liftPlatenSettled(v.game->recipe(),f),"B trigger rests on native A observation");check(v.capture(out/L"02-A-qualified-B-trigger.bmp"),"native A-to-B handoff capture");}
            if(blow<0&&f.relayLow)blow=t;
            if(int(f.result)>=int(Result::Seated))break;
        }
        std::printf("native linked=%d state=%d A=%u@%.3f B=%u@%.3f events=%d/%d/%d/%d bad=%u broken=%u dwell=%u\n",linked,int(f.result),f.interlockLow,f.interlockCenterY,f.relayLow,f.relayCenterY,at,afull,bt,blow,v.game->stats().badParticles,f.broken,f.settleTicks);
        check(at>=0&&afull>at&&f.interlockLow==tensile::liftPlatenCount(v.game->recipe())&&f.relayFound==tensile::liftRelayCount(v.game->recipe())&&!f.broken&&!v.game->stats().badParticles,"original A and B retained; A really drops");
        check(linked?(f.result==Result::Seated&&bt>afull&&blow>bt&&f.relayLow==tensile::liftRelayCount(v.game->recipe())&&f.settleTicks==20):(f.result==Result::Missed&&bt<0&&blow<0&&f.relayTravel==0&&f.relayCenterY>2.f),"positive sequence or isolated-link negative");
        check(v.capture(out/(linked?L"03-linked-rest.bmp":L"04-isolated-held.bmp")),"native final capture");
    };
    run(true);
    check(click(workshopButton(w))&&click(layout.plus[int(LiftField::RelayMode)])&&v.workshop->recipe().liftRelay.mode==2&&v.workshop->preview().pos.size()==count&&v.workshop->preview().links.size()==links,"open A-to-B link with exact same generated topology");
    check(click(layout.apply),"apply isolated comparator");run(false);
    v.key('R',true);check(!v.game->frame().relayTripped&&!v.game->frame().relayLow&&v.game->frame().relayFound==tensile::liftRelayCount(v.game->recipe()),"reset restores both stock modules");
    return ok?0:1;
}
int freeformWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto layout=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    auto tick=[&](int n){for(int t=0;t<n;++t)v.step();};
    check(click(workshopButton(w))&&v.workshop.has_value(),"open physical workshop");
    for(int i=0;i<4;++i)check(click(layout.plus[int(LiftField::RelayMode)]),"cycle authored relay mode");
    check(v.workshop->recipe().liftRelay.mode==4&&v.workshop->preview().pos.size()>29000,"stage freeform 29K+ native particles");
    check(v.capture(out/L"01-freeform-preview.bmp",w,h),"freeform preview capture");
    check(click(layout.apply),"apply playground");
    tick(70);v.key('P',true);v.key('K',true);check(!v.game->frame().relayTripped,"paused input cannot command shelf");v.key('P',true);
    v.key('K',true);tick(400);auto f=v.game->frame();
    check(f.relayManual&&f.relayTripped&&f.relayLow==tensile::liftRelayCount(v.game->recipe())&&!f.interlockTripped&&!f.interlockLow,"B independently drops first while A remains held");
    check(v.capture(out/L"02-manual-B-only.bmp"),"B-only capture");
    v.key('J',true);tick(400);f=v.game->frame();
    check(f.interlockManual&&f.interlockLow==tensile::liftPlatenCount(v.game->recipe())&&f.relayLow==tensile::liftRelayCount(v.game->recipe()),"A drops independently after B");
    v.key(VK_SPACE,true);v.game->setDraw(1);tick(250);check(v.game->draw()>.99f,"support remains controllable after arm");
    tick(1000);f=v.game->frame();check(f.result==Result::Released&&!f.settleTicks&&!f.restQualified&&!v.game->stats().badParticles,"playground continues beyond prior score timeout");
    check(v.capture(out/L"03-both-delivered-unscored.bmp"),"unscored pair capture");
    v.key('R',true);f=v.game->frame();check(!f.relayManual&&!f.interlockManual&&!f.relayTripped&&!f.interlockTripped&&f.relayLow==0&&f.interlockLow==0,"reset clears manual state and restores held stock");
    // Independent forward auto-link witness; the original manual sequence
    // above does not by itself exercise the armed A-arrival threshold.
    check(click(workshopButton(w))&&v.workshop.has_value(),"reopen exact forward playground for shorter dwell");
    for(int i=0;i<4;++i)check(click(layout.minus[int(LiftField::RelayDwell)]),"edit authored arrival dwell");
    check(v.workshop->recipe().liftRelay.mode==4&&v.workshop->recipe().liftRelay.dwellTicks==5,"forward five-tick dwell changes wiring only");
    check(click(layout.apply),"apply same stock with shorter dwell");
    tick(70);v.key('J',true);tick(410);f=v.game->frame();
    const auto aCount=tensile::liftPlatenCount(v.game->recipe());
    const auto bCount=tensile::liftRelayCount(v.game->recipe());
    check(f.interlockManual&&f.interlockFound==aCount&&f.interlockLow==aCount&&!f.relayTripped&&!f.relayLow,
        "unarmed A arrival physically holds B");
    check(v.capture(out/L"04-A-arrived-B-held.bmp"),"forward held control capture");
    v.key('R',true);v.key(VK_SPACE,true);v.key('J',true);
    int arrival=-1,trip=-1,firstB=-1;unsigned tripA=0,tripFound=0;bool early=false;
    for(int t=0;t<650;++t){v.step();f=v.game->frame();
        const bool observed=tensile::liftPlatenArrived(v.game->recipe(),f);
        if(arrival<0&&observed)arrival=t;
        if(arrival<0&&f.relayTripped)early=true;
        if(trip<0&&f.relayTripped){trip=t;tripA=f.interlockLow;tripFound=f.interlockFound;
            check(observed&&!f.relayManual,"B trips on observed A arrival");
            check(v.capture(out/L"05-forward-trigger.bmp"),"forward trigger capture");}
        if(firstB<0&&f.relayLow)firstB=t;
    }
    std::printf("forward arrival=%d trip=%d B_entry=%d A_at_trip=%u census=%u quarter=%u A=%u B=%u support=%.3f bad=%u broken=%u\n",
        arrival,trip,firstB,tripA,tripFound,(aCount+3)/4,f.interlockLow,f.relayLow,v.game->draw(),v.game->stats().badParticles,f.broken);
    check(!early&&arrival>=0&&trip>=arrival+int(v.game->recipe().liftRelay.dwellTicks)-1&&firstB>trip&&tripFound==aCount&&tripA>=(aCount+3)/4&&tripA<aCount,
        "actual partial-stock quarter threshold and five-tick consecutive dwell");
    check(f.interlockFound==aCount&&f.interlockLow==aCount&&f.relayFound==bCount&&f.relayLow==bCount&&v.game->draw()==0.f
        &&f.result==Result::Released&&!f.broken&&!v.game->stats().badParticles,"forward relay delivers both original stocks unscored with lever held");
    check(v.capture(out/L"06-both-stocks-forward.bmp"),"forward result capture");
    v.key('R',true);f=v.game->frame();check(!f.relayTripped&&!f.interlockTripped&&!f.relayLow&&!f.interlockLow,"forward reset restores held stocks");
    return ok?0:1;
}
int geometryWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto layout=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    auto tick=[&](int n){for(int t=0;t<n;++t)v.step();};
    if(!click(workshopButton(w))||!v.workshop||!v.loadWorkshopFrom(L"examples/tensile/liftworks-raised-b.tensile")) return 1;
    const auto original=v.workshop->encoded();
    const auto count=v.workshop->preview().pos.size(),links=v.workshop->preview().links.size();
    check(count==27097&&links==228898&&tensile::liftRelayCount(v.workshop->recipe())==1092,"load real independent raised B fixture");
    check(click(layout.minus[int(LiftField::RelayDepth)])&&v.workshop->preview().pos.size()!=count,"depth button edits actual native stock");
    check(click(layout.plus[int(LiftField::RelayDepth)])&&v.workshop->encoded()==original,"depth roundtrip");
    check(click(layout.minus[int(LiftField::RelayGuardMask)])&&v.workshop->preview().pos.size()==count-322,"guard button removes pinned native geometry");
    check(click(layout.plus[int(LiftField::RelayGuardMask)])&&v.workshop->encoded()==original,"guard roundtrip");
    check(click(layout.minus[int(LiftField::RelayFloorLayers)])&&v.workshop->preview().pos.size()==count-437,"backing button removes pinned layer");
    check(click(layout.plus[int(LiftField::RelayFloorLayers)])&&v.workshop->encoded()==original,"backing roundtrip");
    check(click(layout.minus[int(LiftField::RelayFloor)])&&v.workshop->encoded()!=original,"floor button edits B receiver");
    check(click(layout.plus[int(LiftField::RelayFloor)])&&v.workshop->encoded()==original,"floor roundtrip");
    check(v.capture(out/L"01-raised-B-preview.bmp",w,h),"compact raised B preview capture");
    check(click(layout.apply)&&v.game->scene().pos.size()==count&&v.game->scene().links.size()==links,"apply exact independent raised B geometry");
    const auto ac=tensile::liftPlatenCount(v.game->recipe()),bc=tensile::liftRelayCount(v.game->recipe());
    auto report=[&](const char* name,const auto& f){std::printf("%s A=%u/%u B=%u/%u B_y=%.3f B_speed=%.3f A_trip=%d B_trip=%d broken=%u bad=%u\n",name,f.interlockLow,ac,f.relayLow,bc,f.relayCenterY,f.relaySpeed,f.interlockTripped,f.relayTripped,f.broken,v.game->stats().badParticles);std::fflush(stdout);};
    tick(70);v.key('J',true);tick(410);auto f=v.game->frame();report("unarmed-forward",f);
    check(f.interlockLow==ac&&!f.relayTripped&&!f.relayLow,"actual unarmed arrival holds asymmetric B");
    check(v.capture(out/L"02-A-delivered-B-held.bmp"),"held B capture");
    v.key('R',true);v.key(VK_SPACE,true);v.key('J',true);
    int a=-1,b=-1,entry=-1;
    for(int t=0;t<650;++t){v.step();f=v.game->frame();if(a<0&&tensile::liftPlatenArrived(v.game->recipe(),f))a=t;if(b<0&&f.relayTripped)b=t;if(entry<0&&f.relayLow)entry=t;}
    report("forward",f);std::printf("forward events=%d/%d/%d\n",a,b,entry);
    check(a>=0&&b>=a+int(v.game->recipe().liftRelay.dwellTicks)-1&&entry>b&&f.interlockLow==ac&&f.relayLow==bc&&f.relayFound==bc&&!f.broken&&!v.game->stats().badParticles,"raised B receives original stock on observed forward linkage");
    check(v.capture(out/L"03-forward-raised-B.bmp"),"forward raised B capture");
    check(click(workshopButton(w))&&click(layout.plus[int(LiftField::RelayMode)])&&v.workshop->preview().pos.size()==count&&v.workshop->preview().links.size()==links,"reverse mode preserves independent native geometry");
    check(click(layout.apply),"apply reverse raised B geometry");tick(70);v.key(VK_SPACE,true);v.key('K',true);a=b=entry=-1;
    for(int t=0;t<650;++t){v.step();f=v.game->frame();if(a<0&&tensile::liftRelayArrived(v.game->recipe(),f))a=t;if(b<0&&f.interlockTripped)b=t;if(entry<0&&f.interlockLow)entry=t;}
    report("reverse",f);std::printf("reverse events=%d/%d/%d\n",a,b,entry);
    check(a>=0&&b>=a+int(v.game->recipe().liftRelay.dwellTicks)-1&&entry>b&&f.interlockLow==ac&&f.relayLow==bc&&f.relayFound==bc&&!f.broken&&!v.game->stats().badParticles,"raised B stock physically triggers reverse and delivers both");
    check(v.capture(out/L"04-reverse-raised-B.bmp"),"reverse raised B capture");
    v.key('R',true);f=v.game->frame();check(!f.interlockTripped&&!f.relayTripped&&!f.relayLow&&!f.interlockLow&&v.game->scene().pos.size()==count,"reset restores authored geometry");
    return ok?0:1;
}
int chuteWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto layout=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    if(!click(workshopButton(w))||!v.workshop||!v.loadWorkshopFrom(L"examples/tensile/liftworks-contained-b.tensile"))return 1;
    auto enc=v.workshop->encoded();auto full=v.workshop->preview().pos.size(),links=v.workshop->preview().links.size();
    check(v.workshop->recipe().liftRelay.chute&&v.workshop->recipe().liftRelay.mode==5,"load contained B starter");
    check(click(layout.minus[int(LiftField::RelayChute)])&&v.workshop->preview().pos.size()<full&&v.workshop->preview().links.size()==links,"chute removes only physical pinned stock");
    auto shortCount=v.workshop->preview().pos.size();
    check(click(layout.plus[int(LiftField::RelayChute)])&&v.workshop->encoded()==enc,"chute edit exact roundtrip");
    check(v.capture(out/L"01-chute-preview.bmp",w,h),"compact chute preview");
    auto run=[&](const char* title,const wchar_t* image,bool expect){
        auto ac=tensile::liftPlatenCount(v.game->recipe()),bc=tensile::liftRelayCount(v.game->recipe());
        v.key(VK_SPACE,true);v.key('K',true);
        int arrival=-1,trip=-1,entry=-1;
        for(int t=0;t<650;t++){v.step();auto f=v.game->frame();if(arrival<0&&tensile::liftRelayArrived(v.game->recipe(),f))arrival=t;if(trip<0&&f.interlockTripped)trip=t;if(entry<0&&f.interlockLow)entry=t;}
        auto f=v.game->frame();std::printf("%s A=%u/%u B=%u/%u B_y=%.4f B_speed=%.4f arrival/trip/entry=%d/%d/%d bad=%u broken=%u\n",title,f.interlockLow,ac,f.relayLow,bc,f.relayCenterY,f.relaySpeed,arrival,trip,entry,v.game->stats().badParticles,f.broken);std::fflush(stdout);
        check(f.relayFound==bc&&!f.broken&&!v.game->stats().badParticles,"original B census and finite solver");
        if(expect)check(arrival>=0&&trip>=arrival+int(v.game->recipe().liftRelay.dwellTicks)-1&&entry>trip&&f.relayLow==bc&&f.interlockLow==ac&&f.relaySpeed<.18f,"immediate reverse release physically retains both original inventories");
        else check(f.relayLow<=bc,"control has no artificial added stock");
        check(v.capture(out/image),"native final capture");
        return f.relayLow;
    };
    check(click(layout.apply)&&v.game->scene().pos.size()==full,"apply contained physical chute");
    auto enclosed=run("tall chute",L"02-contained.bmp",true);
    check(click(workshopButton(w))&&click(layout.minus[int(LiftField::RelayChute)])&&v.workshop->preview().pos.size()==shortCount,"same both-side guards without tall chute");
    check(click(layout.apply),"apply short-guard comparator");auto shortResult=run("short both",L"03-short-both.bmp",false);
    check(click(workshopButton(w))&&click(layout.minus[int(LiftField::RelayGuardMask)])&&click(layout.minus[int(LiftField::RelayGuardMask)])&&v.workshop->recipe().liftRelay.guardMask==1,"same geometry original open side comparator");
    check(click(layout.apply),"apply open-side control");auto open=run("left only",L"04-open-control.bmp",false);
    check(enclosed>shortResult&&enclosed>open,"containment preserves more actual original stock than both short and open controls");
    std::printf("matched contained/short/open=%u/%u/%u\n",enclosed,shortResult,open);return ok?0:1;
}
int materialWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto layout=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    if(!click(workshopButton(w))||!v.workshop||!v.loadWorkshopFrom(L"examples/tensile/liftworks-material-b.tensile"))return 1;
    const auto total=v.workshop->preview().pos.size(),links=v.workshop->preview().links.size();
    check(v.workshop->recipe().liftRelay.stockProfile==0&&v.workshop->recipe().liftRelay.mode==4,"open rigid B material playground");
    auto run=[&](const char* label,const wchar_t* image,bool expectFracture){
        check(click(layout.apply)&&v.game->scene().pos.size()==total&&v.game->scene().links.size()==links,"native apply preserves total stock and link topology");
        const auto bc=tensile::liftRelayCount(v.game->recipe());
        v.key('K',true);
        uint32_t peakBroken=0;int firstLow=-1,firstBreak=-1;
        for(int t=0;t<260;t++){v.step();auto f=v.game->frame();peakBroken=std::max(peakBroken,f.broken);if(firstLow<0&&f.relayLow)firstLow=t;if(firstBreak<0&&f.broken)firstBreak=t;}
        auto f=v.game->frame();
        std::printf("%s B=%u/%u original=%u centroid=%.4f contact t=%d fracture t=%d links broken=%u bad=%u\n",label,f.relayLow,bc,f.relayFound,f.relayCenterY,firstLow,firstBreak,peakBroken,v.game->stats().badParticles);
        check(f.relayFound==bc&&f.relayLow==bc&&firstLow>=0&&!v.game->stats().badParticles&&!f.interlockLow,"all finite B stock physically reaches receiver; A stays held");
        check(expectFracture?(firstBreak>firstLow&&peakBroken>0):(firstBreak<0&&peakBroken==0),"matched fracture starts after receiver entry only in brittle run");
        check(v.capture(out/image),"native impact capture");
        return peakBroken;
    };
    auto rigid=run("rigid",L"01-rigid.bmp",false);
    check(click(workshopButton(w))&&click(layout.plus[int(LiftField::RelayStock)])&&click(layout.plus[int(LiftField::RelayStock)])&&v.workshop->recipe().liftRelay.stockProfile==2,"actual UI author brittle stock");
    check(v.capture(out/L"02-preview.bmp",w,h),"compact material control visible");
    auto brittle=run("brittle",L"03-brittle.bmp",true);
    check(rigid==0&&brittle>0,"brittle stock fractures under real contact, rigid matched stock does not");
    v.key('R',true);check(!v.game->frame().broken&&v.game->scene().pos.size()==total,"native reset restores finite original stock and links");
    return ok?0:1;
}
int placementWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto l=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    if(!click(workshopButton(w))||!v.workshop||!v.loadWorkshopFrom(L"examples/tensile/liftworks-contained-b.tensile"))return 1;
    auto run=[&](const char* label,const wchar_t* file){
        auto q=v.game->recipe();auto bc=tensile::liftRelayCount(q);auto ac=tensile::liftPlatenCount(q);
        check(v.game->frame().relayLow==0&&v.game->frame().interlockLow==0,"held B initially outside receiver");
        v.key('K',true);int arrival=-1;float maxFall=0;uint32_t peakAwake=0;double gpu=0;int gpuSamples=0;
        auto start=std::chrono::steady_clock::now();
        for(int t=0;t<260;t++){
            v.step();const auto& f=v.game->frame();auto stats=v.game->stats();
            if(arrival<0&&f.relayLow)arrival=t;
            if(!f.relayLow)maxFall=std::max(maxFall,f.relaySpeed);
            peakAwake=std::max(peakAwake,stats.awake);
            if(stats.gpuMs>0){gpu+=stats.gpuMs;++gpuSamples;}
        }
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/260;
        auto f=v.game->frame();auto scene=v.game->scene();
        std::printf("%s offset=%.2f shelfY=%.2f particles=%zu links=%zu B=%u/%u original=%u arrival=%d peak_preentry_speed=%.3f peak_awake=%u stepwall_ms=%.3f lagged_gpu_ms=%.3f gpu_samples=%d bad=%u\n",
            label,q.liftRelay.offsetX,q.liftRelay.shelfY,scene.pos.size(),scene.links.size(),f.relayLow,bc,f.relayFound,arrival,maxFall,peakAwake,ms,gpuSamples?gpu/gpuSamples:0.,gpuSamples,v.game->stats().badParticles);
        check(f.relayFound==bc&&f.relayLow==bc&&f.interlockFound==ac&&!f.interlockLow&&!f.interlockTripped&&!f.broken&&!v.game->stats().badParticles&&arrival>=0,"native B physically delivers original stock while A held");
        check(v.capture(out/file),"native final render");return arrival;
    };
    auto legacy=v.workshop->encoded();const auto initial=v.workshop->preview().grips[2].center;
    check(click(l.apply),"apply legacy placement");
    auto low=run("legacy",L"01-legacy.bmp");
    check(click(workshopButton(w)),"reopen workshop");
    for(int i=0;i<6;i++)click(l.plus[int(LiftField::RelayOffset)]);
    for(int i=0;i<5;i++)click(l.plus[int(LiftField::RelayShelfY)]);
    const auto moved=v.workshop->encoded();const auto& preview=v.workshop->preview();
    const auto goal=preview.grips[2].center;const auto count=preview.pos.size(),links=preview.links.size();
    check(moved!=legacy&&std::abs(goal.x-initial.x-1.2f)<1e-5f&&std::abs(goal.y-initial.y-.5f)<1e-5f,"actual UI stages displaced raised native shelf");
    check(v.capture(out/L"02-placement-compact.bmp",w,h),"compact placement controls");
    const auto saved=out/L"raised-placement.tensile";
    check(v.saveWorkshopTo(saved)&&v.loadWorkshopFrom(saved)&&v.workshop->encoded()==moved,"save and ordinary reopen preserve placement");
    check(click(inspectorButton(w))&&v.capture(out/L"03-raised-inspector.bmp",1120,780),"native front/plan inspect raised placement");
    v.key(VK_ESCAPE,true);
    check(click(l.apply)&&v.game->scene().pos.size()==count&&v.game->scene().links.size()==links&&v.game->scene().grips[2].center.x==goal.x,"launch exact edited native construction");
    auto high=run("raised relocated",L"04-raised.bmp");
    check(high>low,"greater native drop height delays first receiver entry");
    v.key('R',true);check(v.game->scene().grips[2].center.y==goal.y&&!v.game->frame().relayLow,"reset restores authored placement");
    return ok?0:1;
}
int inspectorWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;const auto l=workshopLayout(w,h);const auto ui=inspectorLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    const auto live=v.game->scene().pos.size(),liveLinks=v.game->scene().links.size();
    if(!click(workshopButton(w))||!v.workshop)return 1;
    check(click(l.plus[int(LiftField::RelayMode)])&&v.workshop->recipe().liftRelay.mode==1,"stage linked relay");
    const auto draft=v.workshop->encoded();const auto count=v.workshop->preview().pos.size(),links=v.workshop->preview().links.size(),undo=v.workshop->undoCount();
    check(click(inspectorButton(w))&&v.inspecting,"open inspector by mouse");
    const float z=v.frontZ,y=v.planY;
    check(tensile::sectionCount(v.workshop->preview(),LiftSection::Front,z).grains>0,"front has actual grain intersections");
    check(tensile::sectionCount(v.workshop->preview(),LiftSection::Plan,y).grains>0,"plan has actual grain intersections");
    check(v.capture(out/L"01-inspector-compact.bmp",w,h),"compact native capture");
    auto front=tensile::sectionCount(v.workshop->preview(),LiftSection::Front,z);
    bool different=false;
    for(int i=0;i<200;i++){
        v.key(VK_RIGHT,true);
        const auto n=tensile::sectionCount(v.workshop->preview(),LiftSection::Front,v.frontZ);
        if(n.grains!=front.grains||n.pinned!=front.pinned){different=true;break;}
    }
    auto side=tensile::sectionCount(v.workshop->preview(),LiftSection::Front,v.frontZ);
    check(v.frontZ>z&&different,"depth moves through different actual grain section");
    check(click(ui.yplus)&&v.planY>y,"click moves plan height");
    v.key(VK_RETURN,true);v.key('Z',true);
    check(v.inspecting&&v.workshop->encoded()==draft&&v.workshop->undoCount()==undo&&v.game->scene().pos.size()==live&&v.game->scene().links.size()==liveLinks,"inspector cannot apply or alter staged/history/live scene");
    check(v.capture(out/L"02-inspector-full.bmp",1120,780),"full native capture");
    v.key('C',true);check(v.frontZ==z&&v.planY==y,"reset planes");
    v.key(VK_ESCAPE,true);check(v.workshop&&!v.inspecting&&v.workshop->encoded()==draft,"Escape returns to unchanged draft");
    v.key('I',true);check(v.inspecting,"keyboard opens inspector");
    check(click(ui.back)&&!v.inspecting&&v.workshop,"Back returns workshop");
    check(click(l.apply)&&!v.workshop&&v.game->scene().pos.size()==count&&v.game->scene().links.size()==links,"Apply builds inspected actual native rig");
    return ok?0:1;
}
int historyWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto layout=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    const auto live=v.game->scene().pos.size();const auto initial=tensile::encodeLiftworksRecipe(tensile::liftWorkshopStarter());
    if(!click(workshopButton(w))||!v.workshop)return 1;
    check(v.workshop->undoCount()==0&&v.workshop->redoCount()==0,"fresh history empty");
    auto start=v.workshop->encoded();
    check(click(layout.plus[int(LiftField::Width)])&&v.workshop->encoded()!=start,"edit staged width");
    const auto width=v.workshop->encoded();const auto widthCount=v.workshop->preview().pos.size();
    check(v.loadWorkshopFrom(L"examples/tensile/liftworks-material-b.tensile"),"open real saved recipe");
    const auto loaded=v.workshop->encoded();const auto loadedCount=v.workshop->preview().pos.size(),loadedLinks=v.workshop->preview().links.size();
    check(click(layout.undo)&&v.workshop->encoded()==width&&v.workshop->preview().pos.size()==widthCount,"mouse Undo rebuilds previous geometry");
    v.key('Z',true);check(v.workshop->encoded()==start,"keyboard Undo reaches start");
    v.key('Y',true);check(v.workshop->encoded()==width,"keyboard Redo");
    check(click(layout.redo)&&v.workshop->encoded()==loaded&&v.workshop->preview().pos.size()==loadedCount&&v.workshop->preview().links.size()==loadedLinks,"mouse Redo rebuilds exact loaded topology");
    check(click(layout.restore)&&v.workshop->encoded()==start,"Restore start recorded");
    check(click(layout.undo)&&v.workshop->encoded()==loaded,"Undo restore");
    const auto uc=v.workshop->undoCount(),rc=v.workshop->redoCount();
    check(!v.loadWorkshopFrom(out/L"missing.tensile")&&v.workshop->undoCount()==uc&&v.workshop->redoCount()==rc,"failed open preserves histories");
    check(v.capture(out/L"01-history.bmp",w,h),"history footer native capture");
    check(v.game->scene().pos.size()==live,"staging never replaces live world");
    check(click(layout.apply)&&!v.workshop&&v.game->scene().pos.size()==loadedCount&&v.game->scene().links.size()==loadedLinks,"Apply builds restored recipe in native runtime");
    check(click(workshopButton(w))&&v.workshop->undoCount()==0&&v.workshop->redoCount()==0,"reopen starts fresh");
    return ok?0:1;
}
int reverseWorkshopWitness(View& v,const std::filesystem::path& out){
    std::filesystem::create_directories(out);bool ok=true;
    auto check=[&](bool yes,const char* why){ok&=yes;std::printf("%s %s\n",yes?"PASS":"FAIL",why);std::fflush(stdout);};
    const int w=704,h=491;auto layout=workshopLayout(w,h);
    auto click=[&](RECT r){return v.clickUi((r.left+r.right)/2,(r.top+r.bottom)/2,w,h);};
    auto tick=[&](int n){for(int t=0;t<n;++t)v.step();};
    if(!click(workshopButton(w))||!v.workshop){check(false,"open reverse workshop");return 1;}
    for(int i=0;i<5;++i)check(click(layout.plus[int(LiftField::RelayMode)]),"cycle relay mode");
    check(v.workshop->recipe().liftRelay.mode==5&&v.workshop->preview().pos.size()>29000,"reverse stock preview");
    check(click(layout.apply),"apply reverse playground");
    tick(70);v.key('K',true);tick(410);auto f=v.game->frame();
    check(f.relayManual&&f.relayLow==tensile::liftRelayCount(v.game->recipe())&&!f.interlockTripped&&!f.interlockLow,
        "unarmed B arrival physically held A");
    check(v.capture(out/L"01-B-arrived-A-held.bmp"),"held control capture");
    v.key('R',true);v.key(VK_SPACE,true);v.key('K',true);
    int arrival=-1,trip=-1,firstA=-1;
    for(int t=0;t<650;++t){v.step();f=v.game->frame();
        if(arrival<0&&tensile::liftRelayArrived(v.game->recipe(),f))arrival=t;
        if(trip<0&&f.interlockTripped){trip=t;check(tensile::liftRelayArrived(v.game->recipe(),f)&&!f.interlockManual,
            "A trips on observed B arrival");check(v.capture(out/L"02-reverse-trigger.bmp"),"reverse trigger capture");}
        if(firstA<0&&f.interlockLow)firstA=t;
    }
    std::printf("reverse arrival=%d trip=%d A_entry=%d A=%u B=%u support=%.3f bad=%u broken=%u\n",
        arrival,trip,firstA,f.interlockLow,f.relayLow,v.game->draw(),v.game->stats().badParticles,f.broken);
    check(arrival>=0&&trip>=arrival+int(v.game->recipe().liftRelay.dwellTicks)-1&&firstA>trip
        &&f.interlockLow==tensile::liftPlatenCount(v.game->recipe())&&f.relayLow==tensile::liftRelayCount(v.game->recipe())
        &&v.game->draw()==0.f&&!f.broken&&!v.game->stats().badParticles,"B reverse relay delivers both original stocks with lever held");
    check(v.capture(out/L"03-both-stocks-reverse.bmp"),"reverse result capture");
    v.key('R',true);f=v.game->frame();check(!f.interlockTripped&&!f.relayTripped&&!f.interlockLow&&!f.relayLow,"reverse reset");
    return ok?0:1;
}
int reboundWorkshopWitness(View& v,const std::filesystem::path& out,bool stagedOnly=false){
    std::filesystem::create_directories(out);
    bool ok=true;int checks=0;auto check=[&](bool good,const char* name){++checks;ok&=good;std::printf("%s %s\n",good?"PASS":"FAIL",name);};
    const int w=704,h=491;
    auto click=[&](RECT b){return v.clickUi((b.left+b.right)/2,(b.top+b.bottom)/2,w,h);};
    auto l=workshopLayout(w,h,int(ReboundField::Count));
    std::vector<ParticleSample> before;std::vector<uint32_t> oldMask;
    if(stagedOnly){
        // Same production workshop renderer/handlers, deliberately without creating a native Sim.
        v.workshop.emplace(tensile::reboundWorkshopStarter());v.workshopStart=v.workshop->recipe();
        check(v.workshop->isRebound()&&v.workshop->preview().links.size()==49366,"CPU staging initial workshop");
    }else{
        click(layout(w,h).tabs[4]);
        before=v.game->particles();oldMask=v.game->brokenMask();
        check(click(workshopButton(w))&&v.workshop&&v.workshop->isRebound(),"open normal Rebound workshop");
    }
    if(!v.workshop)return 1;
    check(v.capture(out/L"01-rebound-workshop.bmp",w,h),"ordinary plan preview capture");
    const auto base=v.workshop->encoded();
    click(l.plus[int(ReboundField::CenterA)]);
    check(v.workshop->encoded()==base&&v.workshop->undoCount()==0,"overlap edit refused");
    click(l.minus[int(ReboundField::CenterA)]);click(l.plus[int(ReboundField::CenterB)]);
    click(l.minus[int(ReboundField::A2)]);click(l.minus[int(ReboundField::B5)]);
    click(l.plus[int(ReboundField::Coupler5)]);click(l.plus[int(ReboundField::Stiffness)]);
    check(v.workshop->preview().pos.size()==7920&&v.workshop->preview().links.size()==49352&&v.workshop->preview().mat[0].linkStiffness==500000.f,"actual changed graph and stiffness via buttons");
    const auto staged=v.workshop->encoded();
    check(v.capture(out/L"02-rebound-edited.bmp",w,h),"edited plan preview with actual spring/cross links");
    v.key('Z',true);check(v.workshop->preview().mat[0].linkStiffness==400000.f,"undo physical material");
    v.key('Y',true);check(v.workshop->encoded()==staged,"redo exact edited recipe");
    click(inspectorButton(w));check(v.inspecting&&v.capture(out/L"03-rebound-sections.bmp",w,h),"inspect real native view slices");
    v.key('I',true);check(!v.inspecting&&v.workshop->encoded()==staged,"return to retained draft");
    auto path=out/L"edited-rebound.tensile";std::filesystem::remove(path);
    check(v.saveWorkshopTo(path)&&!v.saveWorkshopTo(path),"save copy refuses overwrite");
    if(stagedOnly){
        click(l.restore);check(v.workshop->encoded()==base,"restore exact initial staged graph");
        check(v.loadWorkshopFrom(path)&&v.workshop->encoded()==staged,"reopen saved staged graph through real handler");
        std::printf("Rebound graphical CPU staging %s %d checks\n",ok?"PASS":"FAIL",checks);return ok?0:1;
    }
    click(l.cancel);
    const auto& current=v.game->particles();
    check(!v.workshop&&v.selectedTab==4&&v.game->brokenMask()==oldMask&&before.size()==current.size()&&
        std::equal(before.begin(),before.end(),current.begin(),[](const auto& a,const auto& b){
            return a.id==b.id&&a.position.x==b.position.x&&a.position.y==b.position.y&&a.position.z==b.position.z;
        }),"cancel leaves original live geometry unchanged");
    click(workshopButton(w));check(v.loadWorkshopFrom(path)&&v.workshop->encoded()==staged,"reopen saved split draft");
    click(l.apply);check(!v.workshop&&v.selectedTab==3&&v.splitRebound()&&v.game->scene().pos.size()==7920&&v.game->scene().links.size()==49352&&tensile::encodeReboundRecipe(v.game->recipe())==staged,"apply exact authored native graph");
    check(v.capture(out/L"04-rebound-applied.bmp",w,h),"native applied scene capture");
    v.game->setDraw(.4f);v.game->setLift(.2f);for(int tick=0;tick<15;++tick)v.step();
    check(v.game->draw()>0&&v.game->lift()>0&&v.game->stats().badParticles==0,"ordinary independent native grip actuation");
    v.key('R',true);check(v.game->draw()==0.f&&v.game->lift()==0.f&&tensile::encodeReboundRecipe(v.game->recipe())==staged,"reset exact authored split configuration");
    std::printf("Rebound graphical workshop %s %d checks\n",ok?"PASS":"FAIL",checks);return ok?0:1;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show) try {
    int argc=0; LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    bool reboundStagedTesting=argc==3&&std::wstring(argv[1])==L"--rebound-staged-witness";
    bool reboundWorkshopTesting=argc==3&&std::wstring(argv[1])==L"--rebound-workshop-witness";
    bool placementTesting=argc==3&&std::wstring(argv[1])==L"--placement-workshop-witness";
    bool inspectorTesting=argc==3&&std::wstring(argv[1])==L"--inspector-workshop-witness";
    bool historyTesting=argc==3&&std::wstring(argv[1])==L"--history-workshop-witness";
    bool materialTesting=argc==3&&std::wstring(argv[1])==L"--material-workshop-witness";
    bool chuteTesting=argc==3&&std::wstring(argv[1])==L"--chute-workshop-witness";
    bool geometryTesting=argc==3&&std::wstring(argv[1])==L"--geometry-workshop-witness";
    bool reverseTesting=argc==3&&std::wstring(argv[1])==L"--reverse-workshop-witness";
    bool freeformTesting=argc==3&&std::wstring(argv[1])==L"--freeform-workshop-witness";
    bool linkedRelayTesting=argc==3&&std::wstring(argv[1])==L"--linked-relay-workshop-witness";
    bool workshopTesting=argc==3&&std::wstring(argv[1])==L"--workshop-witness";
    bool relayTesting=argc==3&&std::wstring(argv[1])==L"--relay-witness";
    bool craneTesting=argc==3&&std::wstring(argv[1])==L"--crane-witness";
    bool testing=argc==3&&std::wstring(argv[1])==L"--witness";
    bool counterweightTesting=argc==3&&std::wstring(argv[1])==L"--counterweight-witness";
    bool cascadeTesting=argc==3&&std::wstring(argv[1])==L"--cascade-witness";
    bool splitReboundTesting=argc==3&&std::wstring(argv[1])==L"--split-rebound-witness";
    bool twinReboundTesting=argc==3&&std::wstring(argv[1])==L"--twin-rebound-witness";
    bool reboundTesting=argc==3&&std::wstring(argv[1])==L"--rebound-witness";
    bool recipeTesting=argc==4&&std::wstring(argv[1])==L"--recipe-witness";
    bool recipeLaunch=argc==3&&std::wstring(argv[1])==L"--recipe";
    std::filesystem::path out=(reboundStagedTesting||reboundWorkshopTesting||splitReboundTesting||twinReboundTesting||placementTesting||inspectorTesting||historyTesting||materialTesting||chuteTesting||geometryTesting||reverseTesting||freeformTesting||linkedRelayTesting||workshopTesting||relayTesting||craneTesting||testing||reboundTesting||cascadeTesting||counterweightTesting)?std::filesystem::path(argv[2]):recipeTesting?std::filesystem::path(argv[3]):std::filesystem::path();
    std::filesystem::path rec=(recipeTesting||recipeLaunch)?std::filesystem::path(argv[2]):std::filesystem::path();
    LocalFree(argv);
    if(reboundStagedTesting||reboundWorkshopTesting||splitReboundTesting||twinReboundTesting||placementTesting||inspectorTesting||historyTesting||materialTesting||chuteTesting||geometryTesting||reverseTesting||freeformTesting||linkedRelayTesting||workshopTesting||relayTesting||craneTesting||testing||recipeTesting||reboundTesting||cascadeTesting||counterweightTesting) setFatalQuiet(true);
    View v;
    if(reboundStagedTesting) return reboundWorkshopWitness(v,out,true);
    if(recipeTesting||recipeLaunch)v.authored=tensile::loadRecipe(rec);
    if(argc==1)v.startFirstRepair();
    else v.selectTab(craneTesting?7:counterweightTesting?6:cascadeTesting?5:reboundTesting?4:recipeTesting||recipeLaunch?3:0);
    if(reboundWorkshopTesting) return reboundWorkshopWitness(v,out);
    if(placementTesting) return placementWorkshopWitness(v,out);
    if(inspectorTesting) return inspectorWorkshopWitness(v,out);
    if(historyTesting) return historyWorkshopWitness(v,out);
    if(materialTesting) return materialWorkshopWitness(v,out);
    if(chuteTesting) return chuteWorkshopWitness(v,out);
    if(geometryTesting) return geometryWorkshopWitness(v,out);
    if(reverseTesting) return reverseWorkshopWitness(v,out);
    if(freeformTesting) return freeformWorkshopWitness(v,out);
    if(linkedRelayTesting) return linkedRelayWorkshopWitness(v,out);
    if(workshopTesting) return workshopWitness(v,out);
    if(relayTesting) return relayWitness(v,out);
    if(craneTesting) return craneWitness(v,out);
    if(counterweightTesting) return counterweightWitness(v,out);
    if(cascadeTesting) return cascadeWitness(v,out);
    if(splitReboundTesting) return splitReboundWitness(v,out);
    if(twinReboundTesting) return twinReboundWitness(v,out);
    if(reboundTesting) return reboundWitness(v,out);
    if(recipeTesting) return recipeWitness(v,out);
    if(testing) return witness(v,out);
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=handle;
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.lpszClassName=L"TensileSlingPress";
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"TENSILE - Contraption chambers",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,1120,780,nullptr,nullptr,inst,&v);
    if(!hwnd) return 2;ShowWindow(hwnd,show);SetTimer(hwnd,1,12,nullptr);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return int(msg.wParam);
} catch(const std::exception& e) {if(wcsstr(GetCommandLineW(),L"--rebound-staged-witness")||wcsstr(GetCommandLineW(),L"--rebound-workshop-witness")||wcsstr(GetCommandLineW(),L"--split-rebound-witness")||wcsstr(GetCommandLineW(),L"--twin-rebound-witness")||wcsstr(GetCommandLineW(),L"--placement-workshop-witness")||wcsstr(GetCommandLineW(),L"--inspector-workshop-witness")||wcsstr(GetCommandLineW(),L"--history-workshop-witness")||wcsstr(GetCommandLineW(),L"--material-workshop-witness")||wcsstr(GetCommandLineW(),L"--chute-workshop-witness")||wcsstr(GetCommandLineW(),L"--geometry-workshop-witness")||wcsstr(GetCommandLineW(),L"--reverse-workshop-witness")||wcsstr(GetCommandLineW(),L"--freeform-workshop-witness")||wcsstr(GetCommandLineW(),L"--linked-relay-workshop-witness")||wcsstr(GetCommandLineW(),L"--workshop-witness")||wcsstr(GetCommandLineW(),L"--relay-witness")||wcsstr(GetCommandLineW(),L"--crane-witness")||wcsstr(GetCommandLineW(),L"--witness")||wcsstr(GetCommandLineW(),L"--recipe-witness")||wcsstr(GetCommandLineW(),L"--rebound-witness")||wcsstr(GetCommandLineW(),L"--cascade-witness")||wcsstr(GetCommandLineW(),L"--counterweight-witness"))std::fprintf(stderr,"%s\n",e.what());else MessageBoxA(nullptr,e.what(),"TENSILE startup error",MB_OK|MB_ICONERROR);return 3;}
