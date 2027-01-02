#pragma once
// What is in the K2000's memory, asked from a second machine that makes no sound: it gets a copy of the battery RAM and answers
// the OS's own SysEx messages, many times faster than the one that plays, which is left alone. Not for the audio thread.
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "app/midi_split.h"
#include "app/sysex.h"
#include "k2/machine.h"

namespace k2::app {

struct LibraryEntry {
    int id = 0;
    std::string name;
    bool inRam = false;  // the user's, or a changed copy of a built-in one
};

class Library {
public:
    static constexpr int kBanks = 10;
    static std::unique_ptr<Library> create(const Roms& roms, std::string& err);
    bool start(const std::vector<uint8_t>& ram);  // power on with this memory, until the program page shows
    bool bank(int type, int n, std::vector<LibraryEntry>& out);  // adds its objects; false: no answer
    bool read(int type, int id, LibraryEntry& about, std::vector<uint8_t>& data);  // in parts: the OS loses some of a long message

private:
    explicit Library(std::unique_ptr<Machine> m) : machine_(std::move(m)) {}
    // Sends it, and gives each answer to use() until that returns true. False: none came for 3 s of the machine's time.
    bool ask(const sysex::Bytes& message, const std::function<bool(const sysex::Answer&)>& use);
    std::unique_ptr<Machine> machine_;
    MidiSplit split_;
};

// Where the OS keeps them in battery RAM: the channel that the panel plays and shows, 0 to 15, and the program of each.
struct Chosen {
    int channel = 0, program = 0;
};
int programOn(const Machine& m, const std::string& os, int channel);
bool chosen(const Machine& m, const std::string& os, Chosen& out);  // false when it makes no sense (yet)
bool changedInEditor(const Machine& m, const std::string& os);      // what its own editor has open is not saved yet; only true to fact while one is open

// What kind of sound a program is, by its name; the K2000 itself has no such thing.
enum class Sound { Piano, Organ, Guitar, Bass, Strings, Brass, Winds, Orchestra, Voices, Bells, Drums, Synth, Other };
inline constexpr const char* kSoundNames[] = {"Piano & Keys", "Organ", "Guitar", "Bass", "Strings", "Brass", "Sax & Winds", "Orchestra", "Voices", "Bells & Mallets", "Drums & Perc", "Synth & Lead", "Pads & Other"};
Sound soundOf(const std::string& name);

}  // namespace k2::app
