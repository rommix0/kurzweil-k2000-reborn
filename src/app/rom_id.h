#pragma once
// Which of the K2000's ROMs a file is, whatever its name.
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "k2/machine.h"

namespace k2::app {

inline constexpr const char* kRomNames[] = {"eng_hi", "eng_lo", "eng387_hi", "eng387_lo", "eng387j_hi", "eng387j_lo", "eng208j_hi", "eng208j_lo", "eng354j_hi", "eng354j_lo", "su_hi", "su_lo", "su6_hi", "su6_lo",
                                            "su1_hi", "su1_lo", "su3_hi", "su3_lo", "su4_hi", "su4_lo", "suvx_hi", "suvx_lo",
                                            "lcd_font", "pcm1h", "pcm1l",
                                            "pcm2h", "pcm2l", "pcm3h", "pcm3l", "pcm4h", "pcm4l", "fx",
                                            "rm1_1", "rm1_2", "rm1_3", "rm1_4", "rm2_1", "rm2_2", "rm2_3", "rm2_4"};
// By size and content; null: none of them. Setup ROMs: su v1.2TS, su1 v1.0, su3 v3.0, su4 v4.0, su6 v6.0, suvx K2VX v5.00.
const char* romName(const std::vector<uint8_t>& file);
// A dump read as a larger chip: takes away a first half that is empty or the same as the second. False when it is neither.
bool halveDump(std::vector<uint8_t>& dump);
// Setup ROMs v1.2TS and "K2000 + ROM" are both su_hi and su_lo, and halves of different ones don't fit. By size: the largest that
// has both halves; 0: none.
size_t setupPair(const std::map<size_t, std::vector<uint8_t>>& hi, const std::map<size_t, std::vector<uint8_t>>& lo);
// Where it goes in the set for that OS; null: not in that set. "1.0C", or v3.87C by its setup ROM: "3.87C-1.2TS" (or just "3.87C"),
// "3.87C-1.0", "3.87C-3.0", "3.87C-4.0", "3.87C-6.0", "3.87C-VX". v3.87J and v3.54J the same, as "3.87J-1.2TS" and so on. "2.08J" takes
// only v1.2TS: it finds no programs in the later setup ROMs.
std::vector<uint8_t>* romSlot(Roms& roms, const std::string& name, const std::string& os = "1.0C");
// v1.0C has its programs in the engine ROMs; its K2000s left the setup ROMs' sockets empty.
bool romNeeded(const std::string& name, const std::string& os);
// Which sample expansions the setup ROM lists programs for and that are not there: bit 0 RM-1 Orchestral, bit 1 RM-2 Contemporary.
int missingExpansions(const Roms& roms, const std::string& os);
void emptySockets(Roms& roms);  // unless both setup ROMs are there

}  // namespace k2::app
