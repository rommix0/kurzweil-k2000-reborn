#include "app/program_view.h"

#include <algorithm>
#include <functional>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

namespace k2::app {
namespace {

// Built-in keymaps, as lists that start at the given number (KurzFiler's ROM_KEYMAPS).
struct Names {
    int first;
    std::vector<const char*> names;
};
const Names kKeymaps[] = {
    {1, {"Grand Piano", "Dual Elec Piano", "Hard Elec Piano", "Soft Elec Piano", "Voices", "Ensemble Strings", "Elec Jazz Guitar",
         "Acoustic Guitar", "5 String Guitar", "Dual E Bass", "Elec Pick Bass", "Elec Slap Bass", "Finger Atk Bass", "Flute",
         "Tenor Saxophone", "Sax no Altissimo", "Trumpet", "Trombone", "Trombone/Trumpet", "Preview Kit", "Dry Kit 1", "Dry Kit 2",
         "Dry Kit 3", "Dry Kit 4", "Ambient Kit 1", "Ambient Kit 2", "Ambient Kit 3", "Ambient Kit 4", "Ambient Kit 5", "Ambient Kit 6",
         "Ambient Kit 7", "Ambient Kit 8", "Ambient Kit 9", "Ambient Kit 10", "Ambient Kit 11", "Ambient Kit 12", "2 8ve Dry Kit",
         "General MIDI kit", "Ride Rim Cymbal", "Ride Bell Cymbal", "Crash Cymbal", "Closed Hihat", "SlightOpen Hihat", "Open Hihat",
         "Open>Close Hihat", "Foot Close Hihat", "22in Dry Kick", "20in Dry Kick", "24in Amb Kick", "20in Amb Kick", "22in Amb Kick",
         "8in Dry Snare", "Dual Metal Snare", "Metal Snare Soft", "Metal Snare Hard", "Ambient Snare 1", "Ambient Snare 2",
         "Ambient Snare 3", "Ambient Snare 4", "Sidestick", "Toms in 4ths", "10in Dry Tom", "12in Dry Tom", "14in Dry Tom",
         "10in Amb Tom", "12in Amb Tom", "13in Amb Tom", "16in Amb Tom", "Preview Perc", "5 8ve Latin Perc", "Metal Perc",
         "Tracking Perc", "Conga Bass", "Conga Slap", "Conga Tone", "Conga Tap", "Timbale", "Timbale Shell", "Cabasa", "Claves",
         "Cowbell", "Tambourine", "Handclap", "Perc Loop 1", "Perc Loop 2", "Perc Loop 3", "Perc Loop 4", "Chiff", "Chirp",
         "FM Bell Trans", "Waterphone", "Metal Clank", "TimbaleShell Atk", "Cowbell Atk", "Timbale Atk", "Bell Attack", "Clave Atk",
         "Wood Bar Atk", "Conga Tone Atk", "Conga Slap Atk", "Elec Pno Atk", "Brass Attack", "Bow Attack", "Jazz Guitar Atk",
         "Steel Guitar Atk", "Perc Atk 1", "Perc Atk 2", "Perc Atk 3", "Wood Bars", "Solo Strings", "Six String Mutes", "Oboe Wave",
         "Clav Wave", "Elec Piano Wave", "Bell Wave", "Ping Wave", "Drawbars 1-3", "Drawbars 1-4", "Drawbars1-3 Dist", "Full Drawbars",
         "Drawbars 1-4,8", "Organ Wave 1", "Organ Wave 2", "Organ Wave 3", "Organ Wave 4", "Organ Wave 5", "Organ Wave 6",
         "Organ Wave 7", "Partials 1-3", "Partials 4-7", "Partials 8-12", "Partials 13-20", "Partials 21-30", "Partials 1&2",
         "Partials 3&4", "Partials 5-7", "Partials 8-10", "Partials 11-15", "Partials 16-21", "Partials 2-4", "Partials5,7,9,11",
         "Partials 1,2,4", "Partials 1,2,4,6", "Partials 3-5", "Partials 1-3", "Partials 1,3,5", "Partials 1&4", "Partials 1&6",
         "Partials 1&8", "Partials 1&12", "Sawtooth", "Dull Sawtooth", "Very Dull Saw", "Square Wave", "Dull Square",
         "Very Dull Square", "Buzzy Square", "Buzz Wave", "Hi Formant Wave", "PrimeNumber Wave", "Triangle Wave", "Third Wave",
         "Sine Wave", "ExtDynPrtls1", "ExtDynPart2", "ExtDynSaw", "Mellow Vox", "Silence", "FluteClarn", "Flute Breath", "Plus+Bass",
         "Voices 2", "Pluck2Stack", "Amb Snare Loop", "Preview Perc", "Ext Dual Bass"}},
    {900, {"Oboe", "English Horn", "Bassoon", "Clarinet", "Bassoon/Oboe", "Bsn/EHrn/Oboe", "Flute 2", "Eng Horn/Oboe"}},
    {910, {"Soft Trumpet", "French Horn", "French Hrn Sec", "Tuba", "Tuba/Horn", "Tuba/Hrn Sec", "Tuba/Sft Trmp", "Trombet",
           "Trumpbone", "Trombne/SftTrmpt", "Timpani", "Snare Roll", "Snare Hit", "Orch Bass Drum", "Orch Crash", "Tam Tam", "Triangle",
           "Tambourine Roll", "Tamb Hit", "Sleigh Bells", "Woodblock", "Low Clave", "Castanet Hit", "Castanet Up", "Dry Snares",
           "Amb Snares", "Bass Drums", "Orch Perc Units", "Orch Perc Full", "Misc Percussion", "2Hand Amb Kit", "2Hand Dry Kit",
           "2H Kit Unit1", "2H Kit Unit2", "Xylophone", "Glockenspiel", "Chimes", "2Hand DrumCorp", "Lite Metal", "Woody Perc", "Celeste",
           "Plucked Harp", "Harp Gliss", "Nylon String Gtr", "Nylon Str noA2", "Nylon for dulc"}},
    {957, {"Acoustic Bass"}},
    {960, {"Pizz Strings", "Full Kbd DblBass", "Solo Violin", "Solo Viola", "Solo Cello", "fast Solo Cello", "Solo Double Bass",
           "Bass/Cello", "Bass/Cello/Vio", "Cello/Vla/Cello", "Cello/Vla/Vln", "Ens Strings 2", "Solo Section 1", "Solo Section 2"}},
    {979, {"BassDrum/Timp", "Organ Wave 8", "Buzz Wave 2", "Ahh Buzz Wave", "OB Wave 1", "OB Wave 2", "OB Wave 3", "Tenor tune alt",
           "Dual Ride 1", "Black Fills C", "Orc Perc Preview", "<GM>Standard Kit", "<GM> Orch Kit", "Castanets x 3", "Tambourine x 3",
           "Black Fills B", "Black Fills A", "2HandDrumCrp NB", "Sleigh Loop", "BD Rumble <V2.0>", "Church Bell"}},
};
// Built-in effects, by the byte stored in the program.
const Names kEffects[] = {
    {1, {"Sweet Hall", "Warm Room", "Rich Plate", "Cathedral", "Arena", "Opera House", "Gymnasium", "Real Room", "Full Bass",
         "Chorus  Slap", "Guitar Delay 1", "Stereo Delay", "Crispy Lead", "Guitar Delay 2", "Guitar Solo 1", "Delay Chase Room",
         "Generalverb", "DelayVerb", "Chor Small Hall", "Chor Med Hall", "Medium Chorus", "Piano Chorus", "Chor Verb 1", "Chorus Delay",
         "Chorus Hall 1", "Chorus Hall 2", "Big Chorus Room", "Chor+EQ+Dly", "Rotary Organ", "Rapid Flange", "Comb Flange", "Wash",
         "Flange Pan", "Flange Delay 1", "Flange Tap", "Sweeping Hall", "Swimming Delay", "Cavernous Hall", "Big Kick Room",
         "BigSnare Chamber", "Bright Drum Room", "Monster Gate", "Chor Big Hall", "Delay Big Hall", "Space Flanger", "Into The Abyss",
         "Chorus Delay"}},
    {118, {"Rich Delay", "Glass Delay", "Real Plate", "Real Niceverb", "ClassicalChamber", "Empty Stage", "Long & Narrow", "Far Bloom",
           "Floyd Hall", "With A Mic"}},
};
const char* named(const Names* table, size_t count, int n) {
    for (size_t i = 0; i < count; ++i)
        if (n >= table[i].first && n - table[i].first < int(table[i].names.size())) return table[i].names[size_t(n - table[i].first)];
    return nullptr;
}

// DSP functions by code (KurzFiler's FUNCTIONS) and how many blocks each takes.
struct Function {
    int code;
    const char* name;
};
const Function kFunctions[] = {
    {1, "AMP"}, {2, "2POLE LOWPASS"}, {3, "BANDPASS FILT"}, {4, "NOTCH FILTER"}, {5, "2POLE ALLPASS"}, {8, "PARA BASS"},
    {9, "PARA TREBLE"}, {10, "PARA BASS"}, {11, "PARA TREBLE"}, {51, "PARA MID"}, {12, "HIFREQ STIMULATOR"}, {13, "PARAMETRIC EQ"},
    {14, "STEEP RESONANT BASS"}, {50, "4POLE LOPASS W/SEP"}, {54, "4POLE HIPASS W/SEP"}, {55, "TWIN PEAKS BANDPASS"},
    {56, "DOUBLE NOTCH W/SEP"}, {15, "LOPASS"}, {16, "HIPASS"}, {17, "ALPASS"}, {18, "GAIN"}, {19, "SHAPER"}, {20, "DIST"},
    {22, "PWM"}, {23, "SINE"}, {24, "LF SIN"}, {25, "SW+SHP"}, {26, "SAW+"}, {27, "SAW"}, {28, "LF SAW"}, {29, "SQUARE"},
    {30, "LF SQR"}, {31, "WRAP"}, {33, "SYNC M"}, {34, "SYNC S"}, {35, "BAND2"}, {36, "NOTCH2"}, {37, "LOPAS2"}, {52, "HIPAS2"},
    {57, "LPGATE"}, {73, "LP2RES"}, {74, "SHAPE2"}, {38, "AMP U AMP L"}, {39, "BAL AMP"}, {40, "PANNER"}, {41, "x GAIN"},
    {42, "+ GAIN"}, {43, "XFADE"}, {44, "AMPMOD"}, {48, "x AMP"}, {49, "+ AMP"}, {75, "! AMP"}, {76, "NOISE+"}, {53, "SW+DST"},
    {60, "NONE"}, {61, "NONE"}, {62, "NONE"}, {63, "NONE"}, {64, "2PARAM SHAPER"}, {66, "x SHAPEMOD OSC"}, {67, "+ SHAPEMOD OSC"},
    {68, "SHAPE MOD OSC"}, {72, "AMP MOD OSC"}, {69, "LOPAS2"}, {70, "LPCLIP"}, {71, "SINE+"}};
std::string functionName(int code) {
    for (const auto& f : kFunctions)
        if (f.code == code) return f.name;
    return code ? "function " + std::to_string(code) : "NONE";
}
// The blocks where a function starts, bit 0 = F1, for algorithms 1 to 31 (the keys of KurzFiler's ALGORITHMS).
constexpr uint8_t kStarts[32] = {0, 9, 13, 5, 13, 13, 13, 13, 15, 15, 15, 15, 15, 15, 7, 7, 11, 11, 11, 11, 15, 15, 15, 15, 15, 7, 15, 15, 15, 15, 15, 7};

// A value on one of the instrument's scales: start, then each run adds step count times (KurzFiler's SCALES).
int walk(int v, std::initializer_list<std::pair<int, int>> runs, int n) {
    for (const auto& [step, count] : runs)
        for (int i = 0; i < count && n > 0; ++i, --n) v += step;
    return v;
}
// The instrument's cents for the pitch bend range ('ct' scale): the value for 0 to 123, mirrored below 0.
int cents(int raw) {
    const int v = walk(0, {{1, 20}, {2, 15}, {5, 10}, {10, 10}, {20, 10}, {50, 12}, {100, 40}, {300, 1}, {200, 1}, {500, 2}, {200, 1}, {500, 1}},
                       raw < 0 ? -raw : raw);
    return raw < 0 ? -v : v;
}
// An envelope or ASR time ('time' scale, in ms), shown in seconds with two decimals unless it needs three.
std::string seconds(int raw) {
    const int ms = walk(0, {{2, 1}, {3, 1}, {5, 1}, {10, 1}, {20, 99}, {40, 75}, {100, 50}, {500, 10}, {1000, 10}, {5000, 7}}, raw);
    char b[16];
    std::snprintf(b, sizeof b, ms % 10 ? "%.3fs" : "%.2fs", ms / 1000.0);
    return b;
}
std::string hertz(int raw) {  // 'lfoRate', in hundredths
    char b[16];
    std::snprintf(b, sizeof b, "%.2fHz", walk(0, {{1, 20}, {5, 16}, {10, 90}, {20, 50}, {50, 10}}, raw) / 100.0);
    return b;
}
// Control sources by number (KurzFiler's SOURCES); 133 to 251 are the constants -0.99 to 0.99.
const char* const kSources[] = {
    "OFF", "MWheel", "Breath", "MIDI03", "Foot", "PortTim", "Data", "Volume", "Balance", "MIDI09", "Pan", "Express", "MIDI12", "MIDI13", "MIDI14",
    "MIDI15", "Ctl A", "Ctl B", "Ctl C", "Ctl D", "MIDI20", "MIDI21", "MIDI22", "MIDI23", "MIDI24", "MIDI25", "MIDI26", "MIDI27", "MIDI28", "MIDI29",
    "MIDI30", "MIDI31", "Chan St", "MPress", "BMPress", "PWheel", "Bi-Mwl", "AbsPwl", "GASR2", "GFUN2", "GLFO2", "GLFO2ph", "GFUN4", "Vol Ctl",
    "Pan Ctl", "Bal Ctl", "ChanCnt", "A Clk4", "~AClk4", "B Clk4", "-BClk4", "A Clk2", "~AClk2", "B Clk2", "-BClk2", "Sync St", "AClock", "~A Clk",
    "BClock", "-B Clk", "GPhas1", "GPhas2", "GRand1", "GRand2", "Sustain", "PortSw", "SostPd", "SoftPd", "MIDI68", "FrezPd", "MIDI70", "MIDI71",
    "MIDI72", "MIDI73", "MIDI74", "LegatoSW", "MIDI76", "MIDI77", "MIDI78", "MIDI79", "Ctl E", "Ctl F", "Ctl G", "Ctl H", "MIDI84", "MIDI85",
    "MIDI86", "MIDI87", "MIDI88", "MIDI89", "MIDI90", "FX Depth", "MIDI92", "MIDI93", "MIDI94", "MIDI95", "Note St", "Key St", "KeyNum", "BKeyNum",
    "AttVel", "InvAVel", "PPress", "BPPress", "RelVel", "Bi-AVel", "VTRIG1", "VTRIG2", "RandV1", "RandV2", "ASR1", "ASR2", "FUN1", "FUN2", "LFO1",
    "LFO1ph", "LFO2", "LFO2ph", "FUN3", "FUN4", "AMPENV", "ENV2", "ENV3", "Loop St", "PB Rate", "Atk State", "Rel State", "ON", "-ON", "GKeyNum",
    "GAttVel", "GLowKey", "GHiKey"};
std::string source(int v) {
    if (v < int(std::size(kSources))) return kSources[v];
    if (v > 251) return "source " + std::to_string(v);
    const int i = v - 133, c = walk(0, {{1, 10}, {2, 40}, {1, 9}}, i < 59 ? 59 - i : i - 59);
    char b[16];
    std::snprintf(b, sizeof b, "%.2f", (i < 59 ? -c : c) / 100.0);
    return b;
}
const Function kShapes[] = {{0, "None"}, {1, "Sine"}, {2, "+Sine"}, {3, "Square"}, {4, "+Square"}, {5, "Triangle"}, {6, "+Triangle"},
    {7, "Rise Saw"}, {8, "+Rise Saw"}, {9, "Fall Saw"}, {10, "+Fall Saw"}, {20, "3 Step"}, {21, "+3 Step"}, {22, "4 Step"}, {23, "+4 Step"},
    {24, "5 Step"}, {25, "+5 Step"}, {26, "6 Step"}, {27, "+6 Step"}, {28, "7 Step"}, {29, "+7 Step"}, {30, "8 Step"}, {31, "+8 Step"},
    {34, "10 Step"}, {35, "+10 Step"}, {38, "12 Step"}, {39, "+12 Step"}};
const Function kFuns[] = {{0, "None"}, {1, "a+b"}, {2, "a-b"}, {3, "(a+b)/2"}, {4, "a/2+b"}, {5, "a/4+b/2"}, {6, "(a+2b)/3"}, {9, "a*b"},
    {10, "-a*b"}, {13, "a*10^b"}, {16, "|a+b|"}, {17, "|a-b|"}, {18, "min(a,b)"}, {19, "max(a,b)"}, {47, "ramp(f=a+b)"}, {48, "ramp(f=a-b)"},
    {49, "ramp(f=(a+b)/2)"}, {53, "ramp(f=(a+b)/4)"}, {50, "ramp(f=a*b)"}, {51, "ramp(f=-a*b)"}, {52, "ramp(f=a*10^b)"}, {54, "a(y+b)"},
    {57, "y+a(y+b)"}, {25, "b/(1-a)"}, {55, "ay+b"}, {56, "(a+1)y+b"}, {58, "a|y|+b"}, {27, "a(b-y)"}, {22, "lowpass(f=a,b)"},
    {23, "hipass(f=a,b)"}, {29, "(a+b)^2"}, {41, "a AND b"}, {42, "a OR b"}, {43, "b > a"}, {61, "Sample B On A"}, {62, "Sample B On ~A"},
    {63, "Track B While A"}, {69, "Track B While ~A"}, {20, "Quantize B To A"}, {31, "sin(a+b)"}, {32, "cos(a+b)"}, {33, "tri(a+b)"},
    {35, "warp1(a,b)"}, {36, "warp2(a,b)"}, {37, "warp3(a,b)"}, {38, "warp4(a,b)"}, {39, "warp8(a,b)"}, {64, "diode(a-b)"},
    {65, "diode(a-b+.5)"}, {66, "diode(a-b-.5)"}, {67, "diode(a-b+.25)"}, {68, "diode(a-b-.25)"}};
std::string lookup(const Function* table, size_t count, int code) {
    for (size_t i = 0; i < count; ++i)
        if (table[i].code == code) return table[i].name;
    return "type " + std::to_string(code);
}

// A layer's segment by tag: the segments are always there, in this order.
const uint8_t* segment(const uint8_t* at, int tag) {
    static const int order[][2] = {{9, 15}, {16, 7}, {17, 7}, {24, 3}, {25, 3}, {20, 7}, {21, 7}, {26, 3}, {27, 3},
                                   {32, 15}, {33, 15}, {34, 15}, {35, 15}, {64, 31}, {80, 15}, {81, 15}, {82, 15}, {83, 15}};
    for (const auto& o : order) {
        if (o[0] == tag) return at;
        at += 1 + o[1];
    }
    return nullptr;
}
// The program's own copies of the shared modulators, used when Globals is on.
const uint8_t* globalSegment(const uint8_t* d, int tag) {
    switch (tag) {
        case 17: return d + 16;
        case 25: return d + 24;
        case 21: return d + 28;
        case 27: return d + 36;
    }
    return nullptr;
}

// The modulators: their segment, their number as a control source (and the global one), the bytes that take a source.
struct Mod {
    const char* name;
    int tag, src, phase, global, globalPhase;
};
const Mod kMods[] = {{"ASR1", 16, 110, 0, 0, 0}, {"ASR2", 17, 111, 0, 38, 0}, {"LFO1", 20, 114, 115, 0, 0}, {"LFO2", 21, 116, 117, 40, 41},
                     {"FUN1", 24, 112, 0, 0, 0}, {"FUN2", 25, 113, 0, 39, 0}, {"FUN3", 26, 118, 0, 0, 0}, {"FUN4", 27, 119, 0, 42, 0},
                     {"ENV2", 34, 121, 0, 0, 0}, {"ENV3", 35, 122, 0, 0, 0}};
std::vector<int> inputs(int tag) {
    if (tag < 24) return {2};  // ASR trigger, LFO rate control
    if (tag < 28) return {2, 3};
    return {};
}
// Who uses each control source: the places that read it, by name.
using Uses = std::map<int, std::vector<std::string>>;
void use(Uses& u, int src, const std::string& who) {
    auto& v = u[src];
    if (std::find(v.begin(), v.end(), who) == v.end()) v.push_back(who);
}
std::string users(const Uses& u, int src, int phase) {
    std::vector<std::string> all;
    for (int s : {src, phase})
        if (s && u.count(s))
            for (const auto& w : u.at(s))
                if (std::find(all.begin(), all.end(), w) == all.end()) all.push_back(w);
    std::string t;
    for (const auto& w : all) t += (t.empty() ? "" : ", ") + w;
    return t;
}
// Adds what feeds the modulators in use, until nothing new turns up. Global: the shared ones, by their global numbers.
void spread(Uses& u, const std::function<const uint8_t*(int)>& seg, bool global, bool globalsOn) {
    std::set<int> done;
    for (bool grew = true; grew;) {
        grew = false;
        for (const auto& m : kMods) {
            const int s = global ? m.global : m.src, ph = global ? m.globalPhase : m.phase;
            if (!s || (!global && globalsOn && m.global) || done.count(m.tag) || !(u.count(s) || (ph && u.count(ph)))) continue;
            done.insert(m.tag);
            for (int b : inputs(m.tag)) use(u, seg(m.tag)[b], (global ? "G" : "") + std::string(m.name));
            grew = true;
        }
    }
}
std::string envelope(const uint8_t* s, bool amp) {
    static const char* names[] = {"Att1", "Att2", "Att3", "Dec1", "Rel1", "Rel2", "Rel3"};
    std::string t;
    for (int i = 0; i < 7; ++i) {
        if (!s[3 + 2 * i] && i != 0 && i != 3 && i != 4) continue;  // Att2, Att3, Rel2, Rel3 do nothing with no time
        t += (t.empty() ? "" : ", ") + std::string(names[i]) + " " + seconds(s[3 + 2 * i]);
        if (!(amp && i == 6)) t += " to " + std::to_string(amp ? s[2 + 2 * i] : int(int8_t(s[2 + 2 * i]))) + "%";
    }
    static const char* loops[] = {"", "segment 1", "segment 2", "segment 3", "", "segment 1 both ways", "segment 2 both ways", "segment 3 both ways"};
    if (*loops[s[1] & 7])
        t += "; loops " + std::string(loops[s[1] & 7]) + (s[1] >> 3 ? ", " + std::to_string(s[1] >> 3) + " times" : " forever");
    return t;
}
std::string describeMod(const Mod& m, const uint8_t* s, const std::string& name) {
    std::string t = "  " + name + "  ";
    if (m.tag < 20) {
        static const char* modes[] = {"Normal", "Hold", "Repeat", "mode 3"};
        t += "trigger " + source(s[2]) + ", " + modes[s[3] & 3] + ", delay " + seconds(s[4]) + ", attack " + seconds(s[5]) + ", release " +
             seconds(s[7]);
    } else if (m.tag < 24) {
        static const char* phases[] = {"0", "90", "180", "270"};
        t += lookup(kShapes, std::size(kShapes), s[6]) + ", " + hertz(s[3]);
        if (s[2]) t += " to " + hertz(s[4]) + " by " + source(s[2]);
        t += ", phase " + std::string(phases[s[5] & 3]) + " degrees";
    } else if (m.tag < 28) {
        t += lookup(kFuns, std::size(kFuns), s[1]) + ", a " + source(s[2]) + ", b " + source(s[3]);
    } else {
        t += envelope(s, false);
    }
    return t;
}

std::string note(int n) {
    static const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return names[n % 12] + std::to_string(n / 12 - 1);
}
const char* const kVelocities[] = {"ppp", "pp", "p", "mp", "mf", "f", "ff", "fff"};

}  // namespace

std::string describeProgram(const uint8_t* m, size_t size) {
    if (!isProgramAnswer(m, size)) return "The K2000 did not answer as expected.";
    const int id = m[7] << 7 | m[8];
    if (m[4] == 3) {
        static const char* why[] = {"", "it is being edited", "of a checksum error", "the number is out of range", "there is no such program", "memory is full"};
        const int code = size > 15 ? m[15] : 0;
        return "The K2000 did not send program " + std::to_string(id) + (code > 0 && code < 6 ? std::string(": ") + why[code] : "") + ".";
    }
    // WRITE: type and id, size (3), 0, the name ending in 0, the form, the data in nibbles, a checksum, F7.
    size_t p = 13;
    std::string name;
    while (p < size && m[p]) name += char(m[p++]);
    p += 2;  // the name's 0, the form
    if (p + 2 > size || (size - 2 - p) % 2) return "The program's data is cut short.";
    std::vector<uint8_t> d((size - 2 - p) / 2);
    uint8_t sum = 0;
    for (size_t i = 0; i < d.size(); ++i) {
        d[i] = uint8_t(m[p + 2 * i] << 4 | m[p + 2 * i + 1]);
        sum = uint8_t(sum + m[p + 2 * i] + m[p + 2 * i + 1]);
    }
    if ((sum & 127) != m[size - 2]) return "The program came with a wrong checksum.";
    // 48 bytes for the program, 224 for each layer, a zero word; each segment is its tag and then its bytes.
    const int layers = d.size() > 2 ? d[2] : 0;
    if (d.size() != 48 + 224 * size_t(layers) + 2 || d[0] != 8) return "The program is in a form this view doesn't know.";
    const auto s8 = [](uint8_t v) { return int(int8_t(v)); };
    const uint8_t* pgm = &d[0];  // byte n of a segment is seg[n]
    const uint8_t* fx = &d[48 - 8];

    char line[160];
    std::string out;
    const auto add = [&](const char* text) { out += text; out += '\n'; };
    std::snprintf(line, sizeof line, "Program %d  %s  (%d layer%s)", id, name.c_str(), layers, layers == 1 ? "" : "s");
    add(line);
    const char* effect = named(kEffects, std::size(kEffects), fx[2]);
    const int effectId = fx[2] < 38 ? fx[2] : (fx[2] - 8) % 10 + 10 * ((fx[2] - 28) - (fx[2] - 8) % 10);
    std::snprintf(line, sizeof line, "Effect %d %s, wet/dry %d%%", effectId, effect ? effect : "", fx[3]);
    add(line);
    const int bend = cents(s8(pgm[4]));
    std::snprintf(line, sizeof line, "Bend range %+dct   Mono %s   Portamento %s   Globals %s", bend, pgm[3] & 1 ? "On" : "Off",
                  pgm[3] & 2 ? "On" : "Off", pgm[3] & 4 ? "On" : "Off");
    add(line);

    // Who uses what, layer by layer; the layers' uses of the global modulators count for the program.
    const bool globalsOn = pgm[3] & 4;
    std::vector<Uses> layerUses(static_cast<size_t>(layers));
    Uses programUses;
    use(programUses, pgm[6], "Effect mix");
    use(programUses, pgm[9], "Effect");
    use(programUses, pgm[13], "Effect");
    for (int l = 0; l < layers; ++l) {
        const uint8_t* at = &d[48 + 224 * size_t(l)];
        const auto seg = [at](int tag) { return segment(at, tag); };
        Uses& u = layerUses[size_t(l)];
        const uint8_t *lyr = seg(9), *cal = seg(64), *ctl = seg(32);
        use(u, lyr[7], "Enable");
        use(u, lyr[12], "Delay");
        use(u, lyr[15], "Crossfade");
        use(u, cal[15], "Alt start");
        for (int b : {22, 24, 27}) use(u, cal[b], "Pitch");
        for (int b : {6, 10, 14}) use(u, ctl[b], "AmpEnv");
        const uint8_t starts = cal[30] < 32 ? kStarts[cal[30]] : 0;
        for (int f = 1; f <= 4; ++f)
            if (starts >> (f - 1) & 1)
                for (int b : {6, 8, 11}) use(u, seg(79 + f)[b], "F" + std::to_string(f));
        spread(u, seg, false, globalsOn);
        for (const auto& [src, who] : u)
            if (src >= 38 && src <= 42)
                for (const auto& w : who) use(programUses, src, "L" + std::to_string(l + 1) + " " + w);
    }
    if (globalsOn) {
        spread(programUses, [&](int tag) { return globalSegment(pgm, tag); }, true, true);
        for (const auto& mod : kMods)
            if (mod.global && (programUses.count(mod.global) || (mod.globalPhase && programUses.count(mod.globalPhase))))
                add((describeMod(mod, globalSegment(pgm, mod.tag), "G" + std::string(mod.name)) + "  (for " +
                     users(programUses, mod.global, mod.globalPhase) + ")").c_str());
    }

    for (int l = 0; l < layers; ++l) {
        const uint8_t* at = &d[48 + 224 * size_t(l)];
        const auto seg = [at](int tag) { return segment(at, tag); };
        const uint8_t *lyr = seg(9), *cal = seg(64), *f4 = seg(83);
        add("");
        std::snprintf(line, sizeof line, "Layer %d   keys %s to %s   velocity %s to %s", l + 1, note(lyr[4]).c_str(), note(lyr[5]).c_str(),
                      kVelocities[lyr[6] >> 3 & 7], kVelocities[7 - (lyr[6] & 7)]);
        add(line);
        const int alg = cal[30], timbre = s8(cal[16]);  // Transpose and Coarse are stored without Timbre shift
        if (alg < 26) {  // 26 to 31 make their own tone
            const auto keymap = [&](int n) {
                const char* k = named(kKeymaps, std::size(kKeymaps), n);
                return std::to_string(n) + (k ? std::string(" ") + k : "");
            };
            std::string km = "  Keymap " + keymap(cal[12] << 8 | cal[13]);
            if (lyr[9] & 32) km += ", second keymap " + keymap(cal[8] << 8 | cal[9]);
            std::snprintf(line, sizeof line, "   transpose %+dST", s8(cal[2]) + timbre);
            add((km + line).c_str());
        }
        std::snprintf(line, sizeof line, "  Pitch coarse %+dST, fine %+dct", s8(cal[18]) - timbre, s8(cal[19]));
        add(line);
        std::string dsp = "  Algorithm " + std::to_string(alg) + ":";
        const uint8_t starts = alg < 32 ? kStarts[alg] : 0;
        for (int b = 1; b <= 4; ++b)
            if (starts >> (b - 1) & 1) dsp += "  F" + std::to_string(b) + " " + functionName(seg(79 + b)[1]);
        add(dsp.c_str());
        static const char* gains[] = {"+30", "+24", "+18", "+12", "+6", "0", "-6", "-12"};
        const int pan = s8(uint8_t(f4[15] & 0xF0)) >> 4;
        const std::string where = pan ? (pan < 0 ? "left " : "right ") + std::to_string(pan < 0 ? -pan : pan) : "centre";
        std::snprintf(line, sizeof line, "  Output %c, pan %s, gain %sdB", "ABCD"[f4[14] >> 3 & 3], where.c_str(), gains[f4[14] & 7]);
        add(line);
        const uint8_t *ctl = seg(32), *amp = seg(33);
        add(ctl[2] & 1 ? "  AmpEnv  Natural (the sample's own envelope)" : ("  AmpEnv  " + envelope(amp, true)).c_str());
        const Uses& u = layerUses[size_t(l)];
        for (const auto& mod : kMods)
            if (!(globalsOn && mod.global) && (u.count(mod.src) || (mod.phase && u.count(mod.phase))))
                add((describeMod(mod, seg(mod.tag), mod.name) + "  (for " + users(u, mod.src, mod.phase) + ")").c_str());
    }
    return out;
}

}  // namespace k2::app
