#include "tensile_press.h"
#include "fatal.h"
#include <cstdio>
#include <exception>
#include <array>
#include <algorithm>
#include <string_view>
using namespace tensile;
int main(int argc,char** argv) try {
    setFatalQuiet(true);
    // Opt-in native diagnostic for the authored, movable split-Rebound layout.
    // Record actual results without making an unqualified success/timing claim.
    if(argc==3&&std::string_view(argv[1])=="rebound-layout"){
        const auto authored=loadRecipe(argv[2]);
        if(authored.kind!=Chamber::Rebound||authored.reboundMode!=3)return 2;
        bool ok=true;
        for(int control:{0,1}){
            auto q=authored;if(control)q.reboundLayout.springMasks[1]=0;
            SlingPress g(q);
            const auto initial=g.particles();
            for(int t=0;t<65;++t){g.setDraw((t+1)*.01f);g.advance();}
            for(int t=0;t<85;++t){g.setLift((t+1)*.01f);g.advance();}
            for(int t=0;t<120;++t)g.advance();
            const auto before=g.frame();
            const bool held=std::abs(g.draw()-.65f)<.002f&&std::abs(g.lift()-.85f)<.002f&&before.broken==0&&g.stats().badParticles==0;
            ok&=held;
            g.release();for(int t=0;t<535;++t){g.advance();if(int(g.frame().result)>=int(Result::Seated))break;}
            const auto f=g.frame();
            std::printf("layout control=%d masks=%u/%u links=%zu centers=%.2f/%.2f held=%d result=%d A/B=%u/%u fuses=%u seams=%u peaks=%.3f/%.3f dwell=%u bad=%u\n",
                control,reboundSpringMask(q,0),reboundSpringMask(q,1),g.scene().links.size(),reboundBayCenter(q,0),reboundBayCenter(q,1),held,int(f.result),f.lower[0],f.lower[1],f.latchBroken,f.targetBroken,f.peakRamSpeed,f.peakCargoSpeed,f.settleTicks,g.stats().badParticles);
            ok&=f.originalFound==550&&f.stockFound[0]==275&&f.stockFound[1]==275&&g.stats().badParticles==0&&g.draw()==g.target()&&g.lift()==g.liftTarget();
            // This specific full-spring layout has a demonstrated two-stock result.
            if(reboundSpringMask(authored,0)==63&&reboundSpringMask(authored,1)==63&&
                authored.reboundLayout.couplerRows==0&&std::abs(reboundBayCenter(authored,0)+1.5f)<.001f&&
                std::abs(reboundBayCenter(authored,1)-1.65f)<.001f)
                ok&=control?(f.result==Result::Missed&&f.lower[0]==275&&f.lower[1]==0):
                    (f.result==Result::Seated&&f.lower[0]==275&&f.lower[1]==275&&f.settleTicks==requiredSettledTicks);
            g.reset();const auto& reset=g.particles();bool exact=reset.size()==initial.size();
            for(size_t i=0;i<reset.size()&&exact;++i)exact=reset[i].id==initial[i].id&&reset[i].position.x==initial[i].position.x&&reset[i].position.y==initial[i].position.y&&reset[i].position.z==initial[i].position.z;
            ok&=exact&&g.draw()==0&&g.lift()==0&&g.frame().broken==0;
        }
        return ok?0:1;
    }
    // Opt-in comparison for the new physical cross-bank connection.
    // Both cases use identical input and local spring masks. A-only draw
    // tests a transfer path to B without a B local restoring bank.
    if(argc==3&&std::string_view(argv[1])=="rebound-coupler"){
        const auto authored=loadRecipe(argv[2]);
        if(authored.kind!=Chamber::Rebound||authored.reboundMode!=3||!authored.reboundLayout.couplerRows||
            reboundSpringMask(authored,0)==0||reboundSpringMask(authored,1)!=0)return 2;
        bool ok=true;float disconnectedB=0,connectedB=0;
        for(bool connected:{false,true}){
            auto q=authored;if(!connected)q.reboundLayout.couplerRows=0;
            SlingPress g(q);const auto initial=g.particles();
            const auto links=std::count_if(g.scene().links.begin(),g.scene().links.end(),[&](const auto& l){return reboundCouplerLink(g.scene(),l);});
            for(int t=0;t<65;++t){g.setDraw((t+1)*.01f);g.advance();}
            for(int t=0;t<120;++t)g.advance();
            const auto before=g.frame();
            const bool held=std::abs(g.draw()-.65f)<.002f&&g.lift()==0&&g.stats().badParticles==0&&before.broken==0&&before.couplerIntact==links;
            ok&=held;g.release();float maxStrain=before.couplerMaxAbsStrain;
            std::array<float,2> excursion{};
            for(int t=0;t<535;++t){
                g.advance();const auto& f=g.frame();
                maxStrain=std::max(maxStrain,f.couplerMaxAbsStrain);
                for(unsigned z=0;z<2;++z)excursion[z]=std::max(excursion[z],std::abs(f.ramCenterX[z]-before.ramCenterX[z]));
                if(int(f.result)>=int(Result::Seated))break;
            }
            const auto f=g.frame();
            (connected?connectedB:disconnectedB)=excursion[1];
            std::printf("coupler connected=%d links=%zu intact=%u held=%d strain_max=%.6f ram_excursion_A/B=%.6f/%.6f end_A/B=%.5f/%.5f result=%d caught=%u/%u fuses=%u seams=%u bad=%u\n",
                connected,size_t(links),f.couplerIntact,held,maxStrain,excursion[0],excursion[1],f.ramCenterX[0],f.ramCenterX[1],int(f.result),f.lower[0],f.lower[1],f.latchBroken,f.targetBroken,g.stats().badParticles);
            ok&=f.originalFound==550&&f.stockFound[0]==275&&f.stockFound[1]==275&&f.couplerIntact==links&&g.stats().badParticles==0&&std::isfinite(maxStrain)&&std::isfinite(excursion[0])&&std::isfinite(excursion[1])&&g.draw()==g.target()&&g.lift()==g.liftTarget();
            g.reset();const auto& reset=g.particles();bool exact=reset.size()==initial.size();
            for(size_t i=0;i<reset.size()&&exact;++i)exact=reset[i].id==initial[i].id&&reset[i].position.x==initial[i].position.x&&reset[i].position.y==initial[i].position.y&&reset[i].position.z==initial[i].position.z;
            ok&=exact&&g.draw()==0&&g.lift()==0&&g.frame().broken==0;
        }
        // Only the exact qualified alternating-row fixture has a motion
        // envelope. Other authored masks remain diagnostic, not calibrated.
        const bool qualified=authored.reboundLayout.couplerRows==85&&reboundSpringMask(authored,0)==63&&
            std::abs(reboundBayCenter(authored,0)+1.15f)<.001f&&std::abs(reboundBayCenter(authored,1)-1.15f)<.001f;
        if(qualified){
            const bool motion=disconnectedB<.02f&&connectedB>.25f&&connectedB>disconnectedB+.2f;
            std::printf("coupler motion contrast %s (not a stock-recovery claim)\n",motion?"PASS":"FAIL");ok&=motion;
        }
        return ok?0:1;
    }
    if(argc>1&&std::string_view(argv[1])=="liftworks-relay"){
        bool ok=true;
        for(int mode:{1,2}){
            auto q=counterweightRecipe(false,true);q.liftSensor.dwellTicks=45;q.liftSensor.shelfTicks=75;q.liftConstruction.retainer=true;q.liftConstruction.floorLayers=3;q.liftRelay.mode=mode;
            SlingPress g(q);int a=-1,b=-1,alow=-1,blow=-1;uint32_t aDwell=0;
            std::printf("mode=%d stockA=%u stockB=%u particles=%zu links=%zu\n",mode,liftPlatenCount(q),liftRelayCount(q),g.scene().pos.size(),g.scene().links.size());
            for(int t=0;t<70;++t)g.advance();g.setDraw(1);for(int t=0;t<270;++t)g.advance();
            auto f=g.frame();ok&=!f.interlockTripped&&!f.relayTripped&&f.relayTravel==0&&f.relayFound==liftRelayCount(q)&&f.relayLow==0;
            g.release();
            for(int t=0;t<1210;++t){g.advance();f=g.frame();if(a<0&&f.interlockTripped)a=t;if(alow<0&&f.interlockLow==liftPlatenCount(q))alow=t;
                if(!f.relayTripped)aDwell=liftPlatenSettled(q,f)?aDwell+1:0;
                if(b<0&&f.relayTripped){b=t;ok&=aDwell+1>=q.liftRelay.dwellTicks&&liftPlatenSettled(q,f);}if(blow<0&&f.relayLow)blow=t;
                if(t%120==0||int(f.result)>=int(Result::Seated)){std::printf("t=%d state=%d A=%u@%.3f travel=%.3f B=%u@%.3f travel=%.3f Bspeed=%.3f Bsensor=%u events=%d/%d/%d/%d bad=%u broken=%u\n",t,int(f.result),f.interlockLow,f.interlockCenterY,f.interlockTravel,f.relayLow,f.relayCenterY,f.relayTravel,f.relaySpeed,f.relaySensorTicks,a,alow,b,blow,g.stats().badParticles,f.broken);std::fflush(stdout);}
                if(int(f.result)>=int(Result::Seated))break;
            }
            ok&=g.stats().badParticles==0&&f.broken==0&&f.interlockFound==liftPlatenCount(q)&&f.interlockLow==liftPlatenCount(q)&&f.relayFound==liftRelayCount(q)&&a>=0&&alow>a;
            ok&=mode==1?(f.result==Result::Seated&&b>alow&&blow>b&&f.relayLow==liftRelayCount(q)&&f.settleTicks==requiredSettledTicks):(f.result==Result::Missed&&b<0&&blow<0&&f.relayTravel==0&&f.relayCenterY>2.f);
            g.reset();f=g.frame();ok&=!f.relayTripped&&f.relayLow==0&&f.relayFound==liftRelayCount(q)&&f.relayTravel==0&&f.relaySensorTicks==0;
        }return ok?0:1;
    }
    const bool unretained=argc==3&&std::string_view(argv[1])=="interlock-unretained";
    if(unretained||(argc==4&&std::string_view(argv[1])=="interlock-recipe")){
        bool ok=true;
        // Compare the authored positive and high-threshold counterpart; or remove just the upper guide.
        for(int mode=0;mode<(unretained?1:2);++mode){
            auto q=loadRecipe(argv[2+mode]);
            if(unretained){if(!q.liftConstruction.retainer)return 2;q.liftConstruction.retainer=false;}
            if(q.kind!=Chamber::Counterweight||!q.interlock)return 2;
            SlingPress g(q);const auto count=liftPlatenCount(q);int trigger=-1,drop=-1;
            for(int t=0;t<70;++t)g.advance();
            g.setDraw(1.f);for(int t=0;t<270;++t)g.advance();
            auto f=g.frame();
            ok &= !f.interlockTripped&&f.interlockTravel==0&&f.interlockSensorTicks==0&&f.interlockFound==count;
            g.release();
            for(int t=0;t<730;++t){
                g.advance();f=g.frame();
                if(trigger<0&&f.interlockTripped)trigger=t;
                if(drop<0&&f.interlockLow)drop=t;
                if(t%60==0||int(f.result)>=int(Result::Seated)){
                    std::printf("authored=%d t=%d state=%d sensor=%u/%u trip=%d drop=%d gate=%.3f platenY=%.3f low=%u/%u bad=%u\n",mode,t,int(f.result),f.interlockSensorTicks,q.liftSensor.dwellTicks,trigger,drop,f.interlockTravel,f.interlockCenterY,f.interlockLow,f.interlockFound,g.stats().badParticles);
                    std::fflush(stdout);
                }
                if(int(f.result)>=int(Result::Seated))break;
            }
            ok &= g.stats().badParticles==0&&f.broken==0&&f.interlockFound==count;
            if(unretained)ok &= f.result==Result::Missed&&trigger>=int(q.liftSensor.dwellTicks)-1&&drop<0&&f.interlockTravel>=1.f&&f.interlockLow==0&&f.interlockCenterY>2.f;
            else ok &= mode==0?(f.result==Result::Seated&&trigger>=int(q.liftSensor.dwellTicks)-1&&drop>trigger&&f.interlockLow==count):(f.result==Result::Missed&&trigger<0&&drop<0&&f.interlockTravel==0);
            g.reset();f=g.frame();
            ok &= f.result==Result::Ready&&!f.interlockTripped&&f.interlockTravel==0&&f.interlockSensorTicks==0&&f.interlockFound==count;
        }
        return ok?0:1;
    }
    if(argc>1&&std::string_view(argv[1])=="interlock"){
        bool ok=true;
        for(int mode:{0,1,2}){
            SlingPress g(counterweightRecipe(mode==1,true));int trigger=-1,drop=-1;
            std::printf("interlock %d %zu particles %zu links\n",mode,g.scene().pos.size(),g.scene().links.size());
            for(int t=0;t<70;t++)g.advance();
            g.setDraw(mode==2?0.f:1.f);for(int t=0;t<270;t++)g.advance();
            auto f=g.frame();ok &= !f.interlockTripped&&f.interlockTravel==0&&f.interlockFound==2280&&f.interlockCenterY>2.2f;
            g.release();
            for(int t=0;t<730;t++){g.advance();f=g.frame();if(trigger<0&&f.interlockTripped)trigger=t;if(drop<0&&f.interlockLow)drop=t;
              if(t%60==0||int(f.result)>=int(Result::Seated)){std::printf("mode=%d t=%d state=%d trigger=%d drop=%d gate=%.3f load=%.3f count=%u low=%u speed=%.3f lever=%.3f/%.3f broken=%u bad=%u\n", mode,t,int(f.result),trigger,drop,f.interlockTravel,f.interlockCenterY,f.interlockFound,f.interlockLow,f.interlockSpeed,f.stockCenterY[0],f.stockCenterY[1],f.broken,g.stats().badParticles);std::fflush(stdout);}if(int(f.result)>=int(Result::Seated))break;
              }
            ok &= g.stats().badParticles==0 && f.broken==0&& f.interlockFound==2280 && (mode==0?(f.result==Result::Seated&&trigger>=0&&drop>trigger&&f.interlockLow==2280):(f.result==Result::Missed&&trigger<0&&drop<0&&f.interlockTravel==0&&f.interlockCenterY>2.2f));
        }return ok?0:1;
    }
    if(argc>1 && std::string_view(argv[1])=="relay") {
        bool ok=true;
        for(int mode:{3,4}){SlingPress g(cascadeRecipe(mode)); int primary=-1,secondary=-1;
            std::printf("relay mode=%d particles=%zu links=%zu seam=%u\n",mode,g.scene().pos.size(),g.scene().links.size(),g.seamLinks()); std::fflush(stdout);
            for(int t=0;t<70;t++)g.advance(); g.setDraw(1); for(int t=0;t<220;t++)g.advance();
            auto f=g.frame();ok &= f.primarySeamBroken==0&&f.secondarySeamBroken==0&&f.heldAbove[1]==1536;
            g.setLift(1);g.release();
            for(int t=0;t<740;t++){g.advance();f=g.frame();if(primary<0&&f.primarySeamBroken)primary=t;if(secondary<0&&f.secondarySeamBroken)secondary=t;
            if(t%30==0 || int(f.result)>=int(Result::Seated)){std::printf("mode=%d t=%d state=%d primary=%u secondary=%u first=%d/%d upper=%u/%u lower=%u/%u held=%u/%u floor=%u/%u broken=%u stock=%u speed=%.3f bad=%u\n",mode,t,int(f.result),f.primarySeamBroken,f.secondarySeamBroken,primary,secondary,f.upper[0],f.upper[1],f.lower[0],f.lower[1],f.heldAbove[0],f.heldAbove[1],f.floorEver[0],f.floorEver[1],f.broken,f.originalFound,f.speed,g.stats().badParticles); std::fflush(stdout);}if(int(f.result)>=int(Result::Seated))break;}
            ok &= g.stats().badParticles==0&&f.originalFound==1856&&f.floorEver[0]+f.floorEver[1]==0&&f.result==Result::Seated&&(mode==3?(primary>=0&&secondary>primary&&f.primarySeamBroken==213&&f.secondarySeamBroken==213&&f.broken==426):(primary<0&&secondary<0&&f.broken==0));
        }return ok?0:1;
    }
    if(argc>1) {
        SlingPress t(Chamber::Transfer);bool pass=true;
        for(auto targets:{std::array{1.f,0.f},std::array{0.f,1.f},std::array{1.f,1.f}}) {
            t.reset();for(int i=0;i<70;i++)t.advance();
            t.setLift(targets[0]);for(int i=0;i<100;i++)t.advance();
            t.setDraw(targets[1]);for(int i=0;i<160;i++)t.advance();
            t.release();for(int i=0;i<490;i++){t.advance();if(int(t.frame().result)>=int(Result::Seated))break;}
            auto f=t.frame();std::printf("transfer %.2f %.2f state=%d cargo=(%.3f %.3f %.3f) inside=%u broken=%u speed=%.3f bad=%u\n",targets[0],targets[1],int(f.result),f.cargo.x,f.cargo.y,f.cargo.z,f.inside,f.broken,f.speed,t.stats().badParticles);
            pass &= t.stats().badParticles==0 && f.broken==0 && (targets[0]+targets[1]>1.5f?(f.result==Result::Seated&&f.inside==27):(f.result==Result::Missed&&f.inside==0));
        }
        return pass?0:1;
    }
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
