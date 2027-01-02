#pragma once
// What the synth would ask on its display, asked over whatever page is open: under which name and number a program is to be saved,
// or a question with some answers. Nothing happens in the synth until it is answered.
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

#include "FlatButton.h"
#include "Patches.h"

class Card : public juce::Component {
public:
    explicit Card(const Patches&);
    // here: the number that it has now. fixedName: only the number can be chosen.
    void save(const juce::String& heading, const juce::String& name, int id, int here, std::function<void(int id, const juce::String& name)> done, std::function<void()> cancelled = {}, bool fixedName = false);
    void ask(const juce::String& heading, const juce::String& text, const juce::StringArray& answers, std::function<void(int)> done);  // the first one is for Esc too
    void close();  // without an answer
    bool saves() const { return isVisible() && answers_.isEmpty(); }
    bool asks() const { return isVisible() && !answers_.isEmpty(); }
    juce::String heading() const { return heading_; }
    std::function<void()> onClosed;

    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}  // nothing below it
    juce::TextEditor& name() { return name_; }
    juce::TextEditor& number() { return number_; }
    void answer(int i);  // as the buttons do; of save(): 0 is Cancel, 1 Save
    int nextFree() const;

private:
    juce::Rectangle<int> box() const { return getLocalBounds().withSizeKeepingCentre(answers_.isEmpty() ? 410 : std::max(410, 40 + 104 * answers_.size()), answers_.isEmpty() ? 176 : 140); }
    void open();

    const Patches& patches_;
    juce::SharedResourcePointer<Lettering> letters_;
    juce::String heading_, text_;
    juce::StringArray answers_;
    int here_ = 0;
    std::function<void(int, const juce::String&)> saved_;
    std::function<void()> cancelled_;
    std::function<void(int)> answered_;
    juce::TextEditor name_, number_;
    FlatButton free_{"Next free", FlatButton::Word};
    std::array<FlatButton, 4> buttons_{{{"1", FlatButton::Word}, {"2", FlatButton::Word}, {"3", FlatButton::Word}, {"4", FlatButton::Word}}};
};
