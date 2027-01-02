#pragma once
// What the panel's drawings share: which item is what, where the keys and sliders are, and the display's colours.
#include <cstring>

#include "Panel.h"
#include "k2/buttons.h"

namespace panel_parts {

inline const k2::ButtonName* button(const char* id) {
    for (const auto& b : k2::kButtons)
        if (!std::strcmp(b.name, id)) return &b;
    return nullptr;
}

inline bool is(const PanelItem& i, const char* id) { return !std::strcmp(i.id, id); }
inline int driveOf(const PanelItem& i) { return is(i, "floppy") ? 0 : is(i, "scsi0") ? 1 : is(i, "scsi1") ? 2 : -1; }
// What MIDI learn calls it; empty: not for a controller.
inline juce::String targetOf(const PanelItem& i) {
    if (const auto* b = button(i.id)) return "button:" + juce::String(int(b->code));
    for (const char* id : MidiLearn::kParameters)
        if (is(i, id)) return id;
    return {};
}
inline bool isWheel(const PanelItem& i) { return is(i, "pitchWheel") || is(i, "modWheel"); }
inline bool isSwitch(const PanelItem& i) { return is(i, "footSwitch1") || is(i, "footSwitch2"); }
inline bool isSlider(const PanelItem& i) { return is(i, "volume") || is(i, "dataSlider") || is(i, "pressure") || is(i, "controlPedal"); }

inline juce::String nameOf(const PanelItem& i) {  // for the learn menu
    static constexpr const char* names[][2] = {
        {"chan+", "Chan/Bank up"}, {"chan-", "Chan/Bank down"}, {"quickaccess", "Q Access"}, {"midi", "MIDI"}, {"plusminus", "+/-"}, {"clear", "CLR"}, {"minus", "Minus"},
        {"up", "Arrow up"}, {"down", "Arrow down"}, {"left", "Arrow left"}, {"right", "Arrow right"}, {"soft1", "Soft button 1"}, {"soft2", "Soft button 2"},
        {"soft3", "Soft button 3"}, {"soft4", "Soft button 4"}, {"soft5", "Soft button 5"}, {"soft6", "Soft button 6"}, {"dataSlider", "Data slider"}, {"pitchWheel", "Pitch wheel"},
        {"modWheel", "Mod wheel"}, {"controlPedal", "Pedal"}, {"footSwitch1", "Switch pedal 1"}, {"footSwitch2", "Switch pedal 2"}};
    for (const auto& [id, name] : names)
        if (is(i, id)) return name;
    const juce::String id(i.id);
    return id.substring(0, 1).toUpperCase() + id.substring(1);
}

inline const PanelItem* itemAt(const PanelLayout& l, juce::Point<float> p) {
    for (const auto& i : l.items)
        if (i.area().expanded(3).contains(p)) return &i;
    return nullptr;
}
inline const PanelItem& itemOf(const PanelLayout& l, const char* id) {
    for (const auto& i : l.items)
        if (is(i, id)) return i;
    jassertfalse;
    return l.items.front();
}

// The whole column that a slider or wheel moves in. Above the keyboard's strip it is a knob, which stays where it is.
inline juce::Rectangle<float> column(const PanelLayout& l, const PanelItem& i) {
    if (i.y < l.cutTop) return i.area();
    return isWheel(i) ? juce::Rectangle<float>(i.x, l.travelTop, i.w, l.travelEnd - l.travelTop)
                      : juce::Rectangle<float>(i.x, l.sliderTop, i.w, l.sliderEnd - l.sliderTop);
}

// Keys 36 to 96. White ones first in width, black ones on their edges.
inline bool isBlack(int key) { return 0x54A >> key % 12 & 1; }
inline juce::Rectangle<float> keyArea(const PanelLayout& l, int key) {
    const auto all = l.keys;
    const float width = all.getWidth() / 36;
    int white = 0;
    for (int k = 36; k < key; ++k) white += !isBlack(k);
    const float x = all.getX() + float(white) * width;
    return isBlack(key) ? juce::Rectangle<float>(x - .3f * width, all.getY(), .6f * width, l.blackKeys)
                        : juce::Rectangle<float>(x, all.getY(), width, all.getHeight());
}

inline int keyAt(const PanelLayout& l, juce::Point<float> p) {
    for (bool black : {true, false})
        for (int k = 36; k <= 96; ++k)
            if (isBlack(k) == black && keyArea(l, k).contains(p)) return k;
    return -1;
}

inline void paintKeys(juce::Graphics& g, const PanelLayout& l, int held) {
    using juce::Colour;
    for (bool black : {false, true})
        for (int k = 36; k <= 96; ++k) {
            if (isBlack(k) != black) continue;
            const auto r = keyArea(l, k);
            g.setColour(k == held ? Colour(0xff7fa8d8) : black ? Colour(0xff15161a) : Colour(0xfff3f1ea));
            g.fillRect(r);
            if (!black) {
                g.setColour(Colour(0xff333333));
                g.drawRect(r, 1);
            }
        }
}

// A button as a key cap: a flat top, the side of it below, and the hole it sits in. Pressed, it goes down into it.
constexpr float kCapWall = 4, kCapDown = 2.5f;  // the side that shows, and how far it goes down
inline juce::Rectangle<float> capTop(juce::Rectangle<float> r, bool down) {
    return down ? r.withTrimmedTop(kCapDown).withTrimmedBottom(kCapWall - kCapDown) : r.withTrimmedBottom(kCapWall);
}
inline float capShift(bool down) { return down ? kCapDown - kCapWall / 2 : -kCapWall / 2; }  // of what is on it, from the middle
inline void drawKeycap(juce::Graphics& g, juce::Rectangle<float> r, bool down, juce::Colour face) {
    g.setColour(juce::Colour(0xff08090a));
    g.fillRoundedRectangle(r.expanded(1.5f), 3.5f);
    g.setColour(face.darker(.6f));
    g.fillRoundedRectangle(r.withTrimmedTop(down ? kCapDown : 0), 2.5f);
    const auto top = capTop(r, down);
    g.setColour(down ? face.darker(.2f) : face);
    g.fillRoundedRectangle(top, 2.5f);
    g.setColour(face.brighter(.6f).withAlpha(.5f));  // its upper edge takes the light
    g.fillRect(top.getX() + 2, top.getY(), top.getWidth() - 4, .8f);
}

struct Look {
    juce::Colour paper, ink;
};
inline Look displayLook(Screen s) {
    using juce::Colour;
    static const Look looks[] = {{Colour(0xffb9cfe8), Colour(0xff14233f)}, {Colour(0xff2f51b4), Colour(0xfff4eedd)}, {Colour(0xff0050b8), Colour(0xffffffff)}, {Colour(0xff1fc4f2), Colour(0xff052a4a)}};
    return looks[int(s)];
}

inline constexpr const char* kPadLetters[] = {"ABC", "DEF", "GHI", "JKL", "MNO", "PQR", "STU", "VWX", "YZ"};  // of 1 to 9

inline PanelLayout flippedPad(PanelLayout l) {  // 7 8 9 in the place of 1 2 3, and the other way round
    const float between = itemOf(l, "7").y - itemOf(l, "1").y;
    for (auto& i : l.items)
        if (const char c = i.id[0]; !i.id[1] && ((c >= '1' && c <= '3') || (c >= '7' && c <= '9'))) i.y += c <= '3' ? between : -between;
    return l;
}

const PanelLayout& rackLayout(Skin, bool flipped);  // RackSkins.cpp

}  // namespace panel_parts
