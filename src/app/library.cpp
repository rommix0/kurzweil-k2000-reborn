#include "app/library.h"

#include <algorithm>
#include <cctype>

namespace k2::app {

namespace {
constexpr uint64_t kMs = 16000;
}

std::unique_ptr<Library> Library::create(const Roms& roms, std::string& err) {
    auto m = Machine::create(roms, err);
    return m ? std::unique_ptr<Library>(new Library(std::move(m))) : nullptr;
}

bool Library::start(const std::vector<uint8_t>& ram) {
    if (!machine_->setRam(ram)) return false;
    machine_->powerOn();
    for (int i = 0; machine_->screen().find("ProgramMode") == std::string::npos; ++i) {
        if (i == 200) return false;
        machine_->run(100 * kMs);
    }
    machine_->run(500 * kMs);
    for (uint8_t b; machine_->midiOut(b);) {}
    return true;
}

bool Library::ask(const sysex::Bytes& message, const std::function<bool(const sysex::Answer&)>& use) {
    if (!machine_->midi(message.data(), int(message.size()))) return false;
    bool end = false;
    for (int quiet = 0; !end && quiet < 3000; ++quiet) {
        machine_->run(kMs);
        for (uint8_t b; machine_->midiOut(b);)
            split_.feed(b, [&](const uint8_t* d, int size) {
                sysex::Answer a;
                if (end || !sysex::parse(d, size, a)) return;
                quiet = 0;
                end = use(a);
            });
    }
    return end;
}

bool Library::bank(int type, int n, std::vector<LibraryEntry>& out) {
    // An Info for each object of the bank, in RAM and ROM, and then EndOfBank.
    return ask({0xF0, 0x07, 0x00, 0x78, sysex::DirBank, uint8_t(type >> 7), uint8_t(type & 127), uint8_t(n), 0, 0xF7}, [&](const sysex::Answer& a) {
        if (a.object != type) return false;
        if (a.type == sysex::Info && a.id > 0 && a.size > 0) out.push_back({a.id, a.name, a.inRam});
        return a.type == sysex::EndOfBank;
    });
}

bool Library::read(int type, int id, LibraryEntry& about, std::vector<uint8_t>& data) {
    constexpr int kPart = 256;
    int size = 0;
    data.clear();
    if (!ask(sysex::ask(sysex::Dir, type, id), [&](const sysex::Answer& a) {
            if (a.type != sysex::Info || a.object != type || a.id != id) return false;
            about = {id, a.name, a.inRam};
            size = a.size;
            return true;
        }) || !size) return false;
    for (int at = 0; at < size; at += kPart) {
        const int n = std::min(kPart, size - at);
        if (!ask(sysex::dump(type, id, at, n), [&](const sysex::Answer& a) {
                if (a.type != sysex::Load || a.object != type || a.id != id || a.offset != at || a.size != n) return false;
                data.insert(data.end(), a.data.begin(), a.data.end());
                return true;
            })) return false;
    }
    if (type == sysex::kProgram && size % 224 == 48) data.insert(data.end(), 2, uint8_t(0));  // the end, which the size leaves out
    return true;
}

// Where each OS keeps them, found by comparing the RAM after choosing channels and programs and after a change in the
// program editor: the chosen channel, the program of channel 0 and the step to the next channel, the editor's "changed".
namespace {
struct Layout {
    size_t channel, programs, step, changed;
};
Layout layoutOf(const std::string& os) {
    const std::string v = os.substr(0, 4);
    if (v == "1.0C") return {0x0CC4, 0x6E00, 298, 0x0E30};
    if (v == "3.54") return {0x0CC6, 0x7960, 310, 0x0E36};
    if (v == "3.01") return {0x0CC6, 0x78D8, 308, 0x0E32};
    if (v == "2.08" || v == "2.07") return {0x0CC8, 0x73F0, 300, 0x0E34};
    return {0x0CC6, 0x7B58, 310, 0x0E7E};  // 3.87C and 3.87J
}
}  // namespace

int programOn(const Machine& m, const std::string& os, int channel) {
    const Layout l = layoutOf(os);
    const size_t at = l.programs + size_t(channel) * l.step;
    return m.ramByte(at) << 8 | m.ramByte(at + 1);
}

bool chosen(const Machine& m, const std::string& os, Chosen& out) {
    out.channel = m.ramByte(layoutOf(os).channel);
    if (out.channel > 15) return false;
    out.program = programOn(m, os, out.channel);
    return out.program < 1000;  // 0: None, as v1.0C has it on most channels at first
}

// 0 when an editor opens, 1 from the first change on, also back to the old value: then the OS asks on Exit.
bool changedInEditor(const Machine& m, const std::string& os) { return m.ramByte(layoutOf(os).changed) != 0; }

Sound soundOf(const std::string& name) {
    std::string s = " ";  // words between spaces, in small letters
    for (const char c : name) s += std::isalnum(uint8_t(c)) ? char(std::tolower(uint8_t(c))) : ' ';
    s += ' ';
    struct Rule {
        const char* part;
        Sound sound;
    };
    using S = Sound;
    // The first that is in the name counts, so what is special comes before what is general.
    static constexpr Rule rules[] = {
        {"strght mute", S::Brass}, {"stratosphere", S::Other}, {"clav o bass", S::Bass}, {"arco bass", S::Strings}, {"metal garden", S::Drums},
        {"drumcorp", S::Drums}, {"drum corp", S::Drums}, {"drumbar", S::Organ}, {"drawbar", S::Organ}, {" organ rimba", S::Bells}, {"organarimba", S::Bells}, {"toy piano", S::Bells},
        {"bass drum", S::Drums}, {"steel dri", S::Bells}, {"church bell", S::Bells}, {"pipes", S::Organ}, {"kurz d pipe", S::Organ}, {"organ", S::Organ}, {"hammond", S::Organ}, {"offertory", S::Organ}, {"cheeze", S::Organ}, {"b 200", S::Organ}, {"rad rotor", S::Organ}, {"rotating b", S::Organ},
        {"touch orch", S::Orchestra}, {"touch stringorch", S::Strings}, {"orchestral perc", S::Drums}, {"orch perc", S::Drums}, {"jazz quartet", S::Other}, {"rock quartet", S::Other}, {"jazz band", S::Brass}, {"lab band", S::Brass}, {"big band", S::Brass}, {"rock band", S::Guitar},
        {"bassoon", S::Winds}, {"bass horn", S::Brass}, {"english", S::Winds}, {"horn flute", S::Orchestra}, {"horns w", S::Orchestra}, {"oboe flute", S::Orchestra}, {"flute slo str", S::Orchestra}, {"brass horn", S::Brass},
        {"kettle", S::Drums}, {"timpani", S::Drums}, {"glockenspiel", S::Bells}, {"xylophone", S::Bells}, {"dbl bass", S::Strings}, {"bass string", S::Strings}, {"double bass", S::Strings},
        {"pno str", S::Piano}, {"slostrings", S::Piano}, {"piano", S::Piano}, {" pno", S::Piano}, {" e p", S::Piano}, {" ep ", S::Piano}, {"e pno", S::Piano}, {"grand strings", S::Strings}, {"grand", S::Piano}, {"honky", S::Piano}, {"clav ", S::Piano}, {"klav", S::Piano}, {" clav", S::Piano}, {"releaseclav", S::Piano}, {"klakran", S::Piano}, {"chord ", S::Piano}, {"vintage keez", S::Piano}, {"brightpiano", S::Piano}, {"dynamicpiano", S::Piano}, {"nickel odeon", S::Piano},
        {"bassett", S::Winds}, {"brassett", S::Winds}, {"two live bass", S::Bass}, {"ripper", S::Bass}, {"no frets", S::Bass}, {"fretless", S::Bass}, {"stand up", S::Bass}, {"bass", S::Bass},
        {"violin", S::Strings}, {"viola ", S::Strings}, {"cello", S::Strings}, {"pizz", S::Strings}, {"strings", S::Strings}, {"strngs", S::Strings}, {"strg", S::Strings}, {"string ens", S::Strings}, {"chamber section", S::Strings}, {"touchstring", S::Strings}, {"stereo slo str", S::Strings}, {"fast str", S::Strings}, {"med str", S::Strings}, {"classical str", S::Strings}, {"ensemble", S::Strings}, {"solina", S::Strings}, {"mellostr", S::Strings},
        {"12 str", S::Guitar}, {"gtr", S::Guitar}, {"guitar", S::Guitar}, {"strat", S::Guitar}, {"strum", S::Guitar}, {"nylon", S::Guitar}, {"tele ", S::Guitar}, {"phleetwood", S::Guitar}, {"pedal steel", S::Guitar}, {"axe ", S::Guitar}, {"dist harmonics", S::Guitar}, {"kotolin", S::Guitar}, {"koto", S::Guitar}, {"cee tuar", S::Guitar}, {"sweetar", S::Guitar}, {"ravitar", S::Guitar}, {"heavee metal", S::Guitar}, {"hammeron ", S::Guitar}, {"harp on", S::Guitar}, {" harp", S::Orchestra}, {"instaharp", S::Orchestra}, {"kit ", S::Drums}, {"kit1", S::Drums},
        {"trumpet", S::Brass}, {"trump", S::Brass}, {" trp", S::Brass}, {" trmp", S::Brass}, {"trombone", S::Brass}, {" bone", S::Brass}, {"tuba", S::Brass}, {"horn", S::Brass}, {"brass", S::Brass}, {"brazz", S::Brass}, {"braz", S::Brass}, {"muted", S::Brass}, {"harmon section", S::Brass}, {"fanfare", S::Brass},
        {"sax", S::Winds}, {"alto ", S::Winds}, {"tenor", S::Winds}, {"bari ", S::Winds}, {"flute", S::Winds}, {"oboe", S::Winds}, {"clarinet", S::Winds}, {"klarinet", S::Winds}, {"piccolo", S::Winds}, {"reed", S::Winds}, {"wind ", S::Winds}, {"winds", S::Winds}, {"shaku", S::Winds}, {"flutters", S::Winds}, {"kordian", S::Winds}, {"harmonica", S::Winds}, {"chiff", S::Winds},
        {"orch", S::Orchestra}, {"total cntrl", S::Orchestra},
        {"choir", S::Voices}, {"voice", S::Voices}, {" vox", S::Voices}, {"voce", S::Voices}, {"vocal", S::Voices}, {"choral", S::Voices}, {"chorale", S::Voices}, {"enya", S::Voices}, {"angel", S::Voices},
        {"bell", S::Bells}, {"chime", S::Bells}, {"celesta", S::Bells}, {"marimba", S::Bells}, {"rimba", S::Bells}, {"multimba", S::Bells}, {"mbira", S::Bells}, {"mallet", S::Bells}, {"wood bars", S::Bells}, {"vibra", S::Bells}, {"dualimba", S::Bells}, {"glass", S::Bells}, {"balin", S::Bells}, {"gong", S::Bells}, {"mark tree", S::Bells}, {"dulcimer", S::Bells},
        {"kit", S::Drums}, {"drum", S::Drums}, {"perc", S::Drums}, {"beat box", S::Drums}, {"traps", S::Drums}, {"stomper", S::Drums}, {"click ", S::Drums}, {"cymbal", S::Drums}, {"conga", S::Drums}, {"jam ", S::Drums}, {"loop", S::Drums}, {"garage metal", S::Drums}, {"distorto set", S::Drums}, {"industry set", S::Drums}, {"rhythm", S::Drums}, {"steel ghatam", S::Drums}, {"log gate", S::Drums},
        {"lead", S::Synth}, {"synth", S::Synth}, {"saw", S::Synth}, {"square", S::Synth}, {"pulse", S::Synth}, {"sync", S::Synth}, {"moog", S::Synth}, {"mogue", S::Synth}, {"prophet", S::Synth}, {"odyssey", S::Synth}, {"arp ", S::Synth}, {"juno", S::Synth}, {"jupiter", S::Synth}, {"matrix", S::Synth}, {"obx", S::Synth}, {"oh bee", S::Synth}, {"ppg", S::Synth}, {"modular", S::Synth}, {"analog", S::Synth}, {"stack", S::Synth}, {"comp ", S::Synth}, {"rezo", S::Synth}, {" rez", S::Synth}, {"pwm", S::Synth}, {"mini ", S::Synth}, {"digi", S::Synth}, {"k synn", S::Synth}, {"buzz", S::Synth}, {"poly", S::Synth},
    };
    for (const auto& r : rules)
        if (s.find(r.part) != std::string::npos) return r.sound;
    return Sound::Other;
}

}  // namespace k2::app
