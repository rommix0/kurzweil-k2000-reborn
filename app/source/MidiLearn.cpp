#include "MidiLearn.h"

#include <iterator>

#include "Processor.h"

MidiLearn::MidiLearn(K2Processor& p) : processor_(p) {
    last_.fill(-1);
    load();
}

void MidiLearn::load() {
    std::map<int, juce::String> map;
    for (const auto& line : juce::StringArray::fromLines(processor_.settings().getValue("midiMap"))) {
        const int source = line.upToFirstOccurrenceOf("=", false, false).getIntValue();
        const auto target = line.fromFirstOccurrenceOf("=", false, false);
        if (target.isNotEmpty() && packed(target) && (source >= 0 && source < 128 ? true : source >= kNote && source < kNote + 2048)) map[source] = target;
    }
    put(std::move(map));
}

void MidiLearn::save() {
    juce::StringArray lines;
    for (const auto& [source, target] : map_) lines.add(juce::String(source) + "=" + target);
    processor_.reloadSettings();
    processor_.settings().setValue("midiMap", lines.joinIntoString("\n"));
}

uint16_t MidiLearn::packed(const juce::String& target) const {
    const auto code = [](Kind k, int n) { return uint16_t(k << 8 | n); };
    if (target.startsWith("button:")) return code(Button, target.substring(7).getIntValue() & 127);
    if (target == "dial") return code(Dial, 0);
    if (target.startsWith("patch:")) return code(Patch, 0);
    if (target.startsWith("edit:")) return code(Edit, 0);
    for (int i = 0; i < int(std::size(kParameters)); ++i)
        if (target == kParameters[i]) return code(Parameter, i);
    return 0;
}

void MidiLearn::put(std::map<int, juce::String> map) {
    for (const auto& [source, target] : map_)
        if (!map.count(source)) slot(source) = 0;
    map_ = std::move(map);
    for (const auto& [source, target] : map_) slot(source) = packed(target);
    if (map_.empty() && learning_.isEmpty()) stopTimer();
    else if (!isTimerRunning()) startTimerHz(30);
}

void MidiLearn::learn(const juce::String& target) {
    learning_ = target;
    since_ = juce::Time::getMillisecondCounter();
    for (Heard h; heard_.pop(h);) {}
    wants_ = takesNotes(target) ? 2 : 1;
    if (!isTimerRunning()) startTimerHz(30);
    sendChangeMessage();
}

void MidiLearn::stop() {
    wants_ = 0;
    if (learning_.isEmpty()) return;
    learning_ = {};
    sendChangeMessage();
}

juce::String MidiLearn::nameOf(int source) {
    if (source < kNote) return "CC " + juce::String(source);
    const int note = source - kNote;
    return "note " + juce::MidiMessage::getMidiNoteName(note & 127, true, true, 4) + " on channel " + juce::String(note / 128 + 1);
}

juce::String MidiLearn::source(const juce::String& target) const {
    for (const auto& [source, to] : map_)
        if (to == target) return nameOf(source);
    return {};
}

void MidiLearn::forget(const juce::String& target) {
    load();  // what another window has learned meanwhile stays
    auto map = map_;
    for (auto i = map.begin(); i != map.end();) i = i->second == target ? map.erase(i) : std::next(i);
    put(std::move(map));
    save();
    sendChangeMessage();
}

void MidiLearn::forgetAll() {
    put({});
    save();
    sendChangeMessage();
}

void MidiLearn::poll() {
    for (Heard h; heard_.pop(h);) {
        if (h.learned) {
            if (learning_.isEmpty()) continue;  // stopped in this moment
            const auto target = learning_;
            load();
            auto map = map_;
            for (auto i = map.begin(); i != map.end();) i = i->second == target ? map.erase(i) : std::next(i);
            map[h.source] = target;
            learning_ = {};
            put(std::move(map));
            save();
            sendChangeMessage();
            if (onLearned) onLearned(target);
            continue;
        }
        const auto at = map_.find(h.source);
        if (at == map_.end()) continue;
        if (at->second.startsWith("patch:")) {
            auto& patches = processor_.patches();
            if (patches.all().empty() && !patches.reading()) patches.refresh();  // the window has not been open yet; the next press has the list
            patches.step(at->second == "patch:next" ? 1 : -1);
        } else if (onEdit && at->second.startsWith("edit:")) {
            onEdit(at->second.substring(5), h.value);
        }
    }
    if (learning_.isNotEmpty() && juce::Time::getMillisecondCounter() - since_ > 30000) stop();
}

MidiLearn::Action MidiLearn::hear(const uint8_t* d, int size) {
    if (size != 3) return {};
    const int kind = d[0] & 0xF0, channel = d[0] & 15, number = d[1] & 127, value = d[2] & 127;
    const bool on = kind == 0x90 && value, off = kind == 0x80 || (kind == 0x90 && !value), controller = kind == 0xB0 && number < 120;
    if (!on && !off && !controller) return {};
    const int source = controller ? number : kNote + channel * 128 + number;
    if (const int wants = wants_; wants && (controller || (on && wants == 2))) {
        wants_ = 0;
        heard_.push({true, source, value});
        if (controller) last_[size_t(number)] = value;
        return {true};
    }
    const uint16_t to = slot(source);
    const int before = controller ? std::exchange(last_[size_t(number)], value) : -1;
    if (!to) return {};
    const auto what = Kind(to >> 8);
    if (what == Button || what == Patch) {
        // A press: from below half to above, or the same again from a button that sends nothing when it is let go. Not each step of a knob.
        if (!(on || (controller && value >= 64 && (before < 64 || before == value)))) return {true};
        if (what == Button) return {true, Button, to & 255, 127};
        heard_.push({false, source, value});
        return {true};
    }
    if (!controller) return {true};
    if (what == Edit) heard_.push({false, source, value});
    else if (what == Dial) return {true, Dial, 0, before < 0 ? 0 : value - before};
    else if (what == Parameter) return {true, Parameter, to & 255, value};
    return {true};
}
