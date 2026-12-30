#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <exception>
#include <memory>
#include <string>
#include <vector>
#include "tensile_press.h"

namespace {
using tensile::Result;
struct View {
    std::unique_ptr<tensile::SlingPress> game;
    bool dragging=false;
    int lastY=0;
    POINT handle{};
    float scale=1;
    double carry=0;
    std::chrono::steady_clock::time_point last=std::chrono::steady_clock::now();

    void paint(HWND hwnd) {
        RECT rect; GetClientRect(hwnd,&rect);
        PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps);
        int w=rect.right,h=rect.bottom;
        if(w<=0||h<=0) {EndPaint(hwnd,&ps);return;}
        HDC buf=CreateCompatibleDC(dc);
        HBITMAP bitmap=CreateCompatibleBitmap(dc,w,h);
        auto old=SelectObject(buf,bitmap);
        auto solid=[&](RECT q,COLORREF c) {
            HBRUSH b=CreateSolidBrush(c);FillRect(buf,&q,b);DeleteObject(b);
        };
        solid(rect,RGB(16,21,26));
        scale=std::max(1.f,std::min(w/2.9f,(h-130)/1.95f));
        const float cy=h*.77f;
        auto project=[&](Vec3 p)->POINT {
            return {LONG(w*.45f+scale*(p.x+.50f*p.z)),LONG(cy-scale*(p.y-.22f*p.z))};
        };
        auto line=[&](POINT a,POINT b,COLORREF c,int thickness=1) {
            HPEN pen=CreatePen(PS_SOLID,thickness,c);
            auto previous=SelectObject(buf,pen);
            MoveToEx(buf,a.x,a.y,nullptr);LineTo(buf,b.x,b.y);
            SelectObject(buf,previous);DeleteObject(pen);
        };
        for(int i=0;i<=12;i++) {
            const float x=-1.04f+i*.20f;
            line(project({x,0,-.55f}),project({x,0,.55f}),RGB(38,49,56));
        }
        for(int i=0;i<=10;i++) {
            const float z=-.55f+i*.11f;
            line(project({-1.04f,0,z}),project({1.43f,0,z}),RGB(38,49,56));
        }
        // This is the fixed backing frame for the guide on the kinematic draw bar.
        line(project({1.18f,0,-.35f}),project({1.18f,1.42f,-.35f}),RGB(67,77,89),8);
        line(project({1.18f,1.42f,-.35f}),project({-.85f,1.42f,-.35f}),RGB(67,77,89),8);
        const auto& particles=game->particles();
        std::vector<const ParticleSample*> ordered;
        ordered.reserve(particles.size());
        for(auto& p:particles) ordered.push_back(&p);
        std::stable_sort(ordered.begin(),ordered.end(),[](auto a,auto b) {
            return a->position.z-.30f*a->position.x+.22f*a->position.y <
                   b->position.z-.30f*b->position.x+.22f*b->position.y;
        });
        std::array<HBRUSH,kMaxMaterials> brushes{};
        for(int i=0;i<game->scene().matCount;i++) {
            auto c=game->scene().mat[i].color;
            brushes[i]=CreateSolidBrush(RGB(c[0]*255,c[1]*255,c[2]*255));
        }
        auto normalPen=SelectObject(buf,GetStockObject(NULL_PEN));
        auto normalBrush=GetCurrentObject(buf,OBJ_BRUSH);
        for(const auto* p:ordered) {
            auto q=project(p->position); int radius=std::max(2,int(scale*p->radius+.6f));
            SelectObject(buf,brushes[p->material]);
            Ellipse(buf,q.x-radius,q.y-radius,q.x+radius+1,q.y+radius+1);
        }
        SelectObject(buf,normalBrush);SelectObject(buf,normalPen);
        for(auto b:brushes) if(b) DeleteObject(b);
        for(auto& p:particles) if(p.material==5&&p.position.z>.24f) handle=project(p.position);
        line(project({1.18f,1.42f,-.35f}),handle,RGB(151,141,108));
        auto label=[&](int x,int y,const wchar_t* s,COLORREF c) {
            SetTextColor(buf,c);TextOutW(buf,x,y,s,lstrlenW(s));
        };
        SetBkMode(buf,TRANSPARENT);
        auto normalFont=SelectObject(buf,GetStockObject(DEFAULT_GUI_FONT));
        label(18,16,L"TENSILE  /  THE SLING PRESS",RGB(222,226,226));
        label(18,40,L"Drag the teal bar down (or Up/Down). Aim near 100%; wait for cargo to roll up to the red rib, then press Space. R retries.",RGB(162,178,181));
        const auto f=game->frame();
        const int stroke=int(game->draw()*100.f+.5f);
        const wchar_t* status=L"READY";
        switch(f.result) {
            case Result::Drawing: status=L"DRAWING";break;
            case Result::Released: status=L"RIB OPENING / CARGO IN MOTION";break;
            case Result::Seated: status=L"CARGO SEATED";break;
            case Result::Torn: status=L"WEAVE TORN";break;
            case Result::Missed: status=L"CATCH MISSED";break;
            default: break;
        }
        std::wstring hud=std::wstring(status)+L"   |   Stroke: "+std::to_wstring(stroke)+L"%   |   Broken links: "+std::to_wstring(f.broken)+L"   |   Cargo in catcher: "+std::to_wstring(f.inside)+L"/27";
        label(18,h-38,hud.c_str(),RGB(230,205,161));
        SelectObject(buf,normalFont);
        BitBlt(dc,0,0,w,h,buf,0,0,SRCCOPY);
        SelectObject(buf,old);DeleteObject(bitmap);DeleteDC(buf);EndPaint(hwnd,&ps);
    }
};
LRESULT CALLBACK handle(HWND hwnd,UINT message,WPARAM wp,LPARAM lp) {
    if(message==WM_NCCREATE) {
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    }
    auto* v=reinterpret_cast<View*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(!v) return DefWindowProcW(hwnd,message,wp,lp);
    try {
        switch(message) {
        case WM_PAINT:v->paint(hwnd);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_TIMER: {
            const auto now=std::chrono::steady_clock::now();
            v->carry+=std::min(.075,std::chrono::duration<double>(now-v->last).count());
            v->last=now;
            for(int i=0;i<4 && v->carry>=1./60;i++,v->carry-=1./60) v->game->advance();
            v->carry=std::min(v->carry,.025);
            InvalidateRect(hwnd,nullptr,FALSE);return 0;
        }
        case WM_KEYDOWN:
            if(wp=='R') v->game->reset();
            if(wp==VK_SPACE) v->game->release();
            if(wp==VK_DOWN) v->game->drawBy(.08f);
            if(wp==VK_UP) v->game->drawBy(-.08f);
            if(wp==VK_ESCAPE) DestroyWindow(hwnd);
            return 0;
        case WM_LBUTTONDOWN: {
            const int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
            if(std::hypot(float(x-v->handle.x),float(y-v->handle.y))<std::max(20.f,.15f*v->scale)) {
                v->dragging=true;v->lastY=y;SetCapture(hwnd);
            }
            return 0;
        }
        case WM_MOUSEMOVE:
            if(v->dragging) {
                const int y=GET_Y_LPARAM(lp);
                v->game->drawBy((y-v->lastY)/(.59f*v->scale));v->lastY=y;
            }
            return 0;
        case WM_LBUTTONUP:
            if(v->dragging) {v->dragging=false;ReleaseCapture();}
            return 0;
        case WM_CAPTURECHANGED:v->dragging=false;return 0;
        case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;
        }
    } catch(const std::exception& e) {
        MessageBoxA(hwnd,e.what(),"TENSILE runtime error",MB_OK|MB_ICONERROR);
        DestroyWindow(hwnd);return 0;
    }
    return DefWindowProcW(hwnd,message,wp,lp);
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show) try {
    View v;v.game=std::make_unique<tensile::SlingPress>();
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=handle;
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.lpszClassName=L"TensileSlingPress";
    if(!RegisterClassW(&wc)) return 1;
    HWND hwnd=CreateWindowExW(0,wc.lpszClassName,L"TENSILE - The Sling Press",WS_OVERLAPPEDWINDOW,
                             CW_USEDEFAULT,CW_USEDEFAULT,1120,780,nullptr,nullptr,inst,&v);
    if(!hwnd) return 2;
    ShowWindow(hwnd,show);SetTimer(hwnd,1,12,nullptr);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0) {TranslateMessage(&msg);DispatchMessageW(&msg);}
    return int(msg.wParam);
} catch(const std::exception& e) {
    MessageBoxA(nullptr,e.what(),"TENSILE startup error",MB_OK|MB_ICONERROR);return 3;
}
