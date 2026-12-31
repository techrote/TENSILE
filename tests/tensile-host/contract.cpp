// CPU-only contract of production TENSILE authored geometry, not a solver witness.
#include "tensile_press.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <set>

using namespace tensile;
namespace {
void require(bool ok,const char* message) { if(!ok) throw std::runtime_error(message); }
size_t stock(const Scene& s,uint32_t id) {return std::count(s.source.begin(),s.source.end(),id);}
void sceneContract(const RigRecipe& q,size_t cargo,size_t second=0) {
    Scene s=buildRigScene(q);
    require(!s.pos.empty() && s.pos.size()<=kMaxParticles,"particle count");
    require(s.pos.size()==s.vel.size()&&s.vel.size()==s.phase.size()&&s.phase.size()==s.source.size(),"particle arrays");
    require(stock(s,1)==cargo&&stock(s,2)==second,"stock identity census");
    require(s.matCount>0 && s.matCount<=kMaxMaterials,"material count");
    require(s.substeps>0 && s.substeps<=kMaxSubsteps,"substeps");
    require(!s.groupStart.empty()&&s.groupStart.front()==0&&s.groupStart.back()==s.links.size(),"colour group coverage");
    require(s.grips.size()<=kMaxGrips,"grip count");
    for(size_t i=0;i<s.pos.size();++i) {
        auto p=s.pos[i];auto v=s.vel[i];auto phase=s.phase[i];
        require(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&p.w>0&&std::isfinite(p.w),"finite geometry");
        require(p.x>=s.boxMin.x&&p.x<=s.boxMax.x&&p.y>=s.boxMin.y&&p.y<=s.boxMax.y&&p.z>=s.boxMin.z&&p.z<=s.boxMax.z,"geometry within fixture");
        require(v.x==0&&v.y==0&&v.z==0&&v.w==0,"initial velocity");
        require((phase&255u)<static_cast<uint32_t>(s.matCount),"particle material");
        auto grip=(phase>>10)&63u;
        require(!grip||((phase&kFlagPinned)&&grip<=s.grips.size()),"grip membership");
    }
    std::set<std::pair<uint32_t,uint32_t>> edges;
    for(size_t g=1;g<s.groupStart.size();++g) {
        require(s.groupStart[g]>s.groupStart[g-1]&&s.groupStart[g]<=s.links.size(),"nonempty group");
        std::vector<bool> used(s.pos.size(),false);
        for(auto i=s.groupStart[g-1];i<s.groupStart[g];++i) {
            auto l=s.links[i];
            require(l.a<s.pos.size()&&l.b<s.pos.size()&&l.a!=l.b,"valid link indices");
            require(l.material<s.matCount&&std::isfinite(l.rest)&&l.rest>0,"valid link material/rest");
            require(!used[l.a]&&!used[l.b],"disjoint colour group");
            used[l.a]=used[l.b]=true;
            require(edges.emplace(std::min(l.a,l.b),std::max(l.a,l.b)).second,"unique link");
            auto a=s.pos[l.a],b=s.pos[l.b];float d=std::hypot(a.x-b.x,a.y-b.y,a.z-b.z);
            require(std::abs(l.rest-d)<1e-5f,"rest length matches geometry");
        }
    }
    std::cout<<q.name<<": "<<s.pos.size()<<" particles, "<<s.links.size()<<" links\n";
}
void invalidRecipe(const std::filesystem::path& p,const std::string& content) {
    {std::ofstream out(p);out<<content;require(bool(out),"write test recipe");}
    bool rejected=false;
    try {auto q=loadRecipe(p);(void)buildRigScene(q);} catch(const std::runtime_error&) {rejected=true;}
    require(rejected,"invalid recipe accepted");
    std::filesystem::remove(p);
}
}
int main(int argc,char** argv) try {
    require(argc==2,"usage: tensile-host-contract <authored recipe>");
    sceneContract(builtInRecipe(Chamber::Sling),27);
    sceneContract(builtInRecipe(Chamber::Bridge),27);
    sceneContract(builtInRecipe(Chamber::Transfer),27);
    auto authored=loadRecipe(argv[1]);require(authored.catchNet&&authored.name=="Twin-Net Catchworks","authored fixture");
    sceneContract(authored,64);
    sceneContract(builtInRecipe(Chamber::Rebound),275,504);
    for(int i=0;i<5;++i)sceneContract(cascadeRecipe(i),320,1536);
    for(bool light:{false,true})sceneContract(counterweightRecipe(light),1470,3696);
    sceneContract(builtInRecipe(Chamber::Crane),585);
    auto crane=buildRigScene(builtInRecipe(Chamber::Crane));
    require(crane.pos.size()==3834&&crane.links.size()==5768&&std::count_if(crane.links.begin(),crane.links.end(),[](Link l){return l.material==6;})==4,"gantry topology and four latch links");
    auto weak=buildRigScene(cascadeRecipe(0)),strong=buildRigScene(cascadeRecipe(1)),noNet=buildRigScene(cascadeRecipe(2));
    require(weak.pos.size()==strong.pos.size()&&weak.links.size()==strong.links.size()&&weak.mat[6].linkBreak>0&&strong.mat[6].linkBreak==0,"cascade fracture comparison");
    require(weak.pos.size()-noNet.pos.size()==2580 && weak.links.size()>noNet.links.size(),"actual safety weave removed");
    auto relay=buildRigScene(cascadeRecipe(3)),blocked=buildRigScene(cascadeRecipe(4));
    require(relay.pos.size()==17406&&relay.links.size()==64257&&relay.pos.size()==blocked.pos.size()&&relay.links.size()==blocked.links.size(),"relay geometry and matched control");
    unsigned primary=0,secondary=0,blockedPrimary=0,blockedSecondary=0;
    auto stages=[](const Scene& s,unsigned& p,unsigned& q){for(auto l:s.links)if(l.material==6){if(s.pos[l.a].y<1.9f)++q;else ++p;}};
    stages(relay,primary,secondary);stages(blocked,blockedPrimary,blockedSecondary);
    require(primary==213&&secondary==213&&blockedPrimary==0&&blockedSecondary==213,"independent relay stage seams with primary-only reinforced control");
    auto dense=buildRigScene(counterweightRecipe(false)),light=buildRigScene(counterweightRecipe(true));
    require(dense.pos.size()==18228&&dense.links.size()==192618&&dense.pos.size()==light.pos.size()&&dense.links.size()==light.links.size()&&dense.mat[2].density>light.mat[2].density,"counterweight comparison");
    for(bool lightVariant:{false,true})sceneContract(counterweightRecipe(lightVariant,true),1470,3696);
    auto lock=buildRigScene(counterweightRecipe(false,true)),lockLight=buildRigScene(counterweightRecipe(true,true));
    require(lock.pos.size()==22026&&lock.links.size()==217493&&stock(lock,4)==2280&&lock.grips.size()==2,"native interlock topology");
    require(lock.pos.size()==lockLight.pos.size()&&lock.links.size()==lockLight.links.size()&&lock.phase==lockLight.phase&&lock.source==lockLight.source&&lock.groupStart==lockLight.groupStart&&lock.mat[2].density>lockLight.mat[2].density,"interlock matched control topology");
    const auto bad=std::filesystem::current_path()/"invalid-tensile-host-recipe.tensile";
    invalidRecipe(bad,"tensile 2\ntemplate sling\n");
    invalidRecipe(bad,"tensile 1\ntemplate unknown\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\nsubsteps 0\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\ncargo_shape 4000000 4000000 2\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\nsubsteps 2\nsubsteps 3\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\nreceiver 0.47 0.115 0 17 7 7 2\n");
    invalidRecipe(bad,"tensile 1\ntemplate sling\ncloth 30 13 0.24 0.1 trailing\n");
    invalidRecipe(bad,"tensile 1\ntemplate bridge\nseam_column 0\n");
    std::cout<<"TENSILE production scene/recipe CPU contracts passed; solver and gameplay NOT executed.\n";
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}

