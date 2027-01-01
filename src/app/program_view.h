#pragma once
// A program as the K2000 sends it over MIDI, described in words for the read-only program view.
// The tables and byte positions come from KurzFiler's k2-program.js and k2-sysex.js (GPL v3 or later, which
// section 13 lets us combine with this AGPL code); the message form is in the Musician's Guide, chapter 30.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace k2::app {

// READ of program id, for SysEx device ID 0: the K2000 answers with WRITE, or DNAK when it can't.
inline std::array<uint8_t, 11> programRequest(int id) {
    return {0xF0, 0x07, 0x00, 0x78, 10, 132 >> 7, 132 & 127, uint8_t(id >> 7 & 127), uint8_t(id & 127), 0, 0xF7};
}
// Is this message the K2000's answer to a program request (WRITE or DNAK)?
inline bool isProgramAnswer(const uint8_t* m, size_t size) {
    return size >= 10 && m[0] == 0xF0 && m[1] == 0x07 && m[3] == 0x78 && (m[4] == 9 || m[4] == 3) && m[5] == 1 && m[6] == 4;
}
// The answer in words: name, effect, and each layer's keys, keymap, algorithm and output. Or why it can't be read.
std::string describeProgram(const uint8_t* message, size_t size);

}  // namespace k2::app
