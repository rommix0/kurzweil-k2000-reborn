#pragma once
// The plugin: finds the ROMs, keeps the K2000's memory, and plays the engine.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>

#include <array>
#include <atomic>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "app/engine.h"
#include "Drives.h"
#include "MidiLearn.h"
#include "Patches.h"
#include "ProgramEdit.h"
#include "app/host_clock.h"

// v3.87C once for each setup ROM, in the order in which version 1.2.0 and older chose. Now v1.2TS is the default (Processor.cpp).
// Then the other versions, C for the first sample chip (Calvin), J for the later one (Janis). v2.08J takes setup ROM
// v1.2TS only; v3.01J, v2.07C and v2.07J none of the 512 KB ones. The settings page lists them by k2::app::kEngines.
inline constexpr const char* kOsVersions[] = {"3.87C-VX", "3.87C-1.0", "3.87C-1.2TS", "3.87C-6.0", "3.87C-4.0", "3.87C-3.0", "1.0C",
                                              "3.87J-VX", "3.87J-1.0", "3.87J-1.2TS", "3.87J-6.0", "3.87J-4.0", "3.87J-3.0", "2.08J",
                                              "3.54J-VX", "3.54J-1.0", "3.54J-1.2TS", "3.54J-6.0", "3.54J-4.0", "3.54J-3.0",
                                              "3.54C-VX", "3.54C-1.0", "3.54C-1.2TS", "3.54C-6.0", "3.54C-4.0", "3.54C-3.0",
                                              "3.01J-1.0", "3.01J-1.2TS", "3.01J-6.0", "3.01J-3.0", "2.07C-1.0", "2.07C-1.2TS", "2.07C-6.0", "2.07C-3.0",
                                              "2.07J-1.0", "2.07J-1.2TS", "2.07J-6.0", "2.07J-3.0"};
inline constexpr const char* kOldName = "3.87C";  // up to version 1.1.0, whatever the setup ROM: one memory for v3.87C

class K2Processor : public juce::AudioProcessor, private juce::Timer {
public:
    // standalone: the memory lives in a file, saved every minute and on close. Else it lives in the DAW's project.
    explicit K2Processor(bool standalone = juce::PluginHostType::getPluginLoadedAs() == wrapperType_Standalone);
    ~K2Processor() override;

    // Any thread. f(Engine&) runs while the engine can't be exchanged; false: there is none yet.
    template <class F> bool withEngine(F&& f) {
        const juce::ScopedLock lock(engineLock_);
        if (engine_) f(*engine_);
        return engine_ != nullptr;
    }
    juce::String message();  // why there is no engine, or what is wrong with the memory; empty when all is well
    bool setRomFolder(const juce::File& folder, juce::String& err);
    juce::File romFolder();
    juce::String os();                       // of the machine now running; empty: none
    bool hasOs(const juce::String& os);      // its ROM files were there at the last look
    juce::String addForOther();              // the files that would bring the other OS version, or complete a setup ROM; empty: none, or no version is there
    juce::String missingSamples();           // which sample expansions the running setup ROM's programs lack; empty: none
    void setOs(const juce::String& os);      // power off, and on with the other one; each has its own memory
    void restartMachine();  // power off and on; the memory and the samples stay
    void eraseMemory();     // back to factory memory, without samples
    Drives& drives() { return drives_; }
    Patches& patches() { return patches_; }  // for the browser; message thread
    // For the second machine behind the browser; not the audio thread. False: no engine now.
    bool snapshot(juce::String& os, std::vector<uint8_t>& ram);
    std::vector<uint8_t> factoryMemory(const juce::String& os);
    ProgramEdit& edit() { return edit_; }  // for the editor; message thread
    // SysEx to the OS, queued behind what is there. Its next answers, as many as are said, are kept for takeAnswer() and do not
    // go to the host. False: no engine.
    bool ask(const std::vector<uint8_t>& message, int answers);
    bool takeAnswer(std::vector<uint8_t>& message);
    void forgetAnswers() {  // and those already kept
        answersWanted_ = 0;
        for (std::vector<uint8_t> old; takeAnswer(old);) {}
    }
    juce::uint32 blocks() const { return blocks_; }  // rendered so far: whether the host runs the plugin
    bool romsOf(const juce::String& os, k2::Roms& roms);  // from the folder; false: not all there any more
    float takePeak(int side) { return peaks_[size_t(side)].exchange(0); }  // of the mix, since the last call
    // The channel that the host's notes come in on: the one asked about, if it had some of late, else that of the last note. -1: none yet.
    int notesOn(int channel) const;
    MidiLearn& learn() { return learn_; }
    juce::AudioProcessorValueTreeState& params() { return params_; }
    juce::PropertiesFile& settings() { return settings_; }
    void reloadSettings() {  // another instance may have changed them. JUCE itself doesn't lock them for this
        const juce::ScopedLock lock(settings_.getLock());
        settings_.reload();
    }
    bool isStandalone() const { return standalone_; }
    void timerCallback() override;  // every 2 s

    const juce::String getName() const override { return "K2000 Reborn"; }
    void prepareToPlay(double rate, int maxBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); }  // the machine never stops
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    // Counts the MIDI messages that came in: the panel's MIDI light blinks when it changes.
    uint32_t midiIn() const { return midiIn_.load(std::memory_order_relaxed); }
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

private:
    using Bytes = std::vector<uint8_t>;
    static BusesProperties buses();
    struct Memory {
        juce::String os;
        Bytes ram;
        std::vector<int16_t> samples;
        uint32_t writes = 0;  // Machine::sampleWrites() at that time
        bool old = false;     // from the file of version 1.1.0
    };
    struct Packed {
        juce::String memory, samples;  // as in the project
    };
    using Found = std::map<juce::String, Bytes>;  // ROM files by their names in rom_id.h
    // No ram: the project's memory, the one in the file, or the factory's. stateLock_ is held for all of these
    void start(Memory memory);
    Memory fromProject(const juce::String& os);
    Memory fromFile(const juce::String& os);
    Bytes factoryRam(const juce::String& os);
    void makeFactoryRam(k2::Roms roms, juce::String os);
    void look(const Found& found);            // which versions can run
    void adoptOld();                          // a memory of version 1.1.0 goes to one setup ROM, for good
    juce::String usualOs() const;             // when there is no choice, or its ROMs are gone
    bool haveRoms(const juce::String& os);    // looks into the folder again; if not, note_ says what is missing
    juce::String projectNote() const;
    Packed packed();                          // of the machine now running
    Memory current(bool withSamples);  // of the machine now running; empty when there is none
    bool saveMemory();
    juce::File file(const char* kind, const juce::String& os) const { return folder_.getChildFile(juce::String(kind) + "-" + os + ".nv"); }

    const bool standalone_;
    const juce::File folder_;
    juce::PropertiesFile settings_;
    juce::AudioProcessorValueTreeState params_;
    std::array<std::atomic<float>*, k2::kControls> controls_;
    std::atomic<float>*volume_, *boost_;
    std::atomic<uint32_t> midiIn_{0};  // messages from the host or the MIDI port, clock and active sensing left out
    std::array<std::atomic<float>, 2> peaks_{};
    std::atomic<juce::uint32> blocks_{0};
    std::array<std::atomic<juce::uint32>, 16> noteAt_{};  // when each channel had its last note, in ms; 0: never
    static constexpr int kAnswers = 64, kAnswerSize = 64;  // those wanted are short
    std::atomic<int> answersWanted_{0};
    juce::AbstractFifo answers_{kAnswers};
    std::array<std::array<uint8_t, kAnswerSize>, kAnswers> answerBytes_{};
    std::array<int, kAnswers> answerSizes_{};

    juce::InterProcessLock window_;  // of the standalone that saves the memory file
    const bool first_;               // this one
    int ticks_ = 0;                  // of the timer

    std::recursive_mutex stateLock_;  // all below
    juce::String triedFolder_;        // without all ROMs in it
    bool unread_ = false;             // the memory file is there but could not be read: hands off
    juce::String message_, note_;     // what stops the engine; what the user should know about the memory
    std::map<juce::String, Packed> held_;  // plugin, by OS: the project's memories that no engine holds, also those that can't be used
    juce::String wantedOs_, os_;                // the choice, or empty; what the engine runs
    juce::StringArray there_;                   // the versions with all their ROMs
    juce::String addForOther_;
    int missingExpansions_ = 0;                 // of the machine now running, as in rom_id.h
    std::map<juce::String, Bytes> factory_;     // made in this session
    juce::String packed_;                       // the samples as the project gets them, packed when
    uint32_t packedAt_ = 0;                     // sampleWrites() was this; in the standalone, of its file
    std::thread worker_;                        // makes factory memory
    std::optional<std::pair<k2::Roms, juce::String>> next_;  // for the worker, when it asked itself
    bool working_ = false;
    double rate_ = 48000;

    juce::CriticalSection engineLock_;  // with the callback lock: for the exchange of the engine
    std::unique_ptr<k2::app::Engine> engine_;
    k2::app::HostClock clock_;
    juce::MidiBuffer in_, out_;
    Drives drives_;  // after the engine that it serves
    Patches patches_{*this};  // its thread asks for the above
    ProgramEdit edit_{*this};
    MidiLearn learn_{*this};
    void act(const MidiLearn::Action&);  // the audio thread
    bool takeWanted() {  // one answer fewer, if any is wanted: never below 0, whatever forgetAnswers() does meanwhile
        for (int n = answersWanted_.load(); n > 0;)
            if (answersWanted_.compare_exchange_weak(n, n - 1)) return true;
        return false;
    }
    struct Tap {
        int code = -1, frames = 0;  // a button that a controller pressed, and how long it is still down
    };
    std::array<Tap, 8> taps_;
};
