#include "skate3/deck_lab.hpp"
#include <bit>
#include <cmath>
#include <iostream>
using namespace skate3;using namespace skate3::research;
namespace {
unsigned checks{};float f(std::uint32_t w){return std::bit_cast<float>(w);}std::uint32_t u(float x){return std::bit_cast<std::uint32_t>(x);}
void require(bool b,const char* text){++checks;if(!b)throw std::runtime_error(text);}
PoseWords carrier(const BodyWords& b,float dt){PoseWords pose{};for(unsigned c=0;c<3;++c)std::copy_n(b.begin()+16+4*c,3,pose.begin()+4*c);for(unsigned k=0;k<3;++k)pose[12+k]=u(std::fma(f(b[8+k]),dt,f(b[4+k])));return pose;}
void target_bind(DeckLab& lab){auto& actor=*lab.skater();const auto root=carrier(lab.body(),lab.timestep());const auto pose=actor.bind_world_pose(root);auto com=pose[23];const auto weights=skater_com_weights(actor.definition,reference_query_candidate());
    // Explicit HOST static-pose diagnostic, not live native IK/COM producer.
    for(unsigned k=0;k<3;++k){float sum=0;for(unsigned i=0;i<24;++i)sum+=f(weights.fractional[i])*f(pose[i][12+k]);com[12+k]=u(sum);}actor.set_targets({pose[23],root,com,com});
}
}
int main(int argc,char**argv){try{
    require(!native_collision_groups_allow(4,5)&&!native_collision_groups_allow(5,4),"Normal board/rider groups filter own contacts");require(native_collision_groups_allow(5,0),"Normal skater admits world group");
    const auto ops=reference_skater_spawn_candidate();
    const VectorWords short_input{u(1e-8f),0,0,u(7)};require(skater_velocity_clamp_candidate(short_input,u(40),ops)==short_input,"Native short clamp preserves all four lanes");
    const auto capped=skater_velocity_clamp_candidate({u(30),u(40),0,0},u(40),ops);require(std::abs(f(capped[0])-24)<1e-5f&&std::abs(f(capped[1])-32)<1e-5f,"Native velocity cap independent 3-4-5 oracle");
    for(unsigned a=0;a<21;++a)for(unsigned b=0;b<21;++b)require(native_collision_groups_allow(a,b)==native_collision_groups_allow(b,a),"Native group matrix symmetric");
    for(unsigned a=0;a<21;++a)for(unsigned b=0;b<21;++b){ // ==== online physics ==== 827679B4: online only 4-4, 5-5, 5-6 / 6-5 and 5-7 / 7-5 stop colliding
        const bool dropped=(a==4&&b==4)||(a==5&&b==5)||(a==5&&(b==6||b==7))||(b==5&&(a==6||a==7));
        require(native_collision_groups_allow(a,b,true)==native_collision_groups_allow(b,a,true),"Online group matrix symmetric");
        require(native_collision_groups_allow(a,b,true)==(!dropped&&native_collision_groups_allow(a,b)),"Online group matrix differs only in its four pairs");
        if(dropped)require(native_collision_groups_allow(a,b),"The online-only pairs collide offline");
        const bool skaters=a>=4&&a<=7&&b>=4&&b<=7; // ==== skate 1 physics ==== 82628D48
        require(skate1_collision_groups_allow(a,b,false)==native_collision_groups_allow(a,b),"Skate 1 alone: the same pairs");
        require(skate1_collision_groups_allow(a,b,true)==(!skaters&&native_collision_groups_allow(a,b,true)),"Skate 1 online: no skater touches another, nor his own board");}
    {   // 82BD9FB0 arithmetic: velocity = refined(1/dt) * (new - previous); 0x400 flag copies previous.
        SkaterComPublication pub;pub.centre_of_mass={u(1),u(2),u(3),0};
        publish_centre_of_mass(pub,{u(1.5f),u(2),u(2),0},u(1.f/60),false,ops);
        require(pub.previous[0]==u(1)&&std::abs(f(pub.velocity[0])-30)<1e-3f&&f(pub.velocity[1])==0&&std::abs(f(pub.velocity[2])+60)<1e-3f,"COM publication velocity is (new-old)/dt");
        publish_centre_of_mass(pub,{u(2),u(2),u(2),0},u(1.f/60),true,ops);require(pub.previous==pub.centre_of_mass,"0x400 flag replaces previous COM after the velocity");
    }
    if(argc!=5)throw std::runtime_error("Usage: skater_solve_tests BOARD PROFILE RIG PARENTS");
    auto p=read_deck_profile(argv[1]);auto s=SkaterProfile::read(argv[2]);auto r=SkaterRigPose::read(argv[3]);auto t=SkaterJointTopology::read(argv[4],s);
    CollisionAsset floor;floor.name="shared analytic floor";Triangle tri;tri.points={Vec3{-100,0,-100},Vec3{0,0,100},Vec3{100,0,-100}};tri.one_sided=true;tri.has_edges=true;tri.edges={0x20,0x20,0x20};floor.triangles={tri};CollisionWorld world(std::move(floor));
    DeckLab lab(p),replay(p),legacy(p);lab.reset({0,.2f,0},{0,0,2});replay.reset({0,.2f,0},{0,0,2});legacy.reset({0,.2f,0},{0,0,2});
    { // ==== online physics ==== 82763E00: 25 passes online, the profile's (50) offline
        DeckLab on(p);require(!on.online()&&on.solver_passes()==p.iterations,"A lab starts offline with the profile's passes");
        on.set_online(true);require(on.solver_passes()==25u,"Online solves with 25 passes");
        on.set_online(false);require(on.solver_passes()==p.iterations,"Back offline: the profile's passes");}
    const auto root=carrier(lab.body(),0);lab.attach_skater(SkaterAssembly(s,r,t,root,p.simulation,cull_all_skater_pairs()));replay.attach_skater(SkaterAssembly(s,r,t,root,p.simulation,cull_all_skater_pairs()));
    std::uint64_t contact_ticks=0,actor_contact_ticks=0;float half_height=0;
    for(unsigned tick=0;tick<300;++tick){target_bind(lab);target_bind(replay);lab.tick(world);replay.tick(world);legacy.tick(world);
        require(lab.body()==replay.body(),"Shared board replay deterministic");for(unsigned i=0;i<26;++i)require(lab.skater()->state.parts[i].body==replay.skater()->state.parts[i].body,"Shared skater replay deterministic");
        require(lab.body()==legacy.body(),"Native normal board/rider exclusion preserves board momentum word-exactly");
        const auto debug=lab.last_solve();require(debug.joints==28&&debug.drives==51&&debug.reactions==39,"One shared board/skater row batch and reaction array");
        for(const auto& target:lab.skater()->drives.targets)require(target.body[35]==1&&target.body[31]==0,"Targets stay static zero response");
        contact_ticks+=debug.contacts>0;bool actor_contact=false;for(const auto& contact:lab.last_contacts())if(contact.body_a>=8&&contact.body_a<34)actor_contact=true;actor_contact_ticks+=actor_contact;
        if(tick==149)half_height=f(lab.body()[5]);
    }
    require(contact_ticks>0,"Shared board contacts reach solver");require(actor_contact_ticks>0,"Actual skater/world contacts reach shared solver");require(std::abs(f(lab.body()[5])-half_height)<.02f,"Shared board height bounded (HOST smoke threshold)");
    {   // Step 7: record part 0 is the deck frame; COM is the 24-part weighted sum of record translations.
        const auto& a=*lab.skater();require(a.record.pose[0][12]==lab.body()[4]&&a.record.pose[0][14]==lab.body()[6],"Record part 0 is the deck body frame");
        float host[3]{};for(unsigned i=0;i<24;++i)for(unsigned k=0;k<3;++k)host[k]+=f(a.weights.fractional[i])*f(a.record.pose[i][12+k]);
        bool close=true;for(unsigned k=0;k<3;++k)close=close&&std::abs(host[k]-f(a.record.centre_of_mass[k]))<1e-4f&&a.com.centre_of_mass[k]==a.record.centre_of_mass[k];
        require(close,"Published COM equals the weighted record COM (independent host sum)");
        const float height=f(a.com.centre_of_mass[1])-f(lab.body()[5]);require(height>.3f&&height<1.3f,"Physical COM sits above the deck (HOST smoke bounds)");
        std::cout<<"physical COM height above deck "<<height<<" m, COM velocity y "<<f(a.com.velocity[1])<<'\n';
    }
    const auto touches=[&](bool skate1,bool online,bool skate2=false){ // a fallen skater with a part inside the deck: contacts of his board with him, and of his own parts
        auto q=p;q.skate1_solver=skate1;q.skate2_solver=skate2;DeckLab fallen(q);fallen.reset({0,5,0});fallen.set_online(online);
        fallen.attach_skater(SkaterAssembly(s,r,t,carrier(fallen.body(),0),p.simulation,SkaterSelfCulling{}));fallen.skater()->assembly_group=6;
        std::copy_n(fallen.body().begin()+4,3,fallen.skater()->state.parts[13].body.begin()+4);fallen.tick(world);
        std::array<unsigned,3> n{};for(const auto& c:fallen.last_contacts())if(c.body_b>=8&&c.body_b<34){++n[c.body_a<8?0:1];n[2]+=c.body_a>c.body_b;}return n;}; // [2]: the higher part first
    const auto touch3=touches(false,false),touch3_online=touches(false,true),touch1=touches(true,false),touch1_online=touches(true,true);
    require(touch3[0]>0&&touch3[1]>0&&touch3_online[0]>0&&touch3_online[1]==0,"Skate 3 online: his board still hits him, his own parts do not");
    require(touch3[2]>0&&touch1[2]==0,"Skate 1 takes each pair of parts once, Skate 3 both ways round"); // 82B46BF8
    require(touch1[0]>0&&touch1[1]>0&&touch1_online[0]==0&&touch1_online[1]>0,"Skate 1 online: the other way round"); // 82628D48; 82681750, 82681C60
    const auto touch2=touches(false,false,true);require(touch2[0]>0&&touch2[1]>0&&touch2[2]>0,"Skate 2 alone: the same bodies touch as in Skate 3, both ways round"); // 826531BC
    require(touches(false,true,true)==std::array<unsigned,3>{},"Skate 2 online: no two bodies touch"); // 823A5700, 82645474
    const auto weight_after_a_step=[&](bool skate1){auto q=p;q.skate1_solver=skate1;DeckLab fallen(q);fallen.reset({0,5,0});
        fallen.attach_skater(SkaterAssembly(s,r,t,carrier(fallen.body(),0),p.simulation,cull_all_skater_pairs()));auto& hips=fallen.skater()->state.parts[23];hips.inertia[4]=u(.5f);fallen.tick(world);return hips.body[31]==u(.5f);};
    require(weight_after_a_step(true)&&!weight_after_a_step(false),"Skate 1's step takes a body's weight from its record anew, the later games keep the one it was set down with"); // 82B381F4, S2 8293E0A4
    const auto highest=[&](bool skate2){int best=-1;for(int cm=0;cm<60;++cm){auto q=p;q.skate2_solver=skate2;DeckLab fallen(q);fallen.reset({0,5,0}); // how far over the deck a part still gets a contact with it
        fallen.attach_skater(SkaterAssembly(s,r,t,carrier(fallen.body(),0),p.simulation,cull_all_skater_pairs()));fallen.skater()->assembly_group=6;auto& part=fallen.skater()->state.parts[13].body;
        std::copy_n(fallen.body().begin()+4,3,part.begin()+4);part[5]=u(f(part[5])+.01f*cm);fallen.tick(world);for(const auto& c:fallen.last_contacts())if(c.body_a<8&&c.body_b==8+13)best=cm;}return best;};
    const int high3=highest(false),high2=highest(true);std::cout<<"a part over the deck touches it up to "<<high3<<" cm, Skate 2 "<<high2<<" cm\n";
    require(high2>0&&high2<high3&&high3<59,"Skate 2: only when the boxes meet"); // 82653370
    const auto lying=[&](bool skate1,bool online=false,bool skate2=false){ // every part of him flat on a floor of 10 cm triangles: contacts of board and body with it
        CollisionAsset fine;for(int x=-20;x<20;++x)for(int z=-20;z<20;++z)for(const int half:{0,1}){const float l=.1f*x,n=.1f*z;Triangle small=tri;
            small.points=half?std::array<Vec3,3>{Vec3{l+.1f,0,n+.1f},Vec3{l+.1f,0,n},Vec3{l,0,n+.1f}}:std::array<Vec3,3>{Vec3{l,0,n},Vec3{l,0,n+.1f},Vec3{l+.1f,0,n}};fine.triangles.push_back(small);}
        const CollisionWorld ground(std::move(fine));auto q=p;q.skate1_solver=skate1;q.skate2_solver=skate2;q.thins_ground_contacts=false;DeckLab fallen(q);fallen.reset({0,.06f,0});fallen.set_online(online);
        fallen.attach_skater(SkaterAssembly(s,r,t,carrier(fallen.body(),0),p.simulation,cull_all_skater_pairs()));for(auto& part:fallen.skater()->state.parts)part.body[5]=u(.05f);
        fallen.tick(ground);std::array<unsigned,2> n{};for(const auto& c:fallen.last_contacts())++n[c.body_a<8?0:1];return n;};
    const auto lying3=lying(false),lying1=lying(true);std::cout<<"contacts lying: "<<lying3[0]<<'+'<<lying3[1]<<", Skate 1 "<<lying1[0]<<'+'<<lying1[1]<<'\n';
    require(lying3[1]>80&&lying1[1]==80,"Skate 1 keeps 80 contacts of the body, alone in a game too"); // 82634420
    require(lying1[0]>0&&lying1[0]<=80,"The board has its own 80"); // 82633868
    const auto online3=lying(false,true);require(online3[0]+online3[1]==80&&lying(false,true,true)==lying3,"Online Skate 3 keeps 80 of them together, Skate 2 all"); // 827642D8; 823A57FC
    const auto gp=lab.skater()->volumes();for(unsigned i=0;i<26;++i)require(gp[i].type()>=GpType::sphere&&gp[i].type()<=GpType::box,"Live primitive pose exported");
    std::cout<<"PASS "<<checks<<" shared checks; contacts ticks="<<contact_ticks<<" actor world ticks="<<actor_contact_ticks<<" board y="<<f(lab.body()[5])<<" velocity="<<f(lab.body()[10])<<" legacy="<<f(legacy.body()[10])<<" extras y="<<f(lab.skater()->state.parts[24].body[5])<<','<<f(lab.skater()->state.parts[25].body[5])<<" [static-pose HOST carrier; not Xbox capture]\n";
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<'\n';return 1;}}
