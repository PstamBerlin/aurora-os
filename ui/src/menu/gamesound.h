// The short sound a 3DS game has with its banner, heard when the game is opened: read from the user's own file at that
// moment, kept in memory only for as long as it plays, and written nowhere.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "mixer.h"

namespace menu {

// nothing for a game without one, and for anything damaged
std::shared_ptr<const Clip> readGameSound(const std::string& path);
// the same from the banner as it lies in the game ("CBMD")
std::shared_ptr<const Clip> parseGameSound(const std::vector<uint8_t>& banner);

}
