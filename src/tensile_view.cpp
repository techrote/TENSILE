#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <bit>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include "tensile_press.h"
#include "fatal.h"

namespace {
using tensile::Result;
using tensile::Chamber;
constexpr COLORREF bg=RGB(16,21,26), muted=RGB(164,180,184), pale=RGB(227,231,229), teal=RGB(80,202,194), amber=RGB(244,188,80);
struct View {
    std::unique_ptr<tensile::SlingPress> game;
    bool dragging=false, paused=false, up=false, down=false, liftUp=false, liftDown=false, lowerUp=false, lowerDown=false, fine=false, showStrain=true, cutaway=true;
    int originX=0, originY=0, camera=2;
    float originTarget=0, dragScale=1, scale=1;
    POINT handle{}, liftHandle{}; bool liftSelected=false;
    double carry=0;
    std::chrono::steady_clock::time_point last=std::chrono::steady_clock::now();
    bool transfer() const {return game->chamber()==Chamber::Transfer;}
    float target() const {return transfer()&&liftSelected?game->liftTarget():game->target();}
    void setTarget(float value) {if(transfer()&&liftSelected)game->setLift(value);else game->setDraw(value); }
    bool bridge() const {return game->chamber()==Chamber::Bridge;}
    void select(Chamber chamber) {
        stopInput();game.reset();game=std::make_unique<tensile::SlingPress>(chamber);
        paused=false;carry=0;camera=2;liftSelected=false;
    }
    bool canDraw() const {return game->frame().result==Result::Ready||game->frame().result==Result::Drawing;}
    void stopInput() { dragging=false; up=down=liftUp=liftDown=lowerUp=lowerDown=fine=false; }
    void focusLost() {stopInput();paused=true;carry=0;}
    bool beginDrag(int x,int y) {
        if(paused||!canDraw())return false;
        auto dist=[&](POINT p){return std::hypot(float(x-p.x),float(y-p.y));};
        const bool pickLift=transfer()&&dist(liftHandle)<dist(handle);
        if(dist(pickLift?liftHandle:handle)>std::max(25.f,.12f*scale))return false;
        stopInput();liftSelected=pickLift;
        dragging=true;originX=x;originY=y;originTarget=target();dragScale=(transfer()?(liftSelected?.43f:.53f):bridge()?.58f:.59f)*scale;return true;
    }
    void moveDrag(int x,int y) {
        if(dragging && !paused) setTarget(originTarget+(bridge()?x-originX:transfer()&&liftSelected?originY-y:y-originY)/std::max(1.f,dragScale));
    }
    void endDrag() {dragging=false;}
    void key(UINT k,bool press,bool repeat=false) {
        if(k==VK_UP||k=='W') {up=press;return;}
        if(k==VK_DOWN||k=='S') {down=press;return;}
        if(transfer()&&k=='A') {liftUp=press;return;}
        if(transfer()&&k=='D') {liftDown=press;return;}
        if(transfer()&&k=='Q') {lowerUp=press;return;}
        if(transfer()&&k=='E') {lowerDown=press;return;}
        if(k==VK_SHIFT) {fine=press;return;}
        if(!press||repeat) return;
        if(k=='1'||k==VK_F1) {select(Chamber::Sling);return;}
        if(k=='2'||k==VK_F2) {select(Chamber::Bridge);return;}
        if(k=='3'||k==VK_F3) {select(Chamber::Transfer);return;}
        if(k==VK_TAB&&transfer()) {stopInput();liftSelected=!liftSelected;return;}
        if(k=='R') {stopInput();game->reset();paused=false;carry=0;}
        if(k=='P') {paused=!paused;stopInput();carry=0;}
        if(k=='C') {stopInput();camera=(camera+1)%3;}
        if(k=='T') showStrain=!showStrain;
        if(k=='X') cutaway=!cutaway;
        if(k=='U'&&!paused&&game->reopen()) stopInput();
        if(k==VK_SPACE&&!paused) {stopInput();game->release();}
    }
    void step() {
        if(paused) return;
        if(!dragging && canDraw()) {
            const float rate=fine?.003f:.010f;
            if(transfer()) {
                const int liftInput=int(liftUp || (liftSelected&&up))-int(liftDown || (liftSelected&&down));
                const int lowerInput=int(lowerDown || (!liftSelected&&down))-int(lowerUp || (!liftSelected&&up));
                if(liftInput) game->setLift(game->liftTarget()+rate*liftInput);
                if(lowerInput) game->setDraw(game->target()+rate*lowerInput);
            } else if(down!=up) setTarget(target()+(down?rate:-rate));
        }
        game->advance();
    }
    void render(HDC buf,int w,int h) {
        auto solid=[&](RECT q,COLORREF c) {
            HBRUSH b=CreateSolidBrush(c); FillRect(buf,&q,b); DeleteObject(b);
        };
        solid({0,0,w,h},bg);
        int hudTop=std::max(170,h-144);
        float skew=camera==1?0.f:camera==2?-.62f:.50f, tilt=camera==1?0.f:.24f;
        scale=std::max(1.f,std::min((w-80)/3.2f,(hudTop-100)/1.76f));
        const float cy=hudTop-24;
        auto project=[&](Vec3 p)->POINT {
            return {LONG(w*.45f+scale*(p.x+skew*p.z)),LONG(cy-scale*(p.y-tilt*p.z))};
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
        HFONT font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
        auto normalFont=SelectObject(buf,font);
        for(int i=0;i<=12;i++) {
            const float x=-1.04f+i*.20f;
            line(project({x,0,-.55f}),project({x,0,.55f}),RGB(38,49,56));
        }
        for(int i=0;i<=10;i++) {
            float z=-.55f+i*.11f;
            line(project({-1.04f,0,z}),project({1.43f,0,z}),RGB(38,49,56));
        }
        line(project({1.18f,0,-.35f}),project({1.18f,1.42f,-.35f}),RGB(67,77,89),7);
        line(project({1.18f,1.42f,-.35f}),project({-.85f,1.42f,-.35f}),RGB(67,77,89),7);
        const auto& particles=game->particles();const auto& scene=game->scene();
        std::vector<const ParticleSample*> byId(scene.pos.size(),nullptr), ordered;
        ordered.reserve(particles.size());
        Vec3 bar{}, lift{}; unsigned bars=0,lifts=0;
        for(auto& p:particles) {
            ordered.push_back(&p);
            if(p.id>0 && p.id<=byId.size()) byId[p.id-1]=&p;
            if(p.material==5) {bar.x+=p.position.x;bar.y+=p.position.y;bar.z+=p.position.z;++bars;}
            if(transfer()&&p.material==6){lift.x+=p.position.x;lift.y+=p.position.y;lift.z+=p.position.z;++lifts;}
        }
        if(bars) {bar.x/=bars;bar.y/=bars;bar.z/=bars;handle=project(bar);}
        if(lifts){lift.x/=lifts;lift.y/=lifts;lift.z/=lifts;liftHandle=project(lift);}
        std::stable_sort(ordered.begin(),ordered.end(),[&](auto a,auto b) {
            return (camera==2?-1.f:1.f)*a->position.z-.25f*a->position.x+.20f*a->position.y <
                   (camera==2?-1.f:1.f)*b->position.z-.25f*b->position.x+.20f*b->position.y;
        });
        const auto broken=game->brokenMask();
        float peak=0;
        for(size_t i=0;i<scene.links.size();++i) {
            const auto& l=scene.links[i]; if((l.material!=0&&l.material!=6) || (broken[i/32]&(1u<<(i%32)))) continue;
            if(!byId[l.a]||!byId[l.b]) continue;
            Vec3 a=byId[l.a]->position,b=byId[l.b]->position;
            float tension=std::max(0.f,(std::hypot(a.x-b.x,a.y-b.y,a.z-b.z)/l.rest-1.f)/scene.mat[l.material].linkBreak);
            peak=std::max(tension,peak);
            if(l.rest>.056f) continue; // show only nearest warp/weft, not redundant support links
            COLORREF c=l.material==6?RGB(222,121,50):RGB(54,128,134);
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
        const float rimZ=bridge()?.352f:.308f;
        const float nearZ=camera==2?-rimZ:rimZ;
        const float catchLeft=bridge()?-.76f:.47f, catchRight=bridge()?.868f:1.174f;
        const float catchHeight=bridge()?.423f:.379f;
        auto isCatchCargo=[&](const ParticleSample* p){
            return p->material==1&&p->position.x>catchLeft&&p->position.x<catchRight&&p->position.y<catchHeight&&std::abs(p->position.z)<rimZ;
        };
        // The inspection cutaway renders the original solver particles, not a proxy payload.
        // The front wall remains physical; its outline is drawn below.
        auto particle=[&](const ParticleSample* p) {
            // View-only cutaway of the near catcher face. Native contacts stay intact.
            if(cutaway&&p->material==3&&p->position.y>.145f&&std::abs(p->position.z-nearZ)<.015f) return;
            auto q=project(p->position); int radius=std::max(2,int(scale*p->radius+(p->material==1?1.3f:.4f)));
            if(p->material==0) radius=std::max(2,radius/2);
            SelectObject(buf,brushes[p->material]);Ellipse(buf,q.x-radius,q.y-radius,q.x+radius+1,q.y+radius+1);
        };
        for(const auto* p:ordered) if(!cutaway||!isCatchCargo(p)) particle(p);
        if(cutaway) for(const auto* p:ordered) if(isCatchCargo(p)) particle(p);
        SelectObject(buf,normalBrush);SelectObject(buf,normalPen);
        for(auto b:brushes) if(b) DeleteObject(b);
        if(cutaway) {
            line(project({catchLeft,catchHeight,nearZ}),project({catchRight,catchHeight,nearZ}),RGB(76,124,96),1);
            line(project({catchLeft,.115f,nearZ}),project({catchLeft,catchHeight,nearZ}),RGB(76,124,96),1);
            line(project({catchRight,.115f,nearZ}),project({catchRight,catchHeight,nearZ}),RGB(76,124,96),1);
        }
        if(bridge()) {
            // Draw actual intact visible weak links on top of the lattice to locate the seam.
            for(size_t i=0;i<scene.links.size();++i) {
                const auto& l=scene.links[i];
                if(l.material!=6||l.rest>.056f||(broken[i/32]&(1u<<(i%32)))||!byId[l.a]||!byId[l.b]) continue;
                line(project(byId[l.a]->position),project(byId[l.b]->position),RGB(241,141,57),3);
            }
        }
        line(project({1.18f,1.42f,-.35f}),handle,RGB(132,128,102));
        if(canDraw()) {
            ring(handle, std::max(14,int(scale*.05f)),teal);
            POINT ghost=project(game->drawPose(game->target()));
            if(std::abs(game->draw()-game->target())>.025f) {line(handle,ghost,teal);ring(ghost,8,teal);}
        }
        if(transfer()) {
            line(project({-.86f,1.42f,-.35f}),liftHandle,RGB(132,128,102),2);
            if(canDraw()){ring(liftHandle,std::max(14,int(scale*.05f)),amber);
                POINT ghost=project(game->liftPose(game->liftTarget()));
                if(std::abs(game->lift()-game->liftTarget())>.025f){line(liftHandle,ghost,amber);ring(ghost,8,amber);}
                label(liftHandle.x-28,liftHandle.y-38,L"LIFT",amber);
                label(handle.x-22,handle.y-38,L"LOWER",teal);
                ring(liftSelected?liftHandle:handle,25,pale);
            }
        }
        const auto f=game->frame();
        const wchar_t* status=L"READY";
        switch(f.result) {
            case Result::Drawing: status=L"DRAWING";break;
            case Result::Released: status=(bridge()||transfer())?L"ATTEMPT LOCKED / WAIT FOR SETTLEMENT":L"RIB OPENING / CARGO IN MOTION";break;
            case Result::Seated: status=L"CARGO SEATED";break;
            case Result::Torn: status=L"WEAVE TORN";break;
            case Result::Missed: status=transfer()?L"CATCH MISSED / U TO REOPEN INTACT GRIPS":L"CATCH MISSED";break;
            default: break;
        }
        COLORREF result=f.result==Result::Seated?teal:(f.result==Result::Torn||f.result==Result::Missed?RGB(244,120,78):amber);
        solid({0,0,w,76},RGB(22,30,35));
        label(18,10,transfer()?L"TENSILE   /   TWIN-GRIP TRANSFER":bridge()?L"TENSILE   /   FRACTURE BRIDGE":L"TENSILE   /   THE SLING PRESS",pale);
        label(18,32,transfer()?L"Lift amber (A/D), lower teal (E/Q), or drag. Tab selects W/S. Space locks. U reopens on miss.":bridge()?L"Pull ring right to sever orange seam; Space locks attempt. Near wall cutaway (view only). R retry.":L"Drag ring down or hold W/S / Up/Down. Shift = fine. Space opens rib. R retry.",muted);
        label(18,53,L"1 Sling  2 Bridge  3 Transfer   P pause   C view   T strain   X cutaway   R retry  |  "+std::wstring(camera==1?L"SIDE":camera==2?L"REVERSE":L"OBLIQUE")+(cutaway?L" / CUTAWAY":L" / SOLID"),muted);
        solid({0,hudTop,w,h},RGB(23,31,37));
        label(18,hudTop+8,paused?L"PAUSED   |   Press P to resume":status,result);
        int barW=std::max(60,std::min(440,w-55));int left=18,y=hudTop+37;
        auto pos=[&](float x){return left+int(std::clamp((x+(transfer()?0.f:.20f))/(transfer()?1.f:1.75f),0.f,1.f)*barW);};
        solid({left,y,left+barW,y+9},RGB(49,63,70));
        if(!bridge()&&!transfer()) {
            solid({pos(.95f),y,pos(1.07f),y+9},RGB(69,137,93));
            solid({pos(1.16f),y,left+barW,y+9},RGB(103,50,39));
        } else if(bridge()) solid({pos(.40f),y,pos(1.3f),y+9},RGB(91,81,58));
        line({pos(game->draw()),y-4},{pos(game->draw()),y+13},pale,3);
        line({pos(game->target()),y-3},{pos(game->target()),y+12},teal,1);
        if(transfer()){
            solid({left,y,left+barW,y+9},RGB(49,63,70));
            solid({left,y,pos(game->draw()),y+9},RGB(37,127,122));
            line({pos(game->draw()),y-4},{pos(game->draw()),y+13},teal,3);
            line({pos(game->target()),y-3},{pos(game->target()),y+12},pale,1);
            solid({left,y+27,left+barW,y+36},RGB(49,63,70));
            solid({left,y+27,pos(game->lift()),y+36},RGB(148,103,49));
            line({pos(game->lift()),y+23},{pos(game->lift()),y+40},amber,3);
            line({pos(game->liftTarget()),y+23},{pos(game->liftTarget()),y+40},pale,1);
            label(left+barW+12,y-5,L"TEAL LOWER / E Q",teal);
            label(left+barW+12,y+22,L"AMBER LIFT / A D",amber);
        }
        label(left,hudTop+(transfer()?81:51),transfer()?L"Lift "+std::to_wstring(int(game->lift()*100+.5f))+L"% / Lower "+std::to_wstring(int(game->draw()*100+.5f))+L"% | selected: "+(liftSelected?L"lift":L"lower"):L"Draw "+std::to_wstring(int(game->draw()*100+.5f))+L"%  / target "+std::to_wstring(int(target()*100+.5f))+L"%  |  "+std::wstring(bridge()?L"watch actual seam opening":L"green: 95-107%; red: overdraw"),pale);
        label(18,hudTop+(transfer()?108:75),L"Peak strain "+std::to_wstring(int(peak*100))+L"%    |    "+(bridge()?L"seam broken "+std::to_wstring(f.seamBroken)+L"/"+std::to_wstring(game->seamLinks()):L"broken links "+std::to_wstring(f.broken))+L"    |    cargo seated "+std::to_wstring(f.inside)+L"/27",result);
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
            if(wp==VK_ESCAPE) {DestroyWindow(hwnd);return 0;}
            v->key(UINT(wp),true,(lp&(1LL<<30))!=0); if(!v->dragging&&GetCapture()==hwnd) ReleaseCapture(); return 0;
        case WM_KEYUP:v->key(UINT(wp),false);return 0;
        case WM_LBUTTONDOWN:
            if(v->beginDrag(GET_X_LPARAM(lp),GET_Y_LPARAM(lp))) SetCapture(hwnd);return 0;
        case WM_MOUSEMOVE:v->moveDrag(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));return 0;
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
    cap(L"01-start.bmp");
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
    v.key('P',true);tick(90);check(v.game->draw()==before,"resume without stale input");
    v.key('R',true);tick(70);cap(L"08-reset.bmp");check(v.beginDrag(v.handle.x,v.handle.y),"handle picks after camera and retry");v.moveDrag(v.originX,v.originY+int(v.dragScale*1.55f+.5f));v.endDrag();tick(260);
    check(v.game->frame().result==Result::Torn&&v.game->frame().broken>12,"overdraw physically tears weave");cap(L"09-torn.bmp");
    { unsigned torn=0; for(auto b:v.game->brokenMask()) torn+=std::popcount(b); check(torn==v.game->frame().broken&&torn>12,"actual broken-link mask matches solver broken count"); }
    check(v.game->stats().badParticles==0,"no numerically bad particles");
    v.key('2',true);check(v.bridge()&&v.game->frame().result==Result::Ready&&v.game->seamLinks()==63,"select distinct fracture bridge");
    tick(70);cap(L"10-bridge-start.bmp");check(v.game->frame().seamBroken==0&&v.game->frame().cargo.y>1.f,"bridge initially supports cargo");
    check(v.beginDrag(v.handle.x,v.handle.y),"bridge horizontal drag picks rendered handle");
    v.moveDrag(v.originX+int(v.dragScale*.15f+.5f),v.originY);v.endDrag();tick(220);
    check(v.game->frame().seamBroken==0&&v.game->frame().cargo.y>1.f,"underdraw leaves physical bridge intact");
    v.key(VK_SPACE,true);tick(490);check(v.game->frame().result==Result::Missed&&v.game->frame().inside==0,"underdraw correctly misses");cap(L"11-bridge-missed.bmp");
    v.key('R',true);tick(70);cap(L"12-bridge-reset.bmp");
    check(v.beginDrag(v.handle.x,v.handle.y),"bridge drag after reset");v.moveDrag(v.originX+int(v.dragScale*.65f+.5f),v.originY);v.endDrag();tick(50);cap(L"13-bridge-fracture.bmp");tick(170);
    check(v.game->frame().seamBroken==63&&v.game->frame().broken==63&&v.game->frame().inside==27,"seam alone fractures and lowers actual cargo");
    v.key(VK_SPACE,true);tick(100);check(v.game->frame().result==Result::Seated&&v.game->frame().speed<.18f,"stable lower catch qualified");cap(L"14-bridge-seated.bmp");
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
    v.key('U',true);
    const auto& reopened=v.game->particles();
    bool exact=frozen.size()==reopened.size();
    for(size_t i=0;i<frozen.size()&&exact;++i)
        exact=frozen[i].id==reopened[i].id&&frozen[i].position.x==reopened[i].position.x&&frozen[i].position.y==reopened[i].position.y&&frozen[i].position.z==reopened[i].position.z;
    check(v.game->frame().result==Result::Drawing&&exact&&v.game->lift()>.99f&&v.game->draw()==0&&v.game->frame().broken==stuck.broken,"intact miss reopens exact native state without reset");
    v.key('E',true);tick(100);v.key('E',false);tick(160);v.key(VK_SPACE,true);tick(100);
    check(v.game->frame().result==Result::Seated&&v.game->frame().inside==27&&v.game->frame().broken==0,"recovered missed attempt using direct lower grip");
    cap(L"17b-transfer-recovered.bmp");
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
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show) try {
    int argc=0; LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    bool testing=argc==3&&std::wstring(argv[1])==L"--witness";
    std::filesystem::path out=testing?std::filesystem::path(argv[2]):std::filesystem::path();LocalFree(argv);
    if(testing) setFatalQuiet(true);
    View v;v.game=std::make_unique<tensile::SlingPress>();
    if(testing) return witness(v,out);
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=handle;
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.lpszClassName=L"TensileSlingPress";
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"TENSILE - Contraption chambers",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,1120,780,nullptr,nullptr,inst,&v);
    if(!hwnd) return 2;ShowWindow(hwnd,show);SetTimer(hwnd,1,12,nullptr);
    MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return int(msg.wParam);
} catch(const std::exception& e) {if(wcsstr(GetCommandLineW(),L"--witness"))std::fprintf(stderr,"%s\n",e.what());else MessageBoxA(nullptr,e.what(),"TENSILE startup error",MB_OK|MB_ICONERROR);return 3;}
