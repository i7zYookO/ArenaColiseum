#pragma once

#include <algorithm>

namespace ac::game {

enum class Difficulty { Easy, Medium, Hard };
enum class WeaponType { Rifle, Sniper, Shotgun, Launcher };

struct DifficultyParams {
    int botCount{};
    float botFireInterval{};
    float botProjectileSpeed{};
    float botAimJitterPx{};
    int playerHp{};
    int botHp{};
    int playerDamage{};
    int botDamage{};
};

struct WeaponSpec {
    const char* name{};
    float cooldown{};
    float projectileSpeed{};
    int pellets{};
    float spreadRad{};
    int damagePerPellet{};
    int magSize{};
    float reloadTime{};
};

DifficultyParams GetDifficultyParams(Difficulty d);
const char* DifficultyName(Difficulty d);
WeaponSpec GetWeaponSpec(WeaponType w, const DifficultyParams& params);

static constexpr int WEAPON_COUNT = 4;

}  // namespace ac::game
