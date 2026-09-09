#pragma once

#include "world/Map.h"

#include <string>
#include <vector>

namespace ac::world {

bool SaveMapToFile(const Map& m, const std::string& path);
bool LoadMapFromFile(const std::string& path, Map& outMap);
std::vector<std::string> ListMapFiles();

}  // namespace ac::world

