#pragma once
// The programs of the K2000 for the browser: a list, read in the background from a second machine, and the choosing.
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "app/library.h"

class K2Processor;

struct Patch {
    int id = 0;
    juce::String name;
    bool inRam = false;  // the user's
    k2::app::Sound sound = k2::app::Sound::Other;
    bool given = false;  // the sound is what the user says, not a guess from the name
};

struct LoadedProgram {  // as it is in the memory now
    int id = 0;
    juce::String name;
    bool inRam = false;
    std::vector<uint8_t> data;               // empty: it is not there
    juce::String factoryName;
    std::vector<uint8_t> factory;  // of one in RAM that has the number of a built-in one: that one
};

class Patches : public juce::ChangeBroadcaster, private juce::Thread, private juce::AsyncUpdater {
public:
    explicit Patches(K2Processor&);
    ~Patches() override;

    // All on the message thread:
    void refresh();                                  // reads the list again; the old one stays until the new one is there
    bool reading() const { return reading_; }
    const std::vector<Patch>& all() const { return all_; }  // by number
    const Patch* find(int id) const;
    bool now(int& channel, int& program) const;      // what the panel plays; false: no engine
    std::array<int, 16> programs() const;            // of all channels; 0: none
    void choose(int id);                             // on that channel
    void chooseAgain(int id);                        // also when it is chosen already: the OS then does nothing of itself
    void step(int by);                               // to the next or previous one in the list
    const juce::String& keymapName(int id) const { return nameIn(keymaps_, id); }
    const juce::String& effectName(int id) const { return nameIn(effects_, id); }
    const std::map<int, juce::String>& keymaps() const { return keymaps_; }
    const std::map<int, juce::String>& effects() const { return effects_; }
    void read(int id);  // and then:
    std::function<void(const LoadedProgram&)> onRead;
    // Saved, renamed or seen on the display: known here at once, before the list is read again. It stays a favourite.
    void mark(int id, const juce::String& name, bool inRam);
    bool isFavourite(int id) const;
    void setFavourite(int id, bool);
    // What kind of sound it is, as the user says; kept on this computer, by number and name as the favourites. It goes with a new name.
    void setSound(int id, k2::app::Sound);
    void guessSound(int id);              // from the name again
    void copySound(int from, int to);     // saved under another number
    bool changedOnPanel() const;          // the synth's own editor has something that is not saved, while it is open
    juce::String os() const { return shownOs_; }     // of the list
    void update() { handleUpdateNowIfNeeded(); dispatchPendingMessages(); }  // at once, without the message loop: for the checks

private:
    void run() override;
    void handleAsyncUpdate() override;
    juce::String favouriteKey(const Patch&) const;
    void readList();
    void readOne(int id);
    bool open(juce::String& os);  // the second machine, with the memory of now
    static const juce::String& nameIn(const std::map<int, juce::String>& names, int id) {
        static const juce::String none;
        const auto at = names.find(id);
        return at == names.end() ? none : at->second;
    }

    K2Processor& processor_;
    std::vector<Patch> all_;
    std::map<int, juce::String> keymaps_, effects_;
    juce::String shownOs_;
    bool reading_ = false;
    juce::StringArray favourites_;
    juce::StringPairArray sounds_{false};  // from the same key to one of kSoundNames
    void readSounds();
    void give(Patch&) const;
    void keepSound(const Patch&, const char* name);  // nullptr: no longer
    juce::CriticalSection lock_;  // those below, from the thread to handleAsyncUpdate()
    std::vector<Patch> fresh_;
    std::map<int, juce::String> freshKeymaps_, freshEffects_;
    std::vector<LoadedProgram> loaded_;
    juce::String freshOs_;
    bool done_ = false, listed_ = false;
    std::atomic<bool> wanted_{false};
    std::atomic<int> readId_{0};
    std::unique_ptr<k2::app::Library> library_;  // the thread's
    juce::String libraryOs_;
};
