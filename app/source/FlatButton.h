#pragma once
// A button drawn as a word or a sign, for the pages over the panel (James Whittaker's, from his Browser.h).
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

#include "Lettering.h"

juce::Colour& accent();  // the editor's colour, green unless Settings chose another

struct FlatButton : juce::Button {  // a word or a sign; lit when it is toggled on
    enum Shape { Word, Tab, Back, Forward, Star, Up, Down, Cross, Tag };  // Tag: a small word with a frame
    FlatButton(const juce::String& text, Shape s) : Button(text), shape(s) {
        setButtonText(text);
        setTitle(text);
    }
    void paintButton(juce::Graphics&, bool over, bool down) override;
    void mouseDown(const juce::MouseEvent& e) override {
        if (onMenu && e.mods.isPopupMenu()) return onMenu();
        Button::mouseDown(e);
    }
    std::function<void()> onMenu;  // the right mouse button
    const Shape shape;
    juce::SharedResourcePointer<Lettering> letters;
};
