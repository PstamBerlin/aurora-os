// Aurora Buddies in 3DS games. A game draws a person from a file of face parts that belongs to a real 3DS's system
// software; the 3DS core here has only an empty one, so faces there are blank. This makes one of our own designs instead,
// from the drawings of face.cpp: the eyes and mouths as small pictures, heads and hair as shapes. Nothing of Nintendo's
// is in it. The layout is the one documented by the open replacement (github.com/B3n30/citra_system_archives).
#pragma once
#include <cstdint>
#include <vector>

namespace buddies {

std::vector<uint8_t> faceParts();		// CFL_Res.dat
std::vector<uint8_t> facePackage();		// the same as the system file (NCCH) the core opens it from
const int REVISION = 2;				// one more with every change to what is drawn, so consoles make theirs again
int packageRevision(const std::vector<uint8_t>& start);	// from its first 0x200 bytes; 0: not made here

}
