#include "Card.h"

#include <algorithm>
#include <utility>

#include "app/sysex.h"

namespace {
using juce::Colour;
const Colour kWhite(0xfff6f6f8), kGrey(0xffb4b7bf), kField(0xff0a0a0c), kEdge(0xff3a3b41), kAmber(0xffffc83c);
constexpr int kFirstOwn = 200;
}  // namespace

Card::Card(const Patches& p) : patches_(p) {
    setWantsKeyboardFocus(true);
    for (auto* t : {&name_, &number_}) {
        addChildComponent(t);
        t->setFont(letters_->regular(15));
        t->setIndents(8, 4);
        for (const auto& [id, colour] : {std::pair{int(juce::TextEditor::backgroundColourId), kField}, {int(juce::TextEditor::textColourId), kWhite}, {int(juce::TextEditor::outlineColourId), kEdge},
                                         {int(juce::TextEditor::focusedOutlineColourId), accent()}, {int(juce::TextEditor::highlightColourId), accent().withMultipliedBrightness(.35f)}, {int(juce::CaretComponent::caretColourId), accent()}})
            t->setColour(id, colour);
        t->onReturnKey = [this] { answer(1); };
        t->onEscapeKey = [this] { answer(0); };
        t->onTextChange = [this] { repaint(); };
    }
    juce::String allowed;  // the characters that the K2000 has
    for (char c = ' '; c <= 'z'; ++c) allowed << c;
    name_.setInputRestrictions(k2::app::sysex::kMostName, allowed);
    number_.setInputRestrictions(3, "0123456789");
    name_.setTitle("Name");
    number_.setTitle("Number");
    addChildComponent(free_);
    free_.onClick = [this] { number_.setText(juce::String(nextFree()), true); };
    for (int i = 0; i < int(buttons_.size()); ++i) {
        addChildComponent(buttons_[size_t(i)]);
        buttons_[size_t(i)].onClick = [this, i] { answer(i); };
    }
}

int Card::nextFree() const {
    for (int id = kFirstOwn; id < 999; ++id)
        if (!patches_.find(id)) return id;
    return 999;
}

void Card::save(const juce::String& heading, const juce::String& name, int id, int here, std::function<void(int, const juce::String&)> done, std::function<void()> cancelled, bool fixedName) {
    heading_ = heading;
    answers_.clear();
    here_ = here;
    saved_ = std::move(done);
    cancelled_ = std::move(cancelled);
    name_.setText(name, false);
    name_.setEnabled(!fixedName);
    number_.setText(juce::String(id), false);
    open();
    auto& first = fixedName ? number_ : name_;
    if (isShowing()) first.grabKeyboardFocus();
    first.selectAll();
}

void Card::ask(const juce::String& heading, const juce::String& text, const juce::StringArray& answers, std::function<void(int)> done) {
    heading_ = heading;
    text_ = text;
    answers_ = answers;
    answered_ = std::move(done);
    open();
    if (isShowing()) grabKeyboardFocus();
}

void Card::open() {
    const bool saving = answers_.isEmpty();
    for (auto* c : std::initializer_list<juce::Component*>{&name_, &number_, &free_}) c->setVisible(saving);
    const juce::StringArray words = saving ? juce::StringArray{"Cancel", "Save"} : answers_;
    for (int i = 0; i < int(buttons_.size()); ++i) {
        buttons_[size_t(i)].setVisible(i < words.size());
        buttons_[size_t(i)].setButtonText(words[i]);
        buttons_[size_t(i)].setTitle(words[i]);
    }
    setVisible(true);
    toFront(false);
    resized();
    repaint();
}

void Card::close() {
    if (!isVisible()) return;
    setVisible(false);
    if (onClosed) onClosed();
}

void Card::answer(int i) {
    if (!isVisible()) return;
    if (!answers_.isEmpty()) {
        const auto done = answered_;  // it can open the next card
        close();
        if (done) done(i);
        return;
    }
    if (i == 0) {
        const auto done = cancelled_;
        close();
        if (done) done();
        return;
    }
    const int id = number_.getText().getIntValue();
    const auto name = name_.getText().trim();
    if (id < 1 || id > 999 || name.isEmpty()) return;
    const auto done = saved_;
    close();
    if (done) done(id, name);
}

bool Card::keyPressed(const juce::KeyPress& k) {
    if (k.isKeyCode(juce::KeyPress::escapeKey)) answer(0);
    else if (k.isKeyCode(juce::KeyPress::returnKey)) answer(answers_.isEmpty() ? 1 : answers_.size() - 1);
    return true;  // none for the panel behind it
}

void Card::resized() {
    const auto b = box();
    name_.setBounds(b.getX() + 90, b.getY() + 50, 290, 28);
    number_.setBounds(b.getX() + 90, b.getY() + 86, 62, 28);
    free_.setBounds(b.getX() + 158, b.getY() + 88, 76, 24);
    const int n = answers_.isEmpty() ? 2 : answers_.size();
    for (int i = 0; i < n && i < int(buttons_.size()); ++i) buttons_[size_t(i)].setBounds(b.getRight() - 16 - 104 * (n - i) + 8, b.getBottom() - 42, 96, 27);
}

void Card::paint(juce::Graphics& g) {
    g.fillAll(Colour(0xa0000000));
    const auto b = box();
    g.setColour(Colour(0xff26272b));
    g.fillRoundedRectangle(b.toFloat(), 6);
    g.setColour(accent());
    g.drawRoundedRectangle(b.toFloat().reduced(.5f), 6, 1);
    const auto line = [&](const juce::String& text, juce::Rectangle<int> r, float size, Colour colour, bool bold = false, int lines = 1) {
        g.setColour(colour);
        g.setFont(bold ? letters_->bold(size) : letters_->regular(size));
        g.drawFittedText(text, r, juce::Justification::centredLeft, lines, .85f);
    };
    line(heading_, {b.getX() + 20, b.getY() + 14, b.getWidth() - 40, 22}, 17, kWhite, true);
    if (!answers_.isEmpty()) return line(text_, {b.getX() + 20, b.getY() + 42, b.getWidth() - 40, 46}, 14, kGrey, false, 2);
    line("Name", {b.getX() + 20, b.getY() + 50, 66, 28}, 14, kGrey);
    line("Number", {b.getX() + 20, b.getY() + 86, 66, 28}, 14, kGrey);
    const int id = number_.getText().getIntValue();
    const auto* there = patches_.find(id);
    const bool mine = id == here_;
    juce::String about = id < 1 || id > 999 ? "1 to 999" : mine ? "This one" : !there ? "Free" : "Replaces " + there->name;
    if (there && !there->inRam) about << (mine ? " (the built-in one can be brought back)" : " (built in: it is there again if you delete yours)");
    line(about, {b.getX() + 242, b.getY() + 84, 150, 34}, 12.5f, there && !mine ? kAmber : kGrey, false, 3);
}
