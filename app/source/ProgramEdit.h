#pragma once
// The program that the panel plays, for the editor: read from the second machine, changed here, and every change sent to the OS at
// once. The OS changes its own copy in RAM, so a built-in program is never lost: without the copy it is there again.
#include <juce_events/juce_events.h>

#include <deque>
#include <vector>

#include "Patches.h"
#include "app/program.h"
#include "app/sysex.h"

class K2Processor;

class ProgramEdit : public juce::ChangeBroadcaster {
public:
    explicit ProgramEdit(K2Processor&);

    void open();   // the editor is shown: the program is read again
    void close();  // what is not yet sent still goes
    void tick();   // about 30 times a second

    bool ready() const { return !loading_ && !want_.empty(); }
    const k2::app::Program& program() const { return want_; }
    int id() const { return id_; }
    const juce::String& name() const { return name_; }
    juce::String note() const { return note_; }

    // gesture: changes with the same number, not 0, are one step for undo.
    void change(const k2::app::Program& next, int gesture = 0);
    static int newGesture();
    bool canUndo() const { return ready() && !undo_.empty(); }
    bool canRedo() const { return ready() && !redo_.empty(); }
    void undo();
    void redo();
    enum class Back { None, Opened, Factory };  // as it was when it was read, or as it is built in
    Back canGoBack() const;
    void goBack();
    bool settled() const { return !waiting_ && juce::Time::getMillisecondCounter() > settledAt_; }  // the display shows what was done last
    bool canSave() const { return ready() && queue_.empty() && !waiting_; }
    void save(int id, const juce::String& name);  // the changed program there; the number that it came from is as before again
    // The same as soon as it can be, from any page: the program that plays now is read first if need be. 0, no name: as they are.
    void store(int id = 0, const juce::String& name = {});
    bool changed() const { return canGoBack() == Back::Opened; }

private:
    enum class What { Change, Whole, Remove, Save, Restore, RestoreRemove };
    struct Command {
        What what = What::Change;
        std::vector<uint8_t> message, data;  // data: what the OS has when it is done
        int id = 0;
    };
    void loaded(const LoadedProgram&);
    void send(Command);
    void answered(const k2::app::sysex::Answer&);
    void pump();
    void say(const juce::String&);
    bool running();

    K2Processor& processor_;
    bool open_ = false, loading_ = false, fresh_ = false, waiting_ = false, toFactory_ = false;
    int id_ = 0, asked_ = 0;
    juce::String name_, note_;
    k2::app::Program want_;
    std::vector<uint8_t> have_;  // what the OS has; empty: not known
    LoadedProgram original_;
    std::vector<k2::app::Program> undo_, redo_;
    int gesture_ = 0;
    std::deque<Command> queue_;
    Command now_;
    juce::uint32 sentAt_ = 0, patience_ = 0, notBefore_ = 0, blocks_ = 0, blocksAt_ = 0, settledAt_ = 0;
    int saveTo_ = 0;
    juce::String saveName_;
    struct {
        int of = 0, id = 0;  // of: what it is about; 0: nothing to do
        juce::String name;
        juce::uint32 at = 0;
    } store_;
};
