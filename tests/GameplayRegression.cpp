#include "game/Combat.h"
#include "world/Endless.h"
#include "world/Collision.h"
#include "core/Config.h"
#include <iostream>
#include <stdexcept>
#include <string>
static void Require(bool value,const char* message) { if(!value) throw std::runtime_error(message); }
int main() {
    using namespace ac;
    try {
        for(int shooter=0;shooter<4;++shooter) for(int victim=0;victim<4;++victim) {
            ent::Actor actor{}; actor.pos={100,100}; actor.hp=100;
            ent::Projectile shot{}; shot.ownerSlot=shooter; shot.fromPlayer=true; shot.damage=30; shot.pos={106,107}; shot.radius=1; shot.life=2;
            float shield=100,cd=0,quiet=15; bool active=false;
            bool hit=game::HitPlayer(shot,victim,actor,{200,107},shield,cd,quiet,active);
            Require(hit==(shooter!=victim),"PvP ownership matrix");
            Require(actor.hp==(shooter==victim?100:70),"PvP health damage");
        }
        ent::Actor actor{}; actor.pos={100,100}; actor.hp=100;
        float shield=40,cd=0,quiet=20; bool active=true;
        ent::Projectile shot{}; shot.ownerSlot=1; shot.damage=50; shot.pos={120,107}; shot.radius=1; shot.life=2;
        Require(game::HitPlayer(shot,0,actor,{200,107},shield,cd,quiet,active),"front shield intercept");
        Require(actor.hp==100 && shield==0 && cd==30 && !active && quiet==0,"shield break absorbs bullet and locks 30s");
        game::TickShield(shield,cd,quiet,29); Require(shield==0,"no premature shield recharge");
        game::TickShield(shield,cd,quiet,1); Require(shield==100 && cd==0,"shield recharge after 30s");
        shield=50; quiet=0; game::TickShield(shield,cd,quiet,14); Require(shield==50,"regen waits for quiet period");
        game::TickShield(shield,cd,quiet,1); Require(shield==52,"regen rate");
        active=true; shot.pos={101,107}; shot.life=2;
        game::HitPlayer(shot,0,actor,{200,107},shield,cd,quiet,active);
        Require(actor.hp==50 && shield==52,"rear hit bypasses directional shield");
        ent::Explosion blast{}; blast.pos={130,107}; blast.ownerSlot=1; blast.damage=30;
        game::BlastPlayer(blast,0,actor,{200,107},shield,cd,quiet,active);
        Require(shield==22 && actor.hp==50,"blast damages facing shield");
        blast.ownerSlot=0;
        Require(!game::BlastPlayer(blast,0,actor,{200,107},shield,cd,quiet,active),"own blast preserves rocket jump");
        std::vector<ent::Explosion> explosions(1); explosions[0].pos={0,0}; explosions[0].life=explosions[0].maxLife=.35f; explosions[0].damage=30;
        std::vector<ent::Actor> bots(1); bots[0].hp=100; bots[0].pos={10,0};
        std::vector<ent::Particle> particles; std::vector<ent::Pickup> pickups;
        ent::UpdateExplosions(explosions,bots,actor,particles,pickups,.01f);
        ent::UpdateExplosions(explosions,bots,actor,particles,pickups,.002f);
        Require(bots[0].hp==70,"explosion applies damage exactly once at varying dt");
        world::Map empty; empty.rows.assign(20,std::string(40,'.'));
        std::vector<ent::Grenade> grenades; explosions.clear();
        ent::ShootGrenade(grenades,{100,100},{1,0},900,45,2);
        ent::UpdateGrenades(empty,grenades,explosions,particles,.05f,[](const ent::Grenade& g) { return g.pos.x>=115; });
        Require(grenades.empty() && explosions.size()==1 && explosions[0].ownerSlot==2 && explosions[0].damage==45,"grenade actor impact retains owner and damage");
        Require(explosions[0].pos.x<=116,"grenade impact uses spatial steps");
        explosions.clear(); ent::ShootGrenade(grenades,{100,100},{1,0},100,30,1); grenades[0].life=.001f;
        ent::UpdateGrenades(empty,grenades,explosions,particles,.02f);
        Require(grenades.empty() && explosions.size()==1,"grenade fuse detonates in open air");
        for(int seed=0;seed<40;++seed) {
            world::Map incremental,bulk; world::EndlessState a,b; a.seed=b.seed=seed;
            world::InitEndless(incremental,a); world::InitEndless(bulk,b);
            for(int x=0;x<=400;++x) world::UpdateEndless(incremental,a,x*16.0f);
            world::UpdateEndless(bulk,b,400*16.0f);
            Require(incremental.rows==bulk.rows,"endless deterministic across generation cadence");
            Require((int)bulk.rows[0].size()==b.generatedUpToTileX,"endless generation cursor matches width");
            for(const auto& row:bulk.rows) Require(row.size()==bulk.rows[0].size(),"endless rows align");
            for(int start=40;start<b.generatedUpToTileX;start+=24) {
                int platforms=0,tiers=0;
                for(const auto& row:bulk.rows) { int count=0; for(int x=start;x<start+24;++x) count+=row[x]=='='; platforms+=count; if(count) ++tiers; }
                Require(platforms>=25 && tiers==3,"each chunk has wide platforms across three tiers");
            }
        }
        world::Map m; m.rows.assign(20,std::string(30,'.'));
        for(int x=0;x<30;++x) m.rows[14][x]='#';
        for(int x=8;x<14;++x) m.rows[11][x]='=';
        ent::Actor bot{}; bot.pos={112,210}; bot.onGround=true; bot.hp=100;
        actor.pos={160,100}; auto params=game::GetDifficultyParams(game::Difficulty::Medium);
        ent::BotAI(m,bot,actor,params,1.0f/60);
        Require(bot.hasNavTarget && bot.vel.y<0,"bot selects and jumps toward reachable upper platform");
        std::cout<<"PASS: PvP all slots, shield direction/break/regen, blast ownership/once, 40 terrain seeds, bot vertical pursuit\n";
        return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
