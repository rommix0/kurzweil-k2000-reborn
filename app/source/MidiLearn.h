#pragma once
// Which knob, slider, button or pad of a MIDI controller works which control of the panel or the editor. A learned controller goes by
// its number on any channel, a pad (a note) also by its channel. What is learned no longer reaches the synth itself.
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <functional>
#include <map>

#include "app/spsc_ring.h"

class K2Processor;

class MidiLearn : public juce::ChangeBroadcaster, private juce::Timer {
public:
    enum Kind : uint8_t { None, Button, Dial, Parameter, Patch, Edit };
    static constexpr const char* kParameters[] = {"volume", "dataSlider", "pitchWheel", "modWheel", "pressure", "controlPedal", "footSwitch1", "footSwitch2"};

    explicit MidiLearn(K2Processor&);

    // All on the message thread. Targets: "button:<code>", "dial", one of kParameters, "patch:next", "patch:previous", or
    // "edit:<key>" for the editor, which gets what comes for it through onEdit, 0 to 127.
    void load();  // another window may have learned something
    void learn(const juce::String& target);
    void stop();
    const juce::String& learning() const { return learning_; }  // empty: nothing now
    juce::String source(const juce::String& target) const;      // "CC 21", "note C2 on channel 10", or empty
    void forget(const juce::String& target);
    void forgetAll();
    bool any() const { return !map_.empty(); }
    std::function<void(const juce::String& target)> onLearned;
    std::function<void(const juce::String& key, int value)> onEdit;
    void poll();  // about 30 times a second

    // On the audio thread.
    struct Action {
        bool mine = false;  // not for the synth
        Kind kind = None;   // and what to do at once: Button, Dial or Parameter
        int code = 0, value = 0;
    };
    Action hear(const uint8_t* data, int size);

private:
    struct Heard {
        bool learned = false;
        int source = 0, value = 0;  // source: a controller 0 to 127, a note 1000 + channel * 128 + key
    };
    static constexpr int kNote = 1000;
    static bool takesNotes(const juce::String& target) { return target.startsWith("button:") || target.startsWith("patch:"); }
    static juce::String nameOf(int source);
    uint16_t packed(const juce::String& target) const;
    std::atomic<uint16_t>& slot(int source) { return source < kNote ? controllers_[size_t(source)] : notes_[size_t(source - kNote)]; }
    void put(std::map<int, juce::String>);  // all of them, for the audio thread too
    void save();
    void timerCallback() override { poll(); }

    K2Processor& processor_;
    std::map<int, juce::String> map_;  // from the source to the target
    juce::String learning_;
    juce::uint32 since_ = 0;
    std::array<std::atomic<uint16_t>, 128> controllers_{};  // the kind in the high byte, the code in the low one; 0: not learned
    std::array<std::atomic<uint16_t>, 2048> notes_{};
    std::atomic<int> wants_{0};  // 1: a controller, 2: or a note
    k2::app::SpscRing<Heard, 256> heard_;  // from the audio thread
    std::array<int, 128> last_{};          // the audio thread's: of each controller, -1: none yet
};
