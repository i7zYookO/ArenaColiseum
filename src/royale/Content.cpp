#include "royale/Content.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ac::royale {
namespace {
using WC = WeaponClass;
using R = Rarity;
using E = Element;

// name, blurb, class, rarity, dmg, cooldown, speed, pellets, spread, mag, reload, radius, life, gravity,
// bounces, pierce, knock, blast, burst, element, chance, homing, flags, art, main, accent
constexpr WeaponDef kWeapons[kWeaponCount] = {
    // Pistolas
    {"Pistola de recluta","La de siempre. Cumple.",WC::Pistol,R::Common,13,.24f,430,1,.03f,12,1.0f,2,1.1f,0,0,0,40,0,1,E::None,0,0,0,0,{150,156,172,255},{92,98,116,255}},
    {"Revólver oxidado","Seis balas que pesan.",WC::Pistol,R::Common,27,.46f,480,1,.02f,6,1.3f,2.4f,1.2f,0,0,0,95,0,1,E::None,0,0,0,1,{176,120,84,255},{96,64,52,255}},
    {"Gemelas","Dos cañones, dos balas.",WC::Pistol,R::Uncommon,10,.21f,430,2,.07f,20,1.2f,2,1.0f,0,0,0,35,0,1,E::None,0,0,0,0,{214,190,120,255},{120,92,54,255}},
    {"Ráfaga corta","Tres tiros por gatillazo.",WC::Pistol,R::Uncommon,12,.46f,470,1,.05f,18,1.2f,2,1.1f,0,0,0,40,0,3,E::None,0,0,0,0,{110,176,196,255},{58,86,110,255}},
    {"Rebotadora","Las paredes son tus aliadas.",WC::Pistol,R::Uncommon,16,.26f,400,1,.03f,12,1.1f,2.4f,2.2f,0,3,0,45,0,1,E::None,0,0,0,0,{126,220,132,255},{52,112,74,255}},
    {"Mano de plata","Un crítico elegante tras otro.",WC::Pistol,R::Rare,34,.38f,620,1,.01f,7,1.1f,2.4f,1.3f,0,0,1,110,0,1,E::None,0,0,0,1,{226,232,244,255},{124,136,168,255}},
    {"Beso de cobra","Una mordida y a esperar.",WC::Pistol,R::Rare,15,.25f,450,1,.03f,14,1.1f,2,1.1f,0,0,0,35,0,1,E::Poison,.75f,0,0,0,{118,200,76,255},{70,58,120,255}},
    // Subfusiles
    {"Avispa","Pica rápido, pica mucho.",WC::Smg,R::Common,7.5f,.085f,430,1,.10f,28,1.4f,1.8f,.8f,0,0,0,18,0,1,E::None,0,0,0,2,{236,196,72,255},{74,62,48,255}},
    {"Costurera","Precisa para ser tan rápida.",WC::Smg,R::Uncommon,8.5f,.085f,500,1,.045f,32,1.4f,1.8f,.95f,0,0,0,20,0,1,E::None,0,0,0,2,{204,120,164,255},{98,52,92,255}},
    {"Tambor loco","Setenta balas y mala puntería.",WC::Smg,R::Uncommon,7,.07f,410,1,.17f,70,2.3f,1.8f,.85f,0,0,0,16,0,1,E::None,0,0,0,3,{168,108,66,255},{82,84,98,255}},
    {"Chispa","Cada bala puede saltar a otro.",WC::Smg,R::Rare,7.5f,.09f,480,1,.08f,34,1.4f,1.8f,.9f,0,0,0,18,0,1,E::Shock,.22f,0,0,2,{108,210,255,255},{50,78,140,255}},
    {"Granizo","Congela a base de insistir.",WC::Smg,R::Rare,7.5f,.08f,470,1,.09f,36,1.4f,2,.9f,0,0,0,20,0,1,E::Ice,.24f,0,0,2,{186,236,250,255},{88,138,190,255}},
    {"Colibrí","Ligera, veloz, imparable.",WC::Smg,R::Epic,9,.058f,540,1,.07f,48,1.3f,1.8f,.9f,0,0,0,18,0,1,E::None,0,1.2f,0,2,{70,226,178,255},{196,62,118,255}},
    // Rifles
    {"Rifle de guardia","Confiable a media distancia.",WC::Rifle,R::Common,15,.17f,520,1,.03f,24,1.5f,2,1.2f,0,0,0,45,0,1,E::None,0,0,0,4,{128,146,104,255},{70,78,66,255}},
    {"Carabina","Un tiro, un golpe seco.",WC::Rifle,R::Common,23,.29f,580,1,.015f,14,1.4f,2.2f,1.3f,0,0,0,70,0,1,E::None,0,0,0,4,{160,112,72,255},{86,90,104,255}},
    {"Tridente","Ráfagas de tres muy juntas.",WC::Rifle,R::Uncommon,16,.44f,560,1,.025f,27,1.5f,2,1.2f,0,0,0,45,0,3,E::None,0,0,0,4,{84,132,190,255},{46,66,100,255}},
    {"Clavadora","Atraviesa a dos y sigue.",WC::Rifle,R::Uncommon,17,.2f,540,1,.03f,20,1.5f,2,1.3f,0,0,2,40,0,1,E::None,0,0,0,5,{196,204,212,255},{204,92,60,255}},
    {"Dragón rojo","Balas trazadoras que prenden.",WC::Rifle,R::Rare,16,.155f,540,1,.035f,28,1.5f,2.2f,1.2f,0,0,0,45,0,1,E::Fire,.35f,0,0,4,{222,72,58,255},{92,34,44,255}},
    {"Pulsar","Energía que acelera en vuelo.",WC::Rifle,R::Epic,23,.17f,300,1,.02f,26,1.5f,2.8f,1.3f,0,0,1,55,0,1,E::None,0,0,WF_Accel,6,{154,112,255,255},{54,40,112,255}},
    // Escopetas
    {"Recortada","De cerca no perdona.",WC::Shotgun,R::Common,9,.72f,420,6,.21f,2,1.2f,2,.42f,0,0,0,60,0,1,E::None,0,0,WF_Kick,7,{158,98,58,255},{84,86,100,255}},
    {"Corredera","Aguanta ocho disparos.",WC::Shotgun,R::Uncommon,9,.62f,440,6,.17f,8,1.9f,2,.48f,0,0,0,50,0,1,E::None,0,0,0,7,{100,108,126,255},{190,118,62,255}},
    {"Abanico","Una pared de perdigones.",WC::Shotgun,R::Uncommon,8,.68f,430,10,.42f,6,1.7f,1.8f,.42f,0,0,0,40,0,1,E::None,0,0,0,7,{210,152,84,255},{108,66,60,255}},
    {"Perdigón saltarín","Úsala en pasillos.",WC::Shotgun,R::Rare,9.5f,.66f,410,6,.24f,6,1.7f,2.2f,1.1f,0,2,0,45,0,1,E::None,0,0,0,7,{130,224,120,255},{60,96,70,255}},
    {"Aliento de dragón","Una llamarada en abanico.",WC::Shotgun,R::Epic,8,.62f,380,9,.28f,6,1.7f,2.6f,.5f,0,0,1,30,0,1,E::Fire,.6f,0,0,7,{240,112,44,255},{116,36,40,255}},
    {"Trueno","Si no mata, te manda a volar.",WC::Shotgun,R::Legendary,19,.8f,520,8,.18f,5,1.6f,2.6f,.55f,0,0,1,150,0,1,E::Shock,.3f,0,WF_Kick,7,{250,220,92,255},{76,66,140,255}},
    // Precisión
    {"Cazador","El primer rifle con mira.",WC::Precision,R::Common,46,1.05f,820,1,0,5,1.8f,2.2f,1.4f,0,0,0,120,0,1,E::None,0,0,0,8,{120,96,66,255},{88,98,110,255}},
    {"Aguja","Fina, veloz y perforante.",WC::Precision,R::Uncommon,42,.8f,1000,1,0,6,1.7f,1.8f,1.3f,0,0,3,70,0,1,E::None,0,0,0,8,{198,212,226,255},{98,114,146,255}},
    {"Ballesta","Virote pesado con caída.",WC::Precision,R::Uncommon,52,.95f,620,1,0,1,.75f,2.6f,1.8f,240,0,1,140,0,1,E::None,0,0,0,9,{146,94,56,255},{196,202,210,255}},
    {"Viuda blanca","Congela al que toca.",WC::Precision,R::Rare,58,1.0f,900,1,0,5,1.8f,2.4f,1.4f,0,0,1,90,0,1,E::Ice,1,0,0,8,{226,242,252,255},{102,154,206,255}},
    {"Riel","Cruza todo lo que encuentra.",WC::Precision,R::Epic,72,1.25f,1500,1,0,4,2.0f,2.8f,1.1f,0,0,9,130,0,1,E::Shock,.5f,0,0,10,{88,226,240,255},{44,62,118,255}},
    {"Ojo de Dios","Un tiro, una historia.",WC::Precision,R::Legendary,105,1.35f,1300,1,0,4,2.0f,3,1.5f,0,0,2,200,0,1,E::None,0,0,WF_Grow,10,{255,214,96,255},{236,238,248,255}},
    // Pesadas
    {"Yunque","Lenta. Muy lenta. Muy fuerte.",WC::Heavy,R::Uncommon,38,.6f,380,1,.03f,8,2.1f,4.5f,1.4f,60,0,0,230,0,1,E::None,0,0,WF_Dig,11,{106,110,126,255},{64,56,70,255}},
    {"Ametralladora","Cien motivos para agacharse.",WC::Heavy,R::Uncommon,10.5f,.095f,480,1,.11f,100,3.2f,2,1.1f,0,0,0,35,0,1,E::None,0,0,0,12,{98,112,88,255},{170,142,78,255}},
    {"Minigun","El ruido también asusta.",WC::Heavy,R::Epic,10,.05f,520,1,.13f,150,3.6f,2,1.1f,0,0,0,30,0,1,E::None,0,0,WF_Kick,12,{182,188,204,255},{212,80,66,255}},
    {"Rompemuros","Bolas de hierro que rebotan.",WC::Heavy,R::Rare,40,.7f,430,1,.02f,6,2.1f,5,2.4f,320,4,1,240,0,1,E::None,0,0,WF_Dig,11,{88,82,104,255},{222,142,70,255}},
    {"Sierra","Discos que van y regresan.",WC::Heavy,R::Rare,27,.62f,430,1,.02f,7,1.8f,5,1.7f,0,0,9,40,0,1,E::None,0,0,WF_Boomerang,13,{214,218,226,255},{214,72,64,255}},
    {"Cañón de plasma","Esferas que crecen al volar.",WC::Heavy,R::Legendary,44,.52f,300,1,.02f,12,2.2f,4,1.9f,0,0,3,110,0,1,E::Shock,.3f,0,WF_Grow|WF_Dig,6,{92,255,190,255},{40,96,112,255}},
    // Explosivas
    {"Tubo casero","Hecho en el patio.",WC::Explosive,R::Common,30,.95f,360,1,.05f,3,1.9f,3,1.8f,420,0,0,170,38,1,E::None,0,0,0,14,{124,150,88,255},{88,74,60,255}},
    {"Lanzacohetes","Directo y sin sutilezas.",WC::Explosive,R::Rare,54,1.05f,330,1,.01f,3,2.3f,3.6f,2.0f,0,0,0,260,52,1,E::None,0,0,WF_Accel|WF_Dig,14,{94,134,96,255},{222,92,66,255}},
    {"Sembradora","Minas pegajosas con paciencia.",WC::Explosive,R::Rare,50,.85f,300,1,.03f,4,2.0f,3.4f,14,460,0,0,200,46,1,E::None,0,0,WF_Mine,14,{198,82,82,255},{66,70,84,255}},
    {"Pelota bomba","Rebota, rebota y revienta.",WC::Explosive,R::Uncommon,38,.8f,380,1,.04f,4,1.9f,3.6f,2.2f,420,4,0,190,42,1,E::None,0,0,0,14,{240,150,64,255},{74,76,92,255}},
    {"Racimo","Una se convierte en siete.",WC::Explosive,R::Epic,32,1.0f,370,1,.02f,3,2.2f,3.8f,1.4f,380,0,0,180,40,1,E::None,0,0,WF_Split,14,{226,196,76,255},{140,60,120,255}},
    {"Enjambre de misiles","Cuatro cohetes con hambre.",WC::Explosive,R::Legendary,22,1.1f,280,4,.45f,4,2.4f,2.8f,2.6f,0,0,0,130,34,1,E::None,0,4.2f,WF_Accel,15,{228,232,240,255},{226,66,74,255}},
    // Exóticas
    {"Lanzallamas","Mantén a todos calientitos.",WC::Exotic,R::Rare,4.6f,.045f,250,1,.16f,80,2.2f,3.6f,.42f,-40,0,3,8,0,1,E::Fire,.32f,0,0,16,{236,108,48,255},{84,88,104,255}},
    {"Búmeran","Siempre vuelve. Tú, no sé.",WC::Exotic,R::Uncommon,24,.55f,420,1,0,2,.8f,4,1.5f,0,0,9,60,0,1,E::None,0,0,WF_Boomerang,13,{92,196,232,255},{226,172,82,255}},
    {"Bastón de serpiente","Hechizos que ondulan.",WC::Exotic,R::Rare,19,.24f,340,1,.02f,16,1.5f,3,1.6f,0,0,1,40,0,1,E::Poison,.4f,1.0f,WF_Wave,17,{122,214,98,255},{128,82,52,255}},
    {"Cetro del invierno","Esquirlas en abanico.",WC::Exotic,R::Epic,13,.4f,420,5,.2f,10,1.6f,2.6f,1.0f,0,0,1,40,0,1,E::Ice,.5f,0,0,17,{158,224,255,255},{86,98,182,255}},
    {"Agujero negro","Atrae a todos a la fiesta.",WC::Exotic,R::Legendary,46,1.2f,190,1,0,3,2.4f,5,2.0f,0,0,5,300,58,1,E::None,0,0,WF_Pull|WF_Grow|WF_Dig,18,{128,70,206,255},{26,18,46,255}},
    {"Colmillo","Lo que quita, te lo da.",WC::Exotic,R::Epic,14,.15f,430,1,.05f,24,1.5f,2.4f,.9f,0,0,0,25,0,1,E::None,0,.8f,WF_Leech,2,{196,40,66,255},{48,26,40,255}},
    {"Arcoíris","Fuegos artificiales de verdad.",WC::Exotic,R::Legendary,12,.16f,460,2,.09f,30,1.6f,3,1.6f,0,2,1,45,0,1,E::Fire,.2f,1.5f,WF_Split,18,{255,120,186,255},{110,210,255,255}},
};
static_assert(kWeapons[kWeaponCount - 1].name != nullptr, "every weapon slot must be filled");

using G = PerkGroup;
constexpr PerkDef kPerks[P_COUNT] = {
    {"Gatillo veloz","+18% de cadencia",G::Attack,R::Common,5},
    {"Pólvora pesada","+16% de daño",G::Attack,R::Common,6},
    {"Cañón largo","+25% de alcance y velocidad",G::Attack,R::Common,4},
    {"Rebote loco","+1 rebote en las balas",G::Attack,R::Uncommon,5},
    {"Perforante","Atraviesa a +1 enemigo",G::Attack,R::Uncommon,4},
    {"Disparo doble","+1 bala por tiro, -12% de daño",G::Attack,R::Rare,4},
    {"Cargador ampliado","+35% de cargador",G::Attack,R::Common,4},
    {"Manos rápidas","Recargas 25% más rápido",G::Attack,R::Common,4},
    {"Balas gigantes","+35% de tamaño de bala",G::Attack,R::Uncommon,4},
    {"Ojo crítico","+10% de probabilidad crítica",G::Attack,R::Uncommon,6},
    {"Golpe brutal","+50% de daño crítico",G::Attack,R::Rare,4},
    {"Balas buscadoras","Las balas persiguen un poco",G::Attack,R::Rare,3},
    {"Munición explosiva","15% de que la bala explote",G::Attack,R::Rare,4},
    {"Mano pesada","+40% de empuje, +5% de daño",G::Attack,R::Common,3},
    {"Pulso firme","-30% de dispersión, +5% de daño",G::Attack,R::Common,3},
    {"Balas ígneas","18% de quemar al enemigo",G::Element,R::Uncommon,4},
    {"Balas heladas","16% de congelar los pies",G::Element,R::Uncommon,4},
    {"Balas eléctricas","16% de descarga en cadena",G::Element,R::Uncommon,4},
    {"Balas tóxicas","18% de envenenar",G::Element,R::Uncommon,4},
    {"Maestro elemental","+40% de daño elemental",G::Element,R::Rare,3},
    {"Cadena larga","La descarga salta a +2 enemigos",G::Element,R::Uncommon,3},
    {"Escudo reforzado","+35 de escudo máximo",G::Shield,R::Common,5},
    {"Escudo ancho","+30% de tamaño de escudo",G::Shield,R::Common,4},
    {"Batería de escudo","El escudo vuelve 40% más rápido",G::Shield,R::Common,4},
    {"Espejo","25% de devolver la bala al bloquear",G::Shield,R::Rare,3},
    {"Escudo de púas","Embestir con escudo hace 22 de daño",G::Shield,R::Uncommon,3},
    {"Salto extra","+1 salto en el aire",G::Mobility,R::Uncommon,3},
    {"Piernas de acero","+12% de altura de salto",G::Mobility,R::Common,3},
    {"Zapatillas","+12% de velocidad",G::Mobility,R::Common,5},
    {"Reflejos","El dash vuelve 25% más rápido",G::Mobility,R::Common,3},
    {"Dash","Shift: impulso veloz. Repetirlo da +1 carga",G::Mobility,R::Uncommon,3},
    {"Dash fantasma","Eres intocable durante el dash",G::Mobility,R::Epic,1},
    {"Estela ígnea","El dash quema a quien cruzas",G::Mobility,R::Rare,2},
    {"Capa planeadora","Mantén salto para planear",G::Mobility,R::Uncommon,1},
    {"Pisotón","Caer sobre alguien hace 30 de daño",G::Mobility,R::Uncommon,3},
    {"Corazón enorme","+30 de vida máxima",G::Survival,R::Common,6},
    {"Regeneración","+1.4 de vida por segundo",G::Survival,R::Uncommon,4},
    {"Vampirismo","Curas el 8% del daño que haces",G::Survival,R::Rare,4},
    {"Piel dura","-9% de daño recibido",G::Survival,R::Uncommon,5},
    {"Espinas","Devuelves el 20% del daño",G::Survival,R::Uncommon,4},
    {"Segundo aliento","Revives una vez con 40% de vida",G::Survival,R::Legendary,1},
    {"Trofeo","Cada kill te cura 30",G::Survival,R::Common,3},
    {"Adrenalina","Tras una kill: +30% de velocidad y cadencia",G::Survival,R::Rare,1},
    {"Trébol","Mejores mejoras y cofres",G::Utility,R::Uncommon,4},
    {"Saqueador","Los cofres curan 25 y llenan el escudo",G::Utility,R::Common,1},
    {"Dron","Un dron dispara por ti",G::Utility,R::Epic,2},
    {"Furia","Hasta +45% de daño con poca vida",G::Utility,R::Uncommon,3},
    {"Bala final","La última del cargador hace el triple",G::Utility,R::Uncommon,1},
    {"Azufre","Cada pocos tiros lanzas un láser que atraviesa muros",G::Attack,R::Legendary,3},
    {"Demoledor","Tus balas y explosiones rompen los bloques",G::Attack,R::Epic,1},
};
static_assert(kPerks[P_COUNT - 1].name != nullptr, "every perk must be described");

constexpr ComboDef kCombos[C_COUNT] = {
    {"Pinball","Cada rebote busca enemigo y pega 30% más",P_Bounce,P_Homing,1,1},
    {"Tormenta de plomo","30% de los tiros no gastan bala",P_FireRate,P_Mag,2,1},
    {"Bombardero","Explosiones 50% más grandes y frecuentes",P_Explosive,P_BigShots,1,1},
    {"Choque térmico","Quemar a un congelado lo hace estallar",P_Fire,P_Ice,1,1},
    {"Superconductor","Las descargas congelan y pegan el doble",P_Ice,P_Shock,1,1},
    {"Plaga","El veneno salta a los de cerca",P_Poison,P_Pierce,1,1},
    {"Vampiro nocturno","Los críticos curan el triple",P_Vampire,P_Crit,1,1},
    {"Fortaleza","El escudo cubre el doble y recarga en uso",P_ShieldCap,P_ShieldSize,1,1},
    {"Espejo infinito","Siempre devuelve, con doble daño y mira",P_Mirror,P_Bounce,1,1},
    {"Cometa","El dash termina en explosión",P_DashFire,P_DashCharge,1,1},
    {"Canguro","Cada salto en el aire lanza una onda",P_Jump,P_Knock,1,1},
    {"Meteoro","Tu pisotón explota al caer",P_Stomp,P_JumpHeight,1,1},
    {"Berserker","La furia siempre está al máximo tras una kill",P_Fury,P_Adrenaline,1,1},
    {"Tirador","Hasta +80% de daño según la distancia",P_Range,P_Accuracy,1,1},
    {"Enjambre","+1 dron y disparan el doble",P_Drone,P_Multishot,1,1},
    {"Muro de púas","Bloquear lanza púas alrededor",P_ShieldSpikes,P_Thorns,1,1},
    {"Inmortal","Revives con toda la vida y 3 s intocable",P_Revive,P_Regen,1,1},
    {"Infierno","Los quemados prenden a los de cerca",P_Fire,P_Element,1,1},
};
static_assert(kCombos[C_COUNT - 1].name != nullptr, "every combo must be described");
}  // namespace

const WeaponDef& Weapon(int id) { return kWeapons[std::clamp(id, 0, kWeaponCount - 1)]; }
const PerkDef& PerkInfo(int id) { return kPerks[std::clamp(id, 0, static_cast<int>(P_COUNT) - 1)]; }
const std::array<uint8_t, P_COUNT>& PerkOrder(PerkSort sort) {
    using Order = std::array<uint8_t, P_COUNT>;
    // Accents do not count: "Último" goes with the U.
    auto plain = [](const char* text) {
        std::string out;
        for (const unsigned char* c = reinterpret_cast<const unsigned char*>(text); *c; ++c) {
            if (*c != 0xC3) { out += static_cast<char>(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c); continue; }
            switch (*++c | 0x20) { case 0xA1: out += 'a'; break; case 0xA9: out += 'e'; break; case 0xAD: out += 'i'; break; case 0xB3: out += 'o'; break; case 0xBA: case 0xBC: out += 'u'; break; case 0xB1: out += "n~"; break; default: break; }
        }
        return out;
    };
    static const std::array<Order, 3> orders = [&] {
        std::array<Order, 3> all{};
        for (Order& o : all) for (size_t i = 0; i < o.size(); ++i) o[i] = static_cast<uint8_t>(i);
        std::array<std::string, P_COUNT> names;
        for (size_t i = 0; i < names.size(); ++i) names[i] = plain(kPerks[i].name);
        std::sort(all[1].begin(), all[1].end(), [&](int a, int b) { return names[a] < names[b]; });
        std::sort(all[2].begin(), all[2].end(), [&](int a, int b) { return kPerks[a].rarity != kPerks[b].rarity ? kPerks[a].rarity < kPerks[b].rarity : names[a] < names[b]; });
        return all;
    }();
    return orders[static_cast<size_t>(sort)];
}
const ComboDef& ComboInfo(int id) { return kCombos[std::clamp(id, 0, static_cast<int>(C_COUNT) - 1)]; }

Stats ComputeStats(const PerkStacks& s) {
    Stats r;
    for (int c = 0; c < C_COUNT; ++c)
        if (s[kCombos[c].a] >= kCombos[c].needA && s[kCombos[c].b] >= kCombos[c].needB) r.combos |= 1u << c;

    r.fireRate = 1 + .18f * s[P_FireRate];
    r.damage = (1 + .16f * s[P_Damage] + .05f * s[P_Knock] + .05f * s[P_Accuracy]) * std::pow(.88f, static_cast<float>(s[P_Multishot]));
    r.range = 1 + .25f * s[P_Range];
    r.bounces = s[P_Bounce];
    r.pierce = s[P_Pierce];
    r.extraShots = s[P_Multishot];
    r.mag = 1 + .35f * s[P_Mag];
    r.reload = std::pow(.75f, static_cast<float>(s[P_Reload]));
    r.size = 1 + .35f * s[P_BigShots];
    r.critChance = .04f + .10f * s[P_Crit];
    r.critDamage = 1.8f + .5f * s[P_CritDamage];
    r.homing = 1.3f * s[P_Homing];
    r.explosiveChance = .15f * s[P_Explosive] * (r.Has(C_Bombardier) ? 1.5f : 1.0f);
    r.knock = 1 + .4f * s[P_Knock];
    r.spread = std::pow(.7f, static_cast<float>(s[P_Accuracy]));
    r.fire = .18f * s[P_Fire];
    r.ice = .16f * s[P_Ice];
    r.shock = .16f * s[P_Shock];
    r.poison = .18f * s[P_Poison];
    r.elementPower = 1 + .4f * s[P_Element];
    r.chain = 2 + 2 * s[P_Chain];

    r.shieldMax = 50 + 35.0f * s[P_ShieldCap];
    r.shieldSize = (1 + .3f * s[P_ShieldSize]) * (r.Has(C_Fortress) ? 2.0f : 1.0f);
    r.shieldRegen = 1 + .4f * s[P_ShieldRegen];
    r.mirror = r.Has(C_InfiniteMirror) ? 1.0f : .25f * s[P_Mirror];
    r.shieldSpikes = 22.0f * s[P_ShieldSpikes];

    r.jumps = 1 + s[P_Jump];
    r.jump = 1 + .12f * s[P_JumpHeight];
    r.speed = 1 + .12f * s[P_Speed];
    r.dashCooldown = std::pow(.75f, static_cast<float>(s[P_DashCooldown]));
    // Any perk about the dash also brings the dash, in case it comes from a rival or the test panel.
    r.dashCharges = std::max<int>(s[P_DashCharge], s[P_DashCooldown] || s[P_DashGhost] || s[P_DashFire]);
    r.dashGhost = s[P_DashGhost] > 0;
    r.dashFire = s[P_DashFire] > 0;
    r.glide = s[P_Glide] > 0;
    r.stomp = 30.0f * s[P_Stomp];

    r.maxHp = 150 + 30.0f * s[P_Health];
    r.regen = 1.4f * s[P_Regen];
    r.vampire = .08f * s[P_Vampire];
    r.taken = std::pow(.91f, static_cast<float>(s[P_Armor]));
    r.thorns = .20f * s[P_Thorns];
    r.revives = s[P_Revive];
    r.killHeal = 30.0f * s[P_KillHeal];
    r.adrenaline = s[P_Adrenaline] > 0;
    r.luck = s[P_Luck];
    r.looter = s[P_Looter] > 0;
    r.drones = s[P_Drone] + (r.Has(C_Swarm) ? 1 : 0);
    r.fury = .45f * s[P_Fury];
    r.lastBullet = s[P_LastBullet] > 0;
    r.beam = s[P_Beam] ? 9 - 2 * s[P_Beam] : 0;
    r.dig = s[P_Dig] > 0;
    return r;
}

const char* RarityName(Rarity r) {
    constexpr const char* names[] = {"Común", "Poco común", "Rara", "Épica", "Legendaria"};
    return names[static_cast<int>(r)];
}
Color RarityColor(Rarity r) {
    constexpr Color colors[] = {{176,184,200,255},{104,214,120,255},{84,168,255,255},{198,110,255,255},{255,184,60,255}};
    return colors[static_cast<int>(r)];
}
const char* WeaponClassName(WeaponClass c) {
    constexpr const char* names[] = {"Pistola", "Subfusil", "Rifle", "Escopeta", "Precisión", "Pesada", "Explosiva", "Exótica"};
    return names[static_cast<int>(c)];
}
const char* PerkGroupName(PerkGroup g) {
    constexpr const char* names[] = {"Ataque", "Elemento", "Escudo", "Movilidad", "Vida", "Utilidad"};
    return names[static_cast<int>(g)];
}
Color PerkGroupColor(PerkGroup g) {
    constexpr Color colors[] = {{255,112,92,255},{255,170,70,255},{92,190,255,255},{120,230,150,255},{255,110,160,255},{220,190,255,255}};
    return colors[static_cast<int>(g)];
}

const char* const kSpriteInks = ".ALaWMmGKSsBbYyOoRrPpVvCD";

Outfit CleanOutfit(Outfit o) {
    bool own = o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    if (own) for (char& c : o.sprite) if (!c || !std::strchr(kSpriteInks, c)) c = '.';
    if (!own) o.sprite.clear();
    auto part = [&](uint8_t& p) { if (p > kBasePart && !(own && p == kOwnPart)) p = kBasePart; };
    part(o.head); part(o.chest); part(o.legs);
    if (o.head != kOwnPart && o.chest != kOwnPart && o.legs != kOwnPart) o.sprite.clear();
    if (o.skin >= kSkinCount) o.skin = 0;
    return o;
}

}  // namespace ac::royale
