// The 150 powers, the combos they unlock and the extras for the pockets.
#include "royale/Content.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace ac::royale {
namespace {
using R = Rarity;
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
    {"Mira láser","+7% de crítico y +12% de alcance",G::Attack,R::Rare,3},
    {"Munición explosiva","15% de que la bala explote",G::Attack,R::Rare,4},
    {"Mano pesada","+40% de empuje, +5% de daño",G::Attack,R::Common,3},
    {"Pulso firme","-30% de dispersión, +5% de daño",G::Attack,R::Common,3},
    {"Balas ígneas","18% de quemar al enemigo",G::Element,R::Uncommon,4},
    {"Balas heladas","16% de congelar los pies",G::Element,R::Uncommon,4},
    {"Balas eléctricas","16% de descarga en cadena",G::Element,R::Uncommon,4},
    {"Balas tóxicas","18% de envenenar",G::Element,R::Uncommon,4},
    {"Maestro elemental","+40% de daño elemental",G::Element,R::Rare,3},
    {"Cadena larga","La descarga salta a +2 enemigos",G::Element,R::Uncommon,3},
    {"Escudo reforzado","+60 de escudo máximo",G::Shield,R::Common,5},
    {"Escudo ancho","+30% de tamaño de escudo",G::Shield,R::Common,4},
    {"Batería de escudo","El escudo vuelve 40% más rápido",G::Shield,R::Common,4},
    {"Espejo","25% de devolver la bala al bloquear",G::Shield,R::Rare,3},
    {"Escudo de púas","Embestir con escudo hace 22 de daño",G::Shield,R::Uncommon,3},
    {"Salto extra","+1 salto en el aire",G::Mobility,R::Uncommon,3},
    {"Piernas de acero","+12% de altura de salto",G::Mobility,R::Common,3},
    {"Zapatillas","+12% de velocidad",G::Mobility,R::Common,5},
    {"Reflejos","El dash vuelve 30% más rápido",G::Mobility,R::Common,3},
    {"Dash extra","+1 dash guardado y vuelve 15% antes",G::Mobility,R::Uncommon,3},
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
    {"Trébol","Mejores poderes y armas",G::Utility,R::Uncommon,4},
    {"Saqueador","Los cofres curan 25 y llenan el escudo",G::Utility,R::Common,1},
    {"Dron","Un dron dispara por ti",G::Utility,R::Epic,2},
    {"Furia","Hasta +45% de daño con poca vida",G::Utility,R::Uncommon,3},
    {"Bala final","La última del cargador hace el triple",G::Utility,R::Uncommon,1},
    {"Azufre","Cada pocos tiros lanzas un láser que atraviesa muros",G::Attack,R::Legendary,3},
    {"Demoledor","Tus balas y explosiones rompen los bloques",G::Attack,R::Epic,1},
    // ---- 4.0: attack ----
    {"Bala veloz","+30% de velocidad de bala",G::Attack,R::Common,4},
    {"Ojo de halcón","+25% de daño a enemigos lejanos",G::Attack,R::Uncommon,3},
    {"Cuerpo a cuerpo","+25% de daño a enemigos cercanos",G::Attack,R::Uncommon,3},
    {"Pájaro de guerra","+20% de daño mientras estás en el aire",G::Attack,R::Uncommon,3},
    {"Pulso de piedra","+25% de daño si estás quieto",G::Attack,R::Uncommon,2},
    {"A la carrera","+14% de daño mientras corres",G::Attack,R::Common,3},
    {"Primera impresión","La primera bala del cargador pega el doble",G::Attack,R::Uncommon,2},
    {"Ejecutor","+30% de daño a quien tenga poca vida",G::Attack,R::Rare,3},
    {"Cazajefes","+30% de daño a jefes y criaturas",G::Attack,R::Uncommon,3},
    {"Bala de la casa","12% de disparar sin gastar bala",G::Attack,R::Common,4},
    {"Abrelatas","+45% de daño a los escudos",G::Attack,R::Uncommon,3},
    {"Andanada","Cada 7 tiros sueltas un anillo de esquirlas",G::Attack,R::Rare,3},
    {"Cohete de regalo","Cada 7 tiros sale un cohete a donde apuntas",G::Attack,R::Rare,3},
    {"Retaguardia","Cada 2 tiros también disparas hacia atrás",G::Attack,R::Uncommon,2},
    {"Balas fantasma","Tus balas atraviesan paredes",G::Attack,R::Legendary,1},
    {"Ida y vuelta","Tus balas regresan y vuelven a pegar",G::Attack,R::Epic,1},
    {"Carambola","25% de que la bala salte a otro enemigo",G::Attack,R::Rare,3},
    {"Bala creciente","Las balas crecen y pegan más al alejarse",G::Attack,R::Rare,1},
    {"Metralla","20% de que la bala se parta en pedazos",G::Attack,R::Rare,3},
    {"Calibre pesado","+35% de daño, -12% de cadencia",G::Attack,R::Uncommon,3},
    {"Calibre ligero","+35% de cadencia, -12% de daño",G::Attack,R::Uncommon,3},
    {"Balas aguja","-20% de tamaño, +20% de daño, +1 enemigo",G::Attack,R::Uncommon,2},
    {"Cañón de cristal","+50% de daño, -25% de vida máxima",G::Attack,R::Epic,2},
    {"Crítico explosivo","Los críticos explotan",G::Attack,R::Epic,2},
    {"Racha","Cada kill da +5% de daño, hasta 10 veces",G::Attack,R::Rare,2},
    {"Recarga sonora","Recargar lanza una onda que empuja",G::Attack,R::Uncommon,2},
    {"Doble gatillo","10% de disparar dos veces",G::Attack,R::Rare,3},
    // ---- element ----
    {"Aura ardiente","Quemas a los que se te acercan",G::Element,R::Rare,2},
    {"Aura helada","Cada 4 s congelas a los de cerca",G::Element,R::Rare,2},
    {"Nube de tormenta","Cada 5 s un rayo cae sobre el más cercano",G::Element,R::Rare,3},
    {"Sangre tóxica","Si te pegan, dejas un charco de veneno",G::Element,R::Uncommon,2},
    {"Pira","Tus kills dejan brasas alrededor",G::Element,R::Uncommon,2},
    {"Último frío","Tus kills congelan a los de cerca",G::Element,R::Uncommon,2},
    {"Testamento eléctrico","Tus kills lanzan rayos a otros",G::Element,R::Uncommon,2},
    {"Cóctel elemental","20% de un elemento al azar en cada bala",G::Element,R::Rare,3},
    {"Oportunista","+22% de daño a quien arde, sufre o tiembla",G::Element,R::Uncommon,3},
    {"Pies de fuego","Saltar en el aire suelta brasas",G::Element,R::Uncommon,2},
    {"Escudo de escarcha","Bloquear puede congelar a quien dispara",G::Element,R::Rare,2},
    {"Escudo de brasas","Bloquear puede quemar a quien dispara",G::Element,R::Uncommon,2},
    {"Antídoto","Los efectos te duran la mitad",G::Element,R::Common,2},
    {"Efecto duradero","Tus efectos duran 35% más",G::Element,R::Common,3},
    {"Lluvia de meteoros","Cada 9 s cae un meteoro sobre un enemigo",G::Element,R::Epic,3},
    // ---- shield ----
    {"Escudo reactivo","Si tu escudo se rompe, explota hacia afuera",G::Shield,R::Uncommon,2},
    {"Plan B","Si tu escudo se rompe, te curas 45",G::Shield,R::Uncommon,2},
    {"Trofeo blindado","Cada kill devuelve 90 de escudo",G::Shield,R::Common,3},
    {"Escudo ligero","Te mueves 25% mejor con el escudo arriba",G::Shield,R::Common,2},
    {"Contraataque","30% de devolver un cohete al bloquear",G::Shield,R::Rare,3},
    {"Escudo de sangre","Bloquear te cura una quinta parte del golpe",G::Shield,R::Rare,2},
    {"Doble capa","El escudo empieza a volver 40% antes",G::Shield,R::Common,3},
    {"Escudo de torre","+120 de escudo, -7% de velocidad",G::Shield,R::Uncommon,2},
    {"Confianza","+20% de daño con el escudo lleno",G::Shield,R::Rare,2},
    {"Acero templado","Bloquear gasta 22% menos escudo",G::Shield,R::Uncommon,3},
    {"Burbuja de emergencia","Con poca vida, 2.5 s intocable. Cada 40 s",G::Shield,R::Epic,1},
    {"Eco del bloqueo","20% de soltar esquirlas al bloquear",G::Shield,R::Rare,2},
    // ---- mobility ----
    {"Dash largo","+30% de distancia de dash",G::Mobility,R::Common,3},
    {"Dash explosivo","El dash empieza con una explosión",G::Mobility,R::Rare,2},
    {"Dash táctico","El dash recarga parte del arma",G::Mobility,R::Uncommon,2},
    {"Dash reparador","Cada dash te cura 14",G::Mobility,R::Uncommon,3},
    {"Regalo de despedida","El dash deja una mina",G::Mobility,R::Rare,2},
    {"Sed de velocidad","Cada kill te devuelve los dashes",G::Mobility,R::Uncommon,1},
    {"Pluma","Caes 14% más despacio",G::Mobility,R::Common,3},
    {"Manos de araña","Trepas y saltas mejor en las paredes",G::Mobility,R::Common,2},
    {"Nubes en los pies","+1 salto en el aire y +8% de altura",G::Mobility,R::Rare,2},
    {"Aterrizaje forzoso","Caer de alto golpea a los de cerca",G::Mobility,R::Uncommon,2},
    {"Huida","Si te pegan corres más por 2 s",G::Mobility,R::Common,2},
    {"Instinto","Hasta +30% de velocidad con poca vida",G::Mobility,R::Uncommon,2},
    {"Patines","+18% de velocidad, -6% de salto",G::Mobility,R::Common,2},
    {"Botas cohete","+1 salto y los del aire suben 25% más",G::Mobility,R::Epic,1},
    {"Resbaladizo","Te empujan 35% menos",G::Mobility,R::Common,2},
    // ---- survival ----
    {"Come corazones","Cada kill da +8 de vida máxima, hasta 80",G::Survival,R::Rare,2},
    {"Primeros auxilios","Todo te cura 40% más",G::Survival,R::Common,3},
    {"Último aliento","Con poca vida te curas 7 por segundo",G::Survival,R::Uncommon,2},
    {"Descanso","Tras 4 s sin daño te curas 6 por segundo",G::Survival,R::Common,3},
    {"Fuerza vital","Más vida máxima, más daño",G::Survival,R::Rare,2},
    {"Tanque","+80 de vida, -8% de velocidad",G::Survival,R::Uncommon,2},
    {"Escurridizo","8% de esquivar cualquier golpe",G::Survival,R::Uncommon,3},
    {"Chaleco antibombas","-30% de daño de explosiones",G::Survival,R::Common,2},
    {"Erizo","Si te pegan sueltas púas",G::Survival,R::Rare,3},
    {"Sanguijuela","Cada impacto te cura 2",G::Survival,R::Uncommon,3},
    {"Festín","Cada kill cura el 22% de tu vida",G::Survival,R::Uncommon,2},
    {"Siete vidas","Una vez por minuto, un golpe mortal no te mata",G::Survival,R::Epic,1},
    {"Traje térmico","-35% de daño de la zona, lava y eventos",G::Survival,R::Uncommon,2},
    {"Piel de toro","Si te pegan, pegas 25% más por 3 s",G::Survival,R::Uncommon,2},
    // ---- utility ----
    {"Binoculares","Ves 12% más lejos",G::Utility,R::Common,3},
    {"Ojo de águila","Ves 22% más lejos y +10% de alcance",G::Utility,R::Rare,2},
    {"Imán","Recoges curas y balas desde lejos",G::Utility,R::Common,2},
    {"Artificiero","Tus extras son 35% más fuertes",G::Utility,R::Uncommon,3},
    {"Bolsillos hondos","Llevas 2 más de cada extra",G::Utility,R::Common,2},
    {"Carroñero","35% de sacar un extra de cada kill",G::Utility,R::Uncommon,2},
    {"Casquillos","Cada kill llena el cargador",G::Utility,R::Common,1},
    {"Fábrica de balas","Cada 6 s ganas munición",G::Utility,R::Uncommon,2},
    {"Doble fondo","25% de que un cofre dé dos poderes",G::Utility,R::Epic,2},
    {"Buscatesoros","Cada cofre trae siempre un extra",G::Utility,R::Common,1},
    {"Dron artillero","Cada 4 s un cohete sale recto al más cercano",G::Utility,R::Epic,2},
    {"Satélites","Cada 5 s te rodean estrellas afiladas",G::Utility,R::Rare,3},
    {"Rastro minado","Cada 7 s dejas una mina",G::Utility,R::Uncommon,2},
    {"Comodín","+6% de daño, cadencia, velocidad y vida",G::Utility,R::Rare,4},
    {"Apostador","+16% de crítico, recibes 8% más daño",G::Utility,R::Uncommon,2},
    {"El último en pie","Con 10 o menos vivos: +20% de daño",G::Utility,R::Rare,2},
    {"Radar","Ves a los rivales cercanos en el mapa",G::Utility,R::Uncommon,1},
};
static_assert(kPerks[P_COUNT - 1].name != nullptr, "every perk must be described");

// Plain changes of a number: field = field * mul^stacks + add * stacks.
struct Mod { Perk perk; float Stats::*field; float add, mul; };
constexpr Mod kMods[] = {
    {P_ShotSpeed,&Stats::shotSpeed,.3f,1}, {P_Sniper,&Stats::farDamage,.25f,1}, {P_Brawler,&Stats::nearDamage,.25f,1}, {P_Airborne,&Stats::airDamage,.2f,1},
    {P_Still,&Stats::stillDamage,.25f,1}, {P_Runner,&Stats::runDamage,.14f,1}, {P_FirstShot,&Stats::firstShot,1,1}, {P_Execute,&Stats::execute,.3f,1},
    {P_BossHunter,&Stats::bossDamage,.3f,1}, {P_FreeShot,&Stats::freeShot,.12f,1}, {P_Breaker,&Stats::breaker,.45f,1}, {P_ChainShot,&Stats::chainShot,.25f,1},
    {P_Split,&Stats::split,.2f,1}, {P_HeavyBore,&Stats::damage,0,1.35f}, {P_HeavyBore,&Stats::fireRate,0,.88f}, {P_LightBore,&Stats::fireRate,0,1.35f},
    {P_LightBore,&Stats::damage,0,.88f}, {P_Needle,&Stats::size,0,.8f}, {P_Needle,&Stats::damage,0,1.2f}, {P_Glass,&Stats::damage,0,1.5f},
    {P_Glass,&Stats::maxHp,0,.75f}, {P_Streak,&Stats::streak,.05f,1}, {P_DoubleShot,&Stats::doubleShot,.1f,1},
    {P_RandomElement,&Stats::randomElement,.2f,1}, {P_Opportunist,&Stats::opportunist,.22f,1}, {P_Antidote,&Stats::effectTaken,0,.5f}, {P_LongEffects,&Stats::effectTime,.35f,1},
    {P_ShieldRun,&Stats::shieldRun,.25f,1}, {P_BloodShield,&Stats::bloodShield,.2f,1}, {P_QuickShield,&Stats::shieldPause,0,.6f}, {P_Tower,&Stats::shieldMax,120,1},
    {P_Tower,&Stats::speed,0,.93f}, {P_FullShield,&Stats::fullShield,.2f,1}, {P_ShieldTough,&Stats::blockCost,0,.78f},
    {P_DashLong,&Stats::dashLength,.3f,1}, {P_Feather,&Stats::fall,0,.86f}, {P_Climb,&Stats::climb,.35f,1}, {P_TripleJump,&Stats::jump,.08f,1},
    {P_LowHpSpeed,&Stats::lowSpeed,.3f,1}, {P_Roller,&Stats::speed,.18f,1}, {P_Roller,&Stats::jump,0,.94f}, {P_Rocket,&Stats::airJump,.25f,1}, {P_Slip,&Stats::push,0,.65f},
    {P_HpKill,&Stats::hpKill,8,1}, {P_BandAid,&Stats::healing,.4f,1}, {P_LowRegen,&Stats::lowRegen,7,1}, {P_QuietRegen,&Stats::quietRegen,6,1}, {P_Muscle,&Stats::muscle,.0008f,1},
    {P_Tank,&Stats::maxHp,80,1}, {P_Tank,&Stats::speed,0,.92f}, {P_Dodge,&Stats::dodge,.08f,1}, {P_BombVest,&Stats::blastTaken,0,.7f}, {P_Suit,&Stats::worldTaken,0,.65f},
    {P_View,&Stats::view,.12f,1}, {P_FarView,&Stats::view,.22f,1}, {P_FarView,&Stats::range,.1f,1}, {P_Magnet,&Stats::magnet,2.2f,1}, {P_ItemPower,&Stats::itemPower,.35f,1},
    {P_ChestPerk,&Stats::chestPerk,.25f,1}, {P_Allround,&Stats::damage,0,1.06f}, {P_Allround,&Stats::fireRate,0,1.06f}, {P_Allround,&Stats::speed,0,1.06f}, {P_Allround,&Stats::maxHp,0,1.06f},
    {P_Gambler,&Stats::critChance,.16f,1}, {P_Gambler,&Stats::taken,0,1.08f}, {P_LastStand,&Stats::lastStand,.2f,1},
};

constexpr ComboDef kCombos[C_COUNT] = {
    {"Pinball","Cada rebote pega 30% más",P_Bounce,P_LaserSight,1,1},
    {"Tormenta de plomo","30% de los tiros no gastan bala",P_FireRate,P_Mag,2,1},
    {"Bombardero","Explosiones 50% más grandes y frecuentes",P_Explosive,P_BigShots,1,1},
    {"Choque térmico","Quemar a un congelado lo hace estallar",P_Fire,P_Ice,1,1},
    {"Superconductor","Las descargas congelan y pegan el doble",P_Ice,P_Shock,1,1},
    {"Plaga","El veneno salta a los de cerca",P_Poison,P_Pierce,1,1},
    {"Vampiro nocturno","Los críticos curan el triple",P_Vampire,P_Crit,1,1},
    {"Fortaleza","El escudo cubre el doble y recarga en uso",P_ShieldCap,P_ShieldSize,1,1},
    {"Espejo infinito","Siempre devuelve, con el doble de daño",P_Mirror,P_Bounce,1,1},
    {"Cometa","El dash termina en explosión",P_DashFire,P_DashLong,1,1},
    {"Canguro","Cada salto en el aire lanza una onda",P_Jump,P_Knock,1,1},
    {"Meteoro","Tu pisotón explota al caer",P_Stomp,P_JumpHeight,1,1},
    {"Berserker","La furia siempre está al máximo tras una kill",P_Fury,P_Adrenaline,1,1},
    {"Tirador","Hasta +80% de daño según la distancia",P_Range,P_Accuracy,1,1},
    {"Enjambre","+1 dron y disparan el doble",P_Drone,P_Multishot,1,1},
    {"Muro de púas","Bloquear lanza púas alrededor",P_ShieldSpikes,P_Thorns,1,1},
    {"Inmortal","Revives con toda la vida y 3 s intocable",P_Revive,P_Regen,1,1},
    {"Infierno","Los quemados prenden a los de cerca",P_Fire,P_Element,1,1},
    {"Cazador de cabezas","Con poca vida, el rival siempre recibe crítico",P_Execute,P_Crit,1,1},
    {"Tormenta perfecta","Rayos y meteoros caen el doble de seguido",P_Storm,P_Meteor,1,1},
    {"Avalancha","Tu frío alcanza 60% más lejos",P_IceAura,P_IceKill,1,1},
    {"Volcán","El doble de brasas y duran más",P_FireAura,P_FireJump,1,1},
    {"Bastión","Bloquear gasta la mitad y nadie te empuja",P_Tower,P_ShieldTough,1,1},
    {"Relámpago","+1 dash y vuelven 25% antes",P_DashLong,P_DashBlast,1,1},
    {"Titán","+70 de vida y -10% de daño recibido",P_Tank,P_Health,1,1},
    {"Ametralladora humana","+15% de cadencia y el doble de balas gratis",P_LightBore,P_FreeShot,1,1},
    {"Gigante de cristal","+15% de esquivar",P_Glass,P_Dodge,1,1},
    {"Arsenal andante","Cada 20 s aparece un extra en tu bolsillo",P_ItemPower,P_ItemSlot,1,1},
    {"Ojo del dron","Los drones ven el doble y pegan más fuerte",P_FarView,P_Drone,1,1},
    {"Carambola infinita","Tus balas siempre saltan a otro enemigo",P_ChainShot,P_Bounce,1,1},
};
static_assert(kCombos[C_COUNT - 1].name != nullptr, "every combo must be described");

constexpr ItemDef kItems[I_COUNT] = {
    {"Nada","",ItemGroup::Healing,R::Common,-1,{120,124,140,255}},
    {"Venda","Cura 60",ItemGroup::Healing,R::Common,-1,{240,236,226,255}},
    {"Botiquín","Cura 150 y quita los efectos",ItemGroup::Healing,R::Rare,-1,{236,72,84,255}},
    {"Batería","Llena el escudo al instante",ItemGroup::Healing,R::Uncommon,-1,{92,190,255,255}},
    {"Granada","Rueda y explota",ItemGroup::Grenade,R::Common,W_Frag,{110,150,84,255}},
    {"Granada helada","Congela a todos en su zona",ItemGroup::Grenade,R::Uncommon,W_IceBomb,{170,226,250,255}},
    {"Molotov","Deja el suelo ardiendo",ItemGroup::Grenade,R::Uncommon,W_Molotov,{240,136,60,255}},
    {"Bomba pegajosa","Se pega a quien le des",ItemGroup::Grenade,R::Rare,W_Sticky,{236,104,150,255}},
    {"Bomba de gas","Una nube de veneno",ItemGroup::Grenade,R::Uncommon,W_Gas,{164,222,90,255}},
    {"Resorte","Un salto enorme",ItemGroup::Mobility,R::Common,-1,{120,230,150,255}},
    {"Perla","Te lleva a donde caiga",ItemGroup::Mobility,R::Rare,W_Pearl,{130,226,236,255}},
    {"Adrenalina","8 s de velocidad y cadencia",ItemGroup::Support,R::Uncommon,-1,{255,196,76,255}},
    {"Burbuja","3 s intocable",ItemGroup::Healing,R::Epic,-1,{180,220,255,255}},
    {"Drones de apoyo","Dos drones por 15 s",ItemGroup::Support,R::Rare,-1,{200,206,224,255}},
    {"Bengala","Llueven meteoros donde apuntas",ItemGroup::Grenade,R::Epic,-1,{255,110,80,255}},
    {"Catalejo","Ves 40% más lejos por 20 s",ItemGroup::Support,R::Common,-1,{210,170,110,255}},
    {"Gancho","Te jala hasta donde apuntas",ItemGroup::Mobility,R::Uncommon,W_Hook,{214,220,232,255}},
};
}  // namespace

const std::array<Reaction, kReactions> kReactionTable = {{
    {P_Barrage,When::Shot,7,Act::Ring,14,0}, {P_MissileShot,When::Shot,7,Act::Missile,24,0}, {P_BackShot,When::Shot,2,Act::Back,1,0},
    {P_CritBlast,When::Crit,1,Act::Blast,24,.35f}, {P_ReloadBlast,When::Reload,1,Act::Blast,26,0},
    {P_FireAura,When::Timer,1.5f,Act::Burn,70,0}, {P_IceAura,When::Timer,4,Act::Freeze,80,0}, {P_Storm,When::Timer,5,Act::Bolt,30,0},
    {P_PoisonCloud,When::Hurt,1,Act::Toxic,1,3}, {P_FireKill,When::Kill,1,Act::Embers,6,0}, {P_IceKill,When::Kill,1,Act::Freeze,110,0},
    {P_ShockKill,When::Kill,1,Act::Bolt,34,0}, {P_FireJump,When::AirJump,1,Act::Embers,3,.3f}, {P_Meteor,When::Timer,9,Act::Meteor,1,0},
    {P_IceShield,When::Block,.35f,Act::FreezeThem,1,1}, {P_FireShield,When::Block,.5f,Act::BurnThem,1,.5f},
    {P_ShieldBurst,When::ShieldBreak,1,Act::Blast,40,0}, {P_PlanB,When::ShieldBreak,1,Act::Heal,45,0}, {P_ShieldKill,When::Kill,1,Act::Shield,90,0},
    {P_Counter,When::Block,.3f,Act::Missile,26,.4f}, {P_BlockRing,When::Block,.2f,Act::Ring,13,.5f}, {P_Emergency,When::LowHp,1,Act::Untouchable,2.5f,40},
    {P_DashBlast,When::Dash,1,Act::Blast,32,0}, {P_DashReload,When::Dash,1,Act::Ammo,.35f,0}, {P_DashHeal,When::Dash,1,Act::Heal,14,0},
    {P_DashMine,When::Dash,1,Act::Mine,1,0}, {P_DashKill,When::Kill,1,Act::Dashes,1,0}, {P_LandBlast,When::Land,1,Act::Blast,28,.8f},
    {P_HurtSpeed,When::Hurt,1,Act::Speed,2,4}, {P_ThornBurst,When::Hurt,1,Act::Ring,12,1.4f}, {P_HitHeal,When::Hit,1,Act::Heal,2,.12f},
    {P_Feast,When::Kill,1,Act::HealPart,.22f,0}, {P_HurtRage,When::Hurt,1,Act::Rage,3,0}, {P_ItemKill,When::Kill,.35f,Act::Item,1,0},
    {P_AmmoKill,When::Kill,1,Act::Ammo,1,0}, {P_AmmoTime,When::Timer,6,Act::Reserve,.25f,0}, {P_DroneMissile,When::Timer,4,Act::Missile,28,0},
    {P_Orbital,When::Timer,5,Act::Orbit,3,0},
    {P_MineDropper,When::Timer,7,Act::Mine,1,0},
}};

const PerkDef& PerkInfo(int id) { return kPerks[std::clamp(id, 0, static_cast<int>(P_COUNT) - 1)]; }
const ComboDef& ComboInfo(int id) { return kCombos[std::clamp(id, 0, static_cast<int>(C_COUNT) - 1)]; }
const ItemDef& ItemInfo(int id) { return kItems[id > 0 && id < I_COUNT ? id : 0]; }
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
        std::stable_sort(all[0].begin(), all[0].end(), [](int a, int b) { return kPerks[a].group != kPerks[b].group ? kPerks[a].group < kPerks[b].group : kPerks[a].rarity < kPerks[b].rarity; });
        std::array<std::string, P_COUNT> names;
        for (size_t i = 0; i < names.size(); ++i) names[i] = plain(kPerks[i].name);
        std::sort(all[1].begin(), all[1].end(), [&](int a, int b) { return names[a] < names[b]; });
        std::sort(all[2].begin(), all[2].end(), [&](int a, int b) { return kPerks[a].rarity != kPerks[b].rarity ? kPerks[a].rarity < kPerks[b].rarity : names[a] < names[b]; });
        return all;
    }();
    return orders[static_cast<size_t>(sort)];
}
Stats ComputeStats(const PerkStacks& s) {
    Stats r;
    for (int c = 0; c < C_COUNT; ++c)
        if (s[kCombos[c].a] >= kCombos[c].needA && s[kCombos[c].b] >= kCombos[c].needB) r.combos |= 1u << c;

    r.fireRate = 1 + .18f * s[P_FireRate];
    r.damage = (1 + .16f * s[P_Damage] + .05f * s[P_Knock] + .05f * s[P_Accuracy]) * std::pow(.88f, static_cast<float>(s[P_Multishot]));
    r.range = 1 + .25f * s[P_Range] + .12f * s[P_LaserSight];
    r.bounces = s[P_Bounce];
    r.pierce = s[P_Pierce];
    r.extraShots = s[P_Multishot];
    r.mag = 1 + .35f * s[P_Mag];
    r.reload = std::pow(.75f, static_cast<float>(s[P_Reload]));
    r.size = 1 + .35f * s[P_BigShots];
    r.critChance = .04f + .10f * s[P_Crit] + .07f * s[P_LaserSight];
    r.critDamage = 1.8f + .5f * s[P_CritDamage];
    r.explosiveChance = .15f * s[P_Explosive] * (r.Has(C_Bombardier) ? 1.5f : 1.0f);
    r.knock = 1 + .4f * s[P_Knock];
    r.spread = std::pow(.7f, static_cast<float>(s[P_Accuracy]));
    r.fire = .18f * s[P_Fire];
    r.ice = .16f * s[P_Ice];
    r.shock = .16f * s[P_Shock];
    r.poison = .18f * s[P_Poison];
    r.elementPower = 1 + .4f * s[P_Element];
    r.chain = 2 + 2 * s[P_Chain];

    r.shieldMax = kBaseShield + 60.0f * s[P_ShieldCap];
    r.shieldSize = (1.5f + .3f * s[P_ShieldSize]) * (r.Has(C_Fortress) ? 2.0f : 1.0f);
    r.shieldRegen = 1 + .4f * s[P_ShieldRegen];
    r.mirror = r.Has(C_InfiniteMirror) ? 1.0f : .25f * s[P_Mirror];
    r.shieldSpikes = 22.0f * s[P_ShieldSpikes];

    r.jumps = 1 + s[P_Jump];
    r.jump = 1 + .12f * s[P_JumpHeight];
    r.speed = 1 + .12f * s[P_Speed];
    r.dashCooldown = std::pow(.7f, static_cast<float>(s[P_DashCooldown])) * std::pow(.85f, static_cast<float>(s[P_DashCharge]));
    r.dashCharges = 1 + s[P_DashCharge];
    r.dashGhost = s[P_DashGhost] > 0;
    r.dashFire = s[P_DashFire] > 0;
    r.glide = s[P_Glide] > 0;
    r.stomp = 30.0f * s[P_Stomp];

    r.maxHp = kBaseHp + 30.0f * s[P_Health];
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

    for (const Mod& m : kMods) if (const int n = s[m.perk]) {
        float& value = r.*m.field;
        for (int i = 0; i < n; ++i) value = value * m.mul + m.add;
    }
    r.pierce += s[P_Needle];
    r.jumps += s[P_TripleJump] + s[P_Rocket];
    r.ghostShot = s[P_GhostShot] > 0;
    r.returning = s[P_Return] > 0;
    r.growing = s[P_Grow] > 0;
    r.sevenLives = s[P_SevenLives] > 0;
    r.pocket = kPocketStack + 2 * s[P_ItemSlot];
    r.chestItem = s[P_ChestItem] > 0;
    r.radar = s[P_Radar] > 0;
    if (r.Has(C_Bastion)) { r.blockCost *= .5f; r.push = 0; }
    if (r.Has(C_Lightning)) { ++r.dashCharges; r.dashCooldown *= .75f; }
    if (r.Has(C_TitanBody)) { r.maxHp += 70; r.taken *= .9f; }
    if (r.Has(C_HumanGun)) { r.fireRate *= 1.15f; r.freeShot *= 2; }
    if (r.Has(C_CrystalGiant)) r.dodge += .15f;
    if (r.Has(C_EndlessCarom)) r.chainShot = 1;
    return r;
}

float WeaponRange(const WeaponDef& w) {
    // Half a second of flight is about what a screen can use from the slow ones.
    const float flight = w.speed * w.life * (w.flags & WF_Accel ? 1.5f : 1.0f);
    return w.flags & WF_Mine ? 160.0f : w.gravity > 200 ? std::min(flight, w.speed * w.speed / w.gravity * 1.2f) : flight;
}

const char* ItemGroupName(ItemGroup g) {
    constexpr const char* names[] = {"Curas", "Granadas", "Movilidad", "Apoyo"};
    return names[static_cast<int>(g)];
}

const char* RarityName(Rarity r) {
    constexpr const char* names[] = {"Común", "Poco común", "Rara", "Épica", "Legendaria"};
    return names[static_cast<int>(r)];
}
Color RarityColor(Rarity r) {
    constexpr Color colors[] = {{176,184,200,255},{104,214,120,255},{84,168,255,255},{198,110,255,255},{255,184,60,255}};
    return colors[static_cast<int>(r)];
}
const char* PerkGroupName(PerkGroup g) {
    constexpr const char* names[] = {"Ataque", "Elemento", "Escudo", "Movilidad", "Vida", "Utilidad"};
    return names[static_cast<int>(g)];
}
Color PerkGroupColor(PerkGroup g) {
    constexpr Color colors[] = {{255,112,92,255},{255,170,70,255},{92,190,255,255},{120,230,150,255},{255,110,160,255},{220,190,255,255}};
    return colors[static_cast<int>(g)];
}

}  // namespace ac::royale
