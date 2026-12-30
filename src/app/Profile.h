#pragma once
// What the player chose last time, plus a few lifetime numbers.
#include "core/Settings.h"
#include "royale/Session.h"
#include <fstream>
#include <string>
namespace ac::app {
struct Profile {
    royale::Identity me{};
    int arena{0}, skill{1}, fighters{12}, shake{100};
    int matches{0}, wins{0}, kills{0}, best{0};
    std::string address;
    bool isNew{true};

    void Load() {
        std::ifstream in(UserDataDir() / "perfil.txt");
        std::string key, value;
        while (in >> key && std::getline(in >> std::ws, value)) {
            isNew = false;
            int n = 0;
            try { n = std::stoi(value); } catch (...) { n = 0; }
            auto within = [n](int lo, int hi) { return std::clamp(n, lo, hi); };
            if (key == "nombre") me.name = value.substr(0, 16);
            else if (key == "personaje") me.character = static_cast<uint8_t>(within(0, royale::kCharacterCount - 1));
            else if (key == "color") me.color = static_cast<uint8_t>(within(0, 7));
            else if (key == "arena") arena = within(0, 999);
            else if (key == "dificultad") skill = within(0, 2);
            else if (key == "luchadores") fighters = within(2, royale::kMaxFighters);
            else if (key == "sacudida") shake = within(0, 100);
            else if (key == "partidas") matches = within(0, 9999999);
            else if (key == "victorias") wins = within(0, 9999999);
            else if (key == "kills") kills = within(0, 9999999);
            else if (key == "record") best = within(0, 9999);
            else if (key == "direccion") address = value.substr(0, 60);
        }
    }
    bool Save() const {
        const auto temp = UserDataDir() / "perfil.tmp";
        {
            std::ofstream out(temp);
            out << "nombre " << me.name << "\npersonaje " << int(me.character) << "\ncolor " << int(me.color) << "\narena " << arena << "\ndificultad " << skill
                << "\nluchadores " << fighters << "\nsacudida " << shake << "\npartidas " << matches << "\nvictorias " << wins << "\nkills " << kills << "\nrecord " << best << '\n';
            if (!address.empty()) out << "direccion " << address << '\n';
            if (!out) return false;
        }
        std::error_code ec;
        std::filesystem::copy_file(temp, UserDataDir() / "perfil.txt", std::filesystem::copy_options::overwrite_existing, ec);
        return !ec;
    }
};
}  // namespace ac::app
