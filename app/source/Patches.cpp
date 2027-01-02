#include "Patches.h"

#include <algorithm>

#include "Processor.h"

Patches::Patches(K2Processor& p) : Thread("K2000 programs"), processor_(p) {}

Patches::~Patches() {
    signalThreadShouldExit();
    notify();
    stopThread(-1);  // it ends by itself within a part of a second
    cancelPendingUpdate();
}

void Patches::refresh() {
    wanted_ = true;
    reading_ = true;
    if (isThreadRunning()) notify();
    else startThread(juce::Thread::Priority::low);
}

const Patch* Patches::find(int id) const {
    const auto at = std::lower_bound(all_.begin(), all_.end(), id, [](const Patch& p, int n) { return p.id < n; });
    return at != all_.end() && at->id == id ? &*at : nullptr;
}

bool Patches::now(int& channel, int& program) const {
    const auto os = processor_.os().toStdString();
    k2::app::Chosen c;
    bool good = false;
    processor_.withEngine([&](k2::app::Engine& e) {
        const juce::ScopedLock callback(processor_.getCallbackLock());
        good = k2::app::chosen(e.machine(), os, c);
    });
    channel = c.channel;
    program = c.program;
    return good;
}

std::array<int, 16> Patches::programs() const {
    const auto os = processor_.os().toStdString();
    std::array<int, 16> all{};
    processor_.withEngine([&](k2::app::Engine& e) {
        const juce::ScopedLock callback(processor_.getCallbackLock());
        for (int c = 0; c < 16; ++c)
            if (const int id = k2::app::programOn(e.machine(), os, c); id < 1000) all[size_t(c)] = id;
    });
    return all;
}

void Patches::choose(int id) {
    int channel = 0, before = 0;
    if (!now(channel, before) || id < 1 || id > 999) return;
    // Two program changes, 100 to 109 for the hundreds and then the rest: the OS takes this in all its program change modes.
    const uint8_t message[] = {uint8_t(0xC0 | channel), uint8_t(100 + id / 100), uint8_t(0xC0 | channel), uint8_t(id % 100)};
    processor_.withEngine([&](k2::app::Engine& e) {
        const juce::ScopedLock callback(processor_.getCallbackLock());
        e.midi(message, int(sizeof message));
    });
}

void Patches::chooseAgain(int id) {
    for (const auto& p : all_)
        if (p.id != id) {
            choose(p.id);
            break;
        }
    choose(id);
}

void Patches::step(int by) {
    int channel = 0, program = 0;
    if (all_.empty() || !now(channel, program)) return;
    const auto at = std::lower_bound(all_.begin(), all_.end(), program, [](const Patch& p, int n) { return p.id < n; });
    auto i = int(at - all_.begin());
    if (at == all_.end() || at->id != program) i -= by > 0 ? 1 : 0;  // between two
    const int count = int(all_.size());
    choose(all_[size_t(((i + by) % count + count) % count)].id);
}

// By name too: the same number is another program with another setup ROM.
juce::String Patches::favouriteKey(const Patch& p) const { return juce::String(p.id) + " " + p.name; }

bool Patches::isFavourite(int id) const {
    const auto* p = find(id);
    return p && favourites_.contains(favouriteKey(*p));
}

void Patches::setFavourite(int id, bool on) {
    const auto* p = find(id);
    if (!p) return;
    auto& s = processor_.settings();
    processor_.reloadSettings();
    favourites_ = juce::StringArray::fromLines(s.getValue("favourites"));
    favourites_.removeString(favouriteKey(*p));
    if (on) favourites_.add(favouriteKey(*p));
    favourites_.removeEmptyStrings();
    s.setValue("favourites", favourites_.joinIntoString("\n"));
    sendChangeMessage();
}

void Patches::readSounds() {
    sounds_.clear();
    for (const auto& line : juce::StringArray::fromLines(processor_.settings().getValue("sounds")))
        if (line.contains("=")) sounds_.set(line.upToLastOccurrenceOf("=", false, false), line.fromLastOccurrenceOf("=", false, false));
}

void Patches::give(Patch& p) const {
    const auto name = sounds_.getValue(favouriteKey(p), {});
    p.given = false;
    for (int i = 0; i < int(std::size(k2::app::kSoundNames)); ++i)
        if (name == k2::app::kSoundNames[i]) {
            p.sound = k2::app::Sound(i);
            p.given = true;
        }
}

void Patches::keepSound(const Patch& p, const char* name) {
    processor_.reloadSettings();
    readSounds();
    if (name) sounds_.set(favouriteKey(p), name);
    else sounds_.remove(juce::StringRef(favouriteKey(p)));
    juce::StringArray lines;
    for (int i = 0; i < sounds_.size(); ++i) lines.add(sounds_.getAllKeys()[i] + "=" + sounds_.getAllValues()[i]);
    processor_.settings().setValue("sounds", lines.joinIntoString("\n"));
}

void Patches::setSound(int id, k2::app::Sound sound) {
    for (auto& p : all_) {
        if (p.id != id) continue;
        keepSound(p, k2::app::kSoundNames[int(sound)]);
        give(p);
        sendChangeMessage();
    }
}

void Patches::guessSound(int id) {
    for (auto& p : all_) {
        if (p.id != id) continue;
        keepSound(p, nullptr);
        p.sound = k2::app::soundOf(p.name.toStdString());
        p.given = false;
        sendChangeMessage();
    }
}

void Patches::copySound(int from, int to) {
    const auto* p = find(from);
    if (p && p->given && from != to) setSound(to, p->sound);
}

bool Patches::changedOnPanel() const {
    const auto os = processor_.os().toStdString();
    bool changed = false;
    processor_.withEngine([&](k2::app::Engine& e) {
        const juce::ScopedLock callback(processor_.getCallbackLock());
        changed = k2::app::changedInEditor(e.machine(), os);
    });
    return changed;
}

void Patches::read(int id) {
    readId_ = id;
    if (isThreadRunning()) notify();
    else startThread(juce::Thread::Priority::low);
}

void Patches::mark(int id, const juce::String& name, bool inRam) {
    const auto at = std::lower_bound(all_.begin(), all_.end(), id, [](const Patch& p, int n) { return p.id < n; });
    if (at == all_.end() || at->id != id) {
        Patch p{id, name, inRam, k2::app::soundOf(name.toStdString())};
        give(p);
        all_.insert(at, std::move(p));
    } else {
        if (at->name == name && at->inRam == inRam) return;
        const bool favourite = at->name != name && isFavourite(id);
        if (favourite) setFavourite(id, false);
        const Patch old = *at;
        *at = {id, name, inRam, k2::app::soundOf(name.toStdString())};
        if (old.given && old.name != name) {
            keepSound(old, nullptr);
            keepSound(*at, k2::app::kSoundNames[int(old.sound)]);
        }
        give(*at);
        if (favourite) setFavourite(id, true);
    }
    sendChangeMessage();
}

void Patches::handleAsyncUpdate() {
    std::vector<LoadedProgram> loaded;
    bool list = false;
    {
        const juce::ScopedLock lock(lock_);
        loaded.swap(loaded_);
        if (listed_) {
            list = true;
            listed_ = false;
            all_ = fresh_;
            keymaps_ = freshKeymaps_;
            effects_ = freshEffects_;
            shownOs_ = freshOs_;
            if (done_) reading_ = wanted_;
        }
    }
    if (list) {
        favourites_ = juce::StringArray::fromLines(processor_.settings().getValue("favourites"));
        readSounds();
        for (auto& p : all_) give(p);
        sendChangeMessage();
    }
    for (const auto& l : loaded)
        if (onRead) onRead(l);
}

void Patches::run() {
    while (!threadShouldExit()) {
        if (const int id = readId_.exchange(0)) readOne(id);
        else if (wanted_.exchange(false)) readList();
        else wait(-1);
    }
}

bool Patches::open(juce::String& os) {
    std::vector<uint8_t> ram;
    if (!processor_.snapshot(os, ram)) return false;
    if (!library_ || libraryOs_ != os) {
        library_ = nullptr;
        k2::Roms roms;
        std::string err;
        if (processor_.romsOf(os, roms)) library_ = k2::app::Library::create(roms, err);
        libraryOs_ = os;
    }
    return library_ && library_->start(ram);
}

void Patches::readOne(int id) {
    using namespace k2::app;
    LoadedProgram l;
    l.id = id;
    juce::String os;
    LibraryEntry about;
    std::vector<uint8_t> data;
    if (open(os) && library_->read(sysex::kProgram, id, about, data)) {
        l.name = juce::String(about.name);
        l.inRam = about.inRam;
        l.data = data;
        if (l.inRam && library_->start(processor_.factoryMemory(os)) && library_->read(sysex::kProgram, id, about, data)) {
            l.factoryName = juce::String(about.name);
            l.factory = data;
        }
        // The list may be under way: it goes on with the memory of now, which the factory's has just replaced.
    }
    {
        const juce::ScopedLock lock(lock_);
        loaded_.push_back(std::move(l));
    }
    triggerAsyncUpdate();
}

void Patches::readList() {
    using namespace k2::app;
    std::vector<Patch> list;
    std::map<int, juce::String> keymaps, effects;
    juce::String os;
    bool good = open(os), first = true;
    {
        const juce::ScopedLock lock(lock_);
        first = fresh_.empty() || freshOs_ != os;
    }
    const auto show = [&](bool done) {
        if (!done && !first) return;  // the old list is better than half of the new one
        {
            const juce::ScopedLock lock(lock_);
            fresh_ = list;
            freshKeymaps_ = keymaps;
            freshEffects_ = effects;
            freshOs_ = os;
            done_ = done;
            listed_ = true;
        }
        triggerAsyncUpdate();
    };
    for (const int type : {sysex::kProgram, sysex::kKeymap, sysex::kEffect})
        for (int bank = 0; good && bank < Library::kBanks; ++bank) {
            if (const int id = readId_.exchange(0)) {  // the editor waits for it
                readOne(id);
                juce::String now;
                good = open(now) && now == os;
            }
            if (threadShouldExit() || wanted_ || !good) return show(!wanted_);
            std::vector<LibraryEntry> found;
            good = library_->bank(type, bank, found);
            std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
            for (const auto& e : found)
                if (type == sysex::kProgram) list.push_back({e.id, juce::String(e.name), e.inRam, soundOf(e.name)});
                else (type == sysex::kKeymap ? keymaps : effects)[e.id] = juce::String(e.name);
            if (!found.empty()) show(false);
        }
    show(true);
}
