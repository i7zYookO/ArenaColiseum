#pragma once
// What the player chose last time, plus a few lifetime numbers.
#include "core/Settings.h"
#include "app/Touch.h"
#include "royale/Session.h"
#include <array>
#include <fstream>
#include <sstream>
#include <string>
namespace ac::app {
enum Slot { SlotHead, SlotChest, SlotLegs, SlotSkin, kSlotCount };
struct Profile {
    royale::Identity me{};
    int arena{0}, skill{1}, fighters{12}, crowd{kMobile ? 60 : 100}, shake{100}, mode{0};
    // Chaos is played by a crowd; the other modes keep their own number.
    static bool IsCrowd(int mode) { return mode == static_cast<int>(royale::GameMode::Chaos); }
    int& Fighters(int mode) { return IsCrowd(mode) ? crowd : fighters; }
    static int Step(int mode) { return IsCrowd(mode) ? 10 : 1; }
    static int Least(int mode) { return IsCrowd(mode) ? 10 : 2; }
    int matches{0}, wins{0}, kills{0}, best{0}, bosses{0};
    int coins{250};                     // earned by playing; there is no other way to get them
    std::array<int, kSlotCount> owned{};  // one bit per garment or weapon skin
    std::string drawing;                // what the player drew, even while wearing something else
    std::array<int, 2> loadout{4, 25};  // weapons for Deathmatch
    bool all{false};                    // admin edition: everything is unlocked

    static int Count(int slot) { return slot == SlotSkin ? royale::kSkinCount : royale::kCharacterCount; }
    static int Price(int slot, int id) {
        constexpr int skins[royale::kSkinCount] = {0, 600, 350, 350, 450, 300, 700, 300, 800};
        if (id < 0 || id >= Count(slot)) return 0;
        return slot == SlotHead ? 120 + 40 * (id % 5) : slot == SlotChest ? 160 + 40 * ((id + 2) % 5) : slot == SlotLegs ? 80 + 20 * (id % 4) : skins[id];
    }
    bool Owns(int slot, int id) const { return all || id == (slot == SlotSkin ? 0 : royale::kBasePart) || (slot != SlotSkin && id == royale::kOwnPart) || (id >= 0 && id < Count(slot) && (owned[slot] >> id & 1)); }
    bool Buy(int slot, int id) {
        if (id < 0 || id >= Count(slot) || Owns(slot, id) || coins < Price(slot, id)) return false;
        coins -= Price(slot, id); owned[slot] |= 1 << id; return true;
    }
    static uint8_t& Part(royale::Outfit& o, int slot) { return slot == SlotHead ? o.head : slot == SlotChest ? o.chest : slot == SlotLegs ? o.legs : o.skin; }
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
            else if (key == "ropa") { std::istringstream s(value); for (int k = 0, v; k < kSlotCount && s >> v; ++k) Part(me.outfit, k) = static_cast<uint8_t>(std::clamp(v, 0, 255)); old = -2; }
            else if (key == "guardarropa") { std::istringstream s(value); for (int k = 0, v; k < kSlotCount && s >> v; ++k) owned[k] = v & ((1 << Count(k)) - 1); }
            else if (key == "dibujo") drawing = value;
            else if (key == "monedas") coins = within(0, 9999999);
            else if (key == "jefes") bosses = within(0, 9999999);
            else if (key == "modo") mode = within(0, royale::kModeCount);
            else if (key == "armas") { std::istringstream s(value); for (int k = 0, v; k < 2 && s >> v; ++k) loadout[k] = std::clamp(v, 0, royale::kWeaponCount - 1); }
            else if (key == "color") me.color = static_cast<uint8_t>(within(0, 7));
            else if (key == "arena") arena = within(0, 999);
            else if (key == "dificultad") skill = within(0, 2);
            else if (key == "luchadores") fighters = within(2, royale::MostFighters(royale::GameMode::Deathmatch));
            else if (key == "multitud") crowd = within(10, royale::kContestants) / 10 * 10;
            else if (key == "sacudida") shake = within(0, 100);
            else if (key == "partidas") matches = within(0, 9999999);
            else if (key == "victorias") wins = within(0, 9999999);
            else if (key == "kills") kills = within(0, 9999999);
            else if (key == "record") best = within(0, 9999);
            else if (key == "direccion") address = value.substr(0, 60);
        }
        // Until 2.1 everybody picked one of the 16 characters: that set is a gift.
        if (old >= 0) { me.outfit = royale::Outfit::Set(old); for (int k = 0; k < SlotSkin; ++k) owned[k] |= 1 << old; }
        Tidy();
    }
    // Only what is owned can be worn.
    void Tidy() {
        royale::Outfit probe; probe.head = royale::kOwnPart; probe.sprite = drawing;
        drawing = royale::CleanOutfit(probe).sprite;
        me.outfit.sprite = drawing; me.outfit = royale::CleanOutfit(me.outfit);
        for (int k = 0; k < kSlotCount; ++k) if (uint8_t& p = Part(me.outfit, k); !Owns(k, p)) p = static_cast<uint8_t>(k == SlotSkin ? 0 : royale::kBasePart);
    }
    bool Save() const {
        const auto temp = UserDataDir() / "perfil.tmp";
        {
            std::ofstream out(temp);
            out << "nombre " << me.name << "\nropa " << int(me.outfit.head) << ' ' << int(me.outfit.chest) << ' ' << int(me.outfit.legs) << ' ' << int(me.outfit.skin)
                << "\nguardarropa " << owned[0] << ' ' << owned[1] << ' ' << owned[2] << ' ' << owned[3] << "\nmonedas " << coins << "\njefes " << bosses << "\nmodo " << mode << "\narmas " << loadout[0] << ' ' << loadout[1] << "\ncolor " << int(me.color) << "\narena " << arena << "\ndificultad " << skill
                << "\nluchadores " << fighters << "\nmultitud " << crowd << "\nsacudida " << shake << "\npartidas " << matches << "\nvictorias " << wins << "\nkills " << kills << "\nrecord " << best << '\n';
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
