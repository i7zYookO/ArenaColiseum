// Clothes and drawings that people bring to a match.
#include "royale/Content.h"

#include <cstring>

namespace ac::royale {

const char* const kSpriteInks = ".ALaWMmGKSsBbYyOoRrPpVvCD";

Outfit CleanOutfit(Outfit o) {
    bool own = o.sprite.size() == static_cast<size_t>(kSpriteLetters);
    if (own) for (char& c : o.sprite) if (!c || !std::strchr(kSpriteInks, c)) c = '.';
    if (!own) o.sprite.clear();
    auto part = [&](uint8_t& p) { if (p >= kPartCount && !(own && p == kOwnPart)) p = kBasePart; };
    part(o.head); part(o.chest); part(o.legs);
    if (o.head != kOwnPart && o.chest != kOwnPart && o.legs != kOwnPart) o.sprite.clear();
    o.skin = 0;  // weapon skins are put away for now
    if (o.back >= kBackCount) o.back = 0;
    if (o.trail >= kTrailCount) o.trail = 0;
    return o;
}

}  // namespace ac::royale
