#pragma once
// A K2000 program as the OS sends and takes it by SysEx: 48 bytes, 224 for each layer, and a zero word, with every part always in
// its place. What the parameters are, where, and how they are shown comes from KurzFiler (see program_tables.inc).
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace k2::app {

struct Scale {  // the values that the instrument shows for the stored ones
    const char* unit;
    int decimals, min, count, first;
};
enum class Kind { Num, List, Flag, Source, Note, Freq, Start, Keymap, Effect, Pan };
enum class Scope { Layer, Function, Global };  // which control sources can be chosen

struct Field {
    const char *id, *label;
    int tag, byte;  // the part of the program, and the byte in it from 1
    Kind kind;
    int min, max, scale;
    const char* const* options;
    int optionCount, shift, bits;
    bool isSigned, word, reverse;
    int on, offset, shiftWith;  // the stored value that means On; added to the stored one; how Timbre shift goes into it
    Scope scope;
    bool stereoOnly;
};

struct Fields {
    const Field* first = nullptr;
    int count = 0;
    const Field* begin() const { return first; }
    const Field* end() const { return first + count; }
    const Field& operator[](int i) const { return first[i]; }
};

enum class Group {
    Common, Effect, EffectMod1, EffectMod2, Range, Playing, Enable, Pedals, Vtrig, Keymap, Pitch, Crossfade, Algorithm, EnvelopeMode,
    AttackControl, DecayControl, ReleaseControl, AmpTimes, AmpLevels, AmpLoop, Env2Times, Env2Levels, Env2Loop, Env3Times, Env3Levels, Env3Loop,
    Asr1, Asr2, Lfo1, Lfo2, Fun1, Fun2, Fun3, Fun4, GlobalAsr2, GlobalLfo2, GlobalFun2, GlobalFun4, Output
};
Fields fields(Group g);

std::string sourceName(int v);
struct SourceMenu {
    const char* name;
    std::vector<int> sources;
};
std::vector<SourceMenu> sourceMenu(Scope scope);
int effectNumber(int stored);  // the number that the panel shows for the stored byte

std::string text(const Field& f, int v);                     // as the instrument shows it
bool parse(const Field& f, const std::string& s, int& v);    // typed by the user; false: not understood

class Program {
public:
    static constexpr int kWhole = -1;  // in place of a layer: what belongs to the program
    static constexpr int kHead = 48, kLayer = 224, kMostLayers = 32;
    Program() = default;
    static bool valid(const std::vector<uint8_t>& data);
    explicit Program(std::vector<uint8_t> data) : data_(std::move(data)) {}

    const std::vector<uint8_t>& data() const { return data_; }
    bool empty() const { return data_.empty(); }
    int layers() const { return data_.size() > 2 ? data_[2] : 0; }
    // block: for the fields of an input or output of the DSP, 1 to 4; else 0.
    int get(int layer, const Field& f, int block = 0) const;
    void set(int layer, const Field& f, int v, int block = 0);  // kept within its limits
    std::pair<int, int> limits(int layer, const Field& f) const;
    bool globals() const;  // ASR2, LFO2, FUN2 and FUN4 are the program's, not each layer's

    struct Block {
        int block = 1, width = 1, code = 0;  // the first of its inputs, how many it takes, the function
        std::vector<int> choices;
        std::vector<int> pages;  // of each input, for inputFields(); -1: none
    };
    std::vector<Block> blocks(int layer) const;  // of its algorithm; none: an unknown one
    void setAlgorithm(int layer, int algorithm);
    void setFunction(int layer, int block, int code);
    static const char* functionName(int code);
    static Fields inputFields(int page);
    static const char* pageName(int page);
    bool usesKeymap(int layer) const;   // the last algorithms make their own sound
    bool twoOutputs(int layer) const;   // F3 and F4 each have one

    bool addLayer();
    bool copyLayer(int layer);
    bool removeLayer(int layer);

private:
    uint8_t* part(int layer, int tag);  // its first byte after the tag, or null
    const uint8_t* part(int layer, int tag) const { return const_cast<Program*>(this)->part(layer, tag); }
    void putFunction(int layer, int algorithm, int block, int width, int code);
    std::vector<uint8_t> data_;
};

}  // namespace k2::app
