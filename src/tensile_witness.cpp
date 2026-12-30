#include "tensile_press.h"
#include "fatal.h"
#include <cstdio>
#include <exception>
using namespace tensile;
int main() try {
    setFatalQuiet(true);
    SlingPress g;
    std::printf("particles=%zu links=%zu substeps=%d\n",g.scene().pos.size(),g.scene().links.size(),g.scene().substeps);
    bool ok=true;
    struct Trial {float draw;int wait;Result expected;};
    for(Trial trial:{Trial{1.f,240,Result::Seated}, {0.f,75,Result::Missed}, {1.55f,125,Result::Torn}, {.95f,105,Result::Seated}, {.95f,0,Result::Missed}, {1.07f,75,Result::Seated}}) {
        const float target=trial.draw;
        g.reset();
        ok &= g.frame().result==Result::Ready && g.frame().inside==0;
        for(int i=0;i<70;i++) g.advance();
        g.drawBy(target);
        for(int i=0;i<trial.wait;i++) g.advance();
        auto show=[&](int i) {
            auto f=g.frame();
            std::printf("target=%.2f t=%d state=%d cargo=(%.3f %.3f %.3f) receiver=%u max_speed=%.3f broken=%u bad=%u gpu_ms=%.3f\n",
                        target,i,int(f.result),f.cargo.x,f.cargo.y,f.cargo.z,f.inside,f.speed,f.broken,g.stats().badParticles,g.stats().gpuMs);
        };
        show(-1);
        ok &= g.frame().result!=Result::Seated && g.frame().inside==0;
        if(trial.wait==240) ok &= g.frame().cargo.x < .52f && g.frame().cargo.x > .27f;
        g.release();
        for(int i=0;i<490;i++) {
            g.advance();
            if(i%60==0) show(i);
            if(int(g.frame().result)>=int(Result::Seated)) {show(i);break;}
        }
        ok &= g.stats().badParticles==0;
        ok &= g.frame().result==trial.expected;
    }
    SlingPress b(Chamber::Bridge);
    std::printf("bridge particles=%zu links=%zu seam=%u\n",b.scene().pos.size(),b.scene().links.size(),b.seamLinks());
    for(float target:{0.f,.15f,.65f,1.f,1.3f}) {
        b.reset(); for(int i=0;i<70;i++) b.advance();
        b.setDraw(target); for(int i=0;i<220;i++) b.advance();
        auto report=[&](int i){auto f=b.frame();std::printf("bridge draw=%.2f tick=%d state=%d cargo=(%.3f %.3f %.3f) inside=%u broken=%u seam=%u speed=%.3f bad=%u\n", target,i,int(f.result),f.cargo.x,f.cargo.y,f.cargo.z,f.inside,f.broken,f.seamBroken,f.speed,b.stats().badParticles);};
        report(-1); bool holds=target<.16f; ok &= holds?(b.frame().broken==0&&b.frame().inside==0&&b.frame().cargo.y>1.f):(b.frame().seamBroken==63&&b.frame().broken==63&&b.frame().inside==27); b.release(); for(int i=0;i<490;i++){b.advance();if(i%120==0)report(i);if(int(b.frame().result)>=int(Result::Seated)){report(i);break;}}
        ok &= b.stats().badParticles==0 && b.frame().result==(holds?Result::Missed:Result::Seated);
    }
    return ok?0:1;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what()); return 2;
}
