// Clothes and drawings that people bring to a match.
#include "royale/Content.h"

#include <cstring>

namespace ac::royale {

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
