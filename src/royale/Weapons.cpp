// The 150 weapons, and the projectiles that no weapon fires by itself.
#include "royale/Content.h"

#include <algorithm>
#include <vector>

namespace ac::royale {
namespace {
using WC = WeaponClass;
using R = Rarity;
using E = Element;

// name, blurb, class, rarity, dmg, cooldown, speed, pellets, spread, mag, reload, radius, life, gravity,
// bounces, pierce, knock, blast, burst, element, chance, homing, flags, art, main, accent
constexpr WeaponDef kWeapons[kShotKinds] = {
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
    {"Trueno","Si no mata, te manda a volar.",WC::Shotgun,R::Legendary,27,.8f,520,8,.18f,5,1.6f,2.6f,.55f,0,0,1,150,0,1,E::Shock,.3f,0,WF_Kick,7,{250,220,92,255},{76,66,140,255}},
    // Precisión
    {"Cazador","El primer rifle con mira.",WC::Precision,R::Common,46,1.05f,820,1,0,5,1.8f,2.2f,1.4f,0,0,0,120,0,1,E::None,0,0,0,8,{120,96,66,255},{88,98,110,255}},
    {"Aguja","Fina, veloz y perforante.",WC::Precision,R::Uncommon,42,.8f,1000,1,0,6,1.7f,1.8f,1.3f,0,0,3,70,0,1,E::None,0,0,0,8,{198,212,226,255},{98,114,146,255}},
    {"Ballesta","Virote pesado con caída.",WC::Precision,R::Uncommon,52,.95f,620,1,0,1,.75f,2.6f,1.8f,240,0,1,140,0,1,E::None,0,0,0,9,{146,94,56,255},{196,202,210,255}},
    {"Viuda blanca","Congela al que toca.",WC::Precision,R::Rare,58,1.0f,900,1,0,5,1.8f,2.4f,1.4f,0,0,1,90,0,1,E::Ice,1,0,0,8,{226,242,252,255},{102,154,206,255}},
    {"Riel","Cruza todo lo que encuentra.",WC::Precision,R::Epic,72,1.25f,1500,1,0,4,2.0f,2.8f,1.1f,0,0,9,130,0,1,E::Shock,.5f,0,0,10,{88,226,240,255},{44,62,118,255}},
    {"Ojo de Dios","Un tiro, una historia.",WC::Precision,R::Legendary,105,1.35f,1300,1,0,4,2.0f,3,1.5f,0,0,2,200,0,1,E::None,0,0,WF_Grow,10,{255,214,96,255},{236,238,248,255}},
    // Pesadas
    {"Yunque","Lenta. Muy lenta. Muy fuerte.",WC::Heavy,R::Uncommon,38,.6f,380,1,.03f,8,2.1f,4.5f,1.4f,60,0,0,230,0,1,E::None,0,0,WF_Dig,11,{106,110,126,255},{64,56,70,255}},
    {"Ametralladora","Cien motivos para agacharse.",WC::MachineGun,R::Uncommon,10.5f,.095f,480,1,.11f,100,3.2f,2,1.1f,0,0,0,35,0,1,E::None,0,0,0,12,{98,112,88,255},{170,142,78,255}},
    {"Minigun","El ruido también asusta.",WC::MachineGun,R::Epic,10,.05f,520,1,.13f,150,3.6f,2,1.1f,0,0,0,30,0,1,E::None,0,0,WF_Kick,12,{182,188,204,255},{212,80,66,255}},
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
    // ---- 4.0 ----
    // Pistolas
    {"Derringer","Dos tiros y a correr.",WC::Pistol,R::Common,34,.34f,460,1,.03f,2,.7f,2.6f,.9f,0,0,0,110,0,1,E::None,0,0,0,25,{188,168,140,255},{104,72,48,255}},
    {"Pistola de clavos","Barata y puntiaguda.",WC::Pistol,R::Common,11,.17f,480,1,.05f,16,1.1f,1.8f,.9f,0,0,1,25,0,1,E::None,0,0,0,5,{206,166,72,255},{90,92,104,255}},
    {"Bengalera","Ilumina y quema.",WC::Pistol,R::Uncommon,24,.5f,330,1,.02f,5,1.3f,3,1.5f,160,0,0,60,18,1,E::Fire,.8f,0,0,25,{232,96,56,255},{80,74,88,255}},
    {"Duelista","Cuanto más lejos, más duele.",WC::Pistol,R::Rare,26,.42f,560,1,.005f,6,1.1f,2.2f,1.5f,0,0,0,90,0,1,E::None,0,0,WF_Grow,1,{216,184,112,255},{92,46,40,255}},
    {"Sangría","Una bala que te cuida.",WC::Pistol,R::Rare,17,.24f,460,1,.03f,13,1.1f,2.2f,1.1f,0,0,0,40,0,1,E::None,0,0,WF_Leech,0,{186,52,74,255},{58,34,48,255}},
    {"Dado cargado","Nadie sabe qué va a salir.",WC::Pistol,R::Epic,24,.24f,480,1,.03f,12,1.1f,2.8f,1.2f,0,1,0,60,0,1,E::None,1,0,WF_Random,19,{240,240,248,255},{214,60,80,255}},
    {"Cañón de mano","Pistola, dicen. Cañón, digo.",WC::Pistol,R::Epic,56,.46f,560,1,.02f,5,1.4f,4,1.2f,0,0,2,220,0,1,E::None,0,0,WF_Kick,25,{92,96,112,255},{226,178,80,255}},
    {"As de la manga","Cada bala busca otra víctima.",WC::Pistol,R::Legendary,38,.26f,600,1,.01f,10,1.0f,2.6f,1.3f,0,0,4,90,0,1,E::None,0,0,WF_Chain,1,{250,212,96,255},{38,36,52,255}},
    // Metralletas
    {"Aerosol","Más cerca, más divertido.",WC::Smg,R::Common,5.5f,.06f,380,1,.16f,36,1.4f,1.8f,.6f,0,0,0,12,0,1,E::None,0,0,0,2,{120,196,214,255},{58,68,92,255}},
    {"Compacta","Cabe en cualquier bolsillo.",WC::Smg,R::Common,8.5f,.105f,450,1,.07f,24,1.1f,1.8f,.9f,0,0,0,20,0,1,E::None,0,0,0,20,{136,142,158,255},{70,74,92,255}},
    {"Doble avispa","Una en cada mano.",WC::Smg,R::Uncommon,6,.09f,440,2,.09f,48,1.6f,1.8f,.8f,0,0,0,16,0,1,E::None,0,0,0,2,{240,176,58,255},{52,50,62,255}},
    {"Goma de mascar","Las balas se pegan a rebotar.",WC::Smg,R::Uncommon,8,.09f,400,1,.10f,30,1.3f,2.2f,1.8f,0,3,0,18,0,1,E::None,0,0,0,20,{244,130,186,255},{120,58,112,255}},
    {"Víbora","Siseos que envenenan.",WC::Smg,R::Rare,7,.08f,460,1,.08f,34,1.4f,1.8f,.95f,0,0,0,16,0,1,E::Poison,.28f,0,WF_Wave,2,{126,200,70,255},{62,54,96,255}},
    {"Máquina de coser almas","Las balas ignoran paredes.",WC::Smg,R::Epic,9.5f,.085f,420,1,.05f,32,1.5f,2,.8f,0,0,2,16,0,1,E::None,0,0,WF_Ghost,20,{176,220,232,255},{70,62,120,255}},
    {"Tormenta de bolsillo","Un rayo cada dos parpadeos.",WC::Smg,R::Epic,10,.075f,520,1,.06f,40,1.4f,1.8f,.9f,0,0,0,18,0,1,E::Shock,.4f,0,0,20,{112,168,255,255},{250,232,110,255}},
    {"Fin de fiesta","Confeti a mil por hora.",WC::Smg,R::Legendary,9,.05f,500,1,.10f,66,1.4f,2.2f,1.1f,0,1,1,20,0,1,E::None,.5f,1.5f,WF_Random,3,{255,106,150,255},{92,212,236,255}},
    // Rifles
    {"Rifle de feria","Gana un peluche o una guerra.",WC::Rifle,R::Common,12,.15f,480,1,.05f,20,1.3f,2,1.1f,0,0,0,40,0,1,E::None,0,0,0,21,{214,96,84,255},{226,214,186,255}},
    {"Cuerno de cabra","Suena, brinca y pega.",WC::Rifle,R::Uncommon,17,.15f,520,1,.06f,30,1.7f,2,1.2f,0,0,0,50,0,1,E::None,0,0,0,21,{158,98,58,255},{66,70,82,255}},
    {"Escolta","Dos balas, siempre juntas.",WC::Rifle,R::Uncommon,14,.3f,560,1,.02f,24,1.4f,2,1.3f,0,0,0,45,0,2,E::None,0,0,0,4,{92,120,92,255},{200,176,108,255}},
    {"Glacial","Cada tercer tiro enfría.",WC::Rifle,R::Rare,17,.17f,540,1,.03f,26,1.5f,2.2f,1.2f,0,0,0,45,0,1,E::Ice,.34f,0,0,21,{162,214,240,255},{64,92,148,255}},
    {"Rompeescudos","Los escudos le duran nada.",WC::Rifle,R::Rare,17,.19f,560,1,.02f,22,1.5f,2.4f,1.2f,0,0,1,60,0,1,E::None,0,0,WF_Breaker,21,{238,190,80,255},{74,58,96,255}},
    {"Tirabuzón","Dos balas que bailan.",WC::Rifle,R::Rare,25,.22f,430,2,0,28,1.5f,2.4f,1.4f,0,0,1,40,0,1,E::None,0,0,WF_Spiral,6,{232,150,74,255},{70,96,142,255}},
    {"Juez","Remata a los heridos.",WC::Rifle,R::Epic,23,.2f,600,1,.015f,20,1.5f,2.4f,1.3f,0,0,1,70,0,1,E::None,0,0,WF_Execute,4,{52,52,66,255},{226,60,72,255}},
    {"Constelación","Cinco estrellas por ráfaga.",WC::Rifle,R::Epic,17,.55f,540,1,.06f,30,1.6f,2.4f,1.3f,0,0,1,45,0,5,E::None,0,2.0f,0,6,{120,132,236,255},{250,234,150,255}},
    {"Dragón dorado","Fuego que salta de uno a otro.",WC::Rifle,R::Legendary,25,.14f,580,1,.02f,32,1.5f,2.6f,1.3f,0,0,3,60,0,1,E::Fire,.5f,0,WF_Chain,21,{252,196,66,255},{190,48,42,255}},
    // Ametralladoras
    {"Zumbona","Pesa menos de lo que suena.",WC::MachineGun,R::Common,8,.1f,440,1,.13f,70,2.6f,1.8f,1.0f,0,0,0,28,0,1,E::None,0,0,0,24,{144,140,112,255},{82,76,66,255}},
    {"Trinchera","Se planta y no se mueve.",WC::MachineGun,R::Uncommon,14,.13f,520,1,.07f,80,3.0f,2.2f,1.2f,0,0,1,45,0,1,E::None,0,0,0,24,{112,122,84,255},{62,60,56,255}},
    {"Cinta infinita","Trescientas balas sin parar.",WC::MachineGun,R::Rare,9.5f,.075f,480,1,.12f,300,5.0f,1.8f,1.0f,0,0,0,28,0,1,E::None,0,0,0,24,{186,152,78,255},{94,88,104,255}},
    {"Abrasadora","La lluvia, pero de brasas.",WC::MachineGun,R::Rare,9,.08f,460,1,.11f,90,3.0f,2.2f,1.0f,60,0,0,28,0,1,E::Fire,.24f,0,0,12,{226,104,54,255},{70,60,70,255}},
    {"Taladradora","Se abre paso entre bloques.",WC::MachineGun,R::Rare,12,.1f,460,1,.08f,70,2.8f,2.6f,1.0f,0,0,1,40,0,1,E::None,0,0,WF_Dig,24,{232,176,62,255},{82,84,98,255}},
    {"Ventisca","Congela a un batallón.",WC::MachineGun,R::Epic,10,.062f,480,1,.12f,120,3.2f,2,1.0f,0,0,0,26,0,1,E::Ice,.22f,0,0,12,{196,232,250,255},{76,120,190,255}},
    {"Mamut","Diez kilos por bala.",WC::MachineGun,R::Epic,26,.16f,500,1,.06f,60,3.2f,3.4f,1.2f,0,0,2,120,0,1,E::None,0,0,WF_Kick,24,{130,104,92,255},{222,214,196,255}},
    {"Apocalipsis","Cada bala trae su explosión.",WC::MachineGun,R::Legendary,17,.085f,500,1,.10f,110,3.2f,2.6f,1.1f,0,0,0,60,20,1,E::None,0,0,0,12,{94,32,48,255},{255,146,54,255}},
    // Escopetas
    {"Trabuco","Dispara lo que haya a mano.",WC::Shotgun,R::Common,7,.8f,380,8,.3f,3,1.5f,2.2f,.45f,80,0,0,60,0,1,E::None,0,0,0,22,{170,120,66,255},{196,166,92,255}},
    {"Doble dosis","Dos escopetazos seguidos.",WC::Shotgun,R::Uncommon,8,.85f,440,5,.16f,8,1.8f,2,.46f,0,0,0,50,0,2,E::None,0,0,0,22,{126,88,72,255},{92,98,112,255}},
    {"Clavos fríos","Perdigones que paralizan.",WC::Shotgun,R::Rare,9,.64f,430,7,.2f,6,1.7f,2,.5f,0,0,0,45,0,1,E::Ice,.3f,0,0,22,{168,210,232,255},{78,86,112,255}},
    {"Aplanadora","Automática y sin modales.",WC::Shotgun,R::Rare,7,.32f,420,6,.24f,14,2.4f,2,.42f,0,0,0,40,0,1,E::None,0,0,0,42,{98,112,96,255},{214,120,58,255}},
    {"Media luna","Un muro de filo.",WC::Shotgun,R::Rare,8,.58f,400,9,.5f,7,1.6f,2.6f,.55f,0,0,2,40,0,1,E::None,0,0,0,7,{226,232,242,255},{120,90,170,255}},
    {"Tóxica","Un pantano portátil.",WC::Shotgun,R::Epic,9,.6f,400,8,.24f,7,1.7f,2.4f,.55f,0,0,1,40,0,1,E::Poison,.45f,0,0,42,{142,206,70,255},{76,56,104,255}},
    {"Eco","Los perdigones vuelven a casa.",WC::Shotgun,R::Epic,11,.66f,430,6,.2f,6,1.7f,2.8f,.9f,0,0,9,40,0,1,E::None,0,0,WF_Boomerang,22,{102,214,196,255},{52,72,104,255}},
    {"Big Bang","Nace un universo por disparo.",WC::Shotgun,R::Legendary,20,.72f,440,9,.24f,6,1.7f,2.8f,.6f,0,0,0,90,18,1,E::None,0,0,WF_Kick,42,{84,54,150,255},{255,190,84,255}},
    // Francotiradores
    {"Escopeta de corcho","Pega más de lo que parece.",WC::Precision,R::Common,38,.85f,760,1,0,5,1.6f,2.4f,1.3f,0,0,0,150,0,1,E::None,0,0,0,8,{206,150,88,255},{120,62,54,255}},
    {"Arco largo","Tensa, apunta, respira.",WC::Precision,R::Common,40,.8f,640,1,0,1,.55f,2.2f,1.7f,180,0,1,90,0,1,E::None,0,0,0,23,{142,98,60,255},{222,214,196,255}},
    {"Marcador","Dos disparos por respiro.",WC::Precision,R::Uncommon,30,.8f,860,1,.004f,8,1.7f,2.2f,1.3f,0,0,0,80,0,2,E::None,0,0,0,8,{96,116,142,255},{196,110,70,255}},
    {"Serpentario","Un veneno que cruza el mapa.",WC::Precision,R::Rare,48,.95f,880,1,0,5,1.7f,2.4f,1.4f,0,0,1,80,0,1,E::Poison,1,0,0,8,{110,176,84,255},{66,52,92,255}},
    {"Arco de fuego","Flechas que encienden el aire.",WC::Precision,R::Rare,54,.85f,660,1,0,1,.6f,2.8f,1.7f,160,0,2,90,0,1,E::Fire,1,0,0,23,{232,108,52,255},{250,206,96,255}},
    {"Fantasma","Las paredes no existen.",WC::Precision,R::Epic,64,1.15f,760,1,0,4,2.0f,2.6f,1.3f,0,0,2,90,0,1,E::None,0,0,WF_Ghost,10,{188,214,236,255},{92,82,150,255}},
    {"Verdugo","Si está herido, ya perdió.",WC::Precision,R::Epic,62,1.0f,1050,1,0,5,1.8f,2.6f,1.3f,0,0,1,140,0,1,E::None,0,0,WF_Execute,8,{60,42,52,255},{230,70,62,255}},
    {"Meridiano","Rebota donde nadie mira.",WC::Precision,R::Legendary,88,1.1f,1100,1,0,5,1.8f,3,1.9f,0,3,4,150,0,1,E::None,0,.8f,WF_Chain,10,{104,232,196,255},{250,226,128,255}},
    // Pesadas
    {"Lanzarrocas","Piedras. Muchas piedras.",WC::Heavy,R::Common,34,.75f,400,1,.04f,6,2.0f,4.2f,1.6f,300,1,0,170,0,1,E::None,0,0,0,11,{140,130,118,255},{84,78,72,255}},
    {"Bola de demolición","Los edificios le temen.",WC::Heavy,R::Rare,52,.85f,360,1,.02f,5,2.2f,6,1.8f,240,2,2,280,0,1,E::None,0,0,WF_Dig,11,{84,88,104,255},{238,180,60,255}},
    {"Mazo del coloso","Una onda por martillazo.",WC::Heavy,R::Rare,36,.7f,320,3,.22f,8,1.8f,4.4f,.7f,0,0,3,240,0,1,E::None,0,0,WF_Grow,35,{162,170,186,255},{122,80,52,255}},
    {"Sierra gemela","Una va, otra vuelve.",WC::Heavy,R::Epic,27,.6f,430,2,.18f,10,1.9f,5,1.6f,0,2,9,50,0,1,E::None,0,0,WF_Boomerang,13,{236,150,64,255},{104,108,124,255}},
    {"Gravitón","Los junta y luego los suelta.",WC::Heavy,R::Epic,30,.9f,210,1,0,5,2.2f,5,2.2f,0,0,6,180,46,1,E::None,0,0,WF_Vortex|WF_Pull,18,{96,82,196,255},{170,226,255,255}},
    {"Martillo de los dioses","Vuelve a tu mano con un rayo.",WC::Heavy,R::Legendary,62,.62f,480,1,0,3,1.0f,6,1.6f,0,0,9,220,0,1,E::Shock,1,0,WF_Boomerang|WF_Dig,35,{196,220,246,255},{250,212,88,255}},
    // Explosivos
    {"Petardos","Ruido, humo y algún susto.",WC::Explosive,R::Common,17,.42f,360,1,.08f,8,1.7f,2.4f,1.0f,360,1,0,100,28,1,E::None,0,0,0,14,{222,72,72,255},{240,196,92,255}},
    {"Mortero","Cae desde donde no miran.",WC::Explosive,R::Uncommon,44,1.0f,430,1,.03f,4,2.1f,3.8f,3.0f,620,0,0,220,46,1,E::None,0,0,WF_Dig,14,{104,118,92,255},{66,62,58,255}},
    {"Disco volador","Explota donde rebote.",WC::Explosive,R::Uncommon,34,.7f,440,1,.02f,5,1.9f,3.2f,1.6f,0,2,0,160,38,1,E::None,0,0,0,25,{96,190,226,255},{232,112,70,255}},
    {"Lluvia de acero","Pídela y caerá del cielo.",WC::Explosive,R::Rare,22,1.0f,420,5,.0f,4,2.2f,3,1.4f,260,0,0,120,30,1,E::None,0,0,WF_Rain,14,{134,146,170,255},{214,88,58,255}},
    {"Bazuca helada","Un iglú a domicilio.",WC::Explosive,R::Rare,44,1.0f,340,1,.01f,3,2.2f,3.8f,1.9f,0,0,0,180,50,1,E::Ice,1,0,WF_Accel,14,{172,218,240,255},{72,102,160,255}},
    {"Antiaérea","Revienta cerca, no hace falta darle.",WC::Explosive,R::Epic,26,.42f,520,1,.05f,12,2.1f,3,1.2f,0,0,0,130,44,1,E::None,0,0,WF_Flak,15,{98,112,132,255},{246,200,80,255}},
    {"Cascanueces","Ocho cohetes en fila.",WC::Explosive,R::Epic,19,1.3f,360,1,.07f,16,2.6f,2.8f,1.6f,0,0,0,120,30,8,E::None,0,1.6f,WF_Accel,15,{204,72,62,255},{236,206,150,255}},
    {"Cometa Halley","Pasa una vez cada partida.",WC::Explosive,R::Legendary,78,1.1f,300,1,0,3,2.2f,6,2.4f,0,0,0,320,78,1,E::Fire,1,1.2f,WF_Accel|WF_Trail|WF_Dig,14,{120,206,255,255},{255,170,70,255}},
    // Granadas
    {"Granada de piña","La clásica de toda la vida.",WC::Grenade,R::Common,40,.9f,330,1,.02f,2,1.5f,3.4f,1.7f,520,3,0,190,44,1,E::None,0,0,WF_Fuse,26,{96,130,74,255},{58,66,54,255}},
    {"Cóctel casero","Botella, trapo y mala idea.",WC::Grenade,R::Common,20,.85f,340,1,.02f,2,1.4f,3.2f,1.8f,520,0,0,80,40,1,E::Fire,1,0,WF_Split,37,{222,120,58,255},{94,140,96,255}},
    {"Pegajosa","Una vez pegada, no hay modo.",WC::Grenade,R::Uncommon,46,.8f,350,1,.02f,3,1.6f,3.2f,1.9f,460,0,0,200,42,1,E::None,0,0,WF_Stick,26,{110,206,150,255},{52,84,90,255}},
    {"Bola de nieve","No es un juego de niños.",WC::Grenade,R::Uncommon,24,.5f,400,1,.03f,5,1.4f,3.6f,1.5f,360,0,0,110,30,1,E::Ice,.8f,0,0,26,{238,246,252,255},{150,196,230,255}},
    {"Frasco de plaga","Una nube que se queda.",WC::Grenade,R::Rare,26,.8f,340,1,.02f,3,1.6f,3.2f,1.8f,480,0,0,60,48,1,E::Poison,1,0,WF_Split,37,{148,210,74,255},{92,64,130,255}},
    {"Tres en raya","Tres granadas de una tirada.",WC::Grenade,R::Rare,26,.95f,340,3,.16f,3,1.9f,3,1.6f,500,2,0,150,36,1,E::None,0,0,WF_Fuse,26,{214,160,66,255},{70,60,78,255}},
    {"Granada de pulso","Apaga escudos y luces.",WC::Grenade,R::Epic,44,.75f,360,1,.02f,4,1.6f,3.6f,1.5f,420,2,0,160,52,1,E::Shock,1,0,WF_Fuse|WF_Breaker,26,{96,204,246,255},{40,56,108,255}},
    {"Implosión","Todos invitados al centro.",WC::Grenade,R::Epic,50,.95f,330,1,.02f,3,1.8f,3.8f,1.6f,420,2,0,260,66,1,E::None,0,0,WF_Fuse|WF_Pull|WF_Vortex,26,{150,86,214,255},{34,26,60,255}},
    {"Huevo de fénix","Nace, quema y vuelve a nacer.",WC::Grenade,R::Legendary,74,.8f,350,1,.01f,4,1.7f,4.2f,1.8f,420,3,0,220,60,1,E::Fire,1,0,WF_Fuse|WF_Split|WF_Trail,26,{255,172,60,255},{232,72,58,255}},
    // Arrojadizas
    {"Cuchillos","Nunca lleves solo uno.",WC::Thrown,R::Common,16,.22f,460,1,.02f,8,.9f,2.2f,.9f,60,0,0,35,0,1,E::None,0,0,0,27,{206,214,224,255},{122,80,54,255}},
    {"Cartas marcadas","Baraja completa a la cara.",WC::Thrown,R::Common,7,.3f,420,3,.14f,18,1.1f,2,.7f,0,0,0,20,0,1,E::None,0,0,0,41,{240,240,244,255},{208,54,66,255}},
    {"Estrellas ninja","Silenciosas y brillantes.",WC::Thrown,R::Uncommon,9.5f,.28f,480,3,.12f,21,1.2f,2.4f,.9f,0,0,1,22,0,1,E::None,0,0,0,28,{170,180,196,255},{70,74,96,255}},
    {"Hacha leñadora","Gira, corta y cae.",WC::Thrown,R::Uncommon,36,.6f,400,1,.02f,4,1.2f,4,1.6f,420,0,2,120,0,1,E::None,0,0,0,29,{188,196,206,255},{136,84,50,255}},
    {"Lanza espartana","Atraviesa filas enteras.",WC::Thrown,R::Rare,56,.8f,600,1,0,2,1.1f,3,1.5f,200,0,5,120,0,1,E::None,0,0,0,30,{226,192,104,255},{154,54,48,255}},
    {"Pez espada","Fresco y afilado.",WC::Thrown,R::Rare,24,.34f,430,1,.04f,8,1.2f,3.4f,1.8f,340,3,1,90,0,1,E::None,0,0,0,38,{98,154,206,255},{222,232,240,255}},
    {"Kunai eléctrico","Clava y suelta la descarga.",WC::Thrown,R::Rare,21,.24f,540,1,.02f,10,1.1f,2.2f,1.0f,0,0,1,40,0,1,E::Shock,.6f,0,0,27,{110,190,255,255},{44,50,86,255}},
    {"Hacha del verdugo","Va por la cabeza del herido.",WC::Thrown,R::Epic,48,.62f,430,1,0,3,.9f,5,1.6f,0,0,9,110,0,1,E::None,0,0,WF_Boomerang|WF_Execute,29,{92,96,112,255},{206,52,58,255}},
    {"Enjambre de estrellas","Giran contigo y luego atacan.",WC::Thrown,R::Epic,27,.45f,420,4,.0f,24,1.5f,3,2.4f,0,0,3,40,0,1,E::None,0,0,WF_Orbit,28,{252,216,104,255},{120,84,180,255}},
    {"Tridente del mar","Trae la marea en la punta.",WC::Thrown,R::Legendary,58,.6f,620,1,0,3,1.0f,4,1.5f,0,0,6,220,0,1,E::Shock,1,0,WF_Boomerang|WF_Chain,30,{78,208,206,255},{250,218,120,255}},
    // Energía
    {"Puntero láser","Enseña dónde duele.",WC::Energy,R::Common,14,.24f,900,1,0,18,1.3f,1.4f,.45f,0,0,0,10,0,1,E::None,0,0,WF_Beam,19,{255,92,92,255},{110,104,124,255}},
    {"Pistola de rayos","De las películas de antes.",WC::Energy,R::Uncommon,17,.24f,460,1,.02f,16,1.2f,2.8f,1.2f,0,0,1,35,0,1,E::Shock,.2f,0,WF_Accel,19,{112,232,150,255},{214,70,120,255}},
    {"Prisma","Un rayo, siete colores.",WC::Energy,R::Rare,22,.26f,900,1,0,16,1.5f,1.8f,.55f,0,0,3,20,0,1,E::None,.35f,0,WF_Beam|WF_Random,31,{236,240,255,255},{180,120,255,255}},
    {"Bobina Tesla","No hace falta apuntar mucho.",WC::Energy,R::Rare,12,.16f,480,2,.3f,40,1.7f,2,.5f,0,0,2,15,0,1,E::Shock,.4f,5.0f,0,32,{104,176,255,255},{196,138,74,255}},
    {"Soplete de plasma","Corta metal, corta rivales.",WC::Energy,R::Rare,7.5f,.055f,330,1,.05f,90,2.0f,2.8f,.34f,0,0,4,10,0,1,E::Fire,.15f,0,0,16,{120,220,255,255},{74,82,110,255}},
    {"Orbe de tormenta","Avanza lento y electrocuta.",WC::Energy,R::Epic,14,.95f,120,1,0,4,2.0f,8,3.4f,0,0,20,20,0,1,E::Shock,.5f,0,WF_Vortex,32,{146,196,255,255},{60,62,140,255}},
    {"Rifle láser","Línea recta, sin discusión.",WC::Energy,R::Epic,34,.34f,900,1,0,14,1.7f,2.4f,.75f,0,0,5,40,0,1,E::None,0,0,WF_Beam,31,{255,84,140,255},{58,62,96,255}},
    {"Anillo de Saturno","Órbitas que cortan.",WC::Energy,R::Epic,34,.6f,420,3,0,15,1.7f,3.6f,3.0f,0,0,8,60,0,1,E::None,0,0,WF_Orbit,32,{238,204,150,255},{150,110,210,255}},
    {"Cañón solar","Junta sol y devuélvelo.",WC::Energy,R::Legendary,30,.2f,900,1,0,24,1.8f,3.4f,.8f,0,0,9,60,0,1,E::Fire,.5f,0,WF_Beam|WF_Dig,31,{255,208,84,255},{230,96,52,255}},
    {"Singularidad","Un sol muerto en miniatura.",WC::Energy,R::Legendary,18,1.3f,90,1,0,2,2.4f,10,4.0f,0,0,40,60,70,1,E::None,0,0,WF_Vortex|WF_Pull|WF_Dig,18,{40,30,70,255},{255,150,90,255}},
    // Exóticas
    {"Pato de hule","Cuac.",WC::Exotic,R::Uncommon,30,.6f,340,1,.03f,6,1.6f,4,2.6f,420,6,0,140,30,1,E::None,0,0,0,39,{252,214,72,255},{240,130,52,255}},
    {"Trompeta de guerra","Una nota que empuja paredes.",WC::Exotic,R::Uncommon,20,.55f,380,5,.24f,8,1.6f,3.4f,.6f,0,0,4,220,0,1,E::None,0,0,WF_Wave,43,{240,196,84,255},{178,112,52,255}},
    {"Guitarra eléctrica","El solo que te mata.",WC::Exotic,R::Rare,15,.2f,420,2,.1f,24,1.5f,2.8f,1.2f,0,1,1,40,0,1,E::Shock,.25f,0,WF_Wave,36,{222,56,72,255},{246,226,180,255}},
    {"Guante de boxeo","Con resorte y sin aviso.",WC::Exotic,R::Rare,42,.6f,520,1,0,6,1.4f,5,.5f,0,0,2,420,0,1,E::None,0,0,WF_Boomerang,34,{224,62,66,255},{236,232,224,255}},
    {"Lanzaportales","Donde caiga, ahí estarás.",WC::Exotic,R::Epic,48,1.0f,480,1,0,3,1.8f,4,1.4f,120,0,0,140,40,1,E::None,0,0,WF_Teleport,40,{124,96,236,255},{250,150,62,255}},
    {"Grimorio prohibido","Las letras persiguen al lector.",WC::Exotic,R::Epic,15,.42f,260,4,.6f,20,1.7f,2.8f,2.2f,0,0,1,30,0,1,E::Poison,.3f,4.5f,0,33,{112,60,132,255},{226,196,116,255}},
    {"Lira de los vientos","Notas que caen sobre el rival.",WC::Exotic,R::Epic,20,.5f,460,4,0,16,1.6f,3,1.2f,120,0,1,60,0,1,E::Ice,.2f,1.0f,WF_Rain,36,{170,236,214,255},{214,176,96,255}},
    {"Corona del caos","Todo a la vez, en todas partes.",WC::Exotic,R::Legendary,18,.24f,420,3,.3f,24,1.6f,3.2f,1.8f,0,2,2,60,0,1,E::None,.6f,2.5f,WF_Random|WF_Split,33,{252,206,92,255},{190,66,214,255}},
    // ---- What powers, extras and creatures throw. Nobody can carry these. ----
    {"Esquirla","",WC::Exotic,R::Common,12,1,360,1,0,1,1,2.4f,.9f,0,0,0,30,0,1,E::None,0,0,0,0,{236,240,250,255},{150,160,190,255}},
    {"Misil guiado","",WC::Explosive,R::Common,24,1,230,1,0,1,1,2.8f,2.6f,0,0,0,110,28,1,E::None,0,5.0f,WF_Accel,15,{236,238,244,255},{230,80,70,255}},
    {"Meteoro","",WC::Explosive,R::Common,44,1,460,1,0,1,1,5,2.2f,200,0,0,200,50,1,E::Fire,1,0,WF_Dig,11,{255,150,70,255},{120,60,50,255}},
    {"Mina","",WC::Explosive,R::Common,40,1,40,1,0,1,1,3.4f,16,500,0,0,190,42,1,E::None,0,0,WF_Mine,14,{214,88,80,255},{70,74,90,255}},
    {"Brasa","",WC::Exotic,R::Common,7,1,30,1,0,1,1,4,2.2f,320,0,20,0,0,1,E::Fire,.6f,0,WF_Puddle,16,{255,146,60,255},{230,70,40,255}},
    {"Charco tóxico","",WC::Exotic,R::Common,6,1,30,1,0,1,1,5,3.2f,320,0,20,0,0,1,E::Poison,.8f,0,WF_Puddle,37,{150,220,80,255},{86,130,60,255}},
    {"Granada","",WC::Grenade,R::Common,58,1,360,1,0,1,1,3.6f,1.5f,520,3,0,220,54,1,E::None,0,0,WF_Fuse,26,{96,130,74,255},{58,66,54,255}},
    {"Granada helada","",WC::Grenade,R::Common,30,1,360,1,0,1,1,3.6f,1.3f,520,2,0,120,62,1,E::Ice,1,0,WF_Fuse,26,{176,226,250,255},{84,130,196,255}},
    {"Molotov","",WC::Grenade,R::Common,24,1,360,1,0,1,1,3.6f,2,520,0,0,80,48,1,E::Fire,1,0,WF_Split|WF_Trail,37,{236,128,58,255},{120,160,110,255}},
    {"Bomba pegajosa","",WC::Grenade,R::Common,74,1,360,1,0,1,1,3.6f,2,460,0,0,240,50,1,E::None,0,0,WF_Stick,26,{232,96,140,255},{84,46,80,255}},
    {"Bomba de gas","",WC::Grenade,R::Common,16,1,360,1,0,1,1,3.6f,2,520,1,0,60,60,1,E::Poison,1,0,WF_Split,37,{160,220,84,255},{78,110,64,255}},
    {"Perla","",WC::Exotic,R::Common,10,1,470,1,0,1,1,3.4f,2.4f,300,0,0,60,20,1,E::None,0,0,WF_Teleport,40,{150,232,236,255},{70,90,190,255}},
    {"Hueso","",WC::Thrown,R::Common,15,1,250,1,0,1,1,3.4f,2.2f,120,0,0,70,0,1,E::None,0,0,0,27,{238,232,214,255},{170,158,136,255}},
    {"Pluma","",WC::Thrown,R::Common,13,1,330,1,0,1,1,2.6f,1.8f,0,0,0,40,0,1,E::None,0,0,0,27,{96,92,128,255},{40,38,60,255}},
    {"Bola de nieve gigante","",WC::Heavy,R::Common,24,1,260,1,0,1,1,7,2.4f,260,2,0,200,0,1,E::Ice,.7f,0,0,11,{240,248,255,255},{166,206,236,255}},
    {"Burbuja","",WC::Exotic,R::Common,13,1,110,1,0,1,1,6,4.0f,-20,2,0,90,0,1,E::None,0,1.2f,0,33,{170,226,246,255},{110,170,220,255}},
    {"Pelota de circo","",WC::Heavy,R::Common,20,1,280,1,0,1,1,6,4.5f,420,8,0,170,0,1,E::None,0,0,0,11,{240,80,100,255},{250,226,110,255}},
    {"Murciélago","",WC::Exotic,R::Common,12,1,150,1,0,1,1,4,3.6f,0,0,0,30,0,1,E::None,0,3.4f,WF_Leech|WF_Wave,33,{110,60,120,255},{230,60,80,255}},
    {"Media luna de energía","",WC::Energy,R::Common,22,1,340,1,0,1,1,7,1.3f,0,0,9,120,0,1,E::None,0,0,0,31,{255,120,130,255},{255,220,200,255}},
    {"Cráneo","",WC::Exotic,R::Common,18,1,140,1,0,1,1,5,4.2f,0,0,0,80,24,1,E::None,0,2.6f,WF_Ghost,33,{226,236,220,255},{110,220,150,255}},
    {"Bala de cañón","",WC::Heavy,R::Common,30,1,330,1,0,1,1,6,2.4f,300,1,0,240,34,1,E::None,0,0,WF_Dig,11,{70,72,86,255},{150,156,172,255}},
    {"Aguijón","",WC::Thrown,R::Common,13,1,380,1,0,1,1,2.6f,1.6f,0,0,0,30,0,1,E::Poison,.6f,0,0,27,{240,200,80,255},{60,50,50,255}},
    {"Llamarada","",WC::Energy,R::Common,16,1,240,1,0,1,1,6,2.0f,0,0,2,70,0,1,E::Fire,.7f,0,WF_Grow,16,{255,170,70,255},{240,80,50,255}},
    {"Gota de luz","",WC::Energy,R::Common,14,1,210,1,0,1,1,4,3.0f,0,0,0,50,0,1,E::None,0,0,0,32,{255,240,170,255},{255,200,110,255}},
    {"Tinta","",WC::Exotic,R::Common,16,1,300,1,0,1,1,6,2.2f,220,0,0,80,0,1,E::Poison,.4f,0,0,37,{70,60,110,255},{130,110,190,255}},
    {"Telaraña","",WC::Exotic,R::Common,12,1,300,1,0,1,1,6,2.0f,160,0,0,0,0,1,E::Ice,1,0,0,33,{240,240,248,255},{190,190,210,255}},
    {"Baba","",WC::Heavy,R::Common,18,1,270,1,0,1,1,7,2.6f,380,3,0,130,0,1,E::Poison,.25f,0,0,37,{120,226,130,255},{60,150,96,255}},
    {"Esquirla de luna","",WC::Energy,R::Common,17,1,260,1,0,1,1,5,2.6f,0,0,1,90,0,1,E::Ice,.3f,0,WF_Accel,31,{206,216,250,255},{120,120,200,255}},
    {"Gancho","",WC::Exotic,R::Common,6,1,900,1,0,1,1,3,.36f,0,0,0,0,0,1,E::None,0,0,WF_Hook,40,{200,206,220,255},{120,90,70,255}},
};
static_assert(kWeapons[kShotKinds - 1].name != nullptr, "every weapon slot must be filled");
}  // namespace

const WeaponDef& Weapon(int id) { return kWeapons[std::clamp(id, 0, kShotKinds - 1)]; }

const std::array<uint8_t, kWeaponCount>& WeaponOrder() {
    static const auto order = [] {
        std::array<uint8_t, kWeaponCount> o{};
        for (int i = 0; i < kWeaponCount; ++i) o[i] = static_cast<uint8_t>(i);
        std::stable_sort(o.begin(), o.end(), [](int a, int b) {
            const WeaponDef &x = kWeapons[a], &y = kWeapons[b];
            return x.cls != y.cls ? x.cls < y.cls : x.rarity < y.rarity;
        });
        return o;
    }();
    return order;
}

float WeaponDps(const WeaponDef& w) {
    const float volley = w.damage * static_cast<float>(w.pellets * w.burst);
    const float pulls = static_cast<float>(w.mag) / static_cast<float>(w.burst);
    return volley * pulls / (pulls * w.cooldown + w.reload);
}

const char* WeaponClassName(WeaponClass c) {
    constexpr const char* names[] = {"Pistola", "Metralleta", "Rifle", "Ametralladora", "Escopeta", "Francotirador", "Pesada", "Explosivo", "Granada", "Arrojadiza", "Energía", "Exótica"};
    return names[static_cast<int>(c)];
}
const char* WeaponClassPlural(WeaponClass c) {
    constexpr const char* names[] = {"Pistolas", "Metralletas", "Rifles", "Ametralladoras", "Escopetas", "Francotiradores", "Pesadas", "Explosivos", "Granadas", "Arrojadizas", "Energía", "Exóticas"};
    return names[static_cast<int>(c)];
}

}  // namespace ac::royale
