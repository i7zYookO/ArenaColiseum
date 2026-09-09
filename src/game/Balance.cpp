#include "game/Balance.h"

namespace ac::game {

DifficultyParams GetDifficultyParams(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: {
            DifficultyParams p;
            p.botCount = 3;
            p.botFireInterval = 1.20f;
            p.botProjectileSpeed = 140.0f;
            p.botAimJitterPx = 42.0f;
            p.playerHp = 100;
            p.botHp = 80;
            p.playerDamage = 20;
            p.botDamage = 10;
            return p;
        }
        case Difficulty::Medium: {
            DifficultyParams p;
            p.botCount = 5;
            p.botFireInterval = 0.90f;
            p.botProjectileSpeed = 170.0f;
            p.botAimJitterPx = 22.0f;
            p.playerHp = 100;
            p.botHp = 100;
            p.playerDamage = 20;
            p.botDamage = 20;
            return p;
        }
        case Difficulty::Hard: {
            DifficultyParams p;
            p.botCount = 7;
            p.botFireInterval = 0.60f;
            p.botProjectileSpeed = 210.0f;
            p.botAimJitterPx = 10.0f;
            p.playerHp = 100;
            p.botHp = 120;
            p.playerDamage = 30;
            p.botDamage = 20;
            return p;
        }
    }
    return GetDifficultyParams(Difficulty::Medium);
}

const char* DifficultyName(Difficulty d) {
    switch (d) {
        case Difficulty::Easy: return "Facil";
        case Difficulty::Medium: return "Medio";
        case Difficulty::Hard: return "Hard";
    }
    return "Medio";
}

WeaponSpec GetWeaponSpec(WeaponType w, const DifficultyParams& params) {
    switch (w) {
        case WeaponType::Rifle: {
            WeaponSpec s;
            s.name = "Rifle";
            s.cooldown = 0.16f;
            s.projectileSpeed = 280.0f;
            s.pellets = 1;
            s.spreadRad = 0.0f;
            s.damagePerPellet = params.playerDamage;
            s.magSize = 30;
            s.reloadTime = 1.2f;
            return s;
        }
        case WeaponType::Sniper: {
            WeaponSpec s;
            s.name = "Sniper";
            s.cooldown = 0.95f;
            s.projectileSpeed = 420.0f;
            s.pellets = 1;
            s.spreadRad = 0.0f;
            s.damagePerPellet = 999;
            s.magSize = 5;
            s.reloadTime = 2.0f;
            return s;
        }
        case WeaponType::Shotgun: {
            WeaponSpec s;
            s.name = "Shotgun";
            s.cooldown = 0.48f;
            s.projectileSpeed = 240.0f;
            s.pellets = 6;
            s.spreadRad = 0.24f;
            s.damagePerPellet = std::max(1, params.playerDamage - 1);
            s.magSize = 8;
            s.reloadTime = 1.8f;
            return s;
        }
        case WeaponType::Launcher: {
            WeaponSpec s;
            s.name = "Launcher";
            s.cooldown = 0.70f;
            s.projectileSpeed = 200.0f;
            s.pellets = 1;
            s.spreadRad = 0.0f;
            s.damagePerPellet = params.playerDamage * 3;
            s.magSize = 3;
            s.reloadTime = 2.5f;
            return s;
        }
    }
    return GetWeaponSpec(WeaponType::Rifle, params);
}

}  // namespace ac::game
