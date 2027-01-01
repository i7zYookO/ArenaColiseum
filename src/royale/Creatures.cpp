// Guards, bosses and the enormous ones: who they are and how each one attacks.
#include "royale/Match.h"

#include "core/Config.h"
#include "raymath.h"
#include "world/Collision.h"

#include <algorithm>
#include <cmath>

namespace ac::royale {
namespace {
constexpr float kTile = static_cast<float>(cfg::TILE);
using R = Rarity;
Vector2 Direction(Vector2 v) { return Vector2LengthSqr(v) < .0001f ? Vector2{1, 0} : Vector2Normalize(v); }

// name, hint, hp, scale, damage, speed, look, reward, colour, weapons, attacks, pause, flies, wide
constexpr CreatureDef kCreatures[K_COUNT] = {
    {"","",0,1,1,1,0,R::Common,0,{0,0,0},{0,0,0,0,0},9,false,1},
    {"Guardia","Cuida su rincón",80,1,.55f,.8f,0,R::Common,5,{1,7,19},{0,0,0,0,0},9,false,1},
    {"Esqueleto","Viene de a montones",55,1,.5f,.85f,4,R::Common,7,{0,122,1},{0,0,0,0,0},9,false,1},
    {"Murciélago","Vuela y muerde",34,.9f,.45f,1.1f,5,R::Common,4,{7,58,0},{0,0,0,0,0},9,true,1},
    {"Copia","No es el de verdad",45,1.3f,.45f,1.1f,9,R::Common,4,{124,122,0},{0,0,0,0,0},9,false,1},
    {"Gelatina","Un pedazo que saltó",70,1.2f,.5f,.9f,6,R::Common,2,{0,1,0},{0,0,0,0,0},9,false,1},
    // Bosses
    {"El Bruto","Pisotones y anillos de balas",420,1.7f,.8f,.72f,1,R::Rare,1,{20,21,31},{S_Stomp,S_Ring,S_Ring,S_Stomp,S_Ring},4.6f,false,1},
    {"Reina de Plasma","Anillos y rayos de energía",620,1.9f,.8f,.8f,2,R::Epic,4,{45,46,18},{S_Ring,S_Laser,S_Ring,S_Laser,S_Ring},4.6f,false,1},
    {"Titán del Caos","Hace de todo y rompe todo",1000,2.4f,.8f,.6f,3,R::Legendary,6,{33,36,24},{S_Stomp,S_Ring,S_Summon,S_Laser,S_Stomp},3.6f,false,1},
    {"Gólem de Piedra","Lanza rocas y levanta púas del suelo",880,2.2f,.85f,.5f,7,R::Epic,3,{99,99,31},{S_Stomp,S_Boulders,S_Spikes,S_Boulders,S_Spikes},4.2f,false,1},
    {"Nigromante","Levanta esqueletos y lanza cráneos",520,1.6f,.5f,.7f,8,R::Epic,4,{147,45,147},{S_Summon,S_Skulls,S_Blink,S_Skulls,S_Puddles},4.0f,false,1},
    {"Sombra Ninja","Aparece a tu espalda y se multiplica",430,1.4f,.8f,1.25f,9,R::Rare,4,{124,122,128},{S_Blink,S_Fan,S_Clones,S_Blink,S_Fan},3.2f,false,1},
    {"Reina Avispa","Vuela, pica en picada y llueve aguijones",460,1.7f,.75f,1.0f,10,R::Rare,3,{7,62,58},{S_Rain,S_Dive,S_Fan,S_Dive,S_Ring},3.6f,true,1},
    {"Caballero Oscuro","Embiste y devuelve las balas",760,1.8f,.85f,.75f,11,R::Epic,5,{19,101,22},{S_Charge,S_Slash,S_Guard,S_Charge,S_Slash},3.8f,false,1},
    {"Bruja del Pantano","Charcos de veneno por todas partes",480,1.6f,.62f,.8f,12,R::Rare,2,{117,45,114},{S_Puddles,S_Rain,S_Bubbles,S_Puddles,S_Blink},3.8f,false,1},
    {"Centinela MK-9","Rayos en cruz y abanicos de cohetes",820,2.0f,.8f,.6f,13,R::Epic,0,{138,133,79},{S_Cross,S_Missiles,S_Laser,S_Missiles,S_Cross},4.2f,false,1},
    {"Minotauro","Embestidas que atraviesan paredes",860,2.1f,.9f,.85f,14,R::Epic,1,{125,31,125},{S_Charge,S_Charge,S_Stomp,S_Spikes,S_Roar},3.4f,false,1},
    {"Capitán Fantasma","Cañonazos y un gancho muy largo",680,1.8f,.8f,.8f,15,R::Epic,5,{83,56,83},{S_Cannons,S_Pull,S_Cannons,S_Slash,S_Mines},4.0f,false,1},
    {"Yeti","Congela todo lo que respira",780,2.1f,.85f,.7f,16,R::Epic,5,{116,116,29},{S_Nova,S_Boulders,S_Stomp,S_Nova,S_Roar},4.0f,false,1},
    {"Rey Cuervo","Tormentas de plumas desde el aire",440,1.6f,.75f,1.05f,17,R::Rare,4,{124,122,60},{S_Feathers,S_Dive,S_Feathers,S_Blink,S_Dive},3.4f,true,1},
    {"Mago del Tiempo","Te frena mientras él no se detiene",560,1.6f,.8f,.8f,18,R::Epic,0,{18,133,18},{S_Slow,S_Spiral,S_Blink,S_Spiral,S_Ring},4.2f,false,1},
    {"Cangrejo Blindado","Se encierra en su caparazón y hace burbujas",840,1.9f,.8f,.65f,19,R::Epic,1,{22,35,22},{S_Bubbles,S_Guard,S_Slash,S_Bubbles,S_Stomp},3.8f,false,1},
    {"Payaso Demente","Pelotas, cartas y dobles",540,1.7f,.8f,1.0f,20,R::Epic,6,{123,142,105},{S_Balls,S_Clones,S_Balls,S_Fan,S_Rain},3.6f,false,1},
    {"Conde Vampiro","Te roba la vida y suelta murciélagos",600,1.7f,.8f,.95f,21,R::Epic,1,{48,54,48},{S_Bats,S_Drain,S_Blink,S_Bats,S_Drain},3.6f,false,1},
    {"Samurái Carmesí","Cortes que vuelan",580,1.6f,.9f,1.05f,22,R::Epic,1,{126,122,126},{S_Slash,S_Charge,S_Slash,S_Guard,S_Fan},3.0f,false,1},
    {"Escorpión de Arena","Se entierra y sale debajo de ti",660,1.8f,.85f,.8f,23,R::Epic,3,{6,62,6},{S_Burrow,S_Mines,S_Fan,S_Burrow,S_Spikes},3.6f,false,1},
    {"Dama Eléctrica","Rayos del cielo y descargas",560,1.6f,.42f,.95f,24,R::Epic,5,{135,10,135},{S_Storm,S_Spiral,S_Storm,S_Blink,S_Laser},4.6f,false,1},
    {"Rey Gelatina","Aplasta y al morir se parte en dos",720,2.1f,.8f,.7f,25,R::Epic,2,{40,1,40},{S_Slam,S_Balls,S_Slam,S_Puddles,S_Ring},3.6f,false,1},
    {"El Verdugo","Va por los heridos, sin prisa",920,2.0f,.95f,.7f,26,R::Legendary,1,{129,129,129},{S_Charge,S_Slash,S_Roar,S_Pull,S_Stomp},3.6f,false,1},
    // Bosses of an event
    {"COLOSO ANCESTRAL","Puños, láser y meteoros",2600,15,.8f,1,3,R::Legendary,1,{45,45,45},{S_Fist,S_Laser,S_Hail,S_Roar,S_Summon},2.4f,true,1},
    {"CALAVERA SUPREMA","Una cabeza y dos manos gigantes",2500,9,.85f,1,3,R::Legendary,7,{45,45,45},{S_Clap,S_Fist,S_Breath,S_Skulls,S_Summon},2.2f,true,1.4f},
    {"DRAGÓN CELESTIAL","Serpentea por el cielo escupiendo fuego",2700,3,.85f,1,3,R::Legendary,3,{45,45,45},{S_Breath,S_Flares,S_Breath,S_Storm,S_Roar},2.6f,true,1.9f},
    {"OJO CÓSMICO","Donde mira, quema",2300,7.5f,.85f,1,3,R::Legendary,4,{45,45,45},{S_Gaze,S_Spiral,S_Laser,S_Gaze,S_Bubbles},2.3f,true,1.6f},
    {"FÉNIX ETERNO","Muere y vuelve de sus cenizas",1700,6,.85f,1,3,R::Legendary,3,{45,45,45},{S_Dive,S_Feathers,S_Flares,S_Dive,S_Breath},2.0f,true,2.1f},
    {"SOL FURIOSO","Llamaradas en todas direcciones",2500,8,.85f,1,3,R::Legendary,3,{45,45,45},{S_Flares,S_Cross,S_Spiral,S_Hail,S_Flares},2.4f,true,1.6f},
    {"LUNA SOMBRÍA","Tira de ti y te deja helado",2400,8,.85f,1,3,R::Legendary,5,{45,45,45},{S_Shards,S_Pull,S_Nova,S_Shards,S_Slow},2.4f,true,1.6f},
    {"NAVE NODRIZA","Su rayo te levanta del suelo",2400,5,.55f,1,3,R::Legendary,0,{45,45,45},{S_Abduct,S_Missiles,S_Laser,S_Abduct,S_Summon},2.3f,true,3.4f},
    {"KRAKEN DE LAS NUBES","Tentáculos que brotan bajo tus pies",2700,8.5f,.85f,1,3,R::Legendary,4,{45,45,45},{S_Tentacles,S_Ink,S_Tentacles,S_Pull,S_Ink},2.3f,true,1.4f},
    {"ARAÑA TITÁNICA","Telarañas, crías y mucha paciencia",2400,5.5f,.85f,1,3,R::Legendary,4,{45,45,45},{S_Eggs,S_Rain,S_Slam,S_Fan,S_Slam},2.2f,true,2.2f},
    {"GELATINA COLOSAL","Aplasta media arena y se parte en cuatro",2800,8,.85f,1,3,R::Legendary,2,{45,45,45},{S_Slam,S_Balls,S_Slam,S_Puddles,S_Ring},2.2f,true,1.7f},
    {"LA PARCA","Su guadaña corta el aire y te roba la vida",2300,9,.85f,1,3,R::Legendary,5,{45,45,45},{S_Slash,S_Drain,S_Skulls,S_Slash,S_Summon},2.1f,true,1.2f},
    {"HIDRA VENENOSA","Tres cabezas que escupen veneno a la vez",2800,8,.85f,1,3,R::Legendary,2,{45,45,45},{S_Breath,S_Fan,S_Puddles,S_Breath,S_Rain},2.3f,true,1.8f},
    {"MECA EMPERADOR","Puños cohete, misiles y rayos en cruz",2700,8,.82f,1,3,R::Legendary,0,{45,45,45},{S_Missiles,S_Fist,S_Cross,S_Clap,S_Laser},2.3f,true,1.6f},
    {"BALLENA ESTELAR","Nada por el cielo y cae con todo su peso",2900,5.5f,.85f,1,3,R::Legendary,0,{45,45,45},{S_Slam,S_Bubbles,S_Shards,S_Slam,S_Nova},2.4f,true,3.0f},
};
static_assert(kCreatures[K_COUNT - 1].name != nullptr, "every creature must be described");

// What each one throws in the attacks that several share.
int Ammunition(int kind, int special) {
    switch (kind) {
        case K_Ninja: case K_Samurai: return W_Shard;
        case K_Wasp: case K_Scorpion: return W_Sting;
        case K_Witch: return W_Toxic;
        case K_Clown: return special == S_Fan ? 123 : W_Ball;
        case K_Crow: return W_Feather;
        case K_SlimeKing: case K_Jelly: return W_Slime;
        case K_Yeti: return W_Snowball;
        case K_Spider: return W_Web;
        case K_Phoenix: case K_Sun: case K_Dragon: return W_Flame;
        case K_Moon: return W_Moon;
        case K_Hydra: return W_Toxic;
        case K_Skull: return special == S_Breath ? W_Flame : W_Skull;
        case K_Eye: return W_Bubble;
        case K_TimeMage: case K_Electra: return W_Light;
        case K_Golem: return W_Cannon;
        default: return W_Shard;
    }
}
}  // namespace

const CreatureDef& Creature(int kind) { return kCreatures[std::clamp(kind, 0, K_COUNT - 1)]; }

void Match::MakeCreature(Fighter& f, int kind) {
    const CreatureDef& c = Creature(kind);
    f.kind = static_cast<uint8_t>(kind); f.name = c.name; f.scale = c.scale; f.wide = c.wide; f.outfit = Outfit::Set(kFirstCreatureLook + c.look);
    f.color = c.color;
    f.stats = Stats{}; f.stats.maxHp = c.hp; f.stats.damage = c.damage; f.stats.speed = c.speed; f.stats.critChance = 0;
    f.stats.shieldMax = 0; f.shield = 0; f.stats.dashCharges = 0;
    if (IsBoss(kind)) { f.stats.jumps = 2; f.stats.jump = 1.1f; }
}

int Match::Spawn(int kind, Vector2 at) {
    const int first = kind ? kContestants : 0, last = kind ? kMaxFighters : kContestants;
    int slot = -1;
    for (int i = first; i < last && slot < 0; ++i) if (!fighters[static_cast<size_t>(i)].active) slot = i;
    if (slot < 0) return -1;
    Fighter& f = fighters[static_cast<size_t>(slot)];
    const uint8_t epoch = f.epoch; f = Fighter{}; f.epoch = static_cast<uint8_t>(epoch + 1);
    f.active = f.alive = true;
    if (kind) MakeCreature(f, kind);
    else {
        f.name = "Bot " + std::to_string(slot);
        f.outfit = RandomOutfit(rng); f.color = static_cast<uint8_t>(rng.Range(0, kColorCount - 1));
        f.stats = ComputeStats(f.perks); f.shield = f.stats.shieldMax;
    }
    f.weapons = {static_cast<int16_t>(Creature(kind).arms[static_cast<size_t>(rng.Range(0, 2))]), -1};
    f.ammo[0] = static_cast<int16_t>(MagSize(f, f.weapons[0]));
    f.hp = f.stats.maxHp; f.invulnerable = 1; f.special = 3; f.home = f.nest = at;
    f.body.pos = {at.x - kBodySize.x * .5f, at.y + 8 - kBodySize.y};
    f.aim = {at.x + 40, at.y};
    Emit(EventType::Respawn, slot, 0, f.Center());
    return slot;
}

int Match::Bosses() const { return static_cast<int>(std::count_if(fighters.begin() + kContestants, fighters.end(), [](const Fighter& f) { return f.active && f.alive && IsBoss(f.kind) && !IsGiant(f.kind); })); }

void Match::Remove(int slot) {
    if (slot > 0) fighters[static_cast<size_t>(slot)].active = fighters[static_cast<size_t>(slot)].alive = false;
}

// The harder the enemy, the better what it leaves. Only bosses let you choose.
void Match::Loot(int slot, int killer) {
    const Fighter& f = fighters[static_cast<size_t>(slot)];
    const Vector2 at = f.Center();
    const int kind = f.kind;
    if (!IsBoss(kind)) {
        if (rng.Chance(.6f)) DropAmmo(at);
        if (rng.Chance(.4f)) drops.push_back({nextId_++, -1, 0, 0, at, {rng.Signed() * 60, -140}, 0});
        if (rng.Chance(.25f)) DropItem(at, RollItem(0));
        if (kind == K_Guard && rng.Chance(.35f)) { const int w = RollWeapon(Rarity::Common, 0); DropWeapon(at, w, Weapon(w).mag); }
        if (kind == K_Guard && killer >= 0 && !fighters[static_cast<size_t>(killer)].kind) { const int p = RollPerk(killer, 0); if (p < P_COUNT) GivePerk(killer, static_cast<Perk>(p)); }
        return;
    }
    const bool giant = IsGiant(kind);
    if (giant)  // everybody around fought for it
        for (int i = 0; i < kContestants; ++i) if (i != killer && fighters[static_cast<size_t>(i)].active && fighters[static_cast<size_t>(i)].alive && Vector2Distance(fighters[static_cast<size_t>(i)].Center(), f.Heart()) < 520) MakeOffer(i, 4, Rarity::Epic);
    const int rank = giant ? 5 : static_cast<int>(Creature(kind).reward) - 2;  // 0, 1, 2, and the giants
    for (int i = 0; i < 1 + rank; ++i) { const int w = RollWeapon(static_cast<Rarity>(std::min(4, 2 + rank)), 2 + rank); DropWeapon({at.x + rng.Signed() * 14, at.y - 6}, w, Weapon(w).mag); }
    for (int i = 0; i < 2 + rank; ++i) DropAmmo(at);
    for (int i = 0; i < 1 + rank; ++i) DropItem(at, RollItem(2 + rank));
    for (int i = 0; i < 2; ++i) drops.push_back({nextId_++, -1, 0, 0, at, {rng.Signed() * 90, -170}, 0});
    if (killer >= 0) {
        for (int i = 0; i < (giant ? 4 : 1 + (rank > 1)); ++i) MakeOffer(killer, 2 + rank * 2, giant ? Rarity::Epic : Rarity::Common);
        Fighter& k = fighters[static_cast<size_t>(killer)]; k.shield = k.stats.shieldMax; k.shieldBroken = 0;
    }
}

bool Match::Touches(int slot, Vector2 p, float radius) const {
    const Fighter& f = fighters[static_cast<size_t>(slot)];
    if (CheckCollisionCircleRec(p, radius, f.Box())) return true;
    if (f.kind == K_Dragon) for (int i = 1; i < kDragonPieces; ++i) if (CheckCollisionCircles(p, radius, DragonPiece(i), 15 - i * .4f)) return true;
    return false;
}

void Match::StepWake(float) {
    const auto dragon = std::find_if(fighters.begin() + kContestants, fighters.end(), [](const Fighter& f) { return f.active && f.alive && f.kind == K_Dragon; });
    if (dragon == fighters.end()) { wake.clear(); return; }
    const Vector2 head = dragon->Heart();
    if (!wake.empty() && Vector2Distance(wake.front(), head) > 300) wake.clear();
    if (wake.empty() || Vector2Distance(wake.front(), head) >= 5) wake.insert(wake.begin(), head);
    if (wake.size() > 90) wake.resize(90);
}

Vector2 Match::DragonPiece(int i) const {
    if (wake.empty()) return {-9999, -9999};
    const size_t k = static_cast<size_t>(i) * 3;  // about 15 px between pieces
    if (k < wake.size()) return wake[k];
    return wake.back();
}

// Any of the giants floats: walls do not stop it. It arrives from above,
// follows whoever is closest and leaves after a while if nobody brings it down.
int Match::SummonGiant(Vector2 at, int kind) {
    if (!IsGiant(kind) || kind >= K_COUNT) {
        do kind = rng.Range(K_Colossus, K_COUNT - 1); while (kind == lastGiant_);
    }
    lastGiant_ = kind;
    if (std::all_of(fighters.begin() + kContestants, fighters.end(), [](const Fighter& f) { return f.active; }))
        for (int i = kMaxFighters - 1; i >= kContestants; --i) if (!IsBoss(fighters[static_cast<size_t>(i)].kind)) { Remove(i); break; }
    const float h = kBodySize.y * Creature(kind).scale, w = world::MapWidth(map) * kTile;
    const int slot = Spawn(kind, {std::clamp(at.x, 140.0f, std::max(141.0f, w - 140)), std::max(h + 24, at.y - 210)});  // from just above the picture of whoever is near
    if (slot < 0) return slot;
    Fighter& f = fighters[static_cast<size_t>(slot)];
    f.stats.maxHp = f.hp = Creature(kind).hp + 90.0f * static_cast<float>(InPlay());
    f.invulnerable = 2.5f; f.home = at; f.special = 4;
    f.droneCooldown = {62, 0, 0};  // time it stays, next blocks to break, next hit by contact
    ++colossi_;
    Tell(News::EventBoss, slot, kind);
    return slot;
}

// Attacks always warn first; the big ones stand still meanwhile.
void Match::StepCreature(int slot, float dt) {
    Fighter& f = fighters[static_cast<size_t>(slot)];
    if (!IsBoss(f.kind) || sleepers) return;
    if (IsGiant(f.kind)) { StepGiant(slot, dt); return; }
    if (f.going != 255) { StepGoing(slot, dt); return; }
    if (f.windup > 0) {
        f.windup -= dt;
        if (f.windup > 0) return;
        const Vector2 target = f.home;  // locked when it warned
        f.home = f.Center();
        Perform(slot, f.specialKind, target);
        return;
    }
    f.special -= dt;
    if (f.special > 0) return;
    const int target = NearestEnemy(f.Heart(), slot, 330, true);
    if (target < 0) { f.special = .4f; return; }
    const CreatureDef& def = Creature(f.kind);
    const float away = Vector2Distance(fighters[static_cast<size_t>(target)].Center(), f.Center());
    f.specialKind = def.attacks[static_cast<size_t>(rng.Range(0, 4))];
    if (away < 95 && std::find(def.attacks.begin(), def.attacks.end(), S_Stomp) != def.attacks.end()) f.specialKind = S_Stomp;
    if (f.specialKind == S_Stomp && away > 150) f.specialKind = def.attacks[1];
    f.special = def.pause * (f.hp < f.stats.maxHp * .4f ? .75f : 1.0f); f.windup = f.specialKind == S_Blink || f.specialKind == S_Guard ? .5f : .85f;
    f.home = fighters[static_cast<size_t>(target)].Center();
    Emit(EventType::Warn, slot, f.specialKind, f.Heart(), f.home, f.windup);
}

void Match::Perform(int slot, int special, Vector2 target) {
    Fighter& f = fighters[static_cast<size_t>(slot)];
    const bool big = IsGiant(f.kind);
    const Vector2 c = f.Heart(), feet{f.Center().x, f.body.pos.y + kBodySize.y - 4}, dir = Direction(Vector2Subtract(target, c));
    const float w = world::MapWidth(map) * kTile, edge = big ? kBodySize.y * f.scale * .35f : 8.0f;
    const int ammo = Ammunition(f.kind, special);
    auto throwIt = [&](int weapon, Vector2 from, Vector2 way, float scale = 1) { SpawnShot(slot, weapon, from, way, scale, false, true); };
    auto ring = [&](int n, int weapon, float scale) { const float turn = rng.Unit(); for (int i = 0; i < n; ++i) { const Vector2 way = Vector2Rotate({0, -1}, (i + turn) * 2 * PI / n); throwIt(weapon, Vector2Add(c, Vector2Scale(way, edge)), way, scale); } };
    auto fan = [&](int n, float spread, int weapon, float scale) { for (int i = 0; i < n; ++i) { const Vector2 way = Vector2Rotate(dir, n > 1 ? (static_cast<float>(i) / (n - 1) - .5f) * spread : 0); throwIt(weapon, Vector2Add(c, Vector2Scale(way, edge)), way, scale); } };
    auto lob = [&](int n, int weapon, float scale) { for (int i = 0; i < n; ++i) throwIt(weapon, {c.x, c.y - edge}, Vector2Rotate({0, -1}, (n > 1 ? static_cast<float>(i) / (n - 1) - .5f : 0) * 2.2f + (dir.x > 0 ? .25f : -.25f)), scale); };
    auto last = [&](float seconds) { f.going = static_cast<uint8_t>(special); f.goingT = seconds; f.goingTick = 0; f.goingA = std::atan2(dir.y, dir.x); f.home = target; };
    auto reach = [&](float radius, auto&& each) {
        for (int i = 0; i < kContestants; ++i) { Fighter& o = fighters[static_cast<size_t>(i)]; if (o.active && o.alive && Vector2Distance(o.Center(), c) < radius) each(i, o); }
    };
    auto rock = [&](Vector2 at, float wait, int look, float radius, float damage) { meteors_.push_back({at, wait, false, slot, look, radius, damage}); Emit(EventType::Meteor, 0, look, at, {}, wait); };
    // Floor under a point, not too far below.
    auto floorAt = [&](Vector2 p) {
        const int tx = std::clamp(static_cast<int>(p.x / kTile), 2, world::MapWidth(map) - 3); int y = std::clamp(static_cast<int>(p.y / kTile), 1, world::MapHeight(map) - 2);
        for (int k = 0; k < 14 && y < world::MapHeight(map) - 1 && !world::IsSolid(map, tx, y) && !world::IsPlatform(map, tx, y); ++k) ++y;
        return Vector2{tx * kTile + 8, y * kTile};
    };
    Emit(EventType::Attack, slot, special, c, target);
    switch (special) {
        case S_Ring: ring(big ? 24 : 14, f.kind == K_Brute || f.kind == K_Queen || f.kind == K_Titan ? f.WeaponId() : ammo, .8f); break;
        case S_Stomp: Explode({feet.x, feet.y}, 96, 38, slot, 330, -1); break;
        case S_Summon: {
            const int what = f.kind == K_Necromancer || f.kind == K_Skull ? K_Skeleton : f.kind == K_Ufo ? K_Bat : K_Guard;
            for (int i = 0; i < (big ? 4 : what == K_Skeleton ? 3 : 2); ++i) Spawn(what, big ? Vector2{std::clamp(target.x + (i - 1.5f) * 44, 40.0f, w - 40), target.y - 4} : Vector2{feet.x + (i - 1) * 10.0f, feet.y - 6});
            break;
        }
        case S_Laser: Beam(slot, dir, big ? 1000.0f : 620.0f, big ? 50.0f : 46.0f, big ? 24.0f : 9.0f); break;
        case S_Fist:
            Explode(target, 125, 54, slot, 430, -1);
            for (int k = 0; k < 7; ++k) Dig(k ? Vector2Add(target, Vector2Rotate({0, 56}, k * PI / 3)) : target, 40);
            break;
        case S_Clap:  // both hands meet where the target was
            Explode(target, 110, 50, slot, 380, -1);
            for (int side = -1; side <= 1; side += 2) for (int k = 0; k < 5; ++k) throwIt(W_Bone, target, Vector2Rotate({static_cast<float>(side), 0}, -side * k * .3f), 1.1f);
            break;
        case S_Hail:
            for (int k = 0; k < 16; ++k) rock({std::clamp(target.x + rng.Signed() * 330, 40.0f, w - 40), target.y + 8}, .9f + k * .11f, 0, 60, 44);
            break;
        case S_Roar:
            Emit(EventType::Blast, slot, 0, c, {}, big ? 400.0f : 150.0f);
            reach(big ? 420.0f : 170.0f, [&](int i, Fighter& o) { const Vector2 d = Vector2Subtract(o.Center(), c); Push(i, Vector2Add(Vector2Scale(Direction(d), big ? 640.0f : 460.0f), {0, -160})); Hurt(i, 16, slot, c, 0, -1); });
            if (f.kind == K_Colossus) ring(26, f.WeaponId(), 1); else if (big) ring(20, ammo, 1);
            break;
        case S_Spiral: last(big ? 2.6f : 1.8f); break;
        case S_Rain: last(1.6f); break;
        case S_Charge: last(.75f); f.goingA = dir.x > 0 ? 1.0f : -1.0f; f.body.facing = dir.x > 0 ? 1 : -1; break;
        case S_Blink: {
            const float side = rng.Chance(.5f) ? 26.0f : -26.0f;
            Teleport(slot, {target.x + side, target.y - 4});
            Explode(f.Center(), 46, 20, slot, 160, -1);
            break;
        }
        case S_Clones:
            for (int i = 0; i < 2; ++i) { const int n = Spawn(K_Copy, {feet.x + (i ? 22.0f : -22.0f), feet.y - 6}); if (n >= 0) { Fighter& o = fighters[static_cast<size_t>(n)]; o.outfit = f.outfit; o.color = f.color; o.scale = f.scale * .92f; o.weapons = f.weapons; o.ammo = f.ammo; } }
            break;
        case S_Mines: for (int i = 0; i < 5; ++i) throwIt(W_Mine, {c.x, c.y - 6}, Vector2Rotate({0, -5}, (i - 2) * .5f)); break;
        case S_Pull:
            Emit(EventType::Blast, slot, 1, c, {}, big ? 430.0f : 240.0f);
            reach(big ? 460.0f : 260.0f, [&](int i, Fighter& o) { Push(i, Vector2Add(Vector2Scale(Direction(Vector2Subtract(c, o.Center())), 520), {0, -90})); Hurt(i, 10, slot, c, 0, -1); });
            meteors_.push_back({c, .5f, false, slot, -1, big ? 120.0f : 70.0f, 30});
            break;
        case S_Nova: {
            const float radius = big ? 330.0f : 135.0f;
            Emit(EventType::Spikes, slot, 1, c, {}, radius);
            reach(radius, [&](int i, Fighter&) { Hurt(i, 16, slot, c, 60, -1); ApplyElement(i, Element::Ice, slot, 0); });
            if (big) ring(18, W_Moon, 1);
            break;
        }
        case S_Spikes:
            for (int k = 1; k <= 7; ++k) for (int side = -1; side <= 1; side += 2) rock(floorAt({feet.x + side * k * 26.0f, feet.y - 34}), .12f * k, 2, 24, 30);
            break;
        case S_Skulls: for (int i = 0; i < (big ? 9 : 5); ++i) throwIt(W_Skull, c, Vector2Rotate(dir, (i - (big ? 4 : 2)) * .24f)); break;
        case S_Bats: for (int i = 0; i < 6; ++i) throwIt(W_Bat, c, Vector2Rotate(dir, (i - 2.5f) * .3f)); break;
        case S_Guard: last(2.4f); break;
        case S_Fan: fan(big ? 11 : 9, big ? 1.5f : 1.1f, ammo, ammo < kWeaponCount ? 1.6f : 1.0f); break;
        case S_Cross: last(big ? 3.2f : 2.4f); break;
        case S_Balls: lob(big ? 9 : 4, ammo, 1); break;
        case S_Dive: last(big ? .8f : .55f); break;
        case S_Storm: last(big ? 3.0f : 2.0f); break;
        case S_Burrow: last(1.0f); break;
        case S_Slash: if (f.kind == K_Samurai) fan(3, .7f, W_Crescent, 1); else if (big) fan(7, 1.5f, W_Crescent, 1.3f); else { throwIt(W_Crescent, c, dir, 1.1f); throwIt(W_Crescent, c, Vector2Rotate(dir, .25f), .8f); } break;
        case S_Puddles: lob(big ? 12 : 7, W_Toxic, 1.3f); for (size_t k = shots.size(); k-- > 0 && shots.size() - k <= static_cast<size_t>(big ? 12 : 7);) shots[k].vel = Vector2Scale(shots[k].vel, 6 + rng.Unit() * 5); break;
        case S_Cannons: for (int i = 0; i < 5; ++i) throwIt(W_Cannon, c, Vector2Rotate(Direction({dir.x, dir.y - .25f}), (i - 2) * .16f)); break;
        case S_Slow: reach(big ? 520.0f : 260.0f, [&](int i, Fighter& o) { o.frozen = std::max(o.frozen, 2.6f); Hurt(i, 6, slot, c, 0, -1); }); Emit(EventType::Spikes, slot, 2, c, {}, big ? 520.0f : 260.0f); break;
        case S_Bubbles: for (int i = 0; i < (big ? 16 : 9); ++i) throwIt(W_Bubble, c, Vector2Rotate(dir, rng.Signed() * 1.3f)); break;
        case S_Boulders: for (int i = 0; i < 3; ++i) throwIt(f.kind == K_Yeti ? W_Snowball : W_Cannon, {c.x, c.y - 10}, Vector2Rotate(Direction({dir.x, dir.y - .35f}), (i - 1) * .2f), 1.1f); break;
        case S_Missiles: for (int i = 0; i < (big ? 10 : 6); ++i) throwIt(W_Missile, {c.x, c.y - 6}, Vector2Rotate(dir, (i - (big ? 4.5f : 2.5f)) * .2f), .8f); break;
        case S_Drain: last(2.0f); break;
        case S_Breath: last(1.7f); break;
        case S_Gaze: last(1.9f); f.goingA -= .85f; break;
        case S_Tentacles: {
            int n = 0;
            for (int i = 0; i < kContestants && n < 9; ++i) { const Fighter& o = fighters[static_cast<size_t>(i)]; if (o.active && o.alive && Vector2Distance(o.Center(), c) < 620) { rock(floorAt(o.Center()), .9f + n * .08f, 3, 44, 46); ++n; } }
            for (int k = 0; k < 6; ++k) rock(floorAt({target.x + (k - 2.5f) * 62, target.y - 20}), 1.2f + k * .1f, 3, 40, 40);
            break;
        }
        case S_Abduct: last(2.6f); break;
        case S_Eggs:
            for (int i = 0; i < 4; ++i) { const int n = Spawn(K_Blob, {std::clamp(c.x + (i - 1.5f) * 40, 40.0f, w - 40), c.y}); if (n >= 0) { Fighter& o = fighters[static_cast<size_t>(n)]; o.name = "Arañita"; o.outfit = Outfit::Set(kFirstCreatureLook + 27); o.scale = 1; } }
            break;
        case S_Flares: ring(big ? 22 : 12, W_Flame, 1); fan(5, .6f, W_Flame, 1.1f); break;
        case S_Shards: for (int i = 0; i < 20; ++i) throwIt(W_Moon, {target.x + (i - 9.5f) * 26, std::max(30.0f, target.y - 210 - (i % 3) * 26.0f)}, Direction({rng.Signed() * .2f, 1})); break;
        case S_Slam: last(big ? 1.9f : 1.3f); if (!big) { f.body.vel = {std::clamp((target.x - c.x) * 1.4f, -300.0f, 300.0f), -520}; f.body.onGround = false; } break;
        case S_Feathers: fan(big ? 13 : 11, big ? 1.7f : 1.3f, ammo, 1); break;
        case S_Ink: for (int i = 0; i < 9; ++i) throwIt(W_Ink, c, Vector2Rotate(Direction({dir.x, dir.y - .2f}), (i - 4) * .17f)); break;
        default: ring(14, W_Shard, 1); break;
    }
}

// Attacks that take a while.
void Match::StepGoing(int slot, float dt) {
    Fighter& f = fighters[static_cast<size_t>(slot)];
    const bool big = IsGiant(f.kind);
    const Vector2 c = f.Heart();
    f.goingT -= dt; f.goingTick -= dt;
    const bool tick = f.goingTick <= 0, done = f.goingT <= 0;
    const int ammo = Ammunition(f.kind, f.going);
    auto every = [&](float seconds) { f.goingTick = seconds; };
    auto contact = [&](float damage, float knock) {
        const Rectangle box = f.Box();
        for (int i = 0; i < kContestants; ++i) if (fighters[static_cast<size_t>(i)].active && fighters[static_cast<size_t>(i)].alive && CheckCollisionRecs({box.x - 5, box.y - 4, box.width + 10, box.height + 8}, fighters[static_cast<size_t>(i)].Box())) Hurt(i, damage, slot, c, knock, -1);
    };
    switch (f.going) {
        case S_Spiral:
            if (tick) {
                every(big ? .075f : .09f); f.goingA += .33f;
                const int arms = big ? 4 : 2;
                for (int k = 0; k < arms; ++k) { const Vector2 way = Vector2Rotate({1, 0}, f.goingA + k * 2 * PI / arms); SpawnShot(slot, big && f.kind == K_Eye ? W_Light : ammo, Vector2Add(c, Vector2Scale(way, big ? 40.0f : 8.0f)), way, .9f, false, true); }
            }
            break;
        case S_Rain:
            if (tick) {
                every(.1f);
                const float x = f.home.x + rng.Signed() * 150; float y = f.home.y;
                while (y > f.home.y - 190 && y > 40 && !world::IsSolid(map, static_cast<int>(x / kTile), static_cast<int>((y - 10) / kTile))) y -= 8;
                SpawnShot(slot, ammo, {x, y}, Direction({rng.Signed() * .15f, 1}), 1, false, true);
            }
            break;
        case S_Charge:
            f.body.vel.x = f.goingA * 370;
            if (f.kind == K_Minotaur || f.kind == K_Executioner) Dig({c.x + f.goingA * 18, c.y - 4}, 22);
            if (tick) { every(.28f); contact(34, 420); }
            break;
        case S_Dive:
            if (big) f.body.pos = Vector2Add(f.body.pos, Vector2Scale(Vector2Rotate({1, 0}, f.goingA), 430 * dt)); else f.body.vel = Vector2Rotate({390, 0}, f.goingA);
            if (big && tick) SpawnShot(slot, W_Ember, c, {0, 1}, 2, false, true);
            if (tick) { every(.2f); contact(big ? 38.0f : 28.0f, 330); }
            break;
        case S_Cross:
            if (tick) {
                every(.13f); f.goingA += big ? .085f : .11f;
                for (int k = 0; k < 4; ++k) Beam(slot, Vector2Rotate({1, 0}, f.goingA + k * PI / 2), big ? 430.0f : 240.0f, 9, big ? 9.0f : 5.0f);
            }
            break;
        case S_Storm:
            if (tick) {
                every(big ? .2f : .3f);
                std::vector<int> close;
                for (int i = 0; i < kContestants; ++i) if (fighters[static_cast<size_t>(i)].active && fighters[static_cast<size_t>(i)].alive && Vector2Distance(fighters[static_cast<size_t>(i)].Center(), c) < (big ? 620.0f : 300.0f)) close.push_back(i);
                if (!close.empty()) {
                    const Vector2 o = fighters[static_cast<size_t>(close[static_cast<size_t>(rng.Range(0, static_cast<int>(close.size()) - 1))])].Center();
                    const Vector2 at{o.x + rng.Signed() * 46, o.y + 10};
                    meteors_.push_back({at, .75f, true, slot, 1, 46, 36}); Emit(EventType::Meteor, 0, 1, at, {}, .75f);
                }
            }
            break;
        case S_Burrow:
            f.body.vel = {};
            if (done) { Teleport(slot, {f.home.x, f.home.y - 2}); Explode({f.Center().x, f.Center().y + 6}, 74, 44, slot, 380, -1); }
            break;
        case S_Drain:
            if (tick) {
                every(.25f);
                if (big) {  // from everybody around at once
                    for (int i = 0, n = 0; i < kContestants && n < 6; ++i) { const Fighter& o = fighters[static_cast<size_t>(i)]; if (!o.active || !o.alive || Vector2Distance(o.Center(), c) > 330) continue; ++n; Emit(EventType::Chain, slot, i, c, o.Center()); Hurt(i, 8, slot, c, 0, -1); f.hp = std::min(f.stats.maxHp, f.hp + 10); }
                    break;
                }
                const int t = NearestEnemy(c, slot, 230, true);
                if (t >= 0) { Emit(EventType::Chain, slot, t, c, fighters[static_cast<size_t>(t)].Center()); Hurt(t, 8, slot, c, 0, -1); f.hp = std::min(f.stats.maxHp, f.hp + 14); }
            }
            break;
        case S_Breath:
            if (tick) {
                every(.055f);
                const float sweep = std::sin(f.goingT * 5) * .38f;
                const Vector2 way = Vector2Rotate({1, 0}, f.goingA + sweep + rng.Signed() * .06f);
                if (f.kind == K_Hydra) { for (int k = 0; k < 2; ++k) { const int head = rng.Range(0, 2); SpawnShot(slot, ammo, {c.x + f.body.facing * (72.0f + head * 28), c.y - 92 + head * 38}, Vector2Rotate(way, (head - 1) * .22f), .65f, false, true); } break; }  // from the three mouths
                SpawnShot(slot, ammo, Vector2Add(c, Vector2Scale(way, kBodySize.y * f.scale * .4f)), way, .7f, false, true);
            }
            break;
        case S_Gaze:
            if (tick) { every(.1f); f.goingA += .095f; Beam(slot, Vector2Rotate({1, 0}, f.goingA), 720, 14, 11); }
            break;
        case S_Abduct:
            if (tick) {
                every(.12f);
                for (int i = 0; i < kContestants; ++i) {
                    Fighter& o = fighters[static_cast<size_t>(i)]; const Vector2 p = o.Center();
                    if (!o.active || !o.alive || std::fabs(p.x - c.x) > 58 || p.y < c.y || p.y > c.y + 420) continue;
                    Push(i, {(c.x - p.x) * .8f, -115}); Hurt(i, 1.6f, slot, c, 0, -1);
                }
            }
            break;
        case S_Slam:
            if (big) {
                const float half = kBodySize.y * f.scale * .5f, feet = f.body.pos.y + kBodySize.y;
                if (f.goingT > .9f) {  // up, over the target
                    const Vector2 goal{f.home.x, std::max(half * 2 + 10, f.home.y - 200)};
                    f.body.pos = Vector2Lerp(f.body.pos, {goal.x - kBodySize.x * .5f, goal.y - kBodySize.y}, std::min(1.0f, 5 * dt));
                } else if (feet < f.home.y + 6) f.body.pos.y += 640 * dt;
                else { f.goingT = 0; }
                if (f.goingT <= 0) { Explode({f.Center().x, f.body.pos.y + kBodySize.y - 6}, 150, 52, slot, 430, -1); for (int k = 0; k < 5; ++k) Dig({f.Center().x + (k - 2) * 34.0f, f.body.pos.y + kBodySize.y + 8}, 26); f.going = 255; return; }
            } else if (f.goingT < 1.0f && f.body.onGround) {
                Explode({f.Center().x, f.Center().y + 6}, 92, 40, slot, 360, -1); f.goingT = 0;
            }
            break;
        default: break;
    }
    if (f.goingT <= 0) f.going = 255;
}

void Match::StepGiant(int slot, float dt) {
    Fighter& f = fighters[static_cast<size_t>(slot)];
    const float w = world::MapWidth(map) * kTile, h = world::MapHeight(map) * kTile, tall = kBodySize.y * f.scale, wide = kBodySize.x * f.scale * f.wide;
    const Vector2 c = f.Heart();
    int target = -1; float best = 900;
    for (int i = 0; i < kContestants; ++i) if (fighters[static_cast<size_t>(i)].active && fighters[static_cast<size_t>(i)].alive) { const float d = Vector2Distance(fighters[static_cast<size_t>(i)].Center(), c); if (d < best) { best = d; target = i; } }
    f.droneCooldown[0] -= dt;
    if (f.droneCooldown[0] <= 0) {  // enough for today
        f.body.vel = {0, -190}; f.body.pos.y -= 190 * dt; f.windup = 0; f.going = 255;
        if (f.body.pos.y < tall * .5f) { f.active = f.alive = false; }
        return;
    }
    const bool moving = f.going == S_Dive || f.going == S_Slam;
    if (f.going != 255) StepGoing(slot, dt);
    if (!f.active) return;

    // Each one keeps its own distance.
    Vector2 goal = target >= 0 ? fighters[static_cast<size_t>(target)].Center() : f.home;
    float pace = 78, turn = 3;
    switch (f.kind) {
        case K_Dragon: {
            const float t = time * .9f;
            goal.x += std::cos(t) * 270; goal.y += -60 + std::sin(t * 2) * 120; pace = 215; turn = 1.7f;
            break;
        }
        case K_Ufo: goal.y -= 98; pace = f.going == S_Abduct ? 50.0f : 105.0f; break;
        case K_Phoenix: goal.x += std::sin(time * .8f) * 190; goal.y -= 62; pace = 125; break;
        case K_Spider: goal.y -= 72; pace = 80; break;
        case K_Eye: case K_Sun: case K_Moon: goal.x += goal.x > c.x ? -130.0f : 130.0f; goal.y -= 56; pace = 58; break;
        case K_Kraken: goal.y -= 85; pace = 52; break;
        case K_Jelly: goal.y -= 45; pace = 70; break;
        case K_Reaper: goal.x += goal.x > c.x ? -95.0f : 95.0f; goal.y -= 40; pace = f.going == S_Drain ? 40.0f : 88.0f; break;
        case K_Hydra: goal.x += goal.x > c.x ? -120.0f : 120.0f; goal.y -= 50; pace = 72; break;
        case K_Whale: goal.x += std::cos(time * .55f) * 300; goal.y += -72 + std::sin(time * 1.1f) * 50; pace = 130; turn = 1.4f; break;
        default: if (target >= 0) goal.x += goal.x > c.x ? -130.0f : 130.0f; goal.y -= 50; break;
    }
    const float speed = f.kind == K_Dragon ? pace : f.windup > 0 ? 14.0f : f.invulnerable > 0 ? 150.0f : pace;
    const Vector2 to = Vector2Subtract(goal, c); const float far = Vector2Length(to);
    const Vector2 want = far > 14 ? Vector2Scale(to, speed / far) : Vector2{};
    if (!moving) {
        f.body.vel = Vector2Lerp(f.body.vel, want, std::min(1.0f, turn * dt));
        f.body.pos = Vector2Add(f.body.pos, Vector2Scale(f.body.vel, dt));
    }
    f.body.pos.x = std::clamp(f.body.pos.x, wide * .5f + 20, std::max(wide * .5f + 21, w - wide * .5f - 30));
    f.body.pos.y = std::clamp(f.body.pos.y, std::min(tall + 8, h - 60), h - 44);
    f.body.facing = f.kind == K_Dragon || f.kind == K_Whale ? (f.body.vel.x > 0 ? 1 : -1) : goal.x > c.x ? 1 : -1; f.body.onGround = false;
    if (target >= 0) f.aim = fighters[static_cast<size_t>(target)].Center();
    if (target >= 0 && (f.kind == K_Reaper || f.kind == K_Hydra)) f.body.facing = f.aim.x > c.x ? 1 : -1;

    const bool breaks = f.kind == K_Colossus || f.kind == K_Skull || f.kind == K_Jelly || f.kind == K_Sun || f.kind == K_Mecha || f.kind == K_Whale;
    if (breaks && (f.droneCooldown[1] -= dt) <= 0) {
        f.droneCooldown[1] = f.kind == K_Colossus ? .13f : .3f;
        Dig({c.x + rng.Signed() * wide * .5f, c.y + rng.Signed() * tall * .5f}, 32);
    }
    if ((f.droneCooldown[2] -= dt) <= 0) {
        f.droneCooldown[2] = .45f;
        for (int i = 0; i < kContestants; ++i) if (fighters[static_cast<size_t>(i)].active && fighters[static_cast<size_t>(i)].alive && Touches(slot, fighters[static_cast<size_t>(i)].Center(), 7)) {
            Hurt(i, 13, slot, c, 300, -1);
            if (f.kind == K_Sun || f.kind == K_Phoenix) ApplyElement(i, Element::Fire, slot, 0);
        }
    }

    if (f.going != 255) return;
    if (f.windup > 0) {
        if ((f.windup -= dt) > 0) return;
        Perform(slot, f.specialKind, f.home);
        return;
    }
    if ((f.special -= dt) > 0) return;
    if (target < 0) { f.special = .5f; return; }
    const CreatureDef& def = Creature(f.kind);
    f.specialKind = def.attacks[static_cast<size_t>(rng.Range(0, 4))];
    f.special = def.pause * (f.hp < f.stats.maxHp * .4f ? .62f : 1.0f);
    f.windup = f.specialKind == S_Hail || f.specialKind == S_Summon || f.specialKind == S_Eggs || f.specialKind == S_Tentacles ? .8f : 1.2f;
    f.home = fighters[static_cast<size_t>(target)].Center();
    Emit(EventType::Warn, slot, f.specialKind, c, f.home, f.windup);
}

}  // namespace ac::royale
