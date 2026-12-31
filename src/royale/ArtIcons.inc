// Drawings that the newer powers share; "#" main colour, "o" second colour.
enum Glyph : int { G_Bullet = P_COUNT, G_Eye, G_Fist, G_Wing, G_Stone, G_Skull, G_Crown, G_Hammer, G_Ring, G_BackArrow, G_Ghost, G_Loop, G_Hop,
    G_Cone, G_Shards, G_Heavy, G_Light, G_Needle, G_Glass, G_Bang, G_Flame2, G_Cloud, G_Puddle, G_Flask, G_Target, G_Bottle, G_Clock, G_Rock,
    G_Bubble, G_Tower, G_Feather, G_Hand, G_Jet, G_Skate, G_Shoe, G_Cross, G_Moon, G_Arm, G_Tank, G_Dodge, G_Vest, G_Spikes, G_Leech, G_Meat,
    G_Cat, G_Suit, G_Bull, G_Binoc, G_Magnet, G_Grenade, G_Pocket, G_Mine, G_Card, G_Dice, G_Flag, G_Radar, G_Orbit, G_End };
const char* const kGlyphs[G_End - P_COUNT] = {
    /*Bullet*/ "/oo..#####/ooo.######/oooo#######/ooo.######/oo..#####",
    /*Eye*/ "//...#####/.##.....##/#...ooo...#/#..ooooo..#/#...ooo...#/.##.....##/...#####",
    /*Fist*/ "/..##.##/.#########/.##########/.##o##o###o/.##########/.##########/..########/...######/...oooooo/...oooooo",
    /*Wing*/ "/#/####/.#######/.##########/..#########/...#######/....#####oo/......###oo/........ooo",
    /*Stone*/ "/....###/....###/...#####/...#####/...#####/...##.##/...##.##//ooooooooooo/.ooooooooo",
    /*Skull*/ "..#######/.#########/.#########/.#ooo#ooo#/.#ooo#ooo#/.#########/..###o###/...#####/...#.#.#",
    /*Crown*/ "/#....#....#/##..###..##/##.#####.##/###########/###########/#o##ooo##o#/###########//ooooooooooo",
    /*Hammer*/ ".######/.######/.######o/.######.o/....##..o/.....##/......##/.......##/........##/.........##",
    /*Ring*/ "...#.#.#/.#.......#/....ooo/#..o...o..#/..o.....o/#.o.....o.#/..o.....o/#..o...o..#/....ooo/.#.......#/...#.#.#",
    /*BackArrow*/ "/....#/...##/..#########/.##########/..#########/...##/....#/......ooo/.....ooooo/......ooo",
    /*Ghost*/ "...#####/..#######/.#########/.##oo#oo##/.##oo#oo##/.#########/.#########/.#########/.##.###.##/.#...#...#",
    /*Loop*/ "...#####/..#######/.##.....##/.#.......##/.........##/ooo......##/.oo......#/oooo...###/..ooooooo/....ooo",
    /*Hop*/ "/......oo/....oo..o/...o.....o/..o......oo/###.....####/###.....####//..#.......#/.###.....###/..#.......#",
    /*Cone*/ "/.........#/.......###/.....#####/..o.######/.oo#######/..o.######/.....#####/.......###/.........#",
    /*Shards*/ ".#.......#/..##...##/...#...#/.....o/##..ooo..##/...ooooo/##..ooo..##/.....o/...#...#/..##...##/.#.......#",
    /*Heavy*/ "/...#####/..#######/..#######/.#########/.#########/###########/###ooooo###/###ooooo###/###########",
    /*Light*/ "/......ooo/....ooooo/.#.ooooo/.######/.#####/.######/.#.ooooo/....ooooo/......ooo",
    /*Needle*/ "/.........##/........##/.......##/......##/.....##/....##/...##/.o##/ooo/oo",
    /*Glass*/ "/.#########/.#..o....#/.#.o.....#/..#......#/..#o....#/...#...#/....###/.....#/.....#/...#####",
    /*Bang*/ ".....#/.#...#...#/..#.ooo.#/...ooooo/..oo###oo/###o###o###/..oo###oo/...ooooo/..#.ooo.#/.#...#...#/.....#",
    /*Flame2*/ "..#.....#/..##...##/.###.#.###/.#########/###oo#oo###/##ooo#ooo##/##ooooooo##/.##ooooo##/..##ooo##/...#####",
    /*Cloud*/ "/....####/..#######/.#########/###########/###########/.#########//..o..o..o/.o..o..o/o..o..o",
    /*Puddle*/ ".....#/....###/....###/...#####/...#o###/....###///..ooooooo/ooooooooooo/..ooooooo",
    /*Flask*/ "...#####/....#.#/....#.#/....#.#/...#...#/..#ooooo#/.#ooooooo#/.#oo#oooo#/#oooooo#oo#/###########",
    /*Target*/ "...#####/..#..o..#/.#...o...#/#....o....#/#.........#/#ooo...ooo#/#.........#/#....o....#/.#...o...#/..#..o..#/...#####",
    /*Bottle*/ "....ooo/....ooo/....###/...#####/..#######/..##.o.##/..#.ooo.#/..##.o.##/..#######/..#######/..#######",
    /*Clock*/ "...#####/..#.....#/.#...o...#/#....o....#/#....o....#/#....ooo..#/#.........#/#.........#/.#.......#/..#.....#/...#####",
    /*Rock*/ "o......o/.o......o/..o..####/...o#######/..#########/o.##oo#####/.o#oooo####/..##oo#####/..#########/...#######/....####",
    /*Bubble*/ "...#####/..#.....#/.#..oo...#/#..o......#/#..o......#/#.........#/#.........#/#.........#/.#.......#/..#.....#/...#####",
    /*Tower*/ "#.##.##.#/#########/#########/.#######/.##ooo##/.##ooo##/.#######/.#######/##########/##########",
    /*Feather*/ "/.......###/.....#####/....###o##/...###o###/..###o###/..##o###/..#o###/..o/.o/o",
    /*Hand*/ "...#.#.#/...#.#.#.#/...#.#.#.#/.#.#######/.#########/..########/..###o###/..##ooo##/...##o##/...#####",
    /*Jet*/ "..##...##/.####.####/.####.####/.####.####/.#########/.####.####/.####.####/..##...##/..oo...oo/.oooo.oooo/..oo...oo",
    /*Skate*/ ".####/.####/.####/.#####/.#######/.##########/.##########/...#....#/ooooooooooo/o.........o",
    /*Shoe*/ "/..###/..####/..#####/..########/..#########/..#########/ooooooooooo//o.o.o.o.o.o",
    /*Cross*/ "/....###/....###/....###/.#########/.####o####/.#########/....###/....###/....###",
    /*Moon*/ "....####/..####/.####....o/.###....ooo/####.....o/####/####/.###......#/.####...##/..#######/....###",
    /*Arm*/ "/..###/.####/.###/.###...###/.###..#####/.###.######/.##########/.####oooo##/..#########/...#####",
    /*Tank*/ "/...#####/...#########/...#####/..#######/.#########/###########/#o#o#o#o#o#/.#########",
    /*Dodge*/ "/......###/o.....###/.oo..####/o...#####/.oo..####/o.....##/.oo..#..#/o...#....#/...#......#",
    /*Vest*/ ".##.....##/.###...###/.####.####/.####o####/.####o####/.#oo#o#oo#/.#oo#o#oo#/.####o####/.#oo#o#oo#/.####o####/.####.####",
    /*Spikes*/ "#....#....#/.#...#...#/..#.ooo.#/...ooooo/##.ooooo.##/...ooooo/..#.ooo.#/.#...#...#/#....#....#",
    /*Leech*/ "/.......###/......#####/......##o##/..##..#####/.####..###/##..##.##/#....####/......##//.oo",
    /*Meat*/ "/....#####/...########/..###oo####/..##oooo###/..##oooo###/..###oo###/...######/..o.###/ooo/oo",
    /*Cat*/ ".#.......#/.##.....##/.###...###/.#########/.##o###o##/.##o###o##/.####o####/..#######/...#####",
    /*Suit*/ "...#####/..#######/..#ooooo#/..#ooooo#/...#####/.#########/###########/##.#####.##/...#####/...##.##/...##.##",
    /*Bull*/ "o.........o/oo.......oo/.ooo###ooo/..#######/..#o###o#/..#######/...#####/...#ooo#/...#####/....###",
    /*Binoc*/ "/..##...##/..##...##/.####.####/.#########/###########/####.#.####/#ooo#.#ooo#/#ooo#.#ooo#/.###...###",
    /*Magnet*/ ".###...###/.###...###/.ooo...ooo//.###...###/.###...###/.###...###/.####.####/..#######/...#####",
    /*Grenade*/ "...###.o/....#.o.o/...####o/..#######/.#########/.###o#o###/.#########/.###o#o###/.#########/..#######/...#####",
    /*Pocket*/ "/###########/#ooooooooo#/###########/#.........#/#...ooo...#/#...ooo...#/#.........#/.#.......#/..#######",
    /*Mine*/ "/.....#/.....#/..#..#..#/...#####/..#######/.###ooo###/####ooo####/.#########/ooooooooooo",
    /*Card*/ "/..########/..#......#/..#.oo.oo#/..#.ooooo#/..#..ooo.#/..#...o..#/..#......#/..#......#/..########",
    /*Dice*/ "/.#########/.#.......#/.#.oo.oo.#/.#.oo.oo.#/.#...o...#/.#.oo.oo.#/.#.oo.oo.#/.#.......#/.#########",
    /*Flag*/ ".o/.o######/.o#######/.o########/.o#######/.o######/.o/.o/.o/ooo",
    /*Radar*/ "...#####/..#..#..#/.#...#.o.#/#....#....#/#....#....#/######.....#/#.........#/#..o......#/.#.......#/..#.....#/...#####",
    /*Orbit*/ "......o/.....ooo/......o/...###/..#####/o.#####..o/oo#####.ooo/o.#####..o/...###/....o/...ooo",
};
// One for each power after P_Dig: a drawing (new or of an older power) and a small mark.
struct PerkIcon { int base; char mark; };
constexpr PerkIcon kNewIcons[] = {
    {G_Bullet,'>'},{G_Eye,'b'},{G_Fist,0},{G_Wing,'b'},{G_Stone,0},{P_Speed,'b'},{P_Mag,'2'},{G_Skull,'!'},{G_Crown,'x'},{G_Bullet,'+'},
    {G_Hammer,'s'},{G_Ring,'b'},{G_Bullet,'m'},{G_BackArrow,0},{G_Ghost,'b'},{G_Loop,0},{G_Hop,0},{G_Cone,0},{G_Shards,0},{G_Heavy,0},
    {G_Light,0},{G_Needle,0},{G_Glass,'!'},{P_Crit,'e'},{G_Skull,'u'},{P_Reload,'e'},{G_Bullet,'2'},
    {G_Flame2,0},{P_Ice,'c'},{G_Cloud,'z'},{G_Puddle,0},{G_Skull,'f'},{G_Skull,'i'},{G_Skull,'z'},{G_Flask,0},{G_Target,'+'},{P_Jump,'f'},
    {P_ShieldSize,'i'},{P_ShieldSize,'f'},{G_Bottle,0},{G_Clock,'+'},{G_Rock,0},
    {P_ShieldCap,'e'},{P_ShieldCap,'h'},{G_Skull,'s'},{P_ShieldSize,'>'},{P_ShieldCap,'m'},{P_ShieldCap,'d'},{G_Clock,'s'},{G_Tower,0},{P_ShieldCap,'!'},{P_Mirror,'+'},
    {G_Bubble,'s'},{G_Ring,'s'},
    {P_DashCharge,'>'},{P_DashCharge,'e'},{P_DashCharge,'b'},{P_DashCharge,'h'},{G_Mine,'>'},{P_DashCharge,'x'},{G_Feather,0},{G_Hand,0},{G_Cloud,'u'},{P_Stomp,'e'},
    {P_Speed,'!'},{P_Speed,'h'},{G_Skate,0},{G_Jet,0},{G_Shoe,0},
    {P_Health,'x'},{G_Cross,0},{P_Health,'!'},{G_Moon,'h'},{G_Arm,0},{G_Tank,0},{G_Dodge,0},{G_Vest,0},{G_Spikes,0},{G_Leech,0},
    {G_Meat,0},{G_Cat,'+'},{G_Suit,0},{G_Bull,0},
    {G_Binoc,0},{G_Eye,'+'},{G_Magnet,0},{G_Grenade,'u'},{G_Pocket,'+'},{G_Skull,'*'},{G_Skull,'b'},{P_Mag,'c'},{P_Looter,'2'},{P_Looter,'*'},
    {P_Drone,'m'},{G_Orbit,0},{G_Mine,0},{G_Card,'*'},{G_Dice,0},{G_Flag,0},{G_Radar,0},
};
static_assert(sizeof(kNewIcons) / sizeof(PerkIcon) == P_COUNT - P_ShotSpeed, "every power needs an icon");
const char* MarkArt(char m) {  // 5x5
    switch (m) {
        case '+': return "..o/..o/ooooo/..o/..o"; case '>': return ".o/..o/oooo/..o/.o"; case 'u': return "..o/.ooo/ooooo/..o/..o";
        case 'b': return "/oooo/ooooo/oooo"; case 'x': return "ooooo/o.o.o/ooooo/.ooo/.o.o"; case '2': return "ooo/...o/.oo/o/oooo";
        case '!': return "..o/..o/..o//..o"; case 's': return "ooooo/ooooo/ooooo/.ooo/..o"; case 'e': return "o.o.o/.ooo/ooooo/.ooo/o.o.o";
        case 'm': return "o/oooo/ooooo/oooo/o"; case 'z': return "..oo/.oo/oooo/..o/.o"; case 'f': return "..o/.oo/oooo/ooooo/.ooo";
        case 'i': return "o.o.o/.ooo/ooooo/.ooo/o.o.o"; case 'c': return ".ooo/o.o.o/o.ooo/o...o/.ooo"; case 'h': return ".o.o/ooooo/ooooo/.ooo/..o";
        case 'd': return "..o/.ooo/ooooo/ooooo/.ooo"; case '*': return "..o/ooooo/.ooo/.ooo/o...o"; default: return "";
    }
}
