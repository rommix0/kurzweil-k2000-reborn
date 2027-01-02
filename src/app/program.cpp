#include "app/program.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <limits>

namespace k2::app {

namespace {

#include "app/program_tables.inc"

enum Tag { kPgm = 8, kLyr = 9, kFx = 15, kCal = 64, kF1 = 80 };
struct Part {
    int tag, size;
};
constexpr Part kHeadParts[] = {{8, 15}, {17, 7}, {25, 3}, {21, 7}, {27, 3}, {15, 7}};
constexpr Part kLayerParts[] = {{9, 15}, {16, 7}, {17, 7}, {24, 3}, {25, 3}, {20, 7}, {21, 7}, {26, 3}, {27, 3},
                                {32, 15}, {33, 15}, {34, 15}, {35, 15}, {64, 31}, {80, 15}, {81, 15}, {82, 15}, {83, 15}};
constexpr int kShared[] = {17, 21, 25, 27};

template <size_t N> Fields all(const Field (&f)[N]) { return {f, int(N)}; }

const Field& timbre() {
    static const Field& f = *std::find_if(std::begin(kKeymap), std::end(kKeymap), [](const Field& x) { return std::string(x.id) == "timbre"; });
    return f;
}

int raw(const uint8_t* d, const Field& f) {
    if (f.word) return d[f.byte - 1] << 8 | d[f.byte];
    const int mask = (1 << f.bits) - 1, half = 1 << (f.bits - 1);
    int v = d[f.byte - 1] >> f.shift & mask;
    if (f.offset) v = (v + f.offset) & 255;
    return f.isSigned && v >= half ? v - 2 * half : v;
}
void putRaw(uint8_t* d, const Field& f, int v) {
    if (f.word) {
        d[f.byte - 1] = uint8_t(v >> 8);
        d[f.byte] = uint8_t(v);
        return;
    }
    v -= f.offset;
    const int mask = (1 << f.bits) - 1;
    d[f.byte - 1] = uint8_t((d[f.byte - 1] & ~(mask << f.shift)) | (v & mask) << f.shift);
}
// Transpose and Coarse are stored without Timbre shift, which moves them in opposite directions.
void putShifted(uint8_t* d, const Field& f, int v) { putRaw(d, f, std::clamp(v - f.shiftWith * raw(d, timbre()), -128, 127)); }

const Function* function(int code) {
    for (const auto& f : kFunctions)
        if (f.code == code) return &f;
    return nullptr;
}
bool doubleOutput(int algorithm) { return std::find(std::begin(kDoubleOutput), std::end(kDoubleOutput), algorithm) != std::end(kDoubleOutput); }

std::string noteName(int n) {
    static constexpr const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return names[n % 12] + std::to_string(n / 12 - 1);
}
std::string number(double v, int decimals) {
    char s[32];
    std::snprintf(s, sizeof s, "%.*f", decimals, v);
    return s;
}
std::string lower(const std::string& s) {
    std::string o;
    for (const char c : s) o += char(std::tolower(uint8_t(c)));
    return o;
}
// "C#4", "bb 3": the note, and how many letters of the text it took; 0: none.
size_t readNote(const std::string& s, int& note) {
    size_t i = s.find_first_not_of(' ');
    if (i == std::string::npos) return 0;
    const auto at = std::string("c d ef g a b").find(char(std::tolower(uint8_t(s[i]))));
    if (at == std::string::npos || s[i] == ' ') return 0;
    note = int(at);
    ++i;
    if (i < s.size() && s[i] == '#') ++note, ++i;
    else if (i < s.size() && s[i] == 'b') --note, ++i;
    char* end = nullptr;
    const long octave = std::strtol(s.c_str() + i, &end, 10);
    if (end == s.c_str() + i || octave < -2 || octave > 10) return 0;
    note += 12 * (int(octave) + 1);
    return size_t(end - s.c_str());
}

std::vector<uint8_t> newLayer() {
    std::vector<uint8_t> v;
    const auto add = [&](int tag, int size, std::initializer_list<std::pair<int, int>> bytes) {
        v.push_back(uint8_t(tag));
        const size_t at = v.size();
        v.resize(at + size_t(size));
        for (const auto& [byte, value] : bytes) v[at + size_t(byte) - 1] = uint8_t(value);
    };
    for (const auto& [tag, size] : kLayerParts) switch (tag) {  // as in the instrument's own Default Program
            case 9: add(tag, size, {{4, 12}, {5, 108}, {7, 127}, {9, 4}}); break;
            case 16: add(tag, size, {{2, 0x7F}, {3, 1}, {4, 0x35}, {5, 0x35}, {7, 0x35}}); break;
            case 17: add(tag, size, {{2, 0x7F}, {3, 2}, {4, 0x35}, {5, 0x35}, {7, 0x35}}); break;
            case 20: case 21: add(tag, size, {{3, 0x2E}, {6, 1}}); break;
            case 24: add(tag, size, {{1, 1}}); break;
            case 25: add(tag, size, {{1, 2}}); break;
            case 26: add(tag, size, {{1, 3}}); break;
            case 27: add(tag, size, {{1, 4}}); break;
            case 32: add(tag, size, {{2, 1}}); break;
            case 33: add(tag, size, {{2, 100}, {8, 100}}); break;
            case 64: add(tag, size, {{1, 127}, {4, 43}, {13, 1}, {24, 1}, {30, 1}}); break;
            case 80: add(tag, size, {{1, 62}, {8, 1}}); break;
            case 81: add(tag, size, {{8, 1}}); break;
            case 82: add(tag, size, {{1, 40}, {8, 1}}); break;
            case 83: add(tag, size, {{1, 1}, {2, 6}, {5, 20}, {8, 1}, {14, 4}, {15, 4}}); break;
            default: add(tag, size, {});
        }
    return v;
}

}  // namespace

Fields fields(Group g) {
    switch (g) {
        case Group::Common: return all(kCommon);
        case Group::Effect: return all(kEffect);
        case Group::EffectMod1: return all(kEffectMod1);
        case Group::EffectMod2: return all(kEffectMod2);
        case Group::Range: return all(kRange);
        case Group::Playing: return all(kPlaying);
        case Group::Enable: return all(kEnable);
        case Group::Pedals: return all(kPedals);
        case Group::Vtrig: return all(kVtrig);
        case Group::Keymap: return all(kKeymap);
        case Group::Pitch: return all(kPitch);
        case Group::Crossfade: return all(kCrossfade);
        case Group::Algorithm: return all(kAlgorithm);
        case Group::EnvelopeMode: return all(kEnvelopeMode);
        case Group::AttackControl: return all(kAttackControl);
        case Group::DecayControl: return all(kDecayControl);
        case Group::ReleaseControl: return all(kReleaseControl);
        case Group::AmpTimes: return all(kAmpEnvTimes);
        case Group::AmpLevels: return all(kAmpEnvLevels);
        case Group::AmpLoop: return all(kAmpEnvLoop);
        case Group::Env2Times: return all(kEnv2Times);
        case Group::Env2Levels: return all(kEnv2Levels);
        case Group::Env2Loop: return all(kEnv2Loop);
        case Group::Env3Times: return all(kEnv3Times);
        case Group::Env3Levels: return all(kEnv3Levels);
        case Group::Env3Loop: return all(kEnv3Loop);
        case Group::Asr1: return all(kAsr1);
        case Group::Asr2: return all(kAsr2);
        case Group::Lfo1: return all(kLfo1);
        case Group::Lfo2: return all(kLfo2);
        case Group::Fun1: return all(kFun1);
        case Group::Fun2: return all(kFun2);
        case Group::Fun3: return all(kFun3);
        case Group::Fun4: return all(kFun4);
        case Group::GlobalAsr2: return all(kGlobalAsr2);
        case Group::GlobalLfo2: return all(kGlobalLfo2);
        case Group::GlobalFun2: return all(kGlobalFun2);
        case Group::GlobalFun4: return all(kGlobalFun4);
        case Group::Output: return all(kOutput);
    }
    return {};
}

std::string sourceName(int v) {
    if (v >= 0 && v < int(std::size(kSources))) return kSources[v];
    if (v >= 133 && v <= 251) return number(kConstants[v - 133] / 100., 2);
    return "source " + std::to_string(v);
}

std::vector<SourceMenu> sourceMenu(Scope scope) {
    const auto allowed = [scope](int v) {
        if (scope == Scope::Function) return v <= 251;
        if (v == 128 || v > 132) return false;
        // Of the modulators, ASR2, FUN2, LFO2 and FUN4 can be the program's.
        return scope == Scope::Layer || v < 96 || v >= 127 || v == 111 || v == 113 || v == 116 || v == 117 || v == 119;
    };
    std::vector<SourceMenu> menu;
    for (const auto& g : kSourceGroups) {
        SourceMenu m{g.name, {}};
        for (int i = 0; i < g.count; ++i)
            if (const int v = kSourceOrder[g.first + i]; allowed(v)) m.sources.push_back(v);
        if (!m.sources.empty()) menu.push_back(std::move(m));
    }
    return menu;
}

int effectNumber(int b) { return b < 38 ? b : (b - 8) % 10 + 10 * ((b - 28) - (b - 8) % 10); }

std::string text(const Field& f, int v) {
    switch (f.kind) {
        case Kind::Num: {
            const auto& s = kScales[f.scale];
            if (v < s.min || v >= s.min + s.count) return "value " + std::to_string(v);
            const int n = kScaleValues[s.first + v - s.min];
            return number(n / std::pow(10., s.decimals), s.decimals == 3 && n % 10 == 0 ? 2 : s.decimals) + s.unit;
        }
        case Kind::List: return v >= 0 && v < f.optionCount && f.options[v] ? f.options[v] : "value " + std::to_string(v);
        case Kind::Flag: return v == f.on ? "On" : "Off";
        case Kind::Source: return sourceName(v);
        case Kind::Note: return v < 128 ? noteName(v) : "value " + std::to_string(v);
        case Kind::Freq: return noteName(v + 60) + " " + std::to_string(std::lround(440 * std::pow(2., (v - 9) / 12.))) + "Hz";
        case Kind::Start: return v < 0 ? noteName(v + 120) + " both ways" : noteName(v) + " upward";
        case Kind::Pan: return v == 0 ? "Centre" : v == -8 ? "value -8" : (v < 0 ? "Left " : "Right ") + std::to_string(std::abs(v));
        case Kind::Effect: return std::to_string(effectNumber(v));
        case Kind::Keymap: break;
    }
    return std::to_string(v);
}

bool parse(const Field& f, const std::string& typed, int& v) {
    std::string s = lower(typed);
    std::replace(s.begin(), s.end(), ',', '.');
    char* end = nullptr;
    double n = std::strtod(s.c_str(), &end);
    const bool plain = end != s.c_str();
    const std::string rest = end;
    const auto take = [&](double x) { return v = int(std::lround(std::clamp(x, double(f.min), double(f.max)))), true; };
    int note = 0;
    switch (f.kind) {
        case Kind::Num: {
            if (!plain) return false;
            const auto& scale = kScales[f.scale];
            const auto unit = rest.substr(std::min(rest.find_first_not_of(' '), rest.size()));
            if (unit == "ms" && !std::string(scale.unit).compare("s")) n /= 1000;
            else if (unit[0] == 'k' && unit.rfind("key", 0) != 0) n *= 1000;
            double best = std::numeric_limits<double>::max();
            for (int r = std::max(scale.min, f.min); r <= std::min(scale.min + scale.count - 1, f.max); ++r)
                if (const double d = std::abs(kScaleValues[scale.first + r - scale.min] / std::pow(10., scale.decimals) - n); d < best - 1e-9) best = d, v = r;
            return true;
        }
        case Kind::Note: return readNote(s, note) ? take(note) : plain && take(n);
        case Kind::Freq:
            if (readNote(s, note)) return take(note - 60);
            if (!plain || n <= 0) return false;
            if (rest.find('k') != std::string::npos) n *= 1000;
            return take(9 + 12 * std::log2(n / 440));
        case Kind::Start: {
            const size_t used = readNote(s, note);
            return used && take(s.find('b', used) != std::string::npos ? note - 120 : note);
        }
        case Kind::Pan: {
            if (s.find('c') != std::string::npos) return take(0);
            const auto digit = s.find_first_of("0123456789");
            if (digit == std::string::npos) return false;
            const int amount = std::atoi(s.c_str() + digit);
            return take(s.find('l') != std::string::npos || s.find('-') != std::string::npos ? -amount : amount);
        }
        case Kind::Effect:
            for (int b = f.min; plain && b <= f.max; ++b)
                if (effectNumber(b) == int(n)) return v = b, true;
            return false;
        default: return plain && take(n);
    }
}

// ------------------------------------------------------------------------------------------------ the program

bool Program::valid(const std::vector<uint8_t>& d) {
    if (d.size() < size_t(kHead + kLayer + 2) || d[0] != kPgm || d[1] != 2 || d[2] < 1 || d.size() != size_t(kHead + d[2] * kLayer + 2)) return false;
    size_t at = 0;
    for (const auto& p : kHeadParts) {
        if (d[at] != p.tag) return false;
        at += size_t(p.size) + 1;
    }
    for (int layer = 0; layer < d[2]; ++layer)
        for (const auto& p : kLayerParts) {
            if (d[at] != p.tag) return false;
            at += size_t(p.size) + 1;
        }
    return true;
}

uint8_t* Program::part(int layer, int tag) {
    if (layer >= layers()) return nullptr;
    size_t at = layer < 0 ? 0 : size_t(kHead + layer * kLayer);
    const Part* from = layer < 0 ? std::begin(kHeadParts) : std::begin(kLayerParts);
    const Part* to = layer < 0 ? std::end(kHeadParts) : std::end(kLayerParts);
    for (; from != to; ++from) {
        if (from->tag == tag) return &data_[at + 1];
        at += size_t(from->size) + 1;
    }
    return nullptr;
}

int Program::get(int layer, const Field& f, int block) const {
    const uint8_t* d = part(layer, f.tag + std::max(0, block - 1));
    if (!d) return 0;
    return raw(d, f) + (f.shiftWith ? f.shiftWith * raw(d, timbre()) : 0);
}

std::pair<int, int> Program::limits(int layer, const Field& f) const {
    if (!f.shiftWith) return {f.min, f.max};
    const int t = f.shiftWith * get(layer, timbre());
    return {std::max(f.min, t - 128), std::min(f.max, t + 127)};
}

bool Program::globals() const { return data_.size() > 3 && data_[3] & 4; }

void Program::set(int layer, const Field& f, int v, int block) {
    uint8_t* d = part(layer, f.tag + std::max(0, block - 1));
    if (!d) return;
    const auto [lo, hi] = limits(layer, f);
    v = std::clamp(v, lo, hi);
    if (get(layer, f, block) == v) return;
    if (&f == &timbre()) {  // the two that go with it stay as they are shown
        std::vector<std::pair<const Field*, int>> shown;
        for (const auto& list : {all(kKeymap), all(kPitch)})
            for (const auto& other : list)
                if (other.shiftWith) shown.push_back({&other, get(layer, other)});
        putRaw(d, f, v);
        for (const auto& [other, value] : shown) putShifted(d, *other, value);
        return;
    }
    if (f.shiftWith) return putShifted(d, f, v);
    putRaw(d, f, v);
    if (layer < 0 && std::string(f.id) == "globals")  // the modulators go along, so that the sound stays as near as it can
        for (int tag : kShared) {
            uint8_t* head = part(kWhole, tag);
            const int size = std::find_if(std::begin(kHeadParts), std::end(kHeadParts), [tag](const Part& p) { return p.tag == tag; })->size;
            for (int n = 0; n < layers(); ++n) {
                uint8_t* own = part(n, tag);
                if (v != f.on) std::copy(head, head + size, own);
                else if (n == 0) std::copy(own, own + size, head);
            }
        }
}

const char* Program::functionName(int code) {
    const auto* f = function(code);
    return f ? f->name : code ? "?" : "NONE";
}
Fields Program::inputFields(int page) { return page < 0 ? Fields{} : Fields{kPages[page].fields, kPages[page].count}; }
const char* Program::pageName(int page) { return page < 0 ? "" : kPages[page].name; }

std::vector<Program::Block> Program::blocks(int layer) const {
    std::vector<Block> v;
    const uint8_t* cal = part(layer, kCal);
    if (!cal) return v;
    for (const auto& b : kAlgorithmBlocks) {
        if (b.algorithm != cal[29]) continue;
        Block out{b.block, b.width, part(layer, kF1 + b.block - 1)[0], {}, {}};
        for (int i = 0; i < b.count; ++i) out.choices.push_back(kChoices[b.first + i]);
        if (const auto* f = function(out.code))
            for (int i = 0; i < b.width && f->pages[i] >= 0; ++i) out.pages.push_back(f->pages[i]);
        v.push_back(std::move(out));
    }
    return v;
}

bool Program::usesKeymap(int layer) const {
    const uint8_t* cal = part(layer, kCal);
    return cal && (cal[29] < 26 || cal[29] > 31);
}
bool Program::twoOutputs(int layer) const {
    const uint8_t* cal = part(layer, kCal);
    return cal && doubleOutput(cal[29]);
}

// A new function: its inputs start from neutral values. An output that was there stays.
void Program::putFunction(int layer, int algorithm, int block, int width, int code) {
    const auto* f = function(code);
    for (int i = 0; i < width; ++i) {
        uint8_t* d = part(layer, kF1 + block + i - 1);
        const int page = f ? f->pages[i] : -1;
        const bool output = block + i == 4 || (block + i == 3 && doubleOutput(algorithm));
        const uint8_t pan2 = d[2] & 0xF0;
        std::fill(d + 1, d + 13, uint8_t(0));
        if (output) d[2] = pan2;
        else d[14] = 0;
        if (page < 0) continue;
        d[1] = uint8_t(kPages[page].initial);
        d[3] = uint8_t(kPages[page].initialKey);
        if (kPages[page].modulated) d[7] = 1;
    }
    part(layer, kF1 + block - 1)[0] = uint8_t(code);
}

void Program::setFunction(int layer, int block, int code) {
    for (const auto& b : blocks(layer))
        if (b.block == block && b.code != code && std::find(b.choices.begin(), b.choices.end(), code) != b.choices.end())
            return putFunction(layer, part(layer, kCal)[29], block, b.width, code);
}

void Program::setAlgorithm(int layer, int algorithm) {
    uint8_t* cal = part(layer, kCal);
    if (!cal || cal[29] == algorithm || !std::any_of(std::begin(kAlgorithmBlocks), std::end(kAlgorithmBlocks), [&](const auto& b) { return b.algorithm == algorithm; })) return;
    const auto before = blocks(layer);
    const int old = cal[29];
    cal[29] = uint8_t(algorithm);
    uint8_t *f3 = part(layer, kF1 + 2), *f4 = part(layer, kF1 + 3);
    if (doubleOutput(algorithm) && !doubleOutput(old)) {
        f3[13] = f4[13];
        f3[14] = f4[14];
        f3[2] = f4[2] & 0xF0;
    }
    for (const auto& b : kAlgorithmBlocks) {
        if (b.algorithm != algorithm) continue;
        const auto was = std::find_if(before.begin(), before.end(), [&](const Block& x) { return x.block == b.block; });
        const auto *from = kChoices + b.first, *to = from + b.count;
        // What was in the same place, as wide, is still right if it can be there.
        if (was != before.end() && was->width == b.width && std::find(from, to, was->code) != to) continue;
        putFunction(layer, algorithm, b.block, b.width, *from);
    }
}

bool Program::addLayer() {
    if (layers() >= kMostLayers) return false;
    const auto more = newLayer();
    data_.insert(data_.end() - 2, more.begin(), more.end());
    ++data_[2];
    return true;
}
bool Program::copyLayer(int layer) {
    if (layers() >= kMostLayers || layer < 0 || layer >= layers()) return false;
    const auto at = data_.begin() + kHead + layer * kLayer;
    const std::vector<uint8_t> copy(at, at + kLayer);
    data_.insert(data_.begin() + kHead + (layer + 1) * kLayer, copy.begin(), copy.end());
    ++data_[2];
    return true;
}
bool Program::removeLayer(int layer) {
    if (layers() < 2 || layer < 0 || layer >= layers()) return false;
    const auto at = data_.begin() + kHead + layer * kLayer;
    data_.erase(at, at + kLayer);
    --data_[2];
    return true;
}

}  // namespace k2::app
