#include "world/Endless.h"
#include "core/Config.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace ac::world {
static uint32_t Hash(uint32_t x,uint32_t seed) {
    uint32_t h=x*374761393u+seed*668265263u;
    h=(h^(h>>13))*1274126177u; return h^(h>>16);
}
void InitEndless(Map& map, EndlessState& state) {
    state.generatedUpToTileX=40; state.score=0; state.spawnTimer=0; state.distanceTraveled=0;
    map={}; map.name="Endless";
    // A bounded vertical band leaves room for three platform tiers.
    map.rows.assign(24,std::string(40,'.'));
    for(int y=14;y<24;++y) for(int x=0;x<40;++x) map.rows[y][x]='#';
    for(int i=0;i<5;++i) {
        int y=11-(i%3)*3, start=7+i*6;
        for(int x=start;x<start+5;++x) map.rows[y][x]='=';
    }
    map.playerSpawn={4.0f*cfg::TILE,12.0f*cfg::TILE};
    map.botSpawns={{30.0f*cfg::TILE,10.0f*cfg::TILE}};
    state.startX=map.playerSpawn.x;
}
void UpdateEndless(Map& map,EndlessState& state,float playerWorldX) {
    const int target=static_cast<int>(std::floor(playerWorldX/cfg::TILE))+48;
    while(state.generatedUpToTileX<target) {
        const int start=state.generatedUpToTileX, width=24, chunk=(start-40)/width;
        for(auto& row:map.rows) row.resize(start+width,'.');
        int floor=14+static_cast<int>(Hash(chunk,state.seed)%3)-1;
        // Terrain is generated for an entire chunk before any platforms are stamped.
        for(int x=0;x<width;++x) {
            bool gap=x>=16 && x<18 && Hash(chunk,state.seed+100)%3==0;
            if(!gap) for(int y=floor;y<(int)map.rows.size();++y) map.rows[y][start+x]='#';
        }
        // Wide, overlapping stepping stones: at most 3 tiles rise, reachable with a normal jump.
        const int offsets[]={1,5,9,14,18};
        const int rises[]={3,6,9,6,3};
        for(int i=0;i<5;++i) {
            int w=5+static_cast<int>(Hash(chunk*7+i,state.seed+200)%2);
            for(int x=offsets[i];x<std::min(width,offsets[i]+w);++x) map.rows[floor-rises[i]][start+x]='=';
        }
        state.generatedUpToTileX+=width;
    }
    state.distanceTraveled=std::max(state.distanceTraveled,playerWorldX-state.startX);
    state.score=static_cast<int>(state.distanceTraveled/cfg::TILE);
}
}
