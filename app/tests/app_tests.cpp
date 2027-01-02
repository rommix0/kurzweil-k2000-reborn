// The plugin without a window. Settings and memory files go to a folder of their own, never to the user's.
#include <atomic>
#include <functional>
#include <random>
#include <thread>
#ifdef _WIN32
#include <share.h>
#endif

#include "FlatButton.h"
#include "Panel.h"
#include "Processor.h"
#include "app/rom_id.h"
#include "check.h"
#include "k2_firmware.h"
#include "sample_file.h"

namespace {

constexpr const char* kNew = "3.87C-1.2TS";

// Which ROM a file is, whatever its name; empty: none.
juce::String romIn(const juce::File& file) {
    const char* name = k2::app::romName(readFile(file.getFullPathName().toStdString()));
    return name ? name : "";
}

// Both OS versions with setup ROM v1.2TS; the other setup ROMs have tests of their own.
const juce::File& bothRoms() {
    static const struct Copy {
        const juce::File dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("k2_app_roms_" + juce::Uuid().toString());
        Copy() {
            dir.createDirectory();
            for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false))
                if (const auto n = romIn(r); !n.startsWith("su1") && !n.startsWith("su3") && !n.startsWith("su4") && !n.startsWith("su6") && !n.startsWith("suvx") && !n.startsWith("rm"))
                    r.copyFileTo(dir.getChildFile(r.getFileName()));  // by content: they can have any name
        }
        ~Copy() { dir.deleteRecursively(); }
    } copy;
    return copy.dir;
}

// A fresh settings folder, thrown away at the end. ready: with the ROM folder chosen and factory memory made.
struct Folder {
    explicit Folder(bool ready = true)
        : dir(juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("k2_app_tests_" + juce::Uuid().toString())) {
        dir.createDirectory();
#ifdef _WIN32
        _putenv_s("K2_SETTINGS_DIR", dir.getFullPathName().toRawUTF8());
#else
        setenv("K2_SETTINGS_DIR", dir.getFullPathName().toRawUTF8(), 1);
#endif
        if (!ready) return;
        dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"romFolder\" val=\"" + bothRoms().getFullPathName() + "\"/></PROPERTIES>");
        factories();
    }
    void factories() {
        dir.getChildFile("factory-1.0C.nv").replaceWithData(savedRam().data(), savedRam().size());
        dir.getChildFile("factory-3.87C-1.2TS.nv").replaceWithData(savedRam387().data(), savedRam387().size());
    }
    ~Folder() { dir.deleteRecursively(); }
    juce::File dir;
};

bool noRoms() {
    if (!savedRam().empty()) return false;
    std::puts("  skip: no ROMs");
    return true;
}

using Event = std::pair<int, juce::MidiMessage>;  // block, message

// Plays blocks; returns every sample of every channel, one after the other.
std::vector<float> play(juce::AudioProcessor& p, int blocks, const std::vector<Event>& events = {}, int size = 480) {
    juce::AudioBuffer<float> audio(p.getTotalNumOutputChannels(), size);
    juce::MidiBuffer midi;
    std::vector<float> all;
    for (int b = 0; b < blocks; ++b) {
        if (b % 10 == 9) juce::Thread::sleep(1);  // a real callback leaves gaps too
        midi.clear();
        for (const auto& e : events)
            if (e.first == b) midi.addEvent(e.second, 0);
        const juce::ScopedLock lock(p.getCallbackLock());
        p.processBlock(audio, midi);
        for (int c = 0; c < audio.getNumChannels(); ++c) all.insert(all.end(), audio.getReadPointer(c), audio.getReadPointer(c) + size);
    }
    return all;
}

float loudest(const std::vector<float>& v) {
    float most = 0;
    for (float x : v) most = std::max(most, std::abs(x));
    return most;
}

std::string screen(K2Processor& p) {
    std::string s;
    p.withEngine([&](k2::app::Engine& e) { s = e.machine().screen(); });
    return s;
}
bool started(K2Processor& p) { return p.withEngine([](k2::app::Engine&) {}); }

// The program's line on the page. The standalone app boots on the screen, so this first plays until the list is there
// (at most 10 s): the page comes before its list.
std::string chosen(K2Processor& p) {
    const auto line = [&] { return screen(p).substr(3 * 41 + 20, 20); };
    for (int i = 0; i < 100 && started(p); ++i) {
        if (screen(p).find("ProgramMode") != std::string::npos && line() != std::string(20, ' ')) break;
        play(p, 10);
    }
    return line();
}

juce::MidiMessage note(bool on, int key = 60) { return on ? juce::MidiMessage::noteOn(1, key, juce::uint8(100)) : juce::MidiMessage::noteOff(1, key); }

juce::MemoryBlock stateOf(juce::AudioProcessor& p) {
    juce::MemoryBlock b;
    p.getStateInformation(b);
    return b;
}
juce::String memoryIn(const juce::MemoryBlock& state) {
    const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    const auto* m = xml ? xml->getChildByName("MEMORY") : nullptr;
    return m ? m->getStringAttribute("os") + ":" + m->getAllSubText() : juce::String();
}
juce::MemoryBlock withMemory(const juce::MemoryBlock& state, const std::function<void(juce::XmlElement&)>& change) {
    auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
    change(*xml->getChildByName("MEMORY"));
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary(*xml, b);
    return b;
}
void load(juce::AudioProcessor& p, const juce::MemoryBlock& state) { p.setStateInformation(state.getData(), int(state.getSize())); }

void set(K2Processor& p, const char* id, float v) { p.params().getParameter(id)->setValueNotifyingHost(v); }
float get(K2Processor& p, const char* id) { return p.params().getParameter(id)->getValue(); }

bool waitUntil(const std::function<bool()>& done, int ms) {
    for (const auto end = juce::Time::getMillisecondCounter() + juce::uint32(ms); juce::Time::getMillisecondCounter() < end;) {
        if (done()) return true;
        juce::Thread::sleep(20);
    }
    return done();
}

}  // namespace

namespace {

// A ROM folder with the files of one version only.
juce::File romsOf(const Folder& f, const juce::String& os) {
    const auto dir = f.dir.getChildFile("roms " + os);
    dir.createDirectory();
    for (const auto& r : bothRoms().findChildFiles(juce::File::findFiles, false))
        if (const auto n = r.getFileName(); !(os == "1.0C" ? n.startsWith("eng") && !n.startsWith("eng_") : n.startsWith("eng_")))
            r.copyFileTo(dir.getChildFile(n));  // for v1.0C no other engine ROMs
    return dir;
}
void useRoms(const Folder& f, const juce::File& dir) {
    f.dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"romFolder\" val=\"" + dir.getFullPathName() + "\"/></PROPERTIES>");
}

void press(K2Processor& p, Button b, int blocks = 20) {
    for (int down : {1, 0}) {
        p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(b), int16_t(down)}); });
        play(p, down ? 10 : blocks);
    }
}
bool shows(K2Processor& p, const char* text, int seconds = 10) {
    for (int i = 0; i < seconds * 10; ++i) {
        if (screen(p).find(text) != std::string::npos) return true;
        play(p, 10);
    }
    std::printf("  no \"%s\":\n%s", text, screen(p).c_str());
    return false;
}
// Until the OS is in Program mode with its list: the standalone app boots on the screen, as the K2000 does.
bool ready(K2Processor& p) { return waitUntil([&] { return started(p); }, 60000) && chosen(p) != std::string(20, ' '); }
void toDrive(K2Processor& p, int clicks) {  // on the Disk page of v3.87C: 0 floppy, 1 and 2 SCSI 0 and 1
    press(p, Button::Disk);
    if (clicks) p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Wheel, 0, int16_t(clicks)}); });
    play(p, 170);
}
void loadFirst(K2Processor& p, const char* name) {
    press(p, Button::Soft2);
    CHECK(shows(p, name));
    press(p, Button::Soft5);
    CHECK(shows(p, "Load this file as:"));
    press(p, Button::Soft5);
    CHECK(shows(p, "Append"));
    press(p, Button::Soft5);
    CHECK(shows(p, "DiskMode", 30));
    play(p, 100);
}
void program200(K2Processor& p) {
    press(p, Button::Program);
    for (Button b : {Button::Digit2, Button::Digit0, Button::Digit0, Button::Enter}) press(p, b);
    play(p, 50);
}
float sound(K2Processor& p, int key = 60) {
    play(p, 50, {{0, note(true, key)}});  // the first one after power-on is louder: the effects unit is still settling
    play(p, 100, {{0, note(false, key)}});
    const float peak = loudest(play(p, 50, {{0, note(true, key)}}));
    play(p, 100, {{0, note(false, key)}});
    return peak;
}
juce::File write(const Folder& f, const char* name, const std::vector<uint8_t>& data) {
    const auto file = f.dir.getChildFile(name);
    file.getParentDirectory().createDirectory();
    file.replaceWithData(data.data(), data.size());
    return file;
}
std::vector<uint8_t> disk(const std::vector<k2::app::DosFile>& files, uint32_t sectors = 0) {
    std::string err;
    return k2::app::dosDisk(files, sectors, err);
}
std::vector<uint8_t> read(const juce::File& f) { return readFile(f.getFullPathName().toStdString()); }

}  // namespace

TEST(app_parameters) {
    Folder f(false);
    K2Processor p(false);
    juce::StringArray ids;
    for (auto* x : p.getParameters()) ids.add(dynamic_cast<juce::AudioProcessorParameterWithID*>(x)->paramID);
    CHECK(ids.joinIntoString(" ") == "volume pitchWheel modWheel dataSlider pressure controlPedal footSwitch1 footSwitch2 boost");
    CHECK(std::abs(get(p, "boost") - 1 / 3.f) < 1e-6f);  // +6 dB
    CHECK(std::abs(get(p, "volume") - .8f) < 1e-6f && get(p, "pitchWheel") == .5f);
    for (int i = 2; i < 8; ++i) CHECK(p.getParameters()[i]->getValue() == 0);
}

TEST(app_buses) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    CHECK_EQ(p.getBusCount(false), 5);
    CHECK_EQ(p.getTotalNumOutputChannels(), 2);
    auto layout = p.getBusesLayout();
    layout.outputBuses.set(1, juce::AudioChannelSet::stereo());
    layout.outputBuses.set(3, juce::AudioChannelSet::stereo());
    CHECK(p.setBusesLayout(layout));
    CHECK_EQ(p.getTotalNumOutputChannels(), 6);
    p.prepareToPlay(48000, 480);
    for (int bus : {2, 4}) layout.outputBuses.set(bus, juce::AudioChannelSet::stereo());
    CHECK(p.setBusesLayout(layout));
    p.prepareToPlay(48000, 480);
    set(p, "volume", .5f);
    play(p, 4);
    const auto all = play(p, 50, {{0, note(true)}});
    double wrong = 0, loud[5] = {};
    for (size_t b = 1; b < 50; ++b)
        for (size_t i = 0; i < 480; ++i) {
            const float* x = &all[b * 10 * 480 + i];
            double sum = 0;
            for (size_t bus = 1; bus < 5; ++bus) {
                sum += double(x[bus * 2 * 480]);
                loud[bus] = std::max(loud[bus], std::abs(double(x[bus * 2 * 480])));
            }
            wrong = std::max(wrong, std::abs(double(x[0]) - sum / 8));  // Mix is all pairs, 6 dB up
        }
    std::printf("  A %g, B %g, C %g, D %g; the mix is off by %g\n", loud[1], loud[2], loud[3], loud[4], wrong);
    CHECK(loud[1] > .01 && wrong < 1e-6);
    layout.outputBuses.set(0, juce::AudioChannelSet::mono());
    CHECK(!p.checkBusesLayoutSupported(layout));
}

TEST(app_first_start) {
    if (noRoms()) return;
    Folder f(false);
    K2Processor p(false);
    auto t = juce::Time::getMillisecondCounter();
    p.prepareToPlay(44100, 512);
    CHECK(!started(p) && p.message().contains("ROM"));
    CHECK(loudest(play(p, 5, {{0, note(true)}})) == 0);
    juce::String err;
    CHECK(!p.setRomFolder(f.dir, err) && err.contains("eng_hi") && err.contains("fx"));
    CHECK(p.setRomFolder(bothRoms(), err));
    CHECK(juce::Time::getMillisecondCounter() - t < 1000);
    CHECK(p.message().contains("First start"));
    CHECK(waitUntil([&] { return started(p); }, 30000));
    CHECK(p.message().isEmpty() && f.dir.getChildFile("factory-3.87C-1.2TS.nv").getSize() == 0x102000);
    CHECK(loudest(play(p, 50, {{0, note(true)}})) > .003f);
    t = juce::Time::getMillisecondCounter();
    K2Processor again(false);
    again.prepareToPlay(44100, 512);
    CHECK(started(again) && juce::Time::getMillisecondCounter() - t < 2000);
}

TEST(app_rom_names_dont_matter) {
    if (noRoms()) return;
    Folder f(false);
    const auto roms = f.dir.getChildFile("some/where");
    roms.createDirectory();
    int n = 0;
    for (const auto& r : bothRoms().findChildFiles(juce::File::findFiles, false)) r.copyFileTo(roms.getChildFile("x" + juce::String(++n)));
    K2Processor p(false);
    juce::String err;
    CHECK(p.setRomFolder(roms.getParentDirectory(), err));
}

TEST(app_state_round_trip) {
    if (noRoms()) return;
    Folder f;
    K2Processor a(false), b(false);
    a.prepareToPlay(48000, 480);
    set(a, "modWheel", .5f);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 84)}, {0, juce::MidiMessage::programChange(10, 25)}});
    CHECK_EQ(std::atoi(chosen(a).c_str()), 84);
    const auto state = stateOf(a);
    std::printf("  %d bytes\n", int(state.getSize()));
    b.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(b).c_str()), 1);
    load(b, state);
    play(b, 50);
    CHECK(chosen(b) == chosen(a));
    CHECK(std::abs(get(b, "modWheel") - .5f) < 1e-6);
    for (int i = 0; i < 9; ++i) {
        for (int down : {1, 0}) b.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(Button::ChanUp), int16_t(down)}); });
        play(b, 30);
    }
    CHECK(screen(b).find("Channel:10") != std::string::npos && std::atoi(chosen(b).c_str()) == 25);
}

TEST(app_state_that_cannot_be_used) {  // saved again, the memory is the same, letter for letter
    if (noRoms()) return;
    Folder f;
    K2Processor a(false);
    a.prepareToPlay(48000, 480);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    const auto good = stateOf(a);
    CHECK(memoryIn(good).startsWith("3.87C-1.2TS:") && memoryIn(good).length() > 1000);
    {
        Folder empty(false);
        K2Processor b(false);
        load(b, good);
        CHECK(!started(b) && b.message().contains("ROM"));
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        b.prepareToPlay(48000, 480);
        CHECK(memoryIn(stateOf(b)) == memoryIn(good));
        juce::String err;
        CHECK(b.setRomFolder(bothRoms(), err));  // now the project's memory is used, not the factory's
        CHECK(waitUntil([&] { return started(b); }, 30000));
        play(b, 10);
        CHECK(b.message().isEmpty() && std::atoi(chosen(b).c_str()) == 84);
    }
    const Folder again;
    const auto other = withMemory(good, [](juce::XmlElement& m) { m.setAttribute("os", "9.99"); });
    const auto cut = withMemory(good, [](juce::XmlElement& m) {
        const auto text = m.getAllSubText();
        m.deleteAllTextElements();
        m.addTextElement(text.substring(0, text.length() / 2));
    });
    const auto junk = withMemory(good, [](juce::XmlElement& m) {
        m.deleteAllTextElements();
        m.addTextElement("not base64 at all!");
    });
    for (const auto& state : {other, cut, junk}) {
        K2Processor b(false);
        load(b, state);
        b.prepareToPlay(48000, 480);
        CHECK(started(b) && b.message().contains("stays in the project"));
        play(b, 50, {{0, juce::MidiMessage::programChange(1, 3)}});
        CHECK(memoryIn(stateOf(b)) == memoryIn(state));
        b.restartMachine();
        CHECK(memoryIn(stateOf(b)) == memoryIn(state));
        b.eraseMemory();
        CHECK(started(b) && b.message().isEmpty() && memoryIn(stateOf(b)) != memoryIn(state));
        load(b, good);
        CHECK(b.message().isEmpty() && std::atoi(chosen(b).c_str()) == 84);
        load(b, juce::MemoryBlock("rubbish", 7));
        load(b, {});
        CHECK(std::atoi(chosen(b).c_str()) == 84);
    }
}

TEST(app_state_while_playing) {
    if (noRoms()) return;
    Folder f;
    std::vector<Event> events;
    for (int i = 0; i < 60; ++i) events.push_back({i * 16, note(i % 3 != 2, 48 + i / 3)});
    events.push_back({500, juce::MidiMessage::programChange(1, 9)});
    std::vector<float> audio[2];
    for (bool saving : {false, true}) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> stop{false};
        int saves = 0;
        std::thread saver([&] {
            for (; saving && !stop; ++saves) stateOf(p), juce::Thread::sleep(20);
        });
        audio[saving] = play(p, 1000, events);
        stop = true;
        saver.join();
        if (saving) std::printf("  %d saves\n", saves);
        CHECK(!saving || saves > 10);
    }
    CHECK(audio[0] == audio[1]);
}

TEST(app_state_order) {
    if (noRoms()) return;
    Folder f;
    K2Processor a(false);
    a.prepareToPlay(48000, 480);
    play(a, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
    const auto state = stateOf(a);
    K2Processor b(false);
    load(b, state);  // before prepareToPlay, and twice
    load(b, state);
    b.prepareToPlay(44100, 512);
    CHECK(chosen(b) == chosen(a) && loudest(play(b, 50, {{0, note(true)}})) > .003f);
    b.prepareToPlay(96000, 512);  // the note goes on, and stops on its key-up
    CHECK(loudest(play(b, 50)) > .003f);
    play(b, 1000, {{0, note(false)}});
    CHECK(loudest(play(b, 100)) < 1e-4f);
    play(b, 20, {{0, note(true)}});
    load(b, state);  // a held note is gone with the old machine
    CHECK(loudest(play(b, 300)) < 1e-4f);
}

TEST(app_odd_blocks) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(44100, 512);
    CHECK_EQ(p.getLatencySamples(), k2::app::Engine::latency(44100));
    for (int size : {1, 4096, 1024, 0, 513}) play(p, 5, {{0, note(true)}, {2, note(false)}}, size);
    CHECK(loudest(play(p, 20, {{0, note(true)}}, 1024)) > .003f);
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    midi.addEvent(note(false), 5000);  // behind the block's end
    audio.setSample(0, 0, 1.f);
    p.processBlockBypassed(audio, midi);
    CHECK(audio.getMagnitude(0, 512) == 0);
    play(p, 600);
    CHECK(loudest(play(p, 20)) < 1e-4f);
}

TEST(app_midi_out) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    set(p, "modWheel", 1);
    std::vector<juce::MidiMessage> out;
    juce::AudioBuffer<float> audio(2, 480);
    for (int i = 0; i < 20; ++i) {
        juce::MidiBuffer midi;
        midi.addEvent(note(true), 0);  // the DAW's own notes don't come back
        p.processBlock(audio, midi);
        for (const auto m : midi) out.push_back(m.getMessage());
    }
    CHECK(out.size() == 1 && out[0].isControllerOfType(1) && out[0].getControllerValue() == 127);
}

TEST(app_daw_clock) {
    if (noRoms()) return;
    struct Head : juce::AudioPlayHead {
        double at = 0;
        juce::Optional<PositionInfo> getPosition() const override {
            PositionInfo i;
            i.setIsPlaying(true);
            i.setPpqPosition(at);
            i.setBpm(120);
            return i;
        }
    } head;
    Folder f;
    std::string page[2];
    for (bool playing : {false, true}) {  // the K2000's sequencer, set to external clock, follows it: here only that it is sent and harmless
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        if (playing) p.setPlayHead(&head);
        juce::AudioBuffer<float> audio(2, 480);
        juce::MidiBuffer midi;
        for (int i = 0; i < 200; ++i, head.at += .02) p.processBlock(audio, midi);
        page[playing] = screen(p);
        p.setPlayHead(nullptr);
    }
    CHECK(page[0] == page[1] && !page[0].empty());
}

// The panel's MIDI light: what came in, without the clock and active sensing that some keyboards send all the time.
TEST(app_midi_light_counts) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(waitUntil([&] { return started(p); }, 60000));
    CHECK_EQ(p.midiIn(), 0u);
    play(p, 10, {{0, juce::MidiMessage::midiClock()}, {1, juce::MidiMessage(0xFE)}, {2, juce::MidiMessage::midiStart()}});
    CHECK_EQ(p.midiIn(), 0u);
    play(p, 10, {{0, note(true)}, {5, note(false)}, {6, juce::MidiMessage::controllerEvent(1, 7, 100)}});
    CHECK_EQ(p.midiIn(), 3u);
}

// The standalone app shows the K2000's own start: the VAST logo and the version. A DAW's plug-in starts ready to play.
TEST(app_standalone_boots_on_screen) {
    if (noRoms()) return;
    Folder f;
    K2Processor app(true), plugin(false);
    for (auto* p : {&app, &plugin}) {
        p->prepareToPlay(48000, 480);
        CHECK(waitUntil([&] { return started(*p); }, 60000));
    }
    CHECK(screen(plugin).find("ProgramMode") != std::string::npos);
    CHECK(screen(app).find("ProgramMode") == std::string::npos);
    CHECK(shows(app, "Version 3.87"));
    CHECK(ready(app));
}

TEST(app_memory_file) {
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-3.87C-1.2TS.nv");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(ready(p));  // a program change while it starts is lost, as on the K2000
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        CHECK(memoryIn(stateOf(p)).isEmpty());  // the file is its place
        CHECK(!file.exists());
    }
    CHECK_EQ(file.getSize(), 0x102000);
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
        p.eraseMemory();
        CHECK_EQ(std::atoi(chosen(p).c_str()), 1);
    }
    file.replaceWithText("short");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains(".old"));
    }
    CHECK(f.dir.getChildFile("memory-3.87C-1.2TS.nv.old").loadFileAsString() == "short" && file.getSize() == 0x102000);
}

TEST(app_memory_file_bad_with_samples) {  // the samples that belong to it are kept with it
    if (noRoms()) return;
    Folder f;
    f.dir.getChildFile("memory-3.87C-1.2TS.nv").replaceWithText("short");
    f.dir.getChildFile("samples-3.87C-1.2TS.nv").replaceWithText("the user's own samples");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains(".old"));
    }
    CHECK(f.dir.getChildFile("samples-3.87C-1.2TS.nv.old").loadFileAsString() == "the user's own samples");
}

TEST(app_erase_without_factory_file) {  // it is made again first; meanwhile the old memory must not be saved once more
    if (noRoms()) return;
    Folder f;
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(ready(p));  // a program change while it starts is lost, as on the K2000
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    }
    f.dir.getChildFile("factory-3.87C-1.2TS.nv").deleteFile();
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
    p.eraseMemory();
    CHECK(p.message().contains("First start"));
    for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    CHECK(waitUntil([&] { return p.message().isEmpty(); }, 300000));
    CHECK_EQ(std::atoi(chosen(p).c_str()), 1);
}

TEST(app_folder_chosen_in_another_instance) {
    if (noRoms()) return;
    Folder f(false);
    f.factories();
    K2Processor a(false), b(false);
    for (auto* p : {&a, &b}) p->prepareToPlay(48000, 480);
    b.timerCallback();
    CHECK(!started(a) && !started(b));
    juce::String err;
    CHECK(a.setRomFolder(bothRoms(), err));
    b.timerCallback();
    CHECK(started(b) && b.message().isEmpty());
}

TEST(app_never_goes_to_sleep) {  // the machine runs, and its panel works, without notes too
    Folder f(false);
    CHECK(std::isinf(K2Processor(false).getTailLengthSeconds()));
}

#ifdef _WIN32
TEST(app_second_window) {
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-3.87C-1.2TS.nv");
    std::string first, second;
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(ready(p));  // a program change while it starts is lost, as on the K2000
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
        CHECK(file.exists());
        std::thread([&] {  // on Windows the lock belongs to a thread, so another one stands in for the other program
            {
                K2Processor q(true);
                q.prepareToPlay(48000, 480);
                CHECK(started(q) && q.message().contains("already open"));
                q.eraseMemory();
                CHECK(ready(q));
                play(q, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
                CHECK_EQ(std::atoi(chosen(q).c_str()), 5);
                CHECK(file.exists());
            }
        }).join();
        CHECK(p.message().isEmpty());
    }
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
}

TEST(app_memory_file_in_use) {  // by a backup program, say: it is not touched
    if (noRoms()) return;
    Folder f;
    const auto file = f.dir.getChildFile("memory-3.87C-1.2TS.nv");
    auto mine = savedRam387();
    mine[100] ^= 0xFF;
    file.replaceWithData(mine.data(), mine.size());
    {
        std::FILE* held = _fsopen(file.getFullPathName().toRawUTF8(), "rb", _SH_DENYRW);
        CHECK(held);
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(started(p) && p.message().contains("could not be read"));
        if (held) std::fclose(held);
        for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    }
    juce::MemoryBlock now;
    file.loadFileAsData(now);
    CHECK(now == juce::MemoryBlock(mine.data(), mine.size()));
}
#endif

TEST(app_first_start_everything_wrong) {  // unreadable project memory arrives while the factory's is made, and that can't be saved
    if (noRoms()) return;
    Folder f;
    const auto factory = f.dir.getChildFile("factory-3.87C-1.2TS.nv");
    factory.deleteFile();
    factory.getChildFile("in the way").create();
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.message().contains("First start"));
    juce::XmlElement xml("K2000Reborn");
    auto* m = xml.createNewChildElement("MEMORY");
    m->setAttribute("os", kNew);
    m->addTextElement("nonsense");
    juce::MemoryBlock state;
    juce::AudioProcessor::copyXmlToBinary(xml, state);
    load(p, state);
    CHECK(waitUntil([&] { return started(p); }, 30000));
    CHECK(p.message().contains("damaged") && memoryIn(stateOf(p)) == "3.87C-1.2TS:nonsense");
}

namespace {

void loadsAndPlays(juce::AudioPluginFormat& format, const juce::String& file) {
    Folder f;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, file);
    CHECK_EQ(types.size(), 1);
    if (types.isEmpty()) return;
    CHECK(types[0]->name == "K2000 Reborn" && types[0]->manufacturerName == "Anthony C. Bartman" && types[0]->isInstrument);
    juce::String err;
    auto a = format.createInstanceFromDescription(*types[0], 44100, 480, err);
    auto b = format.createInstanceFromDescription(*types[0], 44100, 480, err);
    CHECK(a && b);
    if (!a || !b) return std::printf("  %s\n", err.toRawUTF8()), void();
    for (auto* p : {a.get(), b.get()}) {
        p->disableNonMainBuses();
        p->prepareToPlay(44100, 480);
    }
    const auto first = play(*a, 60, {{0, juce::MidiMessage::programChange(1, 5)}, {40, note(true)}});
    CHECK(loudest(first) > .003f && a->getLatencySamples() == k2::app::Engine::latency(44100));
    play(*a, 100, {{0, note(false)}});
    load(*b, stateOf(*a));
    play(*b, 100);
    const auto x = play(*b, 40, {{0, note(true)}});
    CHECK(loudest(x) > .003f);
}

}  // namespace

TEST(app_vst3_loads) {
    if (noRoms()) return;
    juce::VST3PluginFormat format;
    loadsAndPlays(format, juce::SystemStats::getEnvironmentVariable("K2_VST3", K2_VST3_PATH));  // or that of a release
}

#if JUCE_MAC
TEST(app_au_loads) {  // macOS finds an Audio Unit only in a Components folder: copy it there first
    if (noRoms()) return;
    const juce::String id = "AudioUnit:Synths/aumu,K2rb,K2re";
    juce::AudioUnitPluginFormat format;
    if (!format.fileMightContainThisPluginType(id)) return std::printf("  skipped: the Audio Unit is not installed\n"), void();
    loadsAndPlays(format, id);
}
#endif

TEST(app_together) {  // four instances for a minute, with saves and restarts, sound as each does alone
    if (noRoms()) return;
    Folder f;
    const auto run = [](int which, bool save) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> done{false};
        std::thread saver([&] { while (save && !done) stateOf(p), juce::Thread::sleep(37); });
        std::vector<float> all;
        for (int part = 0; part < 6; ++part) {
            const auto more = play(p, 1000, {{0, juce::MidiMessage::programChange(1, 10 * which + part + 1)}, {30, note(true)}, {31, note(true, 64)}, {400, note(false)}, {500, note(true, 48)}});
            CHECK(loudest(more) > .001f);
            all.insert(all.end(), more.begin(), more.end());
            if (part % 2) p.restartMachine();  // with a key down
        }
        done = true;
        saver.join();
        return all;
    };
    std::vector<float> alone[4], together[4];
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) threads.emplace_back([&, i] { together[i] = run(i, true); });
    for (auto& t : threads) t.join();
    for (int i = 0; i < 4; ++i) {
        alone[i] = run(i, false);
        CHECK(alone[i] == together[i]);
    }
}

TEST(speed) {  // by hand, on a quiet computer: k2_app_tests speed
    if (noRoms()) return;
    Folder f;
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, juce::SystemStats::getEnvironmentVariable("K2_VST3", K2_VST3_PATH));  // or that of a release
    if (types.isEmpty()) return;
    for (int rate : {44100, 48000})
        for (int program : {2, 98, 24, 99}) {
            juce::String err;
            auto p = format.createInstanceFromDescription(*types[0], rate, 128, err);
            p->disableNonMainBuses();
            p->prepareToPlay(rate, 128);
            play(*p, 200, {{0, juce::MidiMessage::programChange(1, program)}}, 128);
            juce::AudioBuffer<float> audio(p->getTotalNumOutputChannels(), 128);
            const int held = 20 * rate / 128, again = 2 * rate / 128, blocks = held + 10 * rate / 128;
            double sum = 0, after = 0, worst = 0;
            int late = 0;
            for (int b = 0; b < blocks; ++b) {
                juce::MidiBuffer midi;
                for (int k = 0; k < 24; ++k) {  // 24 keys held, struck again every 2 s, when most voices sleep
                    if (b < held && b % again == 0) midi.addEvent(note(true, 40 + 2 * k), k);
                    if (b % again == again - 100) midi.addEvent(note(false, 40 + 2 * k), k);
                }
                const auto start = juce::Time::getHighResolutionTicks();
                p->processBlock(audio, midi);
                const double ms = 1000 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start);
                (b < held ? sum : after) += b < held || b >= held + 5 * rate / 128 ? ms : 0;
                worst = std::max(worst, ms);
                late += ms > 128000. / rate;
            }
            const double percent = sum / 200;
            std::printf("  %d Hz, program %d: %.1f %% of a core, %.1f %% after the notes, longest block %.2f ms, late %d of %d\n", rate, program, percent, after / 50, worst, late, blocks);
            CHECK(percent <= 25 && (after / 50 < 12 || program == 2) && late == 0);  // 2 fades for 10 s
        }
}

namespace {

using k2::app::PanelEvent;

// The panel with a mouse, in the drawing's coordinates, whatever the size.
struct Mouse {
    explicit Mouse(Panel& p) : panel(p) {
        p.post = [this](const PanelEvent& e) { sent.push_back({int(e.kind), int(e.code), int(e.value)}); };
    }
    juce::MouseEvent event(juce::Point<float> p, bool right) {
        const auto now = juce::Time::getCurrentTime();
        return {juce::Desktop::getInstance().getMainMouseSource(), (p + juce::Point<float>(0, panel.bar())) * (float(panel.getWidth()) / Panel::kWidth),
                right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &panel, &panel, now, p, now, 1, false};
    }
    void down(juce::Point<float> p, bool right = false) { panel.mouseDown(event(last = p, right)); }
    void drag(juce::Point<float> p) { panel.mouseDrag(event(last = p, false)); }
    void up() { panel.mouseUp(event(last, false)); }
    std::vector<std::array<int, 3>> take() { return std::exchange(sent, {}); }
    Panel& panel;
    juce::Point<float> last;
    std::vector<std::array<int, 3>> sent;
};
using Sent = std::vector<std::array<int, 3>>;

juce::Point<float> middle(const char* id) {
    for (const auto& i : Panel::items())
        if (std::string(i.id) == id) return i.area().getCentre();
    CHECK(false);
    return {};
}

juce::Image painted(Panel& p) { return p.createComponentSnapshot(p.getLocalBounds(), false, 1); }

float brightness(const juce::Image& image, juce::Rectangle<int> r) {
    double sum = 0;
    for (int y = r.getY(); y < r.getBottom(); ++y)
        for (int x = r.getX(); x < r.getRight(); ++x) sum += double(image.getPixelAt(x, y).getBrightness());
    return float(sum / (r.getWidth() * r.getHeight()));
}

}  // namespace

// The program view asks the OS over SysEx and shows the program selected on the Program page, and follows it.
// What the list says of a program: nothing, not a crash, if it is not there (yet).
Patch listed(const Patches& patches, int id) {
    const auto* p = patches.find(id);
    return p ? *p : Patch{};
}

// James Whittaker's, opened here from the panel's Editor button.
TEST(app_editor) {  // what its controls change is in the synth's memory at once, and can be taken back and saved
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Folder f;
        K2Processor p(false);
        p.settings().setValue("darkDisplay", true);
        p.prepareToPlay(48000, 480);
        if (p.os() != os) p.setOs(os);
        Panel panel(p);
        panel.setSize(2400, 1120);
        auto& edit = p.edit();
        auto& patches = p.patches();
        auto& page = panel.editorPage();
        int toHost = 0;
        const auto go = [&](const std::function<bool()>& done) {  // the synth, the message loop and the timer
            juce::AudioBuffer<float> audio(p.getTotalNumOutputChannels(), 480);
            return waitUntil([&] {
                for (int i = 0; i < 4; ++i) {
                    juce::MidiBuffer midi;
                    const juce::ScopedLock lock(p.getCallbackLock());
                    p.processBlock(audio, midi);
                    for (const auto m : midi) toHost += m.data[0] == 0xF0;
                }
                patches.update();
                edit.tick();
                edit.dispatchPendingMessages();
                return done();
            }, 30000);
        };
        const auto settled = [&] {
            return go([&, n = 0]() mutable { return edit.ready() && edit.canSave() && ++n > 12; });
        };
        const auto inSynth = [&] {  // the program as it is there, read again
            edit.open();
            go([&] { return !edit.ready(); });
            CHECK(go([&] { return edit.ready(); }));
            return edit.program().data();
        };
        const auto knob = [&](const char* title, float notches) {
            auto* c = page.control(title);
            CHECK(c != nullptr);
            if (!c) return;
            const auto now = juce::Time::getCurrentTime();
            const juce::MouseEvent e(juce::Desktop::getInstance().getMainMouseSource(), {5, 20}, {}, 0, 0, 0, 0, 0, c, c, now, {5, 20}, now, 1, false);
            for (int i = 0; i < std::abs(int(notches)); ++i) c->mouseWheelMove(e, {0, notches > 0 ? .3f : -.3f, false, false, false});
        };
        CHECK(go([&] { return !patches.reading() && !patches.all().empty(); }));
        patches.choose(2);
        go([n = 0]() mutable { return ++n > 20; });
        panel.openPage(TopBar::Editor);  // its tab
        CHECK(page.isVisible() && go([&] { return edit.ready() && edit.id() == 2; }));
        const auto factory = edit.program().data();
        CHECK(edit.name() == listed(patches, 2).name && edit.canGoBack() == ProgramEdit::Back::None && !edit.canUndo());

        const auto coarse = k2::app::fields(k2::app::Group::Pitch)[0];
        const int before = edit.program().get(0, coarse);
        knob("Coarse", 5);
        CHECK(edit.program().get(0, coarse) == before + 5 && edit.canUndo());
        CHECK(settled());
        CHECK(listed(patches, 2).inRam);  // the OS has made its copy
        const auto changed = edit.program().data();
        CHECK(inSynth() == changed && changed != factory);
        CHECK(edit.canGoBack() == ProgramEdit::Back::Factory);  // read anew, it can still become what it was
        knob("Coarse", -2);
        knob("Fine", 7);
        edit.undo();
        CHECK(edit.program().get(0, coarse) == before + 3);
        edit.undo();
        CHECK(edit.program().data() == changed);
        edit.redo();
        CHECK(settled() && edit.program().get(0, coarse) == before + 3);

        // The other algorithms and functions, each in turn; the page always has room for them.
        for (int algorithm = 1; algorithm <= 31; ++algorithm) {
            auto next = edit.program();
            next.setAlgorithm(0, algorithm);
            edit.change(next);
            for (const auto& b : next.blocks(0))
                for (const int code : b.choices) {
                    next.setFunction(0, b.block, code);
                    edit.change(next);
                    page.update();
                    if (page.lowest() > 502) std::printf("  algorithm %d, block %d, %s: %d\n", algorithm, b.block, k2::app::Program::functionName(code), page.lowest());
                    CHECK(page.lowest() <= 502);
                }
            CHECK(k2::app::Program::valid(next.data()));
            if (algorithm % 10) continue;
            CHECK(settled() && inSynth() == next.data());
            page.choose(EditorPage::Sound, 0);
        }
        for (const auto tab : {EditorPage::Layer, EditorPage::Whole, EditorPage::Sound}) {
            page.choose(tab, 0);
            CHECK(page.lowest() <= 502);
        }
        auto more = edit.program();
        CHECK(more.copyLayer(0) && more.addLayer());
        more.set(k2::app::Program::kWhole, k2::app::fields(k2::app::Group::Common)[6], 1);  // Globals
        edit.change(more);
        for (const auto tab : {EditorPage::Layer, EditorPage::Whole, EditorPage::Sound}) {
            page.choose(tab, 1);
            CHECK(page.lowest() <= 502);
        }
        CHECK(settled());
        CHECK_EQ(int(inSynth()[2]), int(factory[2]) + 2);

        edit.goBack();  // it was read in this state, so: to the factory's
        CHECK(settled() && edit.program().data() == factory && !listed(patches, 2).inRam);
        CHECK(inSynth() == factory && edit.canGoBack() == ProgramEdit::Back::None);

        // Saved under a new number: that one has the changes, and the old one is as it was.
        knob("Fine", 9);
        CHECK(settled());
        const auto mine = edit.program().data();
        edit.save(200, "My Own Sound");
        CHECK(go([&] { return edit.ready() && edit.id() == 200; }));
        CHECK(edit.program().data() == mine && edit.name() == "My Own Sound" && edit.note().startsWith("Saved as 200"));
        CHECK(go([&] { return !patches.reading() && patches.find(200); }));
        CHECK(listed(patches, 200).inRam && !listed(patches, 2).inRam && listed(patches, 200).name == "My Own Sound");
        patches.choose(2);
        CHECK(go([&] { return edit.ready() && edit.id() == 2; }) && edit.program().data() == factory);
        CHECK(toHost == 0);

        // Large kits too.
        int big = 0;
        for (int id = 1; id < 200 && !big; ++id)
            if (listed(patches, id).sound == k2::app::Sound::Drums) {
                patches.choose(id);
                CHECK(go([&] { return edit.ready() && edit.id() == id; }));
                if (edit.program().layers() > 20) big = id;
            }
        CHECK(big > 0);
        page.choose(EditorPage::Sound, edit.program().layers() - 1);
        knob("Coarse", 1);
        CHECK(settled());
        if (std::string(os) != "1.0C") {
            edit.dispatchPendingMessages();
            go([&] { return !patches.keymaps().empty() && !patches.reading(); });
            page.update();
            juce::MemoryOutputStream png;
            juce::PNGImageFormat().writeImageToStream(painted(panel), png);
            juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels/editor-kit.png").replaceWithData(png.getData(), png.getDataSize());
        }
        const auto kit = edit.program().data();
        CHECK(inSynth() == kit);
        edit.goBack();
        CHECK(settled());

        if (std::string(os) == "1.0C") continue;
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
        const auto keep = [&](const char* name) {
            juce::MemoryOutputStream png;
            juce::PNGImageFormat().writeImageToStream(painted(panel), png);
            dir.getChildFile(name).replaceWithData(png.getData(), png.getDataSize());
        };
        patches.choose(1);
        CHECK(go([&] { return edit.ready() && edit.id() == 1; }) && go([&] { return !patches.keymaps().empty(); }));
        for (int i = 0; i < 4; ++i) panel.timerCallback();
        page.choose(EditorPage::Sound, 0);
        keep("editor-sound.png");
        page.choose(EditorPage::Layer, 0);
        keep("editor-layer.png");
        page.choose(EditorPage::Whole, 0);
        keep("editor-program.png");
        page.choose(EditorPage::Sound, 1);
        auto two = edit.program();
        two.setAlgorithm(1, 27);
        edit.change(two);
        page.update();
        edit.undo();
        panel.setSize(1200, 560);
        page.choose(EditorPage::Sound, 1);
        keep("editor-small.png");
    }
}

TEST(app_panel_buttons) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    const auto drawing = juce::parseXML(juce::File(K2_DOCS_DIR).getChildFile("2026-12-24-panel.svg"));
    for (float scale : {.6f, 1.f, 1.7f}) {
        panel.setSize(int(1200 * scale), int(560 * scale));
        Mouse m(panel);
        for (const auto& b : k2::kButtons) {
            m.down(middle(b.name));
            CHECK(m.take() == (Sent{{0, int(b.code), 1}}));
            m.up();
            CHECK(m.take() == (Sent{{0, int(b.code), 0}}));
        }
    }
    int found = 0;
    for (const auto* e : drawing->getChildIterator())
        for (const auto& i : Panel::items())
            if (e->getStringAttribute("id") == i.id) {
                ++found;
                CHECK(i.area() == juce::Rectangle<float>(float(e->getDoubleAttribute("x")), float(e->getDoubleAttribute("y")), float(e->getDoubleAttribute("width")), float(e->getDoubleAttribute("height"))));
            }
    CHECK_EQ(found, int(Panel::items().size()));
    for (const auto& a : Panel::items())
        for (const auto& b : Panel::items()) CHECK(&a == &b || !a.area().intersects(b.area()));
}

TEST(app_panel_indigo) {  // chosen on the settings page, seen at once, and remembered
    Folder f(false);
    K2Processor p(false);
    const auto click = [](Panel& panel, const char* text) {
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) return b->onClick(), panel.timerCallback(), true;
        return false;
    };
    const auto isIndigo = [](Panel& panel) {  // the case, below the panel and left of the volume
        const auto c = painted(panel).getPixelAt(4, 400);
        return c.getBlue() > c.getRed() + 40 && c.getBlue() > c.getGreen() + 40;
    };
    {
        Panel panel(p);
        CHECK(!isIndigo(panel));
        CHECK(click(panel, "Indigo") && isIndigo(panel));
    }
    K2Processor other(false);
    Panel again(other);
    CHECK(isIndigo(again));
    CHECK(click(again, "Black") && !isIndigo(again));
}

TEST(app_panel_racks) {  // James Whittaker's: the two with a drawing of their own: every button works there too, and what only they have
    for (const Skin skin : {Skin::K2500, Skin::K2000}) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    const auto click = [&](const char* text) {
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) return b->onClick(), panel.timerCallback(), true;
        return false;
    };
    CHECK(click(skin == Skin::K2000 ? "Flat rack" : "Rack") && panel.getHeight() == juce::roundToInt(float(panel.getWidth()) * (560 + Panel::kBar) / 1200));
    CHECK(skinOf(p.settings()) == skin && screenOf(p.settings()) == Screen::Light);
    const auto& l = Panel::layout(skin);
    const auto of = [&](const char* id) {
        for (const auto& i : l.items)
            if (std::string(i.id) == id) return i.area().getCentre();
        CHECK(false);
        return juce::Point<float>();
    };
    for (const auto& a : l.items) {
        CHECK(juce::Rectangle<float>(Panel::kWidth, Panel::kHeight).contains(a.area()));
        for (const auto& b : l.items) CHECK(&a == &b || !a.area().expanded(2).intersects(b.area()));
    }
    for (bool hidden : {false, true}) {
        if (hidden) {
            Mouse m(panel);
            m.down(of("hideKeyboard"));
            m.up();
            CHECK(panel.getHeight() == juce::roundToInt(float(panel.getWidth()) * (348 + Panel::kBar) / 1200));
        }
        for (float scale : {.6f, 1.f, 1.7f}) {
            panel.setSize(int(1200 * scale), int((Panel::kBar + (hidden ? 348 : 560)) * scale));
            Mouse m(panel);
            for (const auto& b : k2::kButtons) {
                m.down(of(b.name));
                CHECK(m.take() == (Sent{{0, int(b.code), 1}}));
                m.up();
                CHECK(m.take() == (Sent{{0, int(b.code), 0}}));
            }
        }
    }
    Mouse m(panel);
    m.down(of("hideKeyboard"));
    m.up();
    panel.setSize(1200, 596);
    set(p, "volume", 1);
    m.down(of("volume"));
    m.drag(of("volume") + juce::Point<float>(0, 75));
    m.up();
    CHECK(std::abs(get(p, "volume") - .5f) < .001f);
    m.down({l.keys.getX() + 2, l.keys.getBottom() - 1});
    m.up();
    CHECK(m.take() == (Sent{{2, 36, 127}, {2, 36, 0}}));

    // The three drives in the floppy drive's case: files dropped on a box go into that one.
    const auto box = [&](const char* id) { return painted(panel).getClippedImage(juce::Rectangle<float>(200, 18).withCentre(of(id) + juce::Point<float>(20, Panel::kBar)).toNearestInt()).createCopy(); };
    const auto same = [](const juce::Image& a, const juce::Image& b) {
        for (int y = 0; y < a.getHeight(); ++y)
            for (int x = 0; x < a.getWidth(); ++x)
                if (a.getPixelAt(x, y) != b.getPixelAt(x, y)) return false;
        return true;
    };
    const auto zero = box("scsi0"), one = box("scsi1");
    juce::String err;
    const auto disk = f.dir.getChildFile("big.img");
    disk.replaceWithData(juce::MemoryBlock(4 << 20, true).getData(), 4 << 20);
    panel.filesDropped({disk.getFullPathName()}, int(of("scsi1").x), int(of("scsi1").y + Panel::kBar));
    CHECK(p.drives().text(k2::Drive::Scsi1) == "big.img" && p.drives().text(k2::Drive::Scsi0).isEmpty());
    panel.timerCallback();
    CHECK(!same(box("scsi1"), one) && same(box("scsi0"), zero));
    CHECK(p.drives().eject(k2::Drive::Scsi1, err));
    panel.timerCallback();
    CHECK(same(box("scsi1"), one));
    panel.mouseMove(m.event(of("scsi0"), false));
    CHECK(!same(box("scsi0"), zero) && same(box("scsi1"), one));
    panel.mouseExit(m.event(of("scsi0"), false));
    CHECK(same(box("scsi0"), zero));

    Panel again(p);  // remembered
    const auto paper = [&](Panel& x) { return painted(x).getPixelAt(160, 110); };
    CHECK(paper(again) == juce::Colour(0xffb9cfe8));
    CHECK(click("Cyan") && paper(panel) == juce::Colour(0xff1fc4f2) && click("Dark blue") && paper(panel) == juce::Colour(0xff0050b8));
    CHECK(click("Black") && skinOf(p.settings()) == Skin::Black && screenOf(p.settings()) == Screen::DarkBlue);  // the display stays as it was
    }
}

TEST(app_skins_of_before) {  // settings that were saved when there were two of each
    juce::PropertySet s;
    CHECK(skinOf(s) == Skin::Black && screenOf(s) == Screen::Light);
    s.setValue("darkDisplay", true);
    s.setValue("indigo", true);
    CHECK(skinOf(s) == Skin::Indigo && screenOf(s) == Screen::Blue);
    s.setValue("skin", "black");
    s.setValue("screen", "cyan");
    CHECK(skinOf(s) == Skin::Black && screenOf(s) == Screen::Cyan);
}

TEST(app_panel_lights) {  // James Whittaker's: the meter and the MIDI light follow the sound and the messages; and how it all looks
    if (noRoms()) return;
    const struct { Skin skin; const char *name, *screen; } skins[] = {{Skin::Black, "black", "light"}, {Skin::Indigo, "indigo", "blue"}, {Skin::K2500, "k2500", "darkblue"}, {Skin::K2000, "k2000", "cyan"}};
    for (const auto& k : skins) {
    const auto& l = Panel::layout(k.skin);
    Folder f;
    K2Processor p(false);
    p.settings().setValue("skin", k.name);
    p.settings().setValue("screen", k.screen);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
    dir.createDirectory();
    const auto keep = [&](const char* name) {
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(panel), png);
        dir.getChildFile(juce::String(name).replace("original", k.name)).replaceWithData(png.getData(), png.getDataSize());
    };
    const auto light = [&] { return painted(panel).getPixelAt(int(l.midi.x), int(l.midi.y + Panel::kBar) + 1).getRed(); };
    const auto meter = [&] { return brightness(painted(panel), l.meter.translated(0, Panel::kBar).toNearestInt()); };
    play(p, 20);
    for (int i = 0; i < 90; ++i) panel.timerCallback();
    const float quiet = meter();
    CHECK(light() < 160);
    keep("original-100.png");
    play(p, 40, {{0, juce::MidiMessage::programChange(1, 2)}, {20, note(true, 48)}, {20, note(true, 55)}, {20, note(true, 60)}, {20, note(true, 64)}});
    panel.timerCallback();
    CHECK(light() > 200 && meter() > quiet + .04f);
    const auto end = [&](bool right) { auto m = l.meter.translated(0, Panel::kBar).toNearestInt(); return brightness(painted(panel), right ? m.removeFromRight(20) : m.removeFromLeft(20)); };
    CHECK(end(false) > end(true) + .1f);  // quiet to loud from left to right: the quiet end lights first
    panel.setSize(2400, 1192);
    keep("original-200.png");
    panel.setSize(1200, 596);
    for (int i = 0; i < 150; ++i) panel.timerCallback();  // no more sound is asked for
    CHECK(light() < 160 && std::abs(meter() - quiet) < .001f);
    p.params().getParameter("volume")->setValueNotifyingHost(.3f);
    {  // some buttons held down, and a disk with a long name
        juce::String err;
        const auto disk = f.dir.getChildFile("K2000 Orchestral Strings and Brass Library Disk 01.img");
        CHECK(p.drives().createEmpty(k2::Drive::Floppy, disk, err));
        panel.setSize(2400, 1192);
        Mouse held(panel);
        for (const auto& i : l.items)
            if (std::string(i.id) == "up") held.down(i.area().getCentre());
        panel.timerCallback();
        keep("original-held.png");
        held.up();
        CHECK(p.drives().eject(k2::Drive::Floppy, err));
    }
    panel.setSize(2400, 1192);
    const auto wheel = l.wheel;
    const float first = k.skin == Skin::K2000 ? 2.5f : 0, out = k.skin == Skin::K2000 ? 35.f : 37.f;
    if (k.skin >= Skin::K2500) for (int turn = 0; turn < 4; ++turn) {  // the dimple goes round, and stays a hollow lit from above: dark on top, bright below
        const auto image = painted(panel);
        const auto at = wheel.getCentre().getPointOnCircumference(out, first + float(turn) * juce::MathConstants<float>::halfPi) * 2 + juce::Point<float>(0, 2 * Panel::kBar);
        const auto side = [&](float y) { return brightness(image, juce::Rectangle<float>(12, 8).withCentre(at.translated(0, y)).toNearestInt()); };
        CHECK(side(12) > side(-16) + .2f);
        keep(("original-dial" + juce::String(turn) + ".png").toRawUTF8());
        Mouse hand(panel);
        hand.down(wheel.getCentre().getPointOnCircumference(30, 1));
        for (int i = 1; i <= 9; ++i) hand.drag(wheel.getCentre().getPointOnCircumference(30, 1 + float(i) * juce::MathConstants<float>::pi / 18));
        hand.up();
    }
    panel.setSize(720, 358);
    keep("original-60.png");
    panel.setSize(1200, 596);
    panel.settingsPage().open();
    keep("original-settings.png");
    panel.settingsPage().setVisible(false);
    Mouse m(panel);
    for (const auto& i : l.items)
        if (std::string(i.id) == "hideKeyboard") m.down(i.area().getCentre());
    m.up();
    keep("original-hidden.png");
    panel.openPage(TopBar::Browser);
    CHECK(waitUntil([&] { p.patches().update(); return !p.patches().reading() && !p.patches().all().empty(); }, 30000));
    panel.browserPage().search().setText("bass", true);
    panel.browserPage().search().onTextChange();
    keep("original-browser-hidden.png");
    m.panel.openPage(TopBar::Main);
    p.settings().setValue("hideKeyboard", false);
    Panel whole(p);
    whole.openPage(TopBar::Browser);
    juce::MemoryOutputStream png;
    juce::PNGImageFormat().writeImageToStream(painted(whole), png);
    dir.getChildFile(juce::String(k.name) + "-browser.png").replaceWithData(png.getData(), png.getDataSize());
    }
}


TEST(app_editor_colour) {  // chosen on the settings page, and remembered
    Folder f(false);
    K2Processor p(false);
    const auto click = [](Panel& panel, const char* title) {
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getTitle() == title) return b->onClick(), b->getToggleState();
        return false;
    };
    {
        Panel panel(p);
        CHECK(accent() == juce::Colour(0xff00ff6e));
        CHECK(click(panel, "Blue") && accent() == juce::Colour(0xff4f8cff));
    }
    accent() = juce::Colour(0xff00ff6e);
    K2Processor other(false);
    Panel again(other);
    CHECK(accent() == juce::Colour(0xff4f8cff));
    CHECK(click(again, "Green") && accent() == juce::Colour(0xff00ff6e));
}

TEST(app_panel_arrows) {  // hollow for Chan/Bank, filled for the cursor, as on the real one
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    panel.setSize(2400, 1192);
    const auto image = painted(panel);
    const auto inside = [&](const char* id) { return image.getPixelAt(int(2 * middle(id).x), int(2 * (middle(id).y + Panel::kBar))).getBrightness(); };
    for (const char* id : {"chan+", "chan-"}) CHECK(inside(id) < .4f);
    for (const char* id : {"up", "down", "left", "right"}) CHECK(inside(id) > .8f);
}

TEST(app_panel_wheel) {  // black, a silver ring, and a silver dimple that goes round with it
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto centre = Panel::wheel().getCentre();
    const auto at = [&](float radius, float angle) { return painted(panel).getPixelAt(int(centre.x + radius * std::sin(angle)), int(centre.y + Panel::kBar - radius * std::cos(angle))).getBrightness(); };
    const float start = 2.4f, on = start + juce::MathConstants<float>::pi;
    for (float turn : {0.f, juce::MathConstants<float>::pi}) {
        CHECK(at(0, 0) < .2f && at(45, turn) > .5f && at(45, turn + 1.5f) > .5f);
        CHECK(at(28, start + turn) > .5f && at(28, on + turn) < .2f);
        m.down(centre.getPointOnCircumference(30, 1));
        for (int i = 1; i <= 4; ++i) m.drag(centre.getPointOnCircumference(30, 1 + float(i) * juce::MathConstants<float>::pi / 4));
        m.up();
    }
}

// The panel's own fonts, not whatever the system puts in their place, and every sign on the panel is in them.
TEST(app_lettering) {
    const juce::SharedResourcePointer<Lettering> letters;
    for (const auto& font : {letters->regular(13), letters->slanted(13), letters->bold(13)}) {
        CHECK(font.getTypefaceName().startsWith("Nimbus Sans"));
        for (juce::juce_wchar c : {juce::juce_wchar('A'), juce::juce_wchar('/'), juce::juce_wchar(0x2212)}) CHECK(font.getTypefacePtr()->getNominalGlyphForCodepoint(c).value_or(0) != 0);
    }
    CHECK(letters->bold(13).getTypefacePtr() != letters->slanted(13).getTypefacePtr());
}

// Chooses from the menu of the right mouse button over something, whose entry begins so (James Whittaker's).
bool pick(Panel& panel, juce::Point<float> p, const juce::String& entry) {
    const auto menu = panel.menuAt(p);
    for (juce::PopupMenu::MenuItemIterator i(menu); i.next();)
        if (const auto& item = i.getItem(); item.text.startsWith(entry) && item.isEnabled && item.action) return item.action(), true;
    return false;
}

TEST(app_panel_pairs) {  // two neighbours at once, from the menu, in every skin
    Folder f(false);
    K2Processor p(false);
    for (const char* name : {"black", "k2500", "k2000"}) {
        p.settings().setValue("skin", name);
        Panel panel(p);
        Mouse m(panel);
        const auto at = [&](const char* id) {
            for (const auto& i : Panel::layout(skinOf(p.settings())).items)
                if (std::string(i.id) == id) return i.area().getCentre();
            return juce::Point<float>();
        };
        for (const char* id : {"soft1", "soft2"}) {
            CHECK(pick(panel, at(id), "Press together with Soft button"));
            CHECK(m.take() == (Sent{{0, 0x28, 1}, {0, 0x28, 0}}));
        }
        CHECK(!pick(panel, at("enter"), "Press together") && pick(panel, at("enter"), "MIDI learn") && p.learn().learning() == "button:" + juce::String(int(k2::Button::Enter)));
        p.learn().stop();
        CHECK(panel.menuAt(at("settings")).getNumItems() == 0 && m.take().empty());
    }
}

TEST(app_panel_press) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto look = [&](const char* id) {  // the top of the cap, which goes down into its hole when pressed
        const auto r = juce::Rectangle<int>(10, 2).withCentre(middle(id).toInt()).translated(-8, int(Panel::kBar) - 7);
        return brightness(painted(panel), r);
    };
    const float rest = look("soft2");
    m.down(middle("soft1"));
    CHECK(look("soft1") < rest - .05f && look("soft2") > rest - .05f);
    m.up();
    CHECK(m.take() == (Sent{{0, int(k2::Button::Soft1), 1}, {0, int(k2::Button::Soft1), 0}}));
    CHECK(look("soft1") > rest - .05f);
#if !JUCE_LINUX  // a real menu window: under Xvfb, with no window manager, X aborts the program (BadAtom). app_panel_pairs checks the menu
    m.down(middle("enter"), true);  // the menu, which presses nothing
    m.up();
    CHECK(m.take().empty());
#endif
    const auto ring = juce::Rectangle<int>(20, 2).withCentre(middle("enter").toInt()).translated(0, int(Panel::kBar) - 12);  // above the cap
    const float bare = brightness(painted(panel), ring);
    p.learn().learn("button:" + juce::String(int(k2::Button::Enter)));
    CHECK(brightness(painted(panel), ring) > bare + .1f);
    p.learn().stop();
}

TEST(app_panel_controls) {
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    struct Gestures : juce::AudioProcessorListener {
        void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override {}
        void audioProcessorParameterChangeGestureBegin(juce::AudioProcessor*, int) override { ++begun; }
        void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override { ++ended; }
        int begun = 0, ended = 0;
    } gestures;
    p.addListener(&gestures);
    const struct { const char* id; float by, value; } drags[] = {
        {"volume", 69, .5f}, {"dataSlider", -34.5f, .25f}, {"modWheel", -59, .5f}, {"controlPedal", -500, 1}, {"modWheel", 500, 0}, {"pressure", -69, .5f}};
    set(p, "volume", 1);
    int n = 0;
    for (const auto& d : drags) {
        m.down(middle(d.id));
        m.drag(middle(d.id) + juce::Point<float>(5, d.by));
        CHECK(std::abs(get(p, d.id) - d.value) < .001f);
        CHECK(gestures.begun == ++n && gestures.ended == n - 1);
        m.up();
        CHECK(std::abs(get(p, d.id) - d.value) < .001f && gestures.ended == n);
        set(p, d.id, std::string(d.id) == "volume" ? 1.f : 0.f);
    }
    m.down(middle("pitchWheel"));
    m.drag(middle("pitchWheel") + juce::Point<float>(0, -70));
    CHECK(get(p, "pitchWheel") == 1);
    m.up();
    CHECK(get(p, "pitchWheel") == .5f);
    m.down(middle("footSwitch1"));
    CHECK(get(p, "footSwitch1") == 1);
    m.up();
    CHECK(get(p, "footSwitch1") == 0);
    CHECK(pick(panel, middle("footSwitch2"), "Hold down"));
    CHECK(get(p, "footSwitch2") == 1);
    CHECK(pick(panel, middle("footSwitch2"), "Let go"));
    CHECK(get(p, "footSwitch2") == 0 && gestures.begun == gestures.ended && m.take().empty());

    const auto centre = Panel::wheel().getCentre();
    juce::MouseWheelDetails notch{0, .47f, false, false, false};
    panel.mouseWheelMove(m.event(centre, false), notch);
    notch.deltaY = -.47f;
    panel.mouseWheelMove(m.event(Panel::display().getCentre(), false), notch);
    panel.mouseWheelMove(m.event(middle("enter"), false), notch);
    CHECK(m.take() == (Sent{{1, 0, -1}, {1, 0, 1}}));  // up goes back, as in any list
    notch.isSmooth = true;
    notch.deltaY = -.1f;
    panel.mouseWheelMove(m.event(centre, false), notch);
    CHECK(m.take() == (Sent{{1, 0, 1}}));
    int clicks = 0;
    m.down(centre.getPointOnCircumference(30, 3));  // over the point where angles jump
    for (int i = 1; i <= 36; ++i) {
        m.drag(centre.getPointOnCircumference(30, 3 + float(i) * juce::MathConstants<float>::pi / 18));
        for (const auto& s : m.take()) clicks += s[2];
        CHECK(std::abs(clicks - i) <= 1);
    }
    CHECK_EQ(clicks, 36);
    m.drag(centre.getPointOnCircumference(30, 3 - juce::MathConstants<float>::pi / 18));
    CHECK(m.take() == (Sent{{1, 0, -1}}));
    m.up();
    p.removeListener(&gestures);
}

TEST(app_arrow_keys) {  // Down and Up hold plus and minus, as the Alpha Wheel turns; the scanner repeats them, not the computer
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const juce::KeyPress next(juce::KeyPress::downKey), previous(juce::KeyPress::upKey);
    const int plus = int(Button::Plus), minus = int(Button::Minus);
    CHECK(panel.keyPressed(next) && panel.keyPressed(next));
    CHECK(m.take() == (Sent{{0, plus, 1}}));
    panel.keyStateChanged(false);
    CHECK(m.take() == (Sent{{0, plus, 0}}));
    CHECK(panel.keyPressed(previous));
    CHECK(panel.keyPressed(next));  // the other one before the first is let go
    panel.keyStateChanged(false);
    CHECK(m.take() == (Sent{{0, minus, 1}, {0, minus, 0}, {0, plus, 1}, {0, plus, 0}}));
    CHECK(panel.keyPressed(previous));
    panel.focusLost(juce::Component::focusChangedByMouseClick);
    CHECK(m.take() == (Sent{{0, minus, 1}, {0, minus, 0}}));
    CHECK(!panel.keyPressed(juce::KeyPress('a')));  // no synth: nothing to find
    panel.settingsPage().setVisible(true);
    CHECK(!panel.keyPressed(next));
    CHECK(m.take().empty());
}

TEST(app_arrow_keys_change_program) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(waitUntil([&] { return started(p); }, 30000));
    Panel panel(p);
    const auto number = [&] { return std::atoi(chosen(p).c_str()); };
    const int first = number();
    for (const auto& [key, step] : {std::pair{juce::KeyPress::downKey, 1}, {juce::KeyPress::downKey, 1}, {juce::KeyPress::upKey, -1}}) {
        const int before = number();
        panel.keyPressed(juce::KeyPress(key));
        play(p, 10);
        panel.keyStateChanged(false);
        play(p, 20);
        CHECK_EQ(number(), before + step);
    }
    CHECK_EQ(number(), first + 1);
}

TEST(app_panel_keys) {
    Folder f(false);
    K2Processor p(false);
    const auto keys = Panel::keys();
    Sent end;
    {
        Panel panel(p);
        Mouse m(panel);
        m.down({keys.getX() + 2, keys.getBottom() - 1});
        m.up();
        CHECK(m.take() == (Sent{{2, 36, 127}, {2, 36, 0}}));
        m.down({keys.getRight() - 2, keys.getY() + 1});
        m.up();
        CHECK(m.take() == (Sent{{2, 96, 1}, {2, 96, 0}}));
        m.down({keys.getX() + 23, keys.getY() + 58});  // the first black key, halfway down
        m.drag({keys.getX() + 35, keys.getY() + 150});
        m.drag({keys.getX() + 36, keys.getY() + 160});
        const auto sent = m.take();
        CHECK(sent.size() == 3 && sent[0][1] == 37 && std::abs(sent[0][2] - 64) < 2 && sent[1] == (std::array<int, 3>{2, 37, 0}) && sent[2][1] == 38);
        panel.post = [&](const PanelEvent& e) { end.push_back({int(e.kind), int(e.code), int(e.value)}); };
    }
    CHECK(end == (Sent{{2, 38, 0}}));  // the panel closed with a key down
    Panel panel(p);
    Mouse m(panel);
    const auto key = juce::Point<float>(keys.getX() + 2, keys.getBottom() - 10);
    m.down(key);
    m.drag(key.translated(0, 6));
    CHECK(get(p, "pressure") == 0);  // a hand that is not quite still
    m.drag(key.translated(0, 48));
    CHECK(std::abs(get(p, "pressure") - .5f) < .01f);
    m.drag(key.translated(30, 200));  // on to the next key, still pressed
    CHECK(get(p, "pressure") == 1);
    m.up();
    CHECK(get(p, "pressure") == 0);
    CHECK(m.take() == (Sent{{2, 36, 121}, {2, 36, 0}, {2, 38, 127}, {2, 38, 0}}));
    set(p, "pressure", .25f);  // the slider's
    m.down(key);
    m.drag(key.translated(0, 80));
    m.up();
    CHECK(get(p, "pressure") == .25f);
}

TEST(app_panel_off_the_keys) {  // a pressed key, and the mouse goes past the end of the keyboard: the pressure must not stay
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto key = juce::Point<float>(Panel::keys().getX() + 2, Panel::keys().getBottom() - 60);
    for (int further : {0, 1}) {
        m.down(key);
        m.drag(key.translated(0, 48));
        CHECK(get(p, "pressure") > .4f);
        m.drag(key.translated(-40, 48));
        if (further) m.drag(key.translated(-40, -100));
        m.up();
        CHECK(get(p, "pressure") == 0);
        const auto sent = m.take();
        CHECK(sent.size() == 2 && sent[0][2] > 0 && sent[1] == (std::array<int, 3>{2, 36, 0}));
    }
}

TEST(app_settings_keep_the_wheel) {  // turned over the settings page, the mouse wheel must not work the panel below
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    panel.settingsPage().open();
    panel.settingsPage().mouseWheelMove(m.event(Panel::display().getCentre(), false).getEventRelativeTo(&panel.settingsPage()), {0, .47f, false, false, false});
    CHECK(m.take().empty());
}

TEST(app_settings_from_two_threads) {  // the DAW prepares the plugin while its window is open
    Folder f(false);
    f.dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"darkDisplay\" val=\"1\"/><VALUE name=\"romFolder\" val=\"\"/></PROPERTIES>");
    K2Processor p(false);
    std::atomic<bool> done{false};
    std::thread daw([&] {
        for (int i = 0; i < 1500; ++i) p.prepareToPlay(48000, 480);
        done = true;
    });
    int wrong = 0;
    while (!done) wrong += p.settings().getValue("darkDisplay") != "1";
    daw.join();
    CHECK_EQ(wrong, 0);
}

TEST(app_panel_screen) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);  // before any sound was asked for
    panel.setSize(2400, 1192);
    auto image = painted(panel);
    const auto paper = juce::Colour(0xffb9cfe8).getBrightness();
    int wrong = 0, lit = 0;
    p.withEngine([&](k2::app::Engine& e) {
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 240; ++x) {
                const auto c = image.getPixelAt(int(2 * (122 + (float(x) + .5f) * 2.25f)), int(2 * (62 + Panel::kBar + (float(y) + .5f) * 2.25f)));
                const bool dark = c.getBrightness() < paper / 2;
                wrong += dark != e.machine().lcd.pixel(x, y);
                lit += dark;
            }
    });
    CHECK(wrong == 0 && lit > 500);
    const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
    dir.createDirectory();
    for (int percent : {60, 100, 150, 200}) {
        panel.setSize(12 * percent, (560 + int(Panel::kBar)) * percent / 100);
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(panel), png);
        dir.getChildFile("panel-" + juce::String(percent) + ".png").replaceWithData(png.getData(), png.getDataSize());
    }
    for (bool hidden : {false, true}) {  // the same in indigo, and without the keyboard
        p.settings().setValue("indigo", true);
        p.settings().setValue("hideKeyboard", hidden);
        Panel other(p);
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(other), png);
        dir.getChildFile(hidden ? "indigo-hidden.png" : "indigo.png").replaceWithData(png.getData(), png.getDataSize());
        other.settingsPage().open();
        juce::MemoryOutputStream page;
        juce::PNGImageFormat().writeImageToStream(painted(other), page);
        dir.getChildFile("indigo-settings.png").replaceWithData(page.getData(), page.getDataSize());
        p.settings().setValue("indigo", false);
    }
    float level[2];
    for (int i : {0, 1}) {
        p.withEngine([&](k2::app::Engine& e) { for (int b : {0xB1, 0x00, i ? 0x60 : 0x20}) e.machine().scanner.fromOs(uint8_t(b)); });
        play(p, 10);
        panel.timerCallback();
        level[i] = brightness(painted(panel), (Panel::display().translated(0, Panel::kBar) * 2).toNearestInt());
    }
    CHECK(level[0] > level[1] + .01f);
    panel.settingsPage().open();
    juce::MemoryOutputStream png;
    juce::PNGImageFormat().writeImageToStream(painted(panel), png);
    dir.getChildFile("settings.png").replaceWithData(png.getData(), png.getDataSize());
}

TEST(app_panel_dark_display) {
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    const auto rightPixels = [&](Panel& panel, bool dark) {
        panel.setSize(2400, 1192);
        const auto image = painted(panel);
        int wrong = 0;
        p.withEngine([&](k2::app::Engine& e) {
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 240; ++x) {
                    const auto c = image.getPixelAt(int(2 * (122 + (float(x) + .5f) * 2.25f)), int(2 * (62 + Panel::kBar + (float(y) + .5f) * 2.25f)));
                    wrong += (dark ? c.getRed() > 160 : c.getRed() < 90) != e.machine().lcd.pixel(x, y);
                }
        });
        return wrong == 0;
    };
    const auto click = [](Panel& panel, const char* text) {
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) return b->onClick(), true;
        return false;
    };
    {
        Panel panel(p);
        CHECK(rightPixels(panel, false));
        CHECK(click(panel, "Blue"));
        panel.timerCallback();
        CHECK(rightPixels(panel, true));
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(panel), png);
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
        dir.createDirectory();
        dir.getChildFile("dark.png").replaceWithData(png.getData(), png.getDataSize());
    }
    Panel again(p);
    CHECK(rightPixels(again, true));
    CHECK(click(again, "Light"));
    again.timerCallback();
    CHECK(rightPixels(again, false));
    CHECK(click(again, "+18 dB") && get(p, "boost") == 1);
}

TEST(app_thunder) {  // 129 PressForThunder! of v3.87C: the panel's pressure brings the rumble
    if (noRoms()) return;
    Folder f;
    float low[2];
    for (int pressed : {0, 1}) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew);
        play(p, 50, {{0, juce::MidiMessage::controllerEvent(1, 0, 1)}, {0, juce::MidiMessage::controllerEvent(1, 32, 1)}, {1, juce::MidiMessage::programChange(1, 29)}});
        set(p, "pressure", float(pressed));
        const auto all = play(p, 300, {{0, note(true, 48)}});
        const size_t channels = size_t(p.getTotalNumOutputChannels());
        double pole[4] = {}, sum = 0;
        for (size_t block = 0; block < 300; ++block)
            for (size_t i = 0; i < 480; ++i) {
                double x = double(all[block * channels * 480 + i]);
                for (double& s : pole) x = s += (x - s) * .01;  // some 80 Hz, four times
                if (block >= 200) sum += x * x;
            }
        low[pressed] = float(std::sqrt(sum));
    }
    std::printf("  below 80 Hz: %.3f, pressed %.3f\n", double(low[0]), double(low[1]));
    CHECK(low[1] > 5 * low[0]);
}

TEST(app_panel_works_the_machine) {  // through the queue, down to the OS
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    Mouse events(panel);
    panel.post = [&](const PanelEvent& e) { p.withEngine([&](k2::app::Engine& engine) { CHECK(engine.post(e)); }); };
    events.down(middle("setup"));
    events.up();
    play(p, 40);
    CHECK(screen(p).find("SetupMode") != std::string::npos);
    const auto led = [&](const char* id) { return painted(panel).getPixelAt(int(middle(id).x) + 30, int(middle(id).y + Panel::kBar)).getRed(); };
    panel.timerCallback();
    CHECK(led("setup") > 200 && led("program") < 100);
}

TEST(app_panel_messages) {
    Folder f(false);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    const auto image = painted(panel);
    bool text = false;
    for (int x = 130; x < 650 && !text; ++x) text = image.getPixelAt(x, 134 + int(Panel::kBar)).getBrightness() < .5f;
    CHECK(text && p.message().contains("ROM"));
    Mouse m(panel);
    juce::String err;
    CHECK(p.drives().insertFiles({write(f, "x.krz", {1})}, err));
    const auto slot = [&] { return brightness(painted(panel), juce::Rectangle<int>(60, 12).withCentre({int(middle("scsi1").x) - 66, int(middle("scsi1").y + Panel::kBar)})); };  // where its name begins
    const float empty = slot();
    panel.timerCallback();
    CHECK(slot() != empty);
    CHECK(!panel.settingsPage().isVisible());
    m.down(middle("settings"));
    m.up();
    CHECK(panel.settingsPage().isVisible());
}

TEST(app_panel_without_keyboard) {  // like the rack module: the window ends under the buttons, with the drives
    Folder f(false);
    K2Processor p(false);
    {
        Panel panel(p);
        Mouse m(panel);
        const auto whole = painted(panel);
        const auto press = [&](const char* id) { m.down(middle(id)); m.up(); };
        press("hideKeyboard");
        CHECK(panel.getWidth() == 1200 && panel.getHeight() == 384);
        const auto image = painted(panel);
        int wrong = 0;
        const auto differs = [&](int x, int y, int from) {  // more than by the rounding of an edge
            return std::abs(image.getPixelAt(x, y).getBrightness() - whole.getPixelAt(x, from).getBrightness()) > .01f;
        };
        for (int x = 0; x < 1180; ++x)  // right of it the window has its resize corner
            for (int y = 0; y < 384; ++y) wrong += differs(x, y, y);
        CHECK_EQ(wrong, 0);
        m.take();
        m.down({350, 334});  // under the buttons, where the keys were
        m.up();
        CHECK(m.take().empty());
        press("enter");
        CHECK_EQ(m.take().size(), size_t(2));
        const auto slot = middle("scsi0");
        panel.filesDropped({write(f, "disk.img", std::vector<uint8_t>(1 << 20)).getFullPathName()}, int(slot.x), int(slot.y + Panel::kBar));
        CHECK(p.drives().text(k2::Drive::Scsi0).isNotEmpty());
        press("settings");  // needs the whole height
        CHECK_EQ(panel.getHeight(), 596);
        panel.settingsPage().setVisible(false);
        CHECK_EQ(panel.getHeight(), 384);
        panel.setSize(900, 288);
    }
    Panel again(p);
    CHECK(again.getWidth() == 900 && again.getHeight() == 288);
    Mouse m(again);
    m.down(middle("hideKeyboard"));
    m.up();
    CHECK(again.getWidth() == 900 && again.getHeight() == 447);
}

TEST(app_panel_remembers_its_size) {
    Folder f(false);
    K2Processor p(false);
    { Panel(p).setSize(900, 447); }
    Panel again(p);
    CHECK(again.getWidth() == 900 && again.getHeight() == 447);
}

// Saved by the stage 4 build: version, parameters and MEMORY, nothing else.
TEST(app_old_project) {
    if (noRoms()) return;
    Folder f;
    juce::MemoryBlock old;
    std::string program;
    {
        useRoms(f, romsOf(f, "1.0C"));
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && p.hasOs("1.0C") && !p.hasOs(kNew));
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        program = chosen(p);
        const auto now = stateOf(p);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(now.getData(), int(now.getSize()));
        xml->deleteAllChildElementsWithTagName("DISKS");
        for (auto* e : xml->getChildByName("PARAMETERS")->getChildIterator())
            if (e->getStringAttribute("id") == "volume") e->setAttribute("value", 1.0);
        auto* parameters = xml->getChildByName("PARAMETERS");
        parameters->removeChildElement(parameters->getChildByAttribute("id", "boost"), true);  // came later
        CHECK(!xml->getChildByName("SAMPLES"));
        juce::AudioProcessor::copyXmlToBinary(*xml, old);
    }
    useRoms(f, bothRoms());  // both versions
    {
        K2Processor p(false);
        load(p, old);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && p.message().isEmpty() && chosen(p) == program && get(p, "volume") == 1 && get(p, "boost") == 0);
        CHECK(memoryIn(stateOf(p)).startsWith("1.0C:"));
    }
    useRoms(f, romsOf(f, kNew));  // its version is missing
    {
        K2Processor p(false);
        load(p, old);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && p.message().contains("OS 1.0C") && p.message().contains("stays in the project"));
        play(p, 50);
        CHECK(memoryIn(stateOf(p)) == memoryIn(old));
    }
}

TEST(app_os_choice) {
    if (noRoms()) return;
    Folder f;
    for (const char* os : {"1.0C", kNew}) {
        useRoms(f, romsOf(f, os));
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == os && started(p));
    }
    juce::String err;
    const auto none = f.dir.getChildFile("roms 1.0C");
    none.getChildFile("eng_hi.bin").deleteFile();
    none.getChildFile("fx.bin").deleteFile();
    {
        K2Processor p(false);
        CHECK(!p.setRomFolder(none, err));
        CHECK(err.contains("fx") && err.contains("eng387_hi, eng387_lo (for OS v3.87C) or eng_hi (for OS v1.0C)"));
    }
    useRoms(f, bothRoms());
    // The standalone app of stage 4 leaves memory-1.0C.nv behind.
    auto mine = savedRam();
    write(f, "memory-1.0C.nv", mine);
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        const auto newer = chosen(p);
        p.setOs("1.0C");
        CHECK(p.os() == "1.0C" && std::atoi(chosen(p).c_str()) == 1);
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 5)}});
        const auto older = chosen(p);
        p.setOs(kNew);
        CHECK(p.os() == kNew && chosen(p) == newer);
        p.setOs("1.0C");
        CHECK(chosen(p) == older && p.message().isEmpty());
    }
    {
        K2Processor p(true);  // the choice stays
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && std::atoi(chosen(p).c_str()) == 5);
    }
    K2Processor p(false);  // but not for new plugins; and their projects keep both memories
    p.prepareToPlay(48000, 480);
    CHECK(p.os() == kNew);
    play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    p.setOs("1.0C");
    CHECK(p.os() == "1.0C" && memoryIn(stateOf(p)).startsWith("1.0C:"));
    p.setOs(kNew);
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
    p.setOs("1.0C");
    play(p, 150, {{0, juce::MidiMessage::programChange(1, 7)}});
    K2Processor q(false);
    load(q, stateOf(p));
    q.prepareToPlay(48000, 480);
    CHECK(q.os() == "1.0C" && std::atoi(chosen(q).c_str()) == 7 && q.message().isEmpty());
    q.setOs(kNew);
    CHECK(q.os() == kNew && std::atoi(chosen(q).c_str()) == 84);
}

// One version is enough. The K2000s of v1.0C had no setup ROMs, so it must not ask for them; v3.87C has its programs there.
TEST(app_one_version) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto older = romsOf(f, "1.0C"), newer = romsOf(f, kNew);
    {
        useRoms(f, newer);
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && p.addForOther() == "To use OS v1.0C as well, add eng_hi, eng_lo.");
        CHECK(p.setRomFolder(bothRoms(), err) && p.addForOther().isEmpty());
    }
    for (const auto& dir : {older, newer}) dir.getChildFile("su_lo.bin").deleteFile();
    f.dir.getChildFile("factory-1.0C.nv").deleteFile();
    f.dir.getChildFile("settings.xml").deleteFile();
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(!p.setRomFolder(newer, err) && err.contains("su_lo (for OS v3.87C) or eng_hi, eng_lo (for OS v1.0C)"));
    CHECK(p.setRomFolder(older, err));  // one of the two is as good as none
    CHECK(waitUntil([&] { return started(p); }, 300000) && p.os() == "1.0C" && p.message().isEmpty());
    CHECK(p.addForOther() == "To use OS v3.87C as well, add eng387_hi, eng387_lo, su_lo.");
    play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
    CHECK_EQ(std::atoi(chosen(p).c_str()), 84);
}

// Every setup ROM is a choice with a memory of its own. A dump read as a larger chip works too.
TEST(app_setup_roms) {
    const juce::File roms(K2_ROM_DIR);
    for (const char* name : {"eng387_hi", "su_hi", "su6_hi", "su6_lo", "su1_hi", "su1_lo", "su3_hi", "su3_lo", "su4_hi", "su4_lo", "suvx_hi", "suvx_lo", "rm1_1", "rm2_1"})
        if (!roms.getChildFile(juce::String(name) + ".bin").existsAsFile()) return std::puts("  skip: not all setup ROMs"), void();
    Folder f;
    const auto dir = f.dir.getChildFile("all");
    roms.copyDirectoryTo(dir);
    auto font = readFile((dir.getFullPathName() + "/lcd_font.bin").toStdString());
    const auto once = font;
    font.insert(font.end(), once.begin(), once.end());
    CHECK_EQ(font.size(), size_t(2048));
    dir.getChildFile("lcd_font.bin").replaceWithData(font.data(), font.size());
    useRoms(f, dir);
    const auto choose = [](K2Processor& p, int n) { play(p, 150, {{0, juce::MidiMessage::programChange(1, n)}}); };
    const auto number = [](K2Processor& p) { return std::atoi(chosen(p).c_str()); };
    const std::pair<const char*, const char*> first[] = {{"3.87C-1.0", "3rd World Order"}, {"3.87C-VX", "Acoustic Piano"}, {"3.87C-6.0", "Acoustic Piano"}, {"3.87C-3.0", "3rd World Order"}, {"3.87C-4.0", "3rd World Order"}, {kNew, "3rd World Order"}};
    for (bool standalone : {true, false}) {
        juce::MemoryBlock project;
        {
            K2Processor p(standalone);
            p.prepareToPlay(48000, 480);
            CHECK(waitUntil([&] { return started(p); }, 60000) && p.os() == kNew);  // v1.2TS is the default; until then no other can be chosen
            CHECK(p.hasOs("1.0C") && p.addForOther().isEmpty());
            int n = 10;
            for (const auto& [os, name] : first) {
                p.setOs(os);
                CHECK(waitUntil([&] { return p.os() == os; }, 300000) && p.message().isEmpty());
                CHECK(chosen(p).find(name) != std::string::npos);
                choose(p, n++);
            }
            project = stateOf(p);
        }
        K2Processor q(standalone);
        if (!standalone) load(q, project);
        q.prepareToPlay(48000, 480);
        CHECK(q.os() == kNew && number(q) == 15);
        q.setOs("3.87C-4.0");
        CHECK_EQ(number(q), 14);
        q.setOs("3.87C-3.0");
        CHECK_EQ(number(q), 13);
        q.setOs("3.87C-6.0");
        CHECK_EQ(number(q), 12);
        q.setOs("3.87C-VX");
        CHECK_EQ(number(q), 11);
        q.setOs("3.87C-1.0");
        CHECK_EQ(number(q), 10);
    }
    dir.getChildFile("su6_lo.bin").deleteFile();
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.addForOther() == "To use OS v3.87C with setup ROM v6.0 as well, add su6_lo.");
}

// Setup ROM v1.0 lists the Orchestral programs; Settings says so while their samples are missing.
TEST(app_missing_expansion) {
    if (noRoms()) return;
    Folder f;
    const auto dir = f.dir.getChildFile("roms"), rm1 = f.dir.getChildFile("rm1");
    bothRoms().copyDirectoryTo(dir);
    rm1.createDirectory();
    int setup = 0, chips = 0;
    for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false)) {
        const auto n = romIn(r);
        if (n.startsWith("su1")) setup += r.copyFileTo(dir.getChildFile(n + ".bin"));
        if (n.startsWith("rm1")) chips += r.copyFileTo(rm1.getChildFile(n + ".bin"));
    }
    if (setup != 2 || chips != 4) return std::puts("  skip: not setup ROM v1.0 and RM-1"), void();
    useRoms(f, dir);
    const juce::String lacks = "Some programs above 199 are silent or incomplete without RM-1 Orchestral (rm1_1 to rm1_4 in the guide).";
    const auto loudest = [](K2Processor& p) {  // 909 is all Orchestral
        using M = juce::MidiMessage;
        CHECK(ready(p));
        play(p, 100, {{0, M::controllerEvent(1, 0, 9)}, {0, M::controllerEvent(1, 32, 9)}, {0, M::programChange(1, 9)}});
        float peak = 0;
        for (float x : play(p, 100, {{0, M::noteOn(1, 60, juce::uint8(120))}})) peak = std::max(peak, std::abs(x));
        play(p, 100, {{0, M::noteOff(1, 60)}});
        return peak;
    };
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK(p.os() == kNew && p.missingSamples().isEmpty());  // v1.2TS has no such programs
    for (const char* os : {"1.0C", "3.87C-1.0"}) {
        p.setOs(os);
        CHECK(waitUntil([&] { return p.os() == os; }, 300000) && p.message().isEmpty());
        CHECK(p.missingSamples() == lacks);
        CHECK(loudest(p) < .001f);
    }
    CHECK(rm1.copyDirectoryTo(dir));
    for (const char* os : {"3.87C-1.0", "1.0C"}) {
        p.setOs(os);
        p.restartMachine();
        CHECK(p.os() == os && p.missingSamples().isEmpty());
        CHECK(loudest(p) > .01f);
    }
}

// v1.0C finds nothing in the 512 KB setup ROMs, so it gets one that it can read when there is one.
TEST(app_setup_rom_of_1_0) {
    if (noRoms()) return;
    Folder f;
    std::map<juce::String, juce::File> all;
    for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false))
        if (const auto n = romIn(r); n.startsWith("su")) all.emplace(n, r);
    for (const char* name : {"su1_hi", "su1_lo", "su3_hi", "su3_lo", "suvx_hi", "suvx_lo"})
        if (!all.count(name)) return std::puts("  skip: not setup ROMs v1.0, v3.0 and K2VX"), void();
    const auto program = [&](std::initializer_list<const char*> setups, int bank) {
        const auto dir = f.dir.getChildFile("roms");
        dir.deleteRecursively();
        romsOf(f, "1.0C").copyDirectoryTo(dir);
        for (const char* n : {"su_hi.bin", "su_lo.bin"}) dir.getChildFile(n).deleteFile();
        for (const char* setup : setups)
            for (const char* half : {"_hi", "_lo"}) all.at(juce::String(setup) + half).copyFileTo(dir.getChildFile(juce::String(setup) + half + ".bin"));
        useRoms(f, dir);
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && p.message().isEmpty());
        using M = juce::MidiMessage;
        play(p, 150, {{0, M::controllerEvent(1, 0, bank)}, {0, M::controllerEvent(1, 32, bank)}, {0, M::programChange(1, 9)}});
        const auto name = chosen(p);
        return name.find("Not Found") == std::string::npos ? std::atoi(name.c_str()) : 0;
    };
    CHECK_EQ(program({"suvx", "su1"}, 9), 909);
    CHECK_EQ(program({"suvx", "su", "su3"}, 8), 809);
    CHECK_EQ(program({"suvx"}, 0), 9);
}

// Version 1.1.0 had one memory for v3.87C, whatever the setup ROM.
TEST(app_memory_of_1_1_0) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto number = [](K2Processor& p) { return ready(p) ? std::atoi(chosen(p).c_str()) : -1; };
    const auto choose = [](K2Processor& p, int n) { play(p, 150, {{0, juce::MidiMessage::programChange(1, n)}}); };
    juce::MemoryBlock project;
    std::vector<uint8_t> mine;
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        choose(p, 84);
        p.withEngine([&](k2::app::Engine& e) { mine = e.ram(); });
        const auto now = stateOf(p);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(now.getData(), int(now.getSize()));
        xml->getChildByName("MEMORY")->setAttribute("os", "3.87C");
        juce::AudioProcessor::copyXmlToBinary(*xml, project);
    }
    {
        K2Processor p(false);
        load(p, project);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty() && memoryIn(stateOf(p)).startsWith("3.87C-1.2TS:"));
    }
    useRoms(f, romsOf(f, "1.0C"));  // no v3.87C at first
    {
        K2Processor p(false);
        load(p, project);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == "1.0C" && p.message().contains("OS 3.87C, whose ROM files") && memoryIn(stateOf(p)) == memoryIn(project));
        CHECK(p.setRomFolder(bothRoms(), err));
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty());
    }
    // The standalone's files: samples too, and the old ones stay as they are.
    const auto old = write(f, "memory-3.87C.nv", mine), oldSamples = write(f, "samples-3.87C.nv", std::vector<uint8_t>(1000, 7));
    const auto all = f.dir.getChildFile("all");
    bothRoms().copyDirectoryTo(all);
    f.dir.getChildFile("settings.xml").replaceWithText("<PROPERTIES><VALUE name=\"os\" val=\"3.87C\"/><VALUE name=\"romFolder\" val=\"" + all.getFullPathName() + "\"/></PROPERTIES>");
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty());
        p.withEngine([](k2::app::Engine& e) { CHECK_EQ(e.machine().samples()[499], 0x0707); });
    }
    CHECK(f.dir.getChildFile("memory-3.87C-1.2TS.nv").getSize() == 0x102000 && f.dir.getChildFile("samples-3.87C-1.2TS.nv").getSize() >= 1000);
    CHECK(readFile(old.getFullPathName().toStdString()) == mine && oldSamples.getSize() == 1000);
    // Another setup ROM comes: the memory stays with its own.
    for (const char* name : {"suvx_hi.bin", "suvx_lo.bin"}) juce::File(K2_ROM_DIR).getChildFile(name).copyFileTo(all.getChildFile(name));
    write(f, "factory-3.87C-VX.nv", savedRam387());
    {
        K2Processor p(true);
        p.prepareToPlay(48000, 480);
        CHECK(p.os() == kNew && number(p) == 84);
        if (p.hasOs("3.87C-VX")) {
            p.setOs("3.87C-VX");
            CHECK(p.os() == "3.87C-VX" && number(p) == 1);
            p.setOs(kNew);
        }
        p.eraseMemory();
        CHECK_EQ(number(p), 1);
    }
    f.dir.getChildFile("memory-3.87C-1.2TS.nv").deleteFile();
    K2Processor p(true);  // erased is erased
    p.prepareToPlay(48000, 480);
    CHECK(p.os() == kNew && number(p) == 1 && old.existsAsFile());
}

TEST(app_memory_of_1_1_0_not_for_387j) {  // the old memory is v3.87C's: with only v3.87J there, it waits for v3.87C
    if (noRoms() || !bothRoms().getChildFile("eng387j_hi.bin").exists()) return;
    Folder f;
    const auto dir = f.dir.getChildFile("roms 3.87J");
    dir.createDirectory();
    for (const auto& r : bothRoms().findChildFiles(juce::File::findFiles, false))
        if (const auto n = r.getFileName(); !n.startsWith("eng") || n.startsWith("eng387j")) r.copyFileTo(dir.getChildFile(n));
    useRoms(f, dir);
    const auto old = write(f, "memory-3.87C.nv", savedRam387());
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    CHECK(waitUntil([&] { return started(p); }, 300000) && p.os().startsWith("3.87J"));
    CHECK(p.settings().getValue("memory387").isEmpty() && old.existsAsFile());
}

// v1.2TS is only for who has no memory yet: the others stay with the setup ROM that their version chose.
TEST(app_update_keeps_the_setup_rom) {
    if (noRoms()) return;
    constexpr const char* kBefore = "3.87C-1.0";
    Folder f;
    const auto all = f.dir.getChildFile("all");
    bothRoms().copyDirectoryTo(all);
    int halves = 0;
    for (const auto& r : juce::File(K2_ROM_DIR).findChildFiles(juce::File::findFiles, false))
        if (romIn(r).startsWith("su1_")) halves += r.copyFileTo(all.getChildFile(r.getFileName()));
    if (halves != 2) return std::puts("  skip: no setup ROM v1.0"), void();
    useRoms(f, all);
    const auto opens = [](K2Processor& p, const char* os, int program) {
        p.prepareToPlay(48000, 480);
        return ready(p) && p.os() == os && std::atoi(chosen(p).c_str()) == program && p.message().isEmpty();
    };
    std::vector<uint8_t> mine;
    juce::MemoryBlock project;
    {
        K2Processor p(false);
        CHECK(opens(p, kNew, 1));
        p.setOs(kBefore);
        CHECK(waitUntil([&] { return p.os() == kBefore; }, 300000));
        play(p, 150, {{0, juce::MidiMessage::programChange(1, 84)}});
        p.withEngine([&](k2::app::Engine& e) { mine = e.ram(); });
        const auto now = stateOf(p);
        const auto xml = juce::AudioProcessor::getXmlFromBinary(now.getData(), int(now.getSize()));
        while (auto* m = xml->getChildByName("MEMORY")) {
            if (m->getStringAttribute("os") == kBefore) {
                m->setAttribute("os", "3.87C");  // as 1.1.0 wrote it, and nothing else
                break;
            }
            xml->removeChildElement(m, true);
        }
        juce::AudioProcessor::copyXmlToBinary(*xml, project);
    }
    {
        K2Processor p(true);  // the very first start
        CHECK(opens(p, kNew, 1));
    }
    {
        write(f, "memory-3.87C-1.0.nv", mine);  // from 1.2.0; there is one for v1.2TS as well
        K2Processor p(true), plugin(false);
        CHECK(opens(p, kBefore, 84));
        CHECK(opens(plugin, kNew, 1));
        p.setOs(kNew);
    }
    {
        K2Processor p(true);  // a choice counts more
        CHECK(opens(p, kNew, 1));
    }
    for (const char* name : {"memory-3.87C-1.0.nv", "memory-3.87C-1.2TS.nv"}) f.dir.getChildFile(name).deleteFile();
    useRoms(f, all);
    write(f, "memory-3.87C.nv", mine);  // from 1.1.0
    K2Processor plugin(false), p(true);
    load(plugin, project);
    CHECK(opens(plugin, kBefore, 84));
    CHECK(opens(p, kBefore, 84));
}

// While the memory for one version is made, the other one is asked for, and that needs its own.
TEST(app_first_start_changes_os) {
    if (noRoms()) return;
    Folder f;
    for (const char* name : {"factory-1.0C.nv", "factory-3.87C-1.2TS.nv"}) f.dir.getChildFile(name).deleteFile();
    useRoms(f, romsOf(f, "1.0C"));
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    juce::String err;
    CHECK(p.message().contains("First start") && p.setRomFolder(bothRoms(), err));
    CHECK(waitUntil([&] { return started(p); }, 300000) && p.os() == kNew && p.message().isEmpty());
}

TEST(app_208j) {  // with only the v2.08J engine ROMs, it starts v2.08J, on setup ROM v1.2TS
    if (noRoms() || !bothRoms().getChildFile("eng208j_hi.bin").exists()) return;
    Folder f;
    const auto dir = f.dir.getChildFile("roms 2.08J");
    dir.createDirectory();
    for (const auto& r : bothRoms().findChildFiles(juce::File::findFiles, false))
        if (const auto n = r.getFileName(); !n.startsWith("eng") || n.startsWith("eng208j")) r.copyFileTo(dir.getChildFile(n));  // v2.08J alone
    useRoms(f, dir);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(waitUntil([&] { return started(p); }, 300000) && p.os() == "2.08J" && p.hasOs("2.08J") && !p.hasOs("3.87J-1.2TS"));
    CHECK(shows(p, "3rd World Order", 60));
}

TEST(app_old_os_with_k2000_plus) {  // K2000 + ROM in the folder takes v1.2TS's place: v3.01J can't read it, but keeps v1.0, v3.0 and v6.0
    if (noRoms() || !bothRoms().getChildFile("eng301j_hi.bin").exists()) return;
    Folder f;
    const auto dir = f.dir.getChildFile("roms plus");
    dir.createDirectory();
    for (const auto& r : bothRoms().findChildFiles(juce::File::findFiles, false)) r.copyFileTo(dir.getChildFile(r.getFileName()));
    const juce::File roms(K2_ROM_DIR);
    for (const char* su : {"su1", "su3", "su6"})
        for (const char* half : {"_hi.bin", "_lo.bin"}) roms.getChildFile(juce::String(su) + half).copyFileTo(dir.getChildFile(juce::String(su) + half));
    const juce::File tool = juce::File(K2_DOCS_DIR).getSiblingFile("tools").getChildFile("build_k2000_plus_rom.py");
    juce::ChildProcess python;
    if (!python.start(juce::StringArray{"python", tool.getFullPathName(), roms.getChildFile("su_hi.bin").getFullPathName(), roms.getChildFile("su_lo.bin").getFullPathName(),
                                        roms.getChildFile("suvx_hi.bin").getFullPathName(), roms.getChildFile("suvx_lo.bin").getFullPathName(), dir.getFullPathName()}) ||
        !python.waitForProcessToFinish(120000) || python.getExitCode() != 0)
        return;  // no Python here
    useRoms(f, dir);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(waitUntil([&] { return started(p); }, 300000));
    CHECK(!p.hasOs("3.01J-1.2TS") && !p.hasOs("2.08J"));
    CHECK(p.hasOs("3.01J-1.0") && p.hasOs("3.01J-3.0") && p.hasOs("3.01J-6.0") && p.hasOs("2.07C-1.0") && p.hasOs("2.07J-6.0"));
}

TEST(app_os_list) {  // each OS in the list of Settings starts, with the setup ROM now used where it takes one
    for (const char* eng : {"eng354j", "eng354c", "eng301j", "eng208j", "eng207c", "eng207j"})
        if (!bothRoms().getChildFile(juce::String(eng) + "_hi.bin").exists()) return;
    if (noRoms()) return;
    Folder f;
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    Panel panel(p);
    CHECK(waitUntil([&] { return started(p); }, 300000) && p.os() == kNew);
    for (const auto& [item, os] : {std::pair<const char*, const char*>{"v3.54J", "3.54J-1.2TS"}, {"v2.08J", "2.08J"}, {"v3.54C", "3.54C-1.2TS"},
                                   {"v3.01J", "3.01J-1.2TS"}, {"v2.07C", "2.07C-1.2TS"}, {"v2.07J", "2.07J-1.2TS"}, {"v3.87J", "3.87J-1.2TS"},
                                   {"v1.0C", "1.0C"}, {"v3.87C", kNew}}) {
        panel.settingsPage().open();
        bool chosen = false;
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* box = dynamic_cast<juce::ComboBox*>(c))
                for (int i = 0; i < box->getNumItems(); ++i)
                    if (box->getItemText(i) == item && box->isItemEnabled(box->getItemId(i)))
                        box->setSelectedId(box->getItemId(i), juce::sendNotificationSync), chosen = true;
        CHECK(chosen && waitUntil([&] { return started(p) && p.os() == os; }, 300000));
        if (p.os() != os) std::printf("  %s: %s\n", item, p.os().toRawUTF8());
    }
}

TEST(app_rom_folder_changes) {  // while it runs: nothing is lost, and what is new can be chosen
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const juce::File all(bothRoms()), older = romsOf(f, "1.0C"), newer = romsOf(f, kNew);
    const auto choose = [](K2Processor& p, int program) { play(p, 150, {{0, juce::MidiMessage::programChange(1, program)}}); };
    const auto number = [](K2Processor& p) { return std::atoi(chosen(p).c_str()); };
    useRoms(f, all);
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        choose(p, 84);
        CHECK(p.setRomFolder(newer, err) && !p.hasOs("1.0C"));
        p.setOs("1.0C");
        CHECK(p.os() == kNew && number(p) == 84);
        CHECK(p.setRomFolder(older, err));
        p.restartMachine();  // the ROMs of the one running are gone
        CHECK(p.os() == kNew && number(p) == 84 && p.message().contains("eng387"));
        p.eraseMemory();
        CHECK(p.os() == kNew && number(p) == 84);
        CHECK(p.setRomFolder(all, err));
        p.restartMachine();
        CHECK(p.os() == kNew && number(p) == 84 && p.message().isEmpty());
    }
    useRoms(f, older);
    juce::MemoryBlock project;
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        choose(p, 84);
        project = stateOf(p);
        CHECK(p.setRomFolder(all, err) && p.hasOs(kNew));
        p.restartMachine();
        CHECK(p.os() == "1.0C" && number(p) == 84);
        p.setOs(kNew);
        CHECK(p.os() == kNew && p.message().isEmpty());
    }
    useRoms(f, newer);
    K2Processor p(false);
    load(p, project);
    p.prepareToPlay(48000, 480);
    CHECK(p.os() == kNew && p.message().contains("1.0C"));
    choose(p, 3);
    CHECK(p.setRomFolder(all, err));  // what the message asks for
    CHECK(p.os() == "1.0C" && number(p) == 84 && p.message().isEmpty());
    choose(p, 5);
    K2Processor q(false);
    load(q, stateOf(p));
    q.prepareToPlay(48000, 480);
    CHECK(q.os() == "1.0C" && number(q) == 5 && q.message().isEmpty());
    q.setOs(kNew);
    CHECK(q.os() == kNew && number(q) == 3);
}

// The old version runs on while the other one's first memory is made, and its own must not end up under the new name.
TEST(app_os_first_start_while_running) {
    if (noRoms()) return;
    Folder f;
    f.dir.getChildFile("factory-1.0C.nv").deleteFile();
    K2Processor p(true);
    p.prepareToPlay(48000, 480);
    p.setOs("1.0C");
    CHECK(p.message().contains("First start") && p.os() == kNew);
    for (int i = 0; i < 30; ++i) p.timerCallback();  // a minute
    CHECK(!f.dir.getChildFile("memory-1.0C.nv").exists());
    CHECK(waitUntil([&] { return p.os() == "1.0C"; }, 300000) && p.message().isEmpty());
    p.setOs(kNew);
    CHECK(p.os() == kNew && f.dir.getChildFile("memory-1.0C.nv").getSize() == 0x42000);
}

TEST(app_drives) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto image = write(f, "one.img", disk({{"NEWFILE.KRZ", sampleFile()}}));
    const auto before = read(image);
    juce::MemoryBlock state;
    {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        auto& d = p.drives();
        CHECK(!d.insert(k2::Drive::Scsi0, f.dir.getChildFile("no.img"), err) && err.contains("no.img"));
        CHECK(!d.insert(k2::Drive::Floppy, image, err) && err.contains("not a floppy"));
        CHECK(!d.insert(k2::Drive::Scsi0, write(f, "bad.img", std::vector<uint8_t>(1000)), err) && err.contains("1000 bytes"));
        CHECK(d.text(k2::Drive::Scsi0).isEmpty());
        CHECK(d.insert(k2::Drive::Scsi0, image, err) && d.text(k2::Drive::Scsi0) == "one.img");
        CHECK(d.insert(k2::Drive::Scsi0, image, err) && d.text(k2::Drive::Scsi0) == "one.img");  // again: still for writing
        toDrive(p, 1);
        loadFirst(p, "NEWFILE");
        program200(p);
        CHECK(sound(p) > .01f);
        {
            K2Processor second(false);  // the same image in another instance
            second.drives().insert(k2::Drive::Scsi1, image, err);
            CHECK(second.drives().text(k2::Drive::Scsi1) == "one.img (read only)");
        }
        d.eject(k2::Drive::Scsi0, err);
        CHECK(d.text(k2::Drive::Scsi0).isEmpty());
        d.insert(k2::Drive::Scsi0, image, err);
        const auto floppy = f.dir.getChildFile("new.img");
        CHECK(d.createEmpty(k2::Drive::Floppy, floppy, err) && floppy.getSize() == 1474560);
        CHECK(!d.createEmpty(k2::Drive::Scsi1, floppy, err) && err.contains("exists"));
        // The OS saves on it, and the file has it.
        toDrive(p, -1);
        CHECK(shows(p, "Floppy"));
        press(p, Button::Soft3);
        CHECK(shows(p, "Save selection:"));
        press(p, Button::Soft5);
        for (int i = 0; i < 6 && screen(p).find("Save as:") == std::string::npos; ++i) press(p, Button::Soft5, 50);  // dependent objects?
        CHECK(shows(p, "Save as:"));
        press(p, Button::Soft5);
        CHECK(shows(p, "Use current directory"));
        const auto blank = read(floppy);
        press(p, Button::Soft5, 0);
        for (int i = 0; i < 6000 && read(floppy) == blank; ++i) play(p, 1);
        // Not now: the OS would write the rest on the next disk.
        CHECK(!d.eject(k2::Drive::Floppy, err) && err.contains("writing"));
        CHECK(!d.createEmpty(k2::Drive::Floppy, f.dir.getChildFile("other.img"), err) && err.contains("writing"));
        CHECK(d.text(k2::Drive::Floppy) == "new.img" && !f.dir.getChildFile("other.img").exists());
        CHECK(shows(p, "DiskMode", 60));
        CHECK(dosFiles(read(floppy)).count("NEWFILE KRZ") == 1);
        CHECK(waitUntil([&] { return d.eject(k2::Drive::Floppy, err); }, 5000) && d.insert(k2::Drive::Floppy, floppy, err));
        state = stateOf(p);
    }
    CHECK(read(image) == before);  // read only by the OS: not a byte changed
    image.moveFileTo(f.dir.getChildFile("moved.img"));
    K2Processor p(false);
    load(p, state);
    p.prepareToPlay(48000, 480);
    CHECK(started(p) && p.message().contains("one.img") && p.message().contains("not found"));
    CHECK(p.drives().text(k2::Drive::Floppy) == "new.img" && p.drives().text(k2::Drive::Scsi0).isEmpty());
    f.dir.getChildFile("moved.img").moveFileTo(image);
    K2Processor again(false);
    load(again, stateOf(p));  // saved meanwhile, it still knows the disk
    CHECK(again.drives().text(k2::Drive::Scsi0) == "one.img" && again.message().isEmpty() == started(again));
    again.drives().eject(k2::Drive::Scsi0, err);
    image.setReadOnly(true);
    CHECK(again.drives().insert(k2::Drive::Scsi0, image, err) && again.drives().text(k2::Drive::Scsi0) == "one.img (read only)");
    image.setReadOnly(false);
    again.drives().eject(k2::Drive::Scsi0, err);
#ifdef _WIN32
    std::FILE* held = _fsopen(image.getFullPathName().toRawUTF8(), "r+b", _SH_DENYRW);
    CHECK(held && !again.drives().insert(k2::Drive::Scsi0, image, err) && err.contains("could not be opened"));
    if (held) std::fclose(held);
#endif
}

// A CD as .iso, as raw sectors behind a .cue written elsewhere, and what isn't one.
TEST(app_cd) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    auto iso = disk({{"NEWFILE.KRZ", sampleFile()}});
    iso.resize((iso.size() + 2047) / 2048 * 2048);
    std::vector<uint8_t> raw;
    for (size_t s = 0; s < iso.size(); s += 2048) {
        std::vector<uint8_t> sector(2352, 0xFF);
        sector[0] = sector[11] = 0;
        sector[15] = 1;
        std::copy_n(iso.begin() + std::ptrdiff_t(s), 2048, sector.begin() + 16);
        raw.insert(raw.end(), sector.begin(), sector.end());
    }
    write(f, "Disc.BIN", raw);
    const auto cue = f.dir.getChildFile("disc.cue");
    cue.replaceWithText("FILE \"D:\\Rips\\disc.bin\" BINARY\n  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n");
    for (const auto& file : {write(f, "disc.iso", iso), cue}) {
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        CHECK(p.drives().insert(k2::Drive::Scsi1, file, err));
        CHECK(p.drives().text(k2::Drive::Scsi1) == file.getFileName());
        toDrive(p, 2);
        loadFirst(p, "NEWFILE");
        program200(p);
        CHECK(sound(p) > .01f);
    }
    K2Processor p(false);
    cue.replaceWithText("nothing");
    CHECK(!p.drives().insert(k2::Drive::Scsi1, cue, err) && err.contains("no image"));
    cue.replaceWithText("FILE \"gone.bin\" BINARY");
    CHECK(!p.drives().insert(k2::Drive::Scsi1, cue, err) && err.contains("gone.bin"));
    CHECK(!p.drives().insert(k2::Drive::Floppy, f.dir.getChildFile("disc.iso"), err));
}

TEST(app_folder_from_a_mac) {  // what macOS adds to a folder is no K2000 file, and not worth a message
    Folder f(false);
    juce::String err;
    Drives d([](k2::Drive) {});
    const auto dir = f.dir.getChildFile("sounds");
    dir.createDirectory();
    for (const char* name : {"ONE.KRZ", "._ONE.KRZ", ".DS_Store"}) dir.getChildFile(name).replaceWithText("PRAM");
    CHECK(d.insertFiles({dir}, err) && err.isEmpty());
    CHECK(d.text(k2::Drive::Scsi1) == "ONE.KRZ");
}

TEST(app_cue_without_quotes) {
    Folder f(false);
    juce::String err;
    Drives d([](k2::Drive) {});
    write(f, "My Disc 1.iso", std::vector<uint8_t>(2048 * 20));
    const auto cue = f.dir.getChildFile("disc.cue");
    cue.replaceWithText("FILE My Disc 1.iso BINARY\n  TRACK 01 MODE1/2048\n");
    CHECK(d.insert(k2::Drive::Scsi1, cue, err) && d.medium(k2::Drive::Scsi1).sectors == 80);
    // The same file again, but now it can't be used: the disk stays in.
    cue.replaceWithText("FILE \"gone.iso\" BINARY\n");
    CHECK(!d.insert(k2::Drive::Scsi1, cue, err) && err.contains("gone.iso"));
    CHECK(d.text(k2::Drive::Scsi1) == "disc.cue" && d.medium(k2::Drive::Scsi1).sectors == 80);
}

TEST(app_two_disks_at_once) {  // from two threads: the machine gets the one that the drive has
    Folder f(false);
    const auto one = write(f, "one.img", std::vector<uint8_t>(512 * 100)), two = write(f, "two.img", std::vector<uint8_t>(512 * 200));
    uint32_t sectors = 0;  // as the machine has it
    std::mutex state;  // the processor's stateLock_
    Drives* drives = nullptr;
    Drives d([&](k2::Drive drive) {
        const std::lock_guard<std::mutex> lock(state);
        if (drives->medium(drive).sectors == 100) juce::Thread::sleep(500);  // held up by something else
        sectors = drives->medium(drive).sectors;
    });
    drives = &d;
    std::thread first([&] { juce::String err; d.insert(k2::Drive::Scsi0, one, err); });
    CHECK(waitUntil([&] { return d.medium(k2::Drive::Scsi0).sectors == 100; }, 5000));
    juce::String err;
    CHECK(d.insert(k2::Drive::Scsi0, two, err));
    first.join();
    CHECK_EQ(sectors, d.medium(k2::Drive::Scsi0).sectors);
}

TEST(app_anything_goes) {  // sound on one thread; mouse, disks, projects, sample rates and both versions on another, as they come
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto a = write(f, "newfile.krz", sampleFile());
    for (unsigned seed = 1; seed <= 3; ++seed) {
        std::mt19937 random(seed);
        const auto dice = [&](int n) { return int(random() % unsigned(n)); };
        K2Processor p(seed == 2);
        p.prepareToPlay(48000, 480);
        std::atomic<bool> done{false};
        std::atomic<int> bad{0};
        std::thread audio([&, seed] {
            std::mt19937 r(seed + 100);
            juce::MidiBuffer midi;
            while (!done) {
                const int size = 1 + int(r() % 1024);
                juce::AudioBuffer<float> block(p.getTotalNumOutputChannels(), size);
                midi.clear();
                for (int i = int(r() % 4); i > 0; --i) {
                    const uint8_t m[3] = {uint8_t(0x80 | r() % 0x70), uint8_t(r() % 128), uint8_t(r() % 128)};
                    midi.addEvent(m, (m[0] & 0xE0) == 0xC0 ? 2 : 3, int(r() % unsigned(size)));
                }
                {
                    const juce::ScopedLock lock(p.getCallbackLock());
                    p.processBlock(block, midi);
                }
                for (int c = 0; c < block.getNumChannels(); ++c)
                    for (int i = 0; i < size; ++i) bad += !(std::abs(block.getSample(c, i)) < 100);
                juce::Thread::sleep(1);
            }
        });
        {
            Panel panel(p);
            const auto post = panel.post;
            Mouse m(panel);
            panel.post = post;
            juce::MemoryBlock state = stateOf(p);
            for (int i = 0; i < 400; ++i) {
                const juce::Point<float> at(float(dice(1200)), float(dice(560)));
                const bool menu = at.y > (panel.getHeight() * 1200 < panel.getWidth() * 500 ? 308 : 520) || middle("settings").getDistanceFrom(at) < 60;  // these open a window
                switch (dice(16)) {
                    case 0: p.drives().insertFiles({a}, err); break;
                    case 1: p.drives().eject(k2::Drive(dice(3)), err); break;
                    case 2: p.drives().createEmpty(k2::Drive(dice(3)), f.dir.getChildFile(juce::String(seed * 1000 + unsigned(i)) + ".img"), err); break;
                    case 3: if (!dice(4)) p.setOs(kOsVersions[dice(int(std::size(kOsVersions)))]); break;
                    case 4: if (!dice(4)) p.restartMachine(); break;
                    case 5: state = stateOf(p); break;
                    case 6: if (!dice(4)) load(p, state); break;
                    case 7: p.prepareToPlay(std::array<double, 4>{44100, 48000, 96000, 22050}[size_t(dice(4))], 1024); break;
                    case 8: p.timerCallback(); break;
                    default:
                        if (!menu) m.down(at, !dice(5));
                        for (int k = dice(4); k > 0; --k) m.drag(at + juce::Point<float>(float(dice(400) - 200), float(dice(400) - 200)));
                        if (dice(3)) m.up();
                }
                panel.timerCallback();
                juce::Thread::sleep(5);
            }
        }
        done = true;
        audio.join();
        CHECK_EQ(bad.load(), 0);
        CHECK(started(p) && get(p, "pitchWheel") == .5f);
        std::printf("  %u: OS v%s, \"%s\"\n", seed, p.os().toRawUTF8(), p.message().toRawUTF8());
    }
}

TEST(app_image_cut_short) {  // while it is in the drive: what is left can be read
    if (noRoms()) return;
    Folder f;
    juce::String err;
    std::vector<uint8_t> v(512 * 400);
    for (size_t i = 0; i < v.size(); ++i) v[i] = uint8_t(i / 512);
    const auto image = write(f, "disc.iso", v);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(p.drives().insert(k2::Drive::Scsi1, image, err));
    {
        juce::FileOutputStream out(image);
        CHECK(out.openedOk() && out.setPosition(512 * 110) && out.truncate().wasOk());
    }
    p.withEngine([&](k2::app::Engine& e) {
        auto& port = e.machine().port(k2::Drive::Scsi1);
        const auto id = p.drives().medium(k2::Drive::Scsi1).id;
        for (uint32_t sector : {100u, 120u}) {
            CHECK(port.read(id, sector));
            CHECK(waitUntil([&] { return port.state() != k2::SectorPort::State::Waiting; }, 5000));
            const auto* got = port.data(id, sector);
            CHECK(sector < 110 ? got && got[0] == 100 && port.data(id, 109) && !port.data(id, 110) : !got);
        }
    });
}

TEST(app_drop_files) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto a = write(f, "a.krz", sampleFile()), text = write(f, "notes.txt", {1, 2, 3});
    write(f, "sub/deep/b.KRZ", sampleFile(3000));
    write(f, "sub/c.krz", sampleFile(3000));
    const auto umlaut = f.dir.getChildFile(juce::String::fromUTF8("K\xc3\xa4se mit sehr langem Namen.krz"));
    a.copyFileTo(umlaut);
    K2Processor p(false);
    p.prepareToPlay(48000, 480);
    CHECK(!p.drives().drop({write(f, "x/readme.doc", {1})
                               .getParentDirectory()}, err) && err.contains("No K2000 files"));
    err = {};
    CHECK(p.drives().drop({umlaut, a, f.dir.getChildFile("sub"), text}, err));
    CHECK(err.contains("notes.txt") && !err.contains("b.KRZ"));
    CHECK(p.drives().text(k2::Drive::Scsi1) == "4 files");
    toDrive(p, 2);
    press(p, Button::Soft2);
    CHECK(shows(p, "/4") && shows(p, "A        .KRZ") && shows(p, "B        .KRZ"));
    err = {};
    const auto state = stateOf(p);
    CHECK(p.drives().drop({a}, err) && err.isEmpty() && p.drives().text(k2::Drive::Scsi1) == "a.krz");
    CHECK(p.drives().drop({write(f, "floppy.img", disk({}, 2880))}, err) && p.drives().text(k2::Drive::Floppy) == "floppy.img");
    K2Processor q(false);
    a.deleteFile();
    load(q, state);
    CHECK(q.drives().text(k2::Drive::Scsi1) == "3 files" && q.drives().problem().contains("a.krz"));
}

TEST(app_samples_in_project) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto a = write(f, "newfile.krz", sampleFile());
    const auto samplesIn = [](const juce::MemoryBlock& state) {
        const auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
        const auto* m = xml->getChildByName("MEMORY");  // the first one is that of the OS now running
        const juce::XmlElement* s = nullptr;
        for (s = xml->getChildByName("SAMPLES"); s && s->getStringAttribute("os") != m->getStringAttribute("os");) s = s->getNextElementWithTagName("SAMPLES");
        return s ? s->getAllSubText() : juce::String();
    };
    float before = 0;
    juce::MemoryBlock state;
    for (bool standalone : {false, true}) {
        K2Processor p(standalone);
        p.prepareToPlay(48000, 480);
        CHECK(ready(p));
        play(p, 50);
        CHECK(samplesIn(stateOf(p)).isEmpty());
        CHECK(p.drives().insertFiles({a}, err));
        toDrive(p, 2);
        loadFirst(p, "NEWFILE");
        program200(p);
        before = sound(p);
        CHECK(before > .01f);
        if (standalone) break;
        state = stateOf(p);
        const auto packed = samplesIn(state);
        std::printf("  project of %d KB, %d of it samples\n", int(state.getSize() / 1024), int(packed.length() / 1024));
        CHECK(packed.length() > 1000 && samplesIn(stateOf(p)) == packed);
        p.restartMachine();
        CHECK(std::abs(sound(p) / before - 1) < .02f && samplesIn(stateOf(p)) == packed);
        p.setOs("1.0C");
        CHECK(samplesIn(stateOf(p)).isEmpty());
        p.setOs(kNew);
        CHECK(std::abs(sound(p) / before - 1) < .02f);
    }
    CHECK_EQ(f.dir.getChildFile("samples-3.87C-1.2TS.nv").getSize() / 2, 40002);
    {
        K2Processor q(false);
        load(q, state);
        q.prepareToPlay(48000, 480);
        CHECK(std::abs(sound(q) / before - 1) < .02f);
        CHECK(samplesIn(stateOf(q)) == samplesIn(state));
        auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), int(state.getSize()));
        auto* s = xml->getChildByName("SAMPLES");
        const auto text = s->getAllSubText();
        s->deleteAllTextElements();
        s->addTextElement("?" + text.substring(1, 300));
        juce::MemoryBlock damaged;
        juce::AudioProcessor::copyXmlToBinary(*xml, damaged);
        load(q, damaged);
        CHECK(started(q) && q.message().contains("damaged") && samplesIn(stateOf(q)) == samplesIn(damaged) && memoryIn(stateOf(q)) == memoryIn(damaged));
    }
    K2Processor q(true);  // from the files
    q.prepareToPlay(48000, 480);
    CHECK(ready(q));
    CHECK(q.message().isEmpty() && std::abs(sound(q) / before - 1) < .02f);
    const auto kept = f.dir.getChildFile("samples-3.87C-1.2TS.nv");
    const auto time = kept.getLastModificationTime();
    juce::Thread::sleep(20);
    for (int i = 0; i < 30; ++i) q.timerCallback();
    CHECK(kept.getLastModificationTime() == time);  // not written again
    q.eraseMemory();
    CHECK(!kept.exists() && sound(q) > .001f);
}

// 24 voices and a load at 128 frames; run by hand on a quiet computer too.
TEST(app_no_late_blocks) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    K2Processor p(false);
    p.prepareToPlay(48000, 128);
    CHECK(p.drives().insert(k2::Drive::Scsi0, write(f, "big.img", disk({{"NEWFILE.KRZ", sampleFile(700000)}})), err));
    toDrive(p, 1);
    press(p, Button::Soft2);
    CHECK(shows(p, "NEWFILE"));
    press(p, Button::Soft5);
    CHECK(shows(p, "Load this file as:"));
    press(p, Button::Soft5);
    CHECK(shows(p, "Append"));
    p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(Button::Soft5), 1}); });
    juce::AudioBuffer<float> audio(2, 128);
    std::vector<double> times;
    bool loaded = false;
    const auto from = juce::Time::getHighResolutionTicks();
    for (int b = 0; b < 40 * 375 && !loaded; ++b) {
        juce::MidiBuffer midi;
        if (b % 750 == 0)
            for (int k = 0; k < 24; ++k) midi.addEvent(note(true, 40 + 2 * k), 0);
        if (b == 40) p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(Button::Soft5), 0}); });
        if (b % 13 == 0) stateOf(p);  // the DAW saves meanwhile
        const auto start = juce::Time::getHighResolutionTicks();
        p.processBlock(audio, midi);
        times.push_back(1000 * juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - start));
        while (juce::Time::highResolutionTicksToSeconds(juce::Time::getHighResolutionTicks() - from) < b * 128 / 48000.) juce::Thread::yield();
        if (b > 400 && b % 50 == 0) loaded = screen(p).find("DiskMode") != std::string::npos;
    }
    CHECK(loaded && times.size() > 500);
    std::sort(times.begin(), times.end());
    std::printf("  %d blocks, half under %.2f ms, longest %.2f of 2.67\n", int(times.size()), times[times.size() / 2], times.back());
    CHECK(times[times.size() * 999 / 1000] < 2.67);  // other checks run beside this one
}

TEST(app_offline_render_waits) {
    if (noRoms()) return;
    Folder f;
    juce::String err;
    const auto image = write(f, "big.img", disk({{"NEWFILE.KRZ", sampleFile(300000)}}));
    std::vector<float> audio[2];
    std::vector<uint32_t> progress[2];
    for (int run : {0, 1}) {
        K2Processor p(false);
        p.setNonRealtime(true);
        p.prepareToPlay(48000, run ? 480 : 4800);
        CHECK(p.drives().insert(k2::Drive::Scsi0, image, err));
        int b = 0;
        const auto go = [&](int blocks) { for (int i = 0; i < blocks; ++i, ++b) { const auto x = play(p, run ? 10 : 1, {}, run ? 480 : 4800); (void)x; } };
        const auto tap = [&](Button key) {
            for (int down : {1, 0}) {
                p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Button, uint8_t(key), int16_t(down)}); });
                go(4);
            }
        };
        tap(Button::Disk);
        p.withEngine([&](k2::app::Engine& e) { e.post({k2::app::PanelEvent::Wheel, 0, 1}); });
        go(20);
        for (Button key : {Button::Soft2, Button::Soft5, Button::Soft5}) tap(key), go(10);
        CHECK(shows(p, "Append"));
        const auto written = [&] { uint32_t n = 0; p.withEngine([&](k2::app::Engine& e) { n = e.machine().sampleWrites(); }); return n; };
        const uint32_t before = written();
        tap(Button::Soft5);
        for (int i = 0; i < 40; ++i) go(1), progress[run].push_back(written() - before);
        audio[run] = play(p, run ? 100 : 10, {{0, note(true)}}, run ? 480 : 4800);
    }
    int apart = 0;  // in words; the OS loads some 300 in a millisecond
    for (size_t i = 0; i < progress[0].size(); ++i) apart = std::max(apart, std::abs(int(progress[0][i]) - int(progress[1][i])));
    std::printf("  %d words apart at most\n", apart);
    CHECK(apart < 600 && progress[0][4] < 300000 && progress[0].back() >= 300000);
    CHECK(loudest(audio[0]) > .001f);
}

int main(int argc, char** argv) {
    std::setbuf(stdout, nullptr);  // a crash keeps what was printed
    const juce::ScopedJuceInitialiser_GUI gui;  // the VST3 host needs the message manager
    return ens_test::run(argc, argv);
}

TEST(app_panel_computer_keys) {  // arrows, digits and the rest work the panel; what the DAW needs is left to it (James Whittaker's; Up and Down are ours)
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    using Key = juce::KeyPress;
    const struct { int key; k2::Button button; } keys[] = {
        {Key::upKey, k2::Button::Minus}, {Key::downKey, k2::Button::Plus}, {Key::leftKey, k2::Button::Left}, {Key::rightKey, k2::Button::Right},
        {Key::numberPad0, k2::Button::Digit0}, {Key::numberPad7, k2::Button::Digit7}, {'3', k2::Button::Digit3}, {Key::returnKey, k2::Button::Enter},
        {Key::escapeKey, k2::Button::Cancel}, {Key::backspaceKey, k2::Button::Clear}, {Key::numberPadAdd, k2::Button::Plus}, {Key::numberPadSubtract, k2::Button::Minus}};
    for (bool flipped : {false, true}) {  // what a key means does not change with the drawing
        p.settings().setValue("flipPad", flipped);
        panel.timerCallback();
        for (const auto& k : keys) {
            CHECK(panel.keyPressed(Key(k.key)) && panel.keyPressed(Key(k.key)));  // the second: the computer's repeat
            CHECK(m.take() == (Sent{{0, int(k.button), 1}}));
            CHECK(panel.keyStateChanged(false));
            CHECK(m.take() == (Sent{{0, int(k.button), 0}}));
        }
    }
    CHECK(panel.keyPressed(Key(Key::upKey)));
    panel.focusLost(juce::Component::focusChangedDirectly);
    CHECK(m.take() == (Sent{{0, int(k2::Button::Minus), 1}, {0, int(k2::Button::Minus), 0}}));
    CHECK(!panel.keyPressed(Key(Key::spaceKey)) && !panel.keyPressed(Key('s')) && !panel.keyPressed(Key('3', juce::ModifierKeys::ctrlModifier, 0)));
    panel.settingsPage().open();
    CHECK(!panel.keyPressed(Key(Key::upKey)) && m.take().empty());
}

TEST(app_panel_flip) {  // James Whittaker's: chosen on the settings page, for every skin
    Folder f(false);
    K2Processor p(false);
    Panel panel(p);
    Mouse m(panel);
    const auto click = [&](const char* text) {
        for (auto* c : panel.settingsPage().getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*>(c); b && b->getButtonText() == text) return b->onClick(), panel.timerCallback(), true;
        return false;
    };
    const struct { Skin skin; const char* name; } skins[] = {{Skin::Black, "Black"}, {Skin::Indigo, "Indigo"}, {Skin::K2500, "Rack"}, {Skin::K2000, "Flat rack"}};
    for (const auto& k : skins) {
        CHECK(click(k.name));
        const auto at = [&](const char* id, bool flipped) {
            for (const auto& i : Panel::layout(k.skin, flipped).items)
                if (std::string(i.id) == id) return i.area().getCentre();
            return juce::Point<float>();
        };
        const auto seven = at("7", false);
        CHECK(seven == at("1", true) && at("1", false) == at("7", true) && at("5", false) == at("5", true) && at("0", false) == at("0", true));
        const auto press = [&] {
            m.down(seven);
            m.up();
            return m.take()[0][1];
        };
        const auto sign = juce::Rectangle<float>(36, 18).withCentre(seven.translated(0, Panel::kBar)).toNearestInt();
        const auto before = brightness(painted(panel), sign);
        CHECK(press() == 7);
        CHECK(click("7 8 9 on top") && press() == 1 && brightness(painted(panel), sign) != before);
        juce::MemoryOutputStream png;  // to look at
        juce::PNGImageFormat().writeImageToStream(painted(panel), png);
        juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels/flipped-" + juce::String(int(k.skin)) + ".png").replaceWithData(png.getData(), png.getDataSize());
        CHECK(click("1 2 3 on top") && press() == 7 && brightness(painted(panel), sign) == before);
    }
}

// A panel in Original with a running synth, and its timer.
struct Running {
    explicit Running(const char* os) : p(false) {
        p.settings().setValue("original", true);
        p.settings().setValue("darkDisplay", true);
        p.prepareToPlay(48000, 480);
        if (p.os() != os) p.setOs(os);
        panel = std::make_unique<Panel>(p);
        panel->setSize(2400, 1192);
        CHECK(waitUntil([&] { p.patches().update(); return !p.patches().reading() && !p.patches().all().empty(); }, 30000));
        look();
    }
    void look(int rounds = 40, int size = 480) {  // a round: a thirtieth of a second
        for (int i = 0; i < rounds; ++i) {
            play(p, std::max(1, 1600 / size), {}, size);
            p.learn().poll();
            panel->timerCallback();
        }
    }
    void send(const juce::MidiMessage& m) { play(p, 1, {{0, m}}); }
    void note(int channel, int key = 60) {
        send(juce::MidiMessage::noteOn(channel, key, juce::uint8(90)));
        play(p, 5);
        send(juce::MidiMessage::noteOff(channel, key));
    }
    void key(int code, juce::juce_wchar c = 0, int mods = 0) { used = panel->keyPressed(juce::KeyPress(code, mods, c)); panel->keyStateChanged(false); }
    void type(const char* text) { for (; *text; ++text) key(std::toupper(*text), juce::juce_wchar(*text)); }
    std::pair<int, int> now() {
        int channel = -1, program = -1;
        p.patches().now(channel, program);
        return {channel + 1, program};
    }
    juce::String notice() { return panel->topBar().notice(); }
    // Until that is so, with all that the message loop would do meanwhile.
    bool until(const std::function<bool()>& done, int ms = 20000) {
        return waitUntil([&] {
            look(1);
            p.patches().update();
            p.edit().dispatchPendingMessages();
            return done();
        }, ms);
    }
    bool wheel(juce::Point<float> at, const juce::MouseWheelDetails& w) {  // over the panel's drawing, as it also comes from the pages; true: the synth's program went on
        const int before = now().second;
        const auto time = juce::Time::getCurrentTime();
        const auto where = (at + juce::Point<float>(0, Panel::kBar)) * (float(panel->getWidth()) / Panel::kWidth);
        panel->mouseWheelMove({juce::Desktop::getInstance().getMainMouseSource(), where, {}, 0, 0, 0, 0, 0, panel.get(), panel.get(), time, where, time, 1, false}, w);
        look(20);
        return now().second != before;
    }
    std::string line(int row) { return screen(p).substr(size_t(row) * 41, 40); }
    void keep(const char* name) {
        juce::MemoryOutputStream png;
        juce::PNGImageFormat().writeImageToStream(painted(*panel), png);
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
        dir.createDirectory();
        dir.getChildFile(name).replaceWithData(png.getData(), png.getDataSize());
    }
    Folder f;
    K2Processor p;
    std::unique_ptr<Panel> panel;
    bool used = false;
};

TEST(app_browser) {  // the list from the second machine, and choosing from it on the one that plays
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Folder f;
        K2Processor p(false);
        p.settings().setValue("original", true);
        p.settings().setValue("darkDisplay", true);
        p.prepareToPlay(48000, 480);
        if (p.os() != os) p.setOs(os);
        CHECK(p.os() == os);
        Panel panel(p);
        auto& patches = p.patches();
        const auto ready = [&] {
            return waitUntil([&] {
                patches.update();
                return !patches.reading() && !patches.all().empty();
            }, 30000);
        };
        CHECK(ready());
        CHECK_EQ(int(patches.all().size()), 199);
        CHECK(listed(patches, 2).name == (std::string(os) == "1.0C" ? "Vectoring 1" : "Stereo Grand") && !listed(patches, 2).inRam && !patches.find(200));
        const auto line = [&] { return juce::String(screen(p)).contains(listed(patches, 150).name); };
        play(p, 20);
        int channel = -1, program = -1;
        CHECK(patches.now(channel, program) && channel == 0 && program == 1);
        CHECK(!line());
        patches.choose(150);
        play(p, 40);
        CHECK(patches.now(channel, program) && program == 150 && line());
        patches.step(1);
        play(p, 40);
        CHECK(patches.now(channel, program) && program == 151);
        patches.choose(199);
        play(p, 40);
        patches.step(1);  // round to the first
        play(p, 40);
        CHECK(patches.now(channel, program) && program == 1);

        for (bool down : {true, false}) {  // another channel: the browser chooses on that one
            panel.post({k2::app::PanelEvent::Button, uint8_t(k2::Button::ChanUp), int16_t(down)});
            play(p, 30);
        }
        patches.choose(77);
        play(p, 40);
        CHECK(patches.now(channel, program) && channel == 1 && program == 77);

        panel.openPage(TopBar::Browser);
        CHECK(ready());
        auto& page = panel.browserPage();
        CHECK(page.isVisible() && page.shown().size() == 199);
        page.search().setText(std::string(os) == "1.0C" ? "vectoring" : "flute");
        page.choose(0, 0);
        const auto some = page.shown();
        CHECK(!some.empty() && some.size() < 12);
        for (int id : some) CHECK(listed(patches, id).name.containsIgnoreCase(page.search().getText()));
        page.search().setText("");
        patches.setFavourite(77, true);
        patches.update();
        page.choose(1, 0);
        CHECK(page.shown() == std::vector<int>{77});
        K2Processor other(false);
        CHECK(other.settings().getValue("favourites").startsWith("77 "));
        page.choose(3, 0);
        CHECK_EQ(int(page.shown().size()), 99);
        page.choose(0, 0);
        panel.timerCallback();
        CHECK(panel.keyPressed(juce::KeyPress(juce::KeyPress::rightKey)));
        play(p, 40);
        CHECK(patches.now(channel, program) && program == 78);
        for (int i = 0; i < 4; ++i) panel.timerCallback();
        if (std::string(os) == "1.0C") continue;
        const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile("build-app/panels");
        for (int k = 0; k < 3; ++k) {
            if (k == 1) page.choose(0, 1 + int(k2::app::Sound::Strings));
            if (k == 2) panel.openPage(TopBar::Main);
            panel.setSize(2400, 1192);
            juce::MemoryOutputStream png;
            juce::PNGImageFormat().writeImageToStream(painted(panel), png);
            dir.getChildFile("browser" + juce::String(k) + ".png").replaceWithData(png.getData(), png.getDataSize());
        }
        CHECK(panel.keyPressed(juce::KeyPress(juce::KeyPress::upKey)));  // the panel has the keys again
        panel.keyStateChanged(false);
    }
}

TEST(app_notices) {  // the bar says why a chosen program is not heard, and a click puts it right
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Running r(os);
        auto& p = r.p;
        auto& bar = r.panel->topBar();
        CHECK(r.notice().isEmpty());
        r.note(1);
        r.look();
        CHECK(r.notice().isEmpty());
        for (int i = 0; i < 3; ++i) press(p, Button::ChanUp);
        r.look();
        CHECK(r.now().first == 4 && r.notice().endsWith(" 1"));
        if (std::string(os) != "1.0C") r.keep("notice.png");
        bar.onNotice();
        r.look(60);
        CHECK(r.now().first == 1 && r.notice().isEmpty());
        r.note(3);
        r.look();
        CHECK(r.notice().isEmpty());  // channel 1 has just had notes as well: the host plays several
        press(p, Button::Disk);
        juce::Thread::sleep(10100);
        r.note(3);
        r.look();
        CHECK(r.notice().endsWith(" 3"));
        bar.onNotice();  // from another mode, and upwards
        r.look(60);
        CHECK(r.now().first == 3 && r.notice().isEmpty() && shows(p, "ProgramMode"));

        p.patches().choose(41);
        r.look();
        press(p, Button::Edit);
        r.look();
        CHECK(r.notice().startsWith("LCD"));
        p.patches().choose(77);
        r.look();
        CHECK(r.now().second == 41);  // the OS takes none there
        r.panel->openPage(TopBar::Browser);
        bar.onNotice();
        r.look(60);
        CHECK(r.notice().isEmpty() && r.panel->browserPage().isVisible() && shows(p, "ProgramMode"));  // and it stays on its page
        r.panel->openPage(TopBar::Main);
        p.patches().choose(77);
        r.look();
        CHECK(r.now().second == 77);

        press(p, Button::Edit);  // with a change: the OS asks whether to save it, and that is left to the user
        press(p, Button::Plus);
        r.look();
        bar.onNotice();
        r.look(60);
        CHECK(r.line(3).find("before exiting?") != std::string::npos);
        r.key(juce::KeyPress::escapeKey);  // Cancel
        r.look();
        CHECK(r.line(0).rfind("EditProg", 0) == 0);
        bar.onNotice();
        r.look(60);
        press(p, Button::Soft6);  // No
        r.look();
        CHECK(shows(p, "ProgramMode"));

        press(p, Button::Setup);
        r.look();
        CHECK(r.notice().startsWith("Setup"));
        bar.onNotice();
        r.look(60);
        CHECK(r.notice().isEmpty() && shows(p, "ProgramMode"));
    }
}

TEST(app_channels) {  // arrows, mouse wheel and list
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Running r(os);
        auto& bar = r.panel->topBar();
        r.p.patches().choose(41);
        bar.onChannel(1);
        r.look(60);
        CHECK(r.now().first == 2 && bar.channel() == 1);
        r.p.patches().choose(123);
        bar.onChannel(-1);
        bar.onChannel(-1);  // quickly, and round to the last
        r.look(3);
        CHECK(bar.channel() == 15);  // the bar is there already
        r.look(60);
        CHECK(r.now().first == 16 && bar.channel() == 15);
        const auto wheel = [&](float y) {
            const auto now = juce::Time::getCurrentTime();
            const auto at = TopBar::channelBox().getCentre().toFloat();
            bar.mouseWheelMove({juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0, 0, 0, 0, 0, &bar, &bar, now, at, now, 1, false}, {0, y, false, false, false});
        };
        for (int i = 0; i < 9; ++i) wheel(.3f);
        r.look(120);
        CHECK(r.now().first == 9);
        wheel(-.3f);
        r.look(60);
        CHECK(r.now().first == 8);

        press(r.p, Button::Song);
        r.note(2);
        r.look(6);
        bar.onChannels();
        auto& list = r.panel->channels();
        CHECK(list.isVisible());
        if (std::string(os) != "1.0C") r.keep("channels.png");
        const auto programs = r.p.patches().programs();
        CHECK(programs[0] == 41 && programs[1] == 123);
        const auto now = juce::Time::getCurrentTime();
        const auto at = list.row(1).getCentre().toFloat();
        list.mouseDown({juce::Desktop::getInstance().getMainMouseSource(), at, {}, 0, 0, 0, 0, 0, &list, &list, now, at, now, 1, false});
        CHECK(!list.isVisible());
        r.look(120, 2048);  // with large blocks the synth answers late
        CHECK(r.now() == std::make_pair(2, 123) && r.notice().isEmpty() && shows(r.p, "ProgramMode"));

        // Without the keyboard the window is low: all 16 still fit.
        r.p.settings().setValue("hideKeyboard", true);
        Panel low(r.p);
        low.topBar().onChannels();
        CHECK(low.channels().getHeight() == 384 && low.channels().row(15).getBottom() <= 384);
        bar.onChannels();
        list.keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
        CHECK(!list.isVisible());
    }
}

TEST(app_typing) {  // programs by number and name, and new names
    if (noRoms()) return;
    using Key = juce::KeyPress;
    for (const char* os : {kNew, "1.0C"}) {
        const bool old = std::string(os) == "1.0C";
        Running r(os);
        auto& bar = r.panel->topBar();
        r.type("41");
        r.look();
        r.key(Key::returnKey);
        r.look();
        CHECK(r.now().second == 41 && bar.finding().isEmpty());

        r.type("glo");
        r.look();
        CHECK(r.used && bar.finding() == "glo");
        const auto named = [&] { return r.p.patches().find(r.now().second)->name; };
        if (!old) CHECK(named() == "Glockenspiel");
        if (!old) r.keep("find.png");
        r.key(Key::escapeKey);
        CHECK(bar.finding().isEmpty());
        r.type("bass");
        r.look();
        const int first = r.now().second;
        CHECK(named().containsIgnoreCase("bass"));
        r.key(Key::downKey);
        r.look();
        CHECK(r.now().second != first && named().containsIgnoreCase("bass"));
        r.key(Key::upKey);
        r.look();
        CHECK(r.now().second == first);
        r.key(' ', ' ');  // part of a name now, the DAW's otherwise
        CHECK(r.used && bar.finding() == "bass ");
        r.type("zzz");
        CHECK(r.used);
        r.look();
        for (int i = 0; i < 8; ++i) r.key(Key::backspaceKey);
        CHECK(bar.finding().isEmpty());
        r.key(' ', ' ');
        CHECK(!r.used);
        r.key('S', 's', juce::ModifierKeys::ctrlModifier);
        CHECK(!r.used && bar.finding().isEmpty());

        r.p.patches().choose(123);
        r.look();
        const auto openName = [&] {  // the synth's own page for it
            press(r.p, Button::Edit);
            r.look(10);
            for (int i = 0; i < 6 && r.line(7).find("Name   Save") == std::string::npos; ++i) press(r.p, Button::Soft1);
            press(r.p, Button(int(Button::Soft1) + int(r.line(7).find("Name")) * 6 / 40));
            r.look(10);
        };
        openName();
        const auto before = listed(r.p.patches(), 123).name;
        CHECK(r.line(3).find(before.toStdString()) != std::string::npos && r.notice().startsWith("Type"));
        r.type("Ghost Bells 7");
        r.look(6);
        CHECK(r.line(3).substr(16, 16) == "Ghost Bells 7   ");
        if (!old) r.keep("naming.png");
        r.key(Key::backspaceKey);
        r.key(Key::numberPad0 + 4, '4');
        r.key(Key::homeKey);
        r.type("A ");
        r.key(Key::deleteKey);
        r.look(6);
        CHECK(r.line(3).substr(16, 16) == "A host Bells 4  ");
        r.key(Key::endKey);
        r.type("xyz");  // only what fits
        r.look(6);
        r.key(Key::returnKey);
        r.look(10);
        press(r.p, Button::Exit);
        r.look(10);
        r.key(Key::returnKey);  // Yes
        r.look(60);
        CHECK(r.line(3).rfind("Save A host Bells 4", 0) == 0 && r.line(3).find("as: ID#200") != std::string::npos);
        r.key(Key::returnKey);
        r.look(60);
        CHECK(shows(r.p, "ProgramMode") && r.now().second == 200);
        CHECK(r.line(3).find("200*A host Bells 4") != std::string::npos);
        CHECK(listed(r.p.patches(), 200).name.startsWith("A host Bells 4") && bar.label().startsWith("A host Bells 4"));  // at once, by the display
        CHECK(r.until([&] { return !r.p.patches().reading(); }));  // and the list has been read again without being asked
        CHECK(listed(r.p.patches(), 200).inRam && listed(r.p.patches(), 200).name.startsWith("A host Bells 4") && listed(r.p.patches(), 123).name == before);

        openName();  // and given up
        r.type("Q");
        r.key(Key::escapeKey);
        r.look(20);
        CHECK(r.line(0).rfind("EditProg", 0) == 0);
        press(r.p, Button::Exit);
        r.look();
        if (r.line(3).find("before exiting?") != std::string::npos) press(r.p, Button::Soft6);
    }
}

TEST(app_rename_at_the_top) {  // a double click on the name or F2, a card for the number, and nothing in the synth before that is answered
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Running r(os);
        r.p.settings().setValue("skin", os == kNew ? "black" : "k2000");  // in any skin
        r.p.patches().choose(123);
        r.look();
        auto& bar = r.panel->topBar();
        auto& card = r.panel->card();
        auto& patches = r.p.patches();
        const auto old = listed(patches, 123).name;
        const auto click = [&](int clicks) {
            const auto now = juce::Time::getCurrentTime();
            const auto at = TopBar::name().getCentre().toFloat();
            bar.mouseDown({juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &bar, &bar, now, at, now, clicks, false});
        };
        click(1);
        CHECK(!bar.newName().isVisible() && !r.panel->browserPage().isVisible());  // it may be the first of two
        click(2);
        CHECK(bar.newName().isVisible() && bar.newName().getText() == old && bar.newName().getHighlightedText() == old);
        bar.newName().onEscapeKey();
        CHECK(!bar.newName().isVisible());
        bar.startRename();
        bar.newName().onReturnKey();  // the same name: nothing to do
        r.look(20);
        CHECK(shows(r.p, "ProgramMode") && !card.isVisible());

        for (const auto page : {TopBar::Main, TopBar::Editor, TopBar::Browser}) {  // given up: as it was, everywhere
            r.panel->openPage(page);
            r.key(juce::KeyPress::F2Key);
            CHECK(bar.newName().isVisible());
            bar.newName().setText("Ghost Bells 7 and more~", true);
            if (os == kNew && page == TopBar::Main) r.keep("rename.png");
            bar.newName().onReturnKey();
            CHECK(card.saves() && card.name().getText() == "Ghost Bells 7 an" && card.number().getText() == "123");
            if (page == TopBar::Browser) r.keep("rename-card.png");
            card.answer(0);
            r.look(60);
            CHECK(!card.isVisible() && bar.label() == old && listed(patches, 123).name == old && !listed(patches, 123).inRam && shows(r.p, "ProgramMode"));
            CHECK(r.panel->browserPage().isVisible() == (page == TopBar::Browser) && r.panel->editorPage().isVisible() == (page == TopBar::Editor));
        }

        bar.startRename();
        bar.newName().setText("Ghost Bells 7", true);
        bar.newName().onReturnKey();
        card.answer(1);
        CHECK(r.until([&] { return bar.label() == "Ghost Bells 7 *"; }));
        CHECK(r.panel->browserPage().isVisible() && r.now().second == 123 && shows(r.p, "123*Ghost Bells 7"));
        CHECK(r.until([&] { return !patches.reading(); }));
        CHECK(listed(patches, 123).name == "Ghost Bells 7" && listed(patches, 123).inRam);

        r.panel->openPage(TopBar::Main);  // and again, under another number: the first stays what it is
        patches.setFavourite(123, true);
        bar.startRename();
        bar.newName().setText("Mine", true);
        bar.newName().onReturnKey();
        CHECK(card.nextFree() == 200);
        card.number().setText("200");
        card.answer(1);
        CHECK(r.until([&] { return bar.label() == "Mine *" && r.now().second == 200; }) && shows(r.p, "200*Mine"));
        CHECK(r.until([&] { return !patches.reading(); }) && listed(patches, 123).name == "Ghost Bells 7" && listed(patches, 200).name == "Mine");

        patches.choose(123);
        CHECK(r.until([&] { return bar.label() == "Ghost Bells 7 *"; }));
        bar.startRename();
        bar.newName().setText("Star", true);
        bar.newName().onReturnKey();
        card.answer(1);
        CHECK(r.until([&] { return bar.label() == "Star *"; }) && patches.isFavourite(123));
        patches.setFavourite(123, false);

        bar.startRename();  // another program comes in between: nothing is renamed
        patches.choose(5);
        r.look(20);
        CHECK(!bar.newName().isVisible());
        bar.startRename();
        bar.newName().setText("Wrong one", true);
        bar.newName().onReturnKey();
        patches.choose(6);
        r.look(20);
        CHECK(!card.isVisible());
    }
}

TEST(app_save_over_itself) {  // Save in the editor and Write beside the name, also for what the synth's own editor has open
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Running r(os);
        auto& patches = r.p.patches();
        auto& edit = r.p.edit();
        auto& bar = r.panel->topBar();
        auto& card = r.panel->card();
        auto& page = r.panel->editorPage();
        patches.choose(20);
        r.look();
        const auto name = bar.label();
        r.panel->openPage(TopBar::Editor);
        const auto ready = [&] { return edit.ready() && edit.canSave() && edit.id() == r.now().second; };
        CHECK(r.until(ready));
        const auto factory = edit.program().data();
        page.onSave();  // nothing is changed
        CHECK(r.until([&] { return edit.note().startsWith("Saved already"); }) && !listed(patches, 20).inRam);
        auto next = edit.program();
        next.setAlgorithm(0, 27);
        edit.change(next);
        CHECK(edit.changed());
        page.onSave();
        r.look(3);
        CHECK(edit.ready());  // the page does not go away meanwhile
        CHECK(r.until([&] { return edit.note().startsWith("Saved as 20 "); }));
        CHECK(r.now().second == 20 && !edit.changed() && edit.canGoBack() == ProgramEdit::Back::Factory && edit.canUndo() && edit.program().data() == next.data());
        CHECK(r.until([&] { return !patches.reading() && ready(); }) && listed(patches, 20).inRam && bar.label() == name + " *");
        r.keep("editor-saved.png");

        page.onSaveAs();
        CHECK(card.saves() && card.number().getText() == "200" && card.name().getText() == name);
        card.name().setText("Another");
        r.keep("editor-save.png");
        card.answer(1);
        CHECK(r.until([&] { return r.now().second == 200 && ready() && !patches.reading(); }) && page.isVisible() && bar.label() == "Another *" && edit.program().data() == next.data());
        CHECK(listed(patches, 200).name == "Another" && listed(patches, 20).name == name);

        // To the built-in one, which is then not changed either.
        patches.choose(20);
        CHECK(r.until([&] { return edit.id() == 20 && ready(); }) && edit.canGoBack() == ProgramEdit::Back::Factory);
        edit.goBack();
        CHECK(r.until([&] { return bar.label() == name && ready(); }) && edit.program().data() == factory && !listed(patches, 20).inRam);

        // What the synth's own editor has changed, from here:
        const auto change = [&] {
            press(r.p, Button::Edit);
            press(r.p, Button::Plus);
            CHECK(r.until([&] { return r.notice().startsWith("LCD") && bar.changed(); }, 6000));  // after what was said last
        };
        change();
        bar.onWrite();
        CHECK(r.until([&] { return r.notice().startsWith("Saved"); }) && r.until([&] { return !patches.reading() && ready(); }));
        CHECK(page.isVisible() && shows(r.p, "ProgramMode") && r.now().second == 20 && listed(patches, 20).inRam && edit.program().data() != factory && bar.label() == name + " *");
        const auto once = edit.program().data();

        for (int answer = 0; answer < 4; ++answer) {
            r.look(150);
            change();
            bar.onNotice();
            CHECK(r.until([&] { return card.asks(); }, 5000) && page.isVisible());
            if (!answer) r.keep("question.png");
            card.answer(answer);
            if (answer == 0) {
                r.look(40);
                CHECK(!card.isVisible() && r.line(0).rfind("EditProg", 0) == 0);
                press(r.p, Button::Exit);  // the question again, and again on a card
                CHECK(r.until([&] { return card.asks(); }, 5000));
                card.answer(1);
            }
            if (answer == 2) {
                CHECK(r.until([&] { return card.saves(); }, 5000) && card.number().getText().getIntValue() >= 200 && card.name().getText() == name);
                card.number().setText("300");
                card.answer(1);
            }
            CHECK(r.until([&] { return r.line(0).rfind("ProgramMode", 0) == 0 && !patches.reading() && ready(); }) && !card.isVisible() && page.isVisible());
            CHECK(r.now().second == (answer == 2 ? 300 : 20));
            if (answer < 2) CHECK(edit.program().data() == once);
            if (answer == 2) {
                CHECK(listed(patches, 300).name == name && edit.program().data() != once);
                patches.choose(20);
                CHECK(r.until([&] { return edit.id() == 20 && ready(); }) && edit.program().data() == once);
            }
            if (answer == 3) CHECK(r.until([&] { return ready() && edit.program().data() != once; }));  // the editor has read it again
        }

        r.panel->openPage(TopBar::Main);  // and a new name for it in the same go
        r.look(150);
        change();
        bar.startRename();
        bar.newName().setText("In one go", true);
        bar.newName().onReturnKey();
        card.answer(1);
        CHECK(r.until([&] { return bar.label() == "In one go *"; }) && shows(r.p, " 20*In one go") && r.now().second == 20);
        r.look(150);
        bar.onWrite();  // from the panel, with nothing to do
        CHECK(r.until([&] { return r.notice().startsWith("Saved already"); }, 8000));
    }
}

TEST(app_write_on_the_panel) {  // it is lit by what the synth's own editors change too, and saves it where the user is
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Running r(os);
        auto& patches = r.p.patches();
        auto& bar = r.panel->topBar();
        auto& card = r.panel->card();
        const auto tap = [&](Button b) {
            press(r.p, b);
            r.look(12);
        };
        const auto soft = [&](const char* name) { tap(Button(int(Button::Soft1) + int(r.line(7).find(name)) * 6 / 40)); };
        const auto in = [&](const char* title) { return r.line(0).rfind(title, 0) == 0; };
        const auto saved = [&](const char* notice) { return r.until([&] { return r.notice().startsWith(notice); }, 8000) && r.until([&] { return !patches.reading(); }); };
        patches.choose(20);
        r.look();
        const auto name = bar.label();
        CHECK(!bar.changed());
        tap(Button::Edit);
        soft("LAYER");
        CHECK(in("EditProg:LAYER") && !bar.changed());
        tap(Button::Plus);
        CHECK(bar.changed());
        if (os == kNew) r.keep("write-lit.png");
        tap(Button::Minus);
        CHECK(bar.changed());  // as the OS has it
        tap(Button::Plus);
        const auto page = r.line(7), value = r.line(3);
        bar.onWrite();
        CHECK(saved("Saved as 20"));
        CHECK(r.until([&] { return in("EditProg:LAYER") && r.line(7) == page && r.line(3) == value; }, 8000));  // still there
        r.look(20);
        CHECK(!bar.changed() && listed(patches, 20).inRam && listed(patches, 20).name == name && !listed(patches, 200).inRam);
        bar.onWrite();
        r.look(4);
        CHECK(r.notice() == "Saved already." && in("EditProg:LAYER"));
        tap(Button::Exit);
        CHECK(in("ProgramMode") && r.now().second == 20 && bar.label() == name + " *");  // it did not ask

        tap(Button::Edit);  // a new name there
        for (int i = 0; i < 6 && r.line(7).find("Name   Save") == std::string::npos; ++i) tap(Button::Soft1);
        soft("Name");
        r.type("By hand");
        soft("OK");
        CHECK(bar.changed());
        bar.onWrite();
        CHECK(saved("Saved as 20") && in("EditProg") && !bar.changed());
        CHECK(r.until([&] { return r.line(7).find("Name   Save") != std::string::npos; }, 8000));
        r.look(20);
        tap(Button::Exit);
        r.look();
        CHECK(bar.label() == "By hand *" && r.now().second == 20);
        CHECK(r.until([&] { return !patches.reading(); }) && listed(patches, 20).name == "By hand");

        {  // from another layer and a later page
            patches.choose(41);  // with more than one layer in both
            r.look();
            tap(Button::Edit);
            tap(Button::ChanUp);
            tap(Button::Soft6);
            soft("F4 AMP");
            const auto here = r.line(0), buttons = r.line(7);
            CHECK(here.find("Layer:2/") != std::string::npos);
            tap(Button::Plus);
            CHECK(bar.changed());
            bar.onWrite();
            CHECK(saved("Saved as 41"));
            CHECK(r.until([&] { return r.line(0) == here && r.line(7) == buttons; }, 8000) && !bar.changed());
            tap(Button::Exit);
            patches.choose(20);
            r.look();
        }

        // A keymap, from within the program: that is saved, and the program is left as it is.
        const auto keymaps = [&] { return patches.keymaps().size(); };
        const auto before = keymaps();
        tap(Button::Edit);
        soft("KEYMAP");
        tap(Button::Edit);
        CHECK(in("EditKeyMap") && !bar.changed());
        tap(Button::Down);
        tap(Button::Plus);
        CHECK(bar.changed());
        r.panel->openPage(TopBar::Editor);
        bar.startRename();
        bar.newName().setText("Other", true);
        bar.newName().onReturnKey();
        card.answer(1);  // not now
        r.look(10);
        CHECK(r.notice().startsWith("LCD is editing") && in("EditKeyMap"));
        r.look(150);
        bar.onWrite();
        CHECK(r.until([&] { return card.saves(); }, 8000) && r.panel->editorPage().isVisible());  // a built-in one: under which number?
        card.number().setText("210");
        card.answer(1);
        CHECK(saved("Saved as 210"));
        r.look(20);
        CHECK(in("EditKeyMap") || in("EditProg"));
        CHECK(r.until([&] { return keymaps() == before + 1; }) && patches.keymaps().count(210) == 1);
        CHECK(listed(patches, 20).name == "By hand" && !patches.find(210) && !patches.find(200));
        r.panel->openPage(TopBar::Main);
        for (int i = 0; i < 4 && !in("ProgramMode"); ++i) {
            if (r.line(3).find("before exiting?") != std::string::npos) tap(Button::Soft6);
            else tap(Button::Exit);
        }

        tap(Button::Setup);  // and a setup
        CHECK(!bar.changed());
        tap(Button::Edit);
        CHECK(in("EditSetup") && !bar.changed());
        tap(Button::Plus);
        CHECK(bar.changed());
        bar.onWrite();
        r.look(60);
        CHECK(r.line(3).find(" as: ID#") != std::string::npos && !card.isVisible());  // the display asks
        r.key(juce::KeyPress::returnKey);
        r.look(60);
        CHECK(!bar.changed());
        tap(Button::Plus);  // and now it is the user's own: over itself, without a question
        CHECK(bar.changed());
        bar.onWrite();
        CHECK(saved("Saved as ") && !bar.changed() && r.line(3).find(" as: ID#") == std::string::npos);
    }
}

TEST(app_types) {  // what kind of sound a program is: guessed from the name, until the user says it
    if (noRoms()) return;
    Running r(kNew);
    auto& patches = r.p.patches();
    auto& edit = r.p.edit();
    auto& page = r.panel->editorPage();
    auto& card = r.panel->card();
    using k2::app::Sound;
    patches.choose(2);  // Stereo Grand
    r.look();
    r.panel->openPage(TopBar::Editor);
    CHECK(r.until([&] { return edit.ready() && edit.id() == 2; }));
    CHECK(listed(patches, 2).sound == Sound::Piano && !listed(patches, 2).given && page.type().isVisible());
    const auto pick = [&](const juce::String& text) {
        const auto menu = page.typeMenu();
        for (juce::PopupMenu::MenuItemIterator item(menu); item.next();)
            if (item.getItem().text.startsWith(text)) return item.getItem().action(), true;
        return false;
    };
    const auto shown = [&](Sound s) {
        r.panel->browserPage().choose(0, int(s) + 1);
        const auto all = r.panel->browserPage().shown();
        return [all](int id) { return std::find(all.begin(), all.end(), id) != all.end(); };
    };
    CHECK(shown(Sound::Piano)(2) && !shown(Sound::Bells)(2));
    CHECK(pick("Bells"));
    patches.update();
    CHECK(listed(patches, 2).sound == Sound::Bells && listed(patches, 2).given && shown(Sound::Bells)(2) && !shown(Sound::Piano)(2));
    page.update();
    r.keep("type.png");
    CHECK(!listed(patches, 2).inRam);  // the program itself is not touched
    patches.refresh();
    CHECK(r.until([&] { return !patches.reading(); }) && listed(patches, 2).sound == Sound::Bells);

    page.onRename();
    CHECK(card.saves() && card.number().getText() == "2" && card.name().getText() == "Stereo Grand" && card.name().getHighlightedText() == "Stereo Grand");
    card.name().setText("Organ = loud");  // it goes with a new name
    card.answer(1);
    CHECK(r.until([&] { return r.panel->topBar().label() == "Organ = loud *" && !patches.reading(); }) && page.isVisible());
    CHECK(listed(patches, 2).sound == Sound::Bells && listed(patches, 2).given);
    r.until([&] { return edit.ready() && edit.canSave(); });
    page.onSaveAs();  // and to another number
    card.name().setText("Copy");
    card.answer(1);
    CHECK(r.until([&] { return r.now().second == 200 && !patches.reading(); }) && listed(patches, 200).sound == Sound::Bells && listed(patches, 2).sound == Sound::Bells);

    {
        K2Processor other(false);  // kept for all projects
        other.prepareToPlay(48000, 480);
        other.patches().refresh();
        CHECK(waitUntil([&] { other.patches().update(); return !other.patches().reading() && other.patches().find(3); }, 30000));
        other.patches().mark(200, "Copy", true);
        CHECK(listed(other.patches(), 200).sound == Sound::Bells);
    }
    CHECK(r.until([&] { return edit.ready() && edit.id() == 200; }) && pick("Guess"));
    CHECK(listed(patches, 200).sound == Sound::Other && !listed(patches, 200).given && listed(patches, 2).given);
}

TEST(app_names_at_once) {  // the bar has the name from the display while the list is still being read
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"}) {
        Folder f;
        K2Processor p(false);
        p.prepareToPlay(48000, 480);
        if (p.os() != os) p.setOs(os);
        CHECK(started(p));
        Panel panel(p);
        for (int i = 0; i < 12; ++i) {
            play(p, 4);
            panel.timerCallback();
        }
        int channel = 0, program = 0;
        CHECK(p.patches().now(channel, program) && program > 0);
        const auto label = panel.topBar().label();
        CHECK(label.isNotEmpty() && !label.startsWith("Reading") && screen(p).find(label.toStdString()) != std::string::npos);
        CHECK(waitUntil([&] { p.patches().update(); return !p.patches().reading(); }, 30000));
        for (int i = 0; i < 3; ++i) panel.timerCallback();
        CHECK(panel.topBar().label() == label && p.patches().all().size() > 100);
    }
}

TEST(app_pages_cover_the_panel) {  // the mouse on a page does nothing on the panel behind it
    if (noRoms()) return;
    for (const char* skin : {"black", "indigo", "k2500", "k2000"}) {
        Running r(kNew);
        r.p.settings().setValue("skin", skin);
        r.p.patches().choose(50);
        r.look();
        const auto& l = Panel::layout(skinOf(r.p.settings()));
        juce::MouseWheelDetails down{0, -.5f, false, false, false};
        const auto at = l.display.getCentre();
        CHECK(r.wheel(at, down) && r.wheel(l.wheel.getCentre(), down));
        const float volume = get(r.p, "volume");
        juce::Point<float> knob;
        for (const auto& i : l.items)
            if (std::string(i.id) == "volume") knob = i.area().getCentre();
        const auto nothing = [&] {
            CHECK(!r.wheel(at, down) && !r.wheel(l.wheel.getCentre(), down));
            const auto post = r.panel->post;
            {
                Mouse m(*r.panel);
                for (const auto& i : l.items) {
                    if (i.area().getCentre().y > 300) continue;  // the browser leaves the keyboard, which can be seen
                    m.down(i.area().getCentre());
                    m.drag(i.area().getCentre() + juce::Point<float>(0, -30));
                    m.up();
                }
                CHECK(m.take().empty());
            }
            r.panel->post = post;
            r.wheel(knob, down);
            CHECK(get(r.p, "volume") == volume && !r.panel->settingsPage().isVisible());
        };
        for (const auto page : {TopBar::Browser, TopBar::Editor}) {
            r.panel->openPage(page);
            nothing();
        }
        r.panel->openPage(TopBar::Main);
        r.panel->topBar().onChannels();
        nothing();
        r.panel->channels().setVisible(false);
        r.panel->topBar().startRename();
        r.panel->topBar().newName().setText("x", false);
        r.panel->topBar().newName().onReturnKey();
        nothing();
        r.panel->card().answer(0);
        CHECK(r.wheel(at, down));
    }
}

TEST(app_browser_cross) {
    if (noRoms()) return;
    Running r(kNew);
    r.panel->openPage(TopBar::Browser);
    auto& page = r.panel->browserPage();
    const auto all = page.shown().size();
    CHECK(!page.cross().isVisible());
    const auto settle = [&] { page.search().onTextChange(); };  // JUCE calls it from the message loop
    page.search().setText("bass", true);
    settle();
    CHECK(page.cross().isVisible() && page.shown().size() < all);
    r.keep("cross.png");
    page.cross().onClick();
    settle();
    CHECK(page.search().isEmpty() && !page.cross().isVisible() && page.shown().size() == all);
}

TEST(app_editor_revert_is_heard) {  // not only shown: after Revert, Undo and Redo the channel plays what the editor has
    if (noRoms()) return;
    for (const char* os : {kNew, "1.0C"})
        for (const bool own : {false, true}) {  // a built-in program, and one in RAM
            Running r(os);
            auto& p = r.p;
            auto& edit = p.edit();
            auto& patches = p.patches();
            const int id = std::string(os) == "1.0C" ? 41 : 2;
            const auto spin = [&](int n) {
                for (int i = 0; i < n; ++i) {
                    r.look(1);
                    patches.update();
                    edit.dispatchPendingMessages();
                }
            };
            const auto settle = [&] {
                spin(20);
                CHECK(waitUntil([&] { spin(1); return edit.ready() && edit.canSave(); }, 20000));
                spin(20);
            };
            const auto hear = [&] {
                std::vector<float> v;  // level and brightness of each 10 ms
                juce::AudioBuffer<float> audio(p.getTotalNumOutputChannels(), 480);
                for (int i = 0; i < 80; ++i) {
                    juce::MidiBuffer midi;
                    if (!i) midi.addEvent(note(true), 0);
                    const juce::ScopedLock lock(p.getCallbackLock());
                    p.processBlock(audio, midi);
                    int crossings = 0;
                    for (int s = 1; s < 480; ++s) crossings += (audio.getSample(0, s) > 0) != (audio.getSample(0, s - 1) > 0);
                    v.push_back(float(crossings));
                    v.push_back(audio.getMagnitude(0, 0, 480) * 200);
                }
                r.send(note(false));
                play(p, 300);
                return v;
            };
            const auto apart = [](const std::vector<float>& a, const std::vector<float>& b) {
                float sum = 0;
                for (size_t i = 0; i < a.size(); ++i) sum += std::abs(a[i] - b[i]);
                return sum / float(a.size());
            };
            patches.choose(id);
            spin(30);
            r.panel->openPage(TopBar::Editor);
            settle();
            if (own) {
                edit.save(200, "Mine");
                spin(200);
                settle();
            }
            const int here = own ? 200 : id;
            CHECK_EQ(edit.id(), here);
            const auto first = hear();
            const float same = apart(first, hear());  // some programs are never quite the same
            for (const bool large : {false, true}) {
                const auto was = edit.program().data();
                auto next = edit.program();
                for (int l = 0; l < next.layers(); ++l)
                    if (large) next.setAlgorithm(l, 27);
                    else next.set(l, k2::app::fields(k2::app::Group::Pitch)[0], next.get(l, k2::app::fields(k2::app::Group::Pitch)[0]) + 24);
                edit.change(next);
                settle();
                const auto changed = hear();
                CHECK(apart(first, changed) > 3 * same + 3);
                edit.goBack();
                settle();
                CHECK(edit.id() == here && r.now().second == here && edit.program().data() == was && edit.canUndo());  // it has not gone to another program
                CHECK(apart(first, hear()) < 1.5f * same + .5f);
                edit.undo();
                settle();
                CHECK(apart(changed, hear()) < 1.5f * same + .5f);
                edit.redo();
                settle();
                CHECK(apart(first, hear()) < 1.5f * same + .5f);
                CHECK(waitUntil([&] { spin(1); return patches.find(here) != nullptr; }, 20000));  // the list comes later than the sound
                if (const auto* listed = patches.find(here)) CHECK(listed->inRam == own);
            }
        }
}

TEST(app_midi_learn) {
    if (noRoms()) return;
    Running r(kNew);
    auto& p = r.p;
    auto& learn = p.learn();
    const auto cc = [&](int number, int value, int channel = 1) { r.send(juce::MidiMessage::controllerEvent(channel, number, value)); };
    const auto teach = [&](const char* target, int number, int value = 20) {
        learn.learn(target);
        r.look(4);
        CHECK(r.notice().startsWith("Move"));
        cc(number, value);
        r.look(4);
        CHECK(learn.learning().isEmpty() && learn.source(target) == "CC " + juce::String(number));
    };
    teach("volume", 21);
    if (true) {
        learn.learn("button:16");
        r.look(4);
        r.keep("learn.png");
        learn.stop();
    }
    cc(21, 127, 7);  // on any channel
    CHECK(std::abs(get(p, "volume") - 1) < .001f);
    cc(21, 0);
    CHECK(get(p, "volume") == 0);
    teach("pitchWheel", 22);
    cc(22, 64);
    CHECK(get(p, "pitchWheel") == .5f);
    cc(22, 127);
    CHECK(get(p, "pitchWheel") == 1);
    cc(22, 64);

    const auto dial = [&] { return r.now().second; };
    p.patches().choose(50);
    r.look();
    teach("dial", 23, 60);
    cc(23, 63);
    r.look();
    CHECK_EQ(dial(), 53);
    cc(23, 61);
    r.look();
    CHECK_EQ(dial(), 51);

    teach("button:17", 24, 127);  // the arrow down: the next program; once for each press, held or not
    r.look();
    CHECK_EQ(dial(), 51);
    for (int i = 0; i < 2; ++i) cc(24, 0), cc(24, 127);
    r.look(60);
    CHECK_EQ(dial(), 53);
    cc(24, 127);  // a button that sends only this
    r.look();
    CHECK_EQ(dial(), 54);

    learn.learn("patch:next");  // a pad
    r.note(10, 36);
    r.look(4);
    CHECK(learn.source("patch:next") == "note C2 on channel 10");
    r.note(10, 36);
    r.look();
    CHECK_EQ(dial(), 55);
    r.note(1, 36);  // the same key elsewhere is a note
    r.look();
    CHECK_EQ(dial(), 55);
    learn.learn("modWheel");  // takes no note: it is played
    r.note(1);
    r.look(4);
    CHECK(learn.learning() == "modWheel");
    r.key(juce::KeyPress::escapeKey);
    CHECK(r.used && learn.learning().isEmpty());

    // The editor, for whatever layer and program is there.
    auto& edit = p.edit();
    const auto ready = [&] {
        return waitUntil([&] { r.look(1); p.patches().update(); edit.dispatchPendingMessages(); return edit.ready() && edit.canSave(); }, 20000);
    };
    p.patches().choose(2);
    r.panel->openPage(TopBar::Editor);
    CHECK(waitUntil([&] { r.look(1); p.patches().update(); edit.dispatchPendingMessages(); return edit.ready() && edit.id() == 2; }, 20000));
    auto& page = r.panel->editorPage();
    juce::String target;
    page.onLearn = [&](const juce::String& t, const juce::String&, juce::PopupMenu) { target = t; };
    const auto right = [&](const char* title) {
        auto* c = page.control(title);
        CHECK(c != nullptr);
        const auto now = juce::Time::getCurrentTime();
        c->mouseDown({juce::Desktop::getInstance().getMainMouseSource(), {5, 20}, juce::ModifierKeys::rightButtonModifier, 0, 0, 0, 0, 0, c, c, now, {5, 20}, now, 1, false});
        return target;
    };
    const auto coarse = k2::app::fields(k2::app::Group::Pitch)[0];
    teach(right("Coarse").toRawUTF8(), 25);
    const auto [lo, hi] = edit.program().limits(0, coarse);
    cc(25, 127);
    r.look(4);
    CHECK(edit.program().get(0, coarse) == hi);
    cc(25, 0);
    r.look(4);
    CHECK(edit.program().get(0, coarse) == lo && ready());
    edit.undo();  // one turn is one step
    CHECK(!edit.canUndo() && edit.program().get(0, coarse) != lo && ready());
    const auto keymap = k2::app::fields(k2::app::Group::Keymap)[0];
    teach(right("Keymap").toRawUTF8(), 26);  // a menu
    cc(26, 127);
    r.look(4);
    CHECK(edit.program().get(0, keymap) == p.patches().keymaps().rbegin()->first && ready());
    page.choose(EditorPage::Layer, 1);
    cc(25, 127);
    r.look(4);
    CHECK(edit.program().get(1, coarse) == hi && ready());  // on another tab too, and for the layer that is chosen
    r.panel->openPage(TopBar::Main);
    const auto data = edit.program().data();
    cc(25, 30);
    r.look(4);
    CHECK(edit.program().data() == data);  // not when it is closed

    // Learned anew, kept for the next time, and forgotten.
    teach("modWheel", 21);
    CHECK(learn.source("volume").isEmpty());
    {
        K2Processor again(false);
        CHECK(again.learn().source("modWheel") == "CC 21" && again.learn().source("dial") == "CC 23" && again.learn().source("patch:next").isNotEmpty());
    }
    learn.forget("modWheel");
    set(p, "modWheel", .25f);
    cc(21, 127);
    CHECK(get(p, "modWheel") == .25f && learn.any());
    learn.forgetAll();
    CHECK(!learn.any() && !K2Processor(false).learn().any());
    const int at = dial();
    cc(24, 0);
    cc(24, 127);
    r.look();
    CHECK_EQ(dial(), at);
}
