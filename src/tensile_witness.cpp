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
    return ok?0:1;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what()); return 2;
}
