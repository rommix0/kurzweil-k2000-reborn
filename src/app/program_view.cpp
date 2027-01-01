#include "app/program_view.h"

#include <cstdio>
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

// The instrument's cents for the pitch bend range ('ct' scale): the value for 0 to 123, mirrored below 0.
int cents(int raw) {
    static const int runs[][2] = {{1, 20}, {2, 15}, {5, 10}, {10, 10}, {20, 10}, {50, 12}, {100, 40}, {300, 1}, {200, 1}, {500, 2}, {200, 1}, {500, 1}};
    int v = 0, n = raw < 0 ? -raw : raw;
    for (const auto& r : runs)
        for (int i = 0; i < r[1] && n > 0; ++i, --n) v += r[0];
    return raw < 0 ? -v : v;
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

    for (int l = 0; l < layers; ++l) {
        const uint8_t* at = &d[48 + 224 * size_t(l)];
        const auto seg = [&](int tag) -> const uint8_t* {  // the layer's segments are always there, in this order
            static const int order[][2] = {{9, 15}, {16, 7}, {17, 7}, {24, 3}, {25, 3}, {20, 7}, {21, 7}, {26, 3}, {27, 3},
                                           {32, 15}, {33, 15}, {34, 15}, {35, 15}, {64, 31}, {80, 15}, {81, 15}, {82, 15}, {83, 15}};
            const uint8_t* q = at;
            for (const auto& o : order) {
                if (o[0] == tag) return q;
                q += 1 + o[1];
            }
            return nullptr;
        };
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
    }
    return out;
}

}  // namespace k2::app
