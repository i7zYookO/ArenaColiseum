#pragma once
// What the player chose last time, plus a few lifetime numbers.
#include "core/Settings.h"
#include "app/Rank.h"
#include "app/Touch.h"
#include "royale/Lang.h"
#include "royale/Session.h"
#include <array>
#include <bitset>
#include <fstream>
#include <sstream>
#include <string>
namespace ac::app {
// Two trails that are not for sale: they come with the two highest ranks.
inline constexpr int kHellTrail = royale::kTrailCount - 2, kHeavenTrail = royale::kTrailCount - 1, kStudioPrice = 5000;
enum Slot { SlotHead, SlotChest, SlotLegs, SlotBack, SlotTrail, kSlotCount };
constexpr bool IsGarment(int slot) { return slot <= SlotLegs; }
struct Profile {
    royale::Identity me{};
    int arena{0}, skill{1}, fighters{12}, crowd{royale::kCrowd}, shake{100}, mode{0};
    // Chaos is played by a crowd; the other modes keep their own number.
    static bool IsCrowd(int mode) { return royale::IsChaos(static_cast<royale::GameMode>(mode)); }
    static bool IsRanked(int mode) { return mode == static_cast<int>(royale::GameMode::Ranked); }
    static bool IsSmall(int mode) { return royale::IsSmall(static_cast<royale::GameMode>(mode)); }
    // Only the admin edition changes how many play, and never in a ranked match.
    int& Fighters(int mode) { if (!all || IsRanked(mode)) return few = royale::Crowd(static_cast<royale::GameMode>(mode)); if (IsSmall(mode)) return few = royale::MostFighters(static_cast<royale::GameMode>(mode)); return IsCrowd(mode) ? crowd : fighters; }
    // The tiny modes have their own arenas, so each kind remembers its choice (-1: a random one).
    int& Arena(int mode) { return IsSmall(mode) ? tiny : arena; }
    static bool IsTeams(int mode) { return mode == static_cast<int>(royale::GameMode::Teams); }
    static int Step(int mode) { return IsCrowd(mode) ? 5 : IsTeams(mode) ? 2 : 1; }
    static int Least(int mode) { return IsSmall(mode) ? royale::MostFighters(static_cast<royale::GameMode>(mode)) : IsCrowd(mode) ? 10 : IsTeams(mode) ? 4 : 2; }
    // Both teams have the same size.
    void Even(int mode) { if (IsTeams(mode)) fighters = std::clamp(fighters + fighters % 2, 4, royale::MostFighters(royale::GameMode::Teams)); }
    int tiny{royale::kAnyArena}, few{2};
    bool together{true};                // friends on the same team
    int matches{0}, wins{0}, kills{0}, best{0}, bosses{0};
    int coins{250};                     // earned by playing; there is no other way to get them
    std::array<int, 3> volume{100, 100, 100};  // of the effects: weapons, jumps and steps, announcers
    enum Graphics { Automatic, Low, Medium, High };
    int graphics{Automatic}, reached{0};       // what was chosen, and what the automatic one had to go down to
    int language{-1};                          // -1: the one of this computer or phone
    bool meter{true};                          // pictures per second and milliseconds of the connection
    std::array<std::bitset<royale::kPartCount>, kSlotCount> owned{};
    std::string drawing;                // what the player drew, even while wearing something else
    std::array<int, 2> loadout{4, 25};  // weapons for Deathmatch
    bool all{false};                    // admin edition: everything is unlocked
    bool studio{false};                 // can draw its own clothes: the most expensive thing there is
    int points{0}, peak{0}, ranked{0}, podium{0};  // of Ranked Chaos: now, the best, matches and victories
    int Place() const { return PlaceOf(points, ranked); }
    ac::app::Rank Rank() const { return RankOf(points, Place()); }

    static int Count(int slot) { return slot == SlotBack ? royale::kBackCount : slot == SlotTrail ? royale::kTrailCount : royale::kPartCount; }
    static int Plain(int slot) { return IsGarment(slot) ? royale::kBasePart : 0; }  // what everybody has
    static int Price(int slot, int id) {
        if (id < 0 || id >= Count(slot) || id == Plain(slot)) return 0;
        if (slot == SlotTrail && id > 16) return id >= kHellTrail ? 0 : 700 + 100 * (id % 6);
        return slot == SlotHead ? 120 + 40 * (id % 5) : slot == SlotChest ? 160 + 40 * ((id + 2) % 5) : slot == SlotLegs ? 80 + 20 * (id % 4) : slot == SlotBack ? 300 + 50 * (id * 5 % 7) : 350 + 50 * (id * 3 % 7);
    }
    static bool Earned(int slot, int id) { return slot == SlotTrail && id >= kHellTrail; }  // with the rank, never with coins
    bool CanDraw() const { return all || studio; }
    bool BuyStudio() { if (CanDraw() || coins < kStudioPrice) return false; coins -= kStudioPrice; return studio = true; }
    bool Owns(int slot, int id) const { return all || id == Plain(slot) || (IsGarment(slot) && id == royale::kOwnPart && (studio || !drawing.empty())) || (id >= 0 && id < Count(slot) && owned[slot][static_cast<size_t>(id)]); }
    bool Buy(int slot, int id) {
        if (id < 0 || id >= Count(slot) || Owns(slot, id) || Earned(slot, id) || coins < Price(slot, id)) return false;
        coins -= Price(slot, id); owned[slot].set(static_cast<size_t>(id)); return true;
    }
    static uint8_t& Part(royale::Outfit& o, int slot) { return slot == SlotHead ? o.head : slot == SlotChest ? o.chest : slot == SlotLegs ? o.legs : slot == SlotBack ? o.back : o.trail; }
    std::string address;
    bool isNew{true};

    void Load() {
        std::ifstream in(UserDataDir() / "perfil.txt");
        std::string key, value;
        int old = -1;
        while (in >> key && std::getline(in >> std::ws, value)) {
            isNew = false;
            int n = 0;
            try { n = std::stoi(value); } catch (...) { n = 0; }
            auto within = [n](int lo, int hi) { return std::clamp(n, lo, hi); };
            if (key == "nombre") me.name = value.substr(0, 16);
            else if (key == "personaje") old = within(0, royale::kCharacterCount - 1);
            else if (key == "ropa") { std::istringstream s(value); for (int k = 0, v; k < SlotBack && s >> v; ++k) Part(me.outfit, k) = static_cast<uint8_t>(std::clamp(v, 0, 255)); old = -2; }
            else if (key == "guardarropa") { std::istringstream s(value); for (int k = 0, v; k < SlotBack && s >> v; ++k) for (int i = 0; i < royale::kCharacterCount; ++i) if (v >> i & 1) owned[k].set(static_cast<size_t>(i)); }  // until 3.3
            else if (key == "extras") { std::istringstream s(value); int back = 0, trail = 0; s >> back >> trail; me.outfit.back = static_cast<uint8_t>(std::clamp(back, 0, 255)); me.outfit.trail = static_cast<uint8_t>(std::clamp(trail, 0, 255)); }
            else if (key == "tengo") { std::istringstream s(value); int slot = -1; if (s >> slot && slot >= 0 && slot < kSlotCount) for (int v; s >> v;) if (v >= 0 && v < Count(slot)) owned[slot].set(static_cast<size_t>(v)); }
            else if (key == "locutores") { if (!n) volume[2] = 0; }  // until 4.1
            else if (key == "volumenes") { std::istringstream s(value); for (int k = 0, v; k < 3 && s >> v; ++k) volume[static_cast<size_t>(k)] = std::clamp(v, 0, 100); }
            else if (key == "graficos") graphics = within(0, 3);
            else if (key == "alcance") reached = within(0, 3);
            else if (key == "medidor") meter = n != 0;
            else if (key == "idioma") language = std::clamp(n, -1, royale::kLanguages - 1);
            else if (key == "dibujo") drawing = value;
            else if (key == "monedas") coins = within(0, 9999999);
            else if (key == "jefes") bosses = within(0, 9999999);
            else if (key == "modo") mode = within(0, royale::kModeCount);
            else if (key == "armas") { std::istringstream s(value); for (int k = 0, v; k < 2 && s >> v; ++k) loadout[k] = std::clamp(v, 0, royale::kWeaponCount - 1); }
            else if (key == "color") me.color = static_cast<uint8_t>(within(0, 7));
            else if (key == "arena") arena = within(-1, 999);
            else if (key == "arenita") tiny = within(-1, royale::kArenaCount - 1);
            else if (key == "dificultad") skill = within(0, 2);
            else if (key == "luchadores") fighters = within(2, royale::MostFighters(royale::GameMode::Deathmatch));
            else if (key == "rango") { std::istringstream s(value); s >> points >> peak >> ranked >> podium; points = std::clamp(points, 0, 99999); peak = std::clamp(peak, points, 99999); ranked = std::clamp(ranked, 0, 9999999); podium = std::clamp(podium, 0, ranked); }
            else if (key == "taller") studio = n != 0;
            else if (key == "publico") crowd = within(10, royale::kContestants) / 5 * 5;  // until 4.0 it was "multitud", with 100, and until 4.2 "gentio", with 75
            else if (key == "juntos") together = n != 0;
            else if (key == "sacudida") shake = within(0, 100);
            else if (key == "partidas") matches = within(0, 9999999);
            else if (key == "victorias") wins = within(0, 9999999);
            else if (key == "kills") kills = within(0, 9999999);
            else if (key == "record") best = within(0, 9999);
            else if (key == "direccion") address = value.substr(0, 60);
        }
        // Until 2.1 everybody picked one of the 16 characters: that set is a gift.
        if (old >= 0) { me.outfit = royale::Outfit::Set(old); for (int k = 0; k < SlotBack; ++k) owned[k].set(static_cast<size_t>(old)); }
        Tidy();
    }
    // Only what is owned can be worn.
    void Tidy() {
        royale::Outfit probe; probe.head = royale::kOwnPart; probe.sprite = drawing;
        drawing = royale::CleanOutfit(probe).sprite;
        me.outfit.sprite = drawing; me.outfit.skin = 0; me.outfit = royale::CleanOutfit(me.outfit);
        for (int k = 0; k < kSlotCount; ++k) if (uint8_t& p = Part(me.outfit, k); !Owns(k, p)) p = static_cast<uint8_t>(Plain(k));
    }
    bool Save() const {
        const auto temp = UserDataDir() / "perfil.tmp";
        {
            std::ofstream out(temp);
            out << "nombre " << me.name << "\nidioma " << language << "\nropa " << int(me.outfit.head) << ' ' << int(me.outfit.chest) << ' ' << int(me.outfit.legs) << " 0\nextras " << int(me.outfit.back) << ' ' << int(me.outfit.trail) << "\nvolumenes " << volume[0] << ' ' << volume[1] << ' ' << volume[2] << "\ngraficos " << graphics << "\nalcance " << reached << "\nmedidor " << meter << "\nmonedas " << coins << "\njefes " << bosses << "\nmodo " << mode << "\narmas " << loadout[0] << ' ' << loadout[1] << "\ncolor " << int(me.color) << "\narena " << arena << "\ndificultad " << skill
                << "\narenita " << tiny << "\nluchadores " << fighters << "\npublico " << crowd << "\nrango " << points << ' ' << peak << ' ' << ranked << ' ' << podium << "\ntaller " << studio << "\njuntos " << together << "\nsacudida " << shake << "\npartidas " << matches << "\nvictorias " << wins << "\nkills " << kills << "\nrecord " << best << '\n';
            for (int k = 0; k < kSlotCount; ++k) if (owned[k].any()) { out << "tengo " << k; for (int i = 0; i < Count(k); ++i) if (owned[k][static_cast<size_t>(i)]) out << ' ' << i; out << '\n'; }
            if (!drawing.empty()) out << "dibujo " << drawing << '\n';
            if (!address.empty()) out << "direccion " << address << '\n';
            if (!out) return false;
        }
        std::error_code ec;
        std::filesystem::copy_file(temp, UserDataDir() / "perfil.txt", std::filesystem::copy_options::overwrite_existing, ec);
        return !ec;
    }
};
}  // namespace ac::app
