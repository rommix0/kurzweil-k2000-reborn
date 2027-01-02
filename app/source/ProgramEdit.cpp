#include "ProgramEdit.h"

#include <algorithm>
#include <utility>

#include "Processor.h"

using namespace k2::app;

namespace {
juce::uint32 ms() { return juce::Time::getMillisecondCounter(); }
constexpr int kMostSteps = 200;
constexpr int kMostPart = 16;  // bytes; more goes as a whole program, so that the OS never plays half of a change
}  // namespace

ProgramEdit::ProgramEdit(K2Processor& p) : processor_(p) {
    processor_.patches().onRead = [this](const LoadedProgram& l) { loaded(l); };
}

int ProgramEdit::newGesture() {
    static int last = 0;
    return ++last;
}

void ProgramEdit::open() {
    open_ = true;
    fresh_ = true;  // the panel may have changed it meanwhile
    sendChangeMessage();
}

void ProgramEdit::close() { open_ = false; }

void ProgramEdit::say(const juce::String& text) {
    if (text == note_) return;
    note_ = text;
    sendChangeMessage();
}

bool ProgramEdit::running() {
    if (const auto n = processor_.blocks(); n != blocks_) {
        blocks_ = n;
        blocksAt_ = ms();
    }
    return blocksAt_ && ms() - blocksAt_ < 500;
}

void ProgramEdit::store(int id, const juce::String& name) {
    int channel = 0, program = 0;
    if (!processor_.patches().now(channel, program) || !program) return;
    store_ = {program, id, name, ms()};
    if (!open_) fresh_ = true;  // the panel may have changed it meanwhile
    note_ = {};
    say("Saving...");
}

void ProgramEdit::tick() {
    const bool busy = store_.of || waiting_ || !queue_.empty() || (!want_.empty() && !have_.empty() && want_.data() != have_);
    if (!open_ && !busy) return;
    const bool on = running();
    std::vector<uint8_t> bytes;
    while (processor_.takeAnswer(bytes)) {
        sysex::Answer a;
        if (sysex::parse(bytes.data(), int(bytes.size()), a)) answered(a);
    }
    int channel = 0, program = 0;
    if (!processor_.patches().now(channel, program)) return;
    if (!on && store_.of) store_.at = ms();
    if (!on && busy) return say("Waiting for the DAW: the synth stands still while its audio is off.");
    if (on && note_.startsWith("Waiting for the DAW")) say({});
    if (waiting_ && on && ms() - sentAt_ > patience_) {  // lost: send the whole program, which is right whatever arrived
        waiting_ = false;
        processor_.forgetAnswers();
        have_.clear();
        notBefore_ = ms() + 1000;
        if (now_.what == What::Save) queue_.clear();
        say("The synth does not answer. On its MIDI page, RECV, the SysEx ID must be 0.");
    }
    if (store_.of && (program != store_.of || ms() - store_.at > 10000)) {  // another program came in between
        store_ = {};
        say("Not saved.");
    }
    if (store_.of && !fresh_ && !toFactory_ && canSave() && id_ == program) {
        const auto s = std::exchange(store_, {});
        const int id = s.id ? s.id : id_;
        const auto name = s.name.trim().isEmpty() ? name_ : s.name.trim();
        if (id == id_ && name == name_ && want_.data() == original_.data) return say("Saved already: " + juce::String(id_) + " " + name_ + ".");
        save(id, name);
    }
    if ((open_ || store_.of) && !waiting_ && queue_.empty() && !toFactory_ && ms() > settledAt_ && (fresh_ || program != id_) && (!loading_ || program != asked_)) {
        if (!fresh_ && !want_.empty() && !have_.empty() && want_.data() != have_) pump();  // the last change first
        if (waiting_) return;
        fresh_ = false;
        loading_ = true;
        asked_ = program;
        if (program) processor_.patches().read(program);
        sendChangeMessage();
        return;
    }
    if (!loading_ && ms() >= notBefore_) pump();
}

void ProgramEdit::loaded(const LoadedProgram& l) {
    if (l.id != asked_) return;
    loading_ = false;
    id_ = l.id;
    name_ = l.name;
    original_ = l;
    undo_.clear();
    redo_.clear();
    gesture_ = 0;
    if (Program::valid(l.data)) {
        want_ = Program(l.data);
        have_ = l.data;
        if (!note_.startsWith("Saved")) note_ = {};
    } else {
        want_ = {};
        have_.clear();
        note_ = l.data.empty() ? "There is no program " + juce::String(l.id) + "." : juce::String("This program has a form that the editor does not know.");
    }
    sendChangeMessage();
}

void ProgramEdit::change(const Program& next, int gesture) {
    if (!ready() || next.data() == want_.data()) return;
    if (!gesture || gesture != gesture_) {
        undo_.push_back(want_);
        if (undo_.size() > kMostSteps) undo_.erase(undo_.begin());
    }
    gesture_ = gesture;
    redo_.clear();
    want_ = next;
    if (note_.startsWith("Saved")) note_ = {};
    if (!waiting_ && ms() >= notBefore_ && running()) pump();
    sendChangeMessage();
}

void ProgramEdit::undo() {
    if (!canUndo()) return;
    redo_.push_back(want_);
    want_ = undo_.back();
    undo_.pop_back();
    gesture_ = 0;
    toFactory_ = !original_.inRam && want_.data() == original_.data;  // no copy in RAM is needed any more
    sendChangeMessage();
}

void ProgramEdit::redo() {
    if (!canRedo()) return;
    undo_.push_back(want_);
    want_ = redo_.back();
    redo_.pop_back();
    gesture_ = 0;
    toFactory_ = !original_.inRam && want_.data() == original_.data;  // no copy in RAM is needed any more
    sendChangeMessage();
}

ProgramEdit::Back ProgramEdit::canGoBack() const {
    if (!ready()) return Back::None;
    if (want_.data() != original_.data) return Back::Opened;
    return original_.inRam && Program::valid(original_.factory) ? Back::Factory : Back::None;
}

void ProgramEdit::goBack() {
    const auto back = canGoBack();
    if (back == Back::None) return;
    undo_.push_back(want_);
    redo_.clear();
    gesture_ = 0;
    if (back == Back::Factory) {
        name_ = original_.factoryName;
        want_ = Program(original_.factory);
    } else {
        want_ = Program(original_.data);
    }
    toFactory_ = back == Back::Factory || !original_.inRam;  // without the copy in RAM the built-in one is there again
    sendChangeMessage();
}

void ProgramEdit::save(int id, const juce::String& name) {
    if (!canSave() || id < 1 || id > 999) return;
    saveTo_ = id;
    saveName_ = name.trim().isEmpty() ? name_ : name.trim().substring(0, sysex::kMostName);
    const auto& data = want_.data();
    queue_.push_back({What::Save, sysex::write(sysex::kProgram, id, saveName_.toStdString(), data), data, id});
    if (id != id_ && data != original_.data) {
        if (original_.inRam) queue_.push_back({What::Restore, sysex::write(sysex::kProgram, id_, original_.name.toStdString(), original_.data), original_.data, id_});
        else queue_.push_back({What::RestoreRemove, sysex::ask(sysex::Del, sysex::kProgram, id_), original_.data, id_});
    }
    say("Saving...");
}

void ProgramEdit::send(Command c) {
    now_ = std::move(c);
    processor_.forgetAnswers();
    if (!processor_.ask(now_.message, 1)) return;
    waiting_ = true;
    sentAt_ = ms();
    patience_ = 1500 + juce::uint32(now_.message.size());  // three bytes take a millisecond; the OS and the buffers some more
}

void ProgramEdit::pump() {
    if (waiting_) return;
    if (!queue_.empty()) {
        auto c = std::move(queue_.front());
        queue_.pop_front();
        return send(std::move(c));
    }
    if (want_.empty()) return;
    const auto& want = want_.data();
    if (toFactory_) {
        toFactory_ = false;
        return send({What::Remove, sysex::ask(sysex::Del, sysex::kProgram, id_), want, id_});
    }
    if (want == have_) return;
    if (have_.size() == want.size()) {
        size_t from = 0, to = want.size();
        while (want[from] == have_[from]) ++from;
        while (want[to - 1] == have_[to - 1]) --to;
        from &= ~size_t(1);  // whole words
        to = std::min(want.size(), (to + 1) & ~size_t(1));
        if (to - from <= size_t(kMostPart)) return send({What::Change, sysex::load(sysex::kProgram, id_, int(from), want.data() + from, int(to - from)), want, id_});
    }
    send({What::Whole, sysex::write(sysex::kProgram, id_, name_.toStdString(), want), want, id_});
}

void ProgramEdit::answered(const sysex::Answer& a) {
    if (!waiting_ || a.object != sysex::kProgram || a.id != now_.id) return;
    waiting_ = false;
    auto& patches = processor_.patches();
    if (a.type == sysex::Dnak) {
        notBefore_ = ms() + 700;
        switch (a.code) {
            case sysex::Edited:
                if (now_.what == What::Save || now_.what == What::Restore) queue_.clear();
                return say("The panel has this program open in its own editor. Press Exit there.");
            case sysex::Full:
                queue_.clear();
                if (!have_.empty()) want_ = Program(have_);
                undo_.clear();
                return say("The memory for programs is full. Delete some on the panel first.");
            default:  // a bad checksum, or not there any more
                if (now_.what == What::Save) queue_.push_front(now_);
                else have_.clear();
                return;
        }
    }
    int channel = 0, program = 0;
    const bool playing = patches.now(channel, program) && program == id_;
    switch (now_.what) {
        case What::Change:
            have_ = now_.data;
            patches.mark(id_, name_, true);
            break;
        case What::Whole:
            have_ = now_.data;
            patches.mark(id_, name_, true);
            if (playing) patches.choose(id_);  // so that the channel takes it anew
            break;
        case What::Remove:
            have_ = now_.data;
            original_.inRam = false;
            original_.name = name_;
            original_.data = now_.data;
            original_.factory.clear();
            patches.mark(id_, name_, false);
            if (playing) {  // else the channel goes on with the removed copy, until another program is chosen
                patches.chooseAgain(id_);
                settledAt_ = ms() + 500;  // the other one, in between, is not for the editor
            }
            break;
        case What::Save:
        case What::Restore:
        case What::RestoreRemove: {
            if (!queue_.empty()) break;
            have_ = want_.data();  // no more to send to the old number
            const int from = id_;
            if (saveTo_ != id_) patches.mark(id_, original_.name, original_.inRam);
            if (saveTo_ == id_ || !patches.find(saveTo_)) {  // what it is now is known, so the editor can go on with it
                if (saveTo_ != id_) {
                    original_.factory.clear();
                    undo_.clear();
                    redo_.clear();
                } else if (!original_.inRam) {
                    original_.factory = original_.data;
                    original_.factoryName = original_.name;
                }
                original_.id = id_ = saveTo_;
                original_.name = name_ = saveName_;
                original_.data = want_.data();
                original_.inRam = true;
                gesture_ = 0;
                settledAt_ = ms() + 500;
                if (playing) patches.chooseAgain(id_);  // so that the channel and the display take it anew
                else patches.choose(id_);
            } else {
                patches.choose(saveTo_);
            }
            patches.mark(saveTo_, saveName_, true);
            patches.copySound(from, saveTo_);
            patches.refresh();
            return say("Saved as " + juce::String(saveTo_) + " " + saveName_ + ".");
        }
    }
    if (note_.isNotEmpty() && !note_.startsWith("Saving")) say({});
    sendChangeMessage();
}
