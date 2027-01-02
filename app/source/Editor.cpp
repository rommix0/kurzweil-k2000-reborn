#include "Editor.h"

#include <algorithm>
#include <cmath>

#include "Processor.h"

using namespace k2::app;
using juce::Colour;
using juce::Graphics;
using juce::Rectangle;
using juce::String;

namespace {

const Colour kWhite(0xfff6f6f8), kGrey(0xffb4b7bf), kBack(0xff1b1c20), kCard(0xff131417), kField(0xff0a0a0c), kEdge(0xff3a3b41);
constexpr int kRow = 22, kKnob = 54, kTitle = 21, kTop = 33, kBottom = 502, kGap = 5;

String shortLabel(const Field& f) {
    static const std::pair<const char*, const char*> names[] = {
        {"Velocity tracking", "Vel track"}, {"Key tracking", "Key track"}, {"Minimum depth", "Min depth"}, {"Maximum depth", "Max depth"}, {"Depth control", "Depth ctl"},
        {"Pitch bend range", "Bend range"}, {"Portamento rate", "Porta rate"}, {"Attack portamento", "Attack porta"}, {"Timbre shift", "Timbre"}, {"Second keymap", "Keymap 2"},
        {"Playback mode", "Playback"}, {"Alternative start", "Alt start"}, {"Minimum rate", "Min rate"}, {"Maximum rate", "Max rate"}, {"Rate control", "Rate ctl"},
        {"Pan of second keymap", "Pan 2"}, {"Minimum delay", "Min delay"}, {"Maximum delay", "Max delay"}, {"Pitch bend mode", "Pitch bend"}, {"Output pair", "Pair"},
        {"Wet/dry mix", "Wet/dry"}, {"Low velocity", "Low vel"}, {"High velocity", "High vel"}, {"Hold through attack", "Hold thru att"}, {"Hold until decay", "Hold to decay"}};
    for (const auto& [from, to] : names)
        if (!std::strcmp(f.label, from)) return to;
    return f.label;
}
bool isPick(const Field& f) { return f.kind == Kind::List || f.kind == Kind::Source || f.kind == Kind::Keymap || f.kind == Kind::Effect; }

void write(Graphics& g, const Lettering& letters, const String& text, Rectangle<int> r, float size, Colour colour, juce::Justification j, bool bold = false) {
    g.setColour(colour);
    g.setFont(bold ? letters.bold(size) : letters.regular(size));
    g.drawFittedText(text, r, j, 1, .75f);
}
void focusFrame(Graphics& g, const juce::Component& c) {
    if (!c.hasKeyboardFocus(true)) return;
    g.setColour(accent());
    g.drawRoundedRectangle(c.getLocalBounds().toFloat().reduced(.5f), 3, 1);
}
void box(Graphics& g, Rectangle<float> r, bool over) {
    g.setColour(kField);
    g.fillRoundedRectangle(r, 3);
    g.setColour(over ? Colour(0xff70737c) : kEdge);
    g.drawRoundedRectangle(r.reduced(.5f), 3, 1);
}

}  // namespace

// ------------------------------------------------------------------------------------------------ the controls

class EditorPage::Control : public juce::Component {
public:
    Control(EditorPage& p, Item i) : page(p), item(std::move(i)) {
        label = item.label.isNotEmpty() ? item.label : shortLabel(*item.field);
        setTitle(item.field->label);
        setWantsKeyboardFocus(true);
        setRepaintsOnMouseActivity(true);
    }
    EditorPage& page;
    const Item item;
    String label;
    int value() const { return page.value(item); }
    void paintOverChildren(Graphics& g) override {
        if (page.processor_.learn().learning() != "edit:" + page.keyOf(item)) return;
        g.setColour(Colour(0xffffc83c));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1), 3, 1.6f);
    }

protected:
    float turned_ = 0;
    int notches(const juce::MouseWheelDetails& w) {  // up: more
        turned_ += w.isSmooth ? w.deltaY * 12 : w.deltaY > 0 ? 1.f : w.deltaY < 0 ? -1.f : 0.f;
        const int n = int(turned_);
        turned_ -= float(n);
        return w.isReversed ? -n : n;
    }
};

// A knob, or only its number. Drag up or down, with Shift for fine steps; the mouse wheel; the arrow keys; a double click to type.
class EditorPage::Knob : public Control {
public:
    Knob(EditorPage& p, Item i, bool numberOnly = false) : Control(p, std::move(i)), plain_(numberOnly) {}
    void paint(Graphics& g) override {
        const auto& letters = *page.letters_;
        const int v = value();
        const auto text = page.valueText(item, v);
        if (plain_) {
            const bool named = label != " ";
            if (named) write(g, letters, label, {0, 0, getWidth(), 12}, 11, kGrey, juce::Justification::centred);
            const auto r = getLocalBounds().withTrimmedTop(named ? 12 : 0).withTrimmedBottom(named ? 0 : 1);
            box(g, r.toFloat().reduced(1, 0), isMouseOverOrDragging());
            write(g, letters, text, r, 11, kWhite, juce::Justification::centred);
            return focusFrame(g, *this);
        }
        write(g, letters, label, {0, 0, getWidth(), 13}, 11.5f, kGrey, juce::Justification::centred);
        write(g, letters, text, {0, getHeight() - 13, getWidth(), 13}, 12, kWhite, juce::Justification::centred);
        const auto [lo, hi] = limits();
        constexpr float kEnd = juce::MathConstants<float>::pi * .78f;
        const auto angle = [&, low = lo, high = hi](int x) { return high > low ? kEnd * (2 * float(x - low) / float(high - low) - 1) : 0.f; };
        const juce::Point<float> c(float(getWidth()) / 2, 27);
        const float radius = 13.5f;
        juce::Path track, part;
        track.addCentredArc(c.x, c.y, radius, radius, 0, -kEnd, kEnd, true);
        g.setColour(Colour(0xff34363c));
        g.strokePath(track, juce::PathStrokeType(2.6f));
        part.addCentredArc(c.x, c.y, radius, radius, 0, angle(juce::jlimit(lo, hi, 0)), angle(juce::jlimit(lo, hi, v)), true);
        g.setColour(accent());
        g.strokePath(part, juce::PathStrokeType(2.6f));
        g.setGradientFill(juce::ColourGradient::vertical(Colour(isMouseOverOrDragging() ? 0xff686a72 : 0xff4d4f55), c.y - 10, Colour(0xff141518), c.y + 10));
        g.fillEllipse(Rectangle<float>(20, 20).withCentre(c));
        g.setColour(kWhite);
        g.drawLine({c.getPointOnCircumference(3.5f, angle(juce::jlimit(lo, hi, v))), c.getPointOnCircumference(9, angle(juce::jlimit(lo, hi, v)))}, 2);
        focusFrame(g, *this);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) {
            juce::PopupMenu first;
            first.addItem("Type a value...", [self = SafePointer<Knob>(this)] { if (self) self->type(); });
            return page.learn(item, first);
        }
        from_ = value();
        gesture_ = ProgramEdit::newGesture();
        lastY_ = e.position.y;
        moved_ = 0;
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (e.mods.isPopupMenu()) return;
        const auto [lo, hi] = limits();
        const float whole = float(hi - lo) / juce::jlimit(110.f, 220.f, float(hi - lo));
        moved_ += (lastY_ - e.position.y) * (e.mods.isShiftDown() ? .1f : whole);
        lastY_ = e.position.y;
        page.set(item, juce::jlimit(lo, hi, from_ + juce::roundToInt(moved_)), gesture_);
    }
    void mouseDoubleClick(const juce::MouseEvent&) override { type(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        if (const int n = notches(w)) page.set(item, value() + n, wheel_);
    }
    void mouseEnter(const juce::MouseEvent&) override { wheel_ = ProgramEdit::newGesture(); }
    bool keyPressed(const juce::KeyPress& k) override {
        const auto [lo, hi] = limits();
        const int big = std::max(1, (hi - lo) / 12);
        if (k.isKeyCode(juce::KeyPress::upKey) || k.isKeyCode(juce::KeyPress::rightKey)) page.set(item, value() + 1);
        else if (k.isKeyCode(juce::KeyPress::downKey) || k.isKeyCode(juce::KeyPress::leftKey)) page.set(item, value() - 1);
        else if (k.isKeyCode(juce::KeyPress::pageUpKey)) page.set(item, value() + big);
        else if (k.isKeyCode(juce::KeyPress::pageDownKey)) page.set(item, value() - big);
        else if (k.isKeyCode(juce::KeyPress::returnKey)) type();
        else return false;
        return true;
    }
    void type() {
        typed_ = std::make_unique<juce::TextEditor>();
        typed_->setFont(page.letters_->regular(12.5f));
        typed_->setColour(juce::TextEditor::backgroundColourId, kField);
        typed_->setColour(juce::TextEditor::textColourId, kWhite);
        typed_->setColour(juce::TextEditor::focusedOutlineColourId, accent());
        typed_->setColour(juce::TextEditor::highlightColourId, accent().withMultipliedBrightness(.35f));
        typed_->setJustification(juce::Justification::centred);
        typed_->setIndents(1, 2);
        typed_->setText(page.valueText(item, value()), false);
        typed_->onReturnKey = [this] { finish(true); };
        typed_->onEscapeKey = [this] { finish(false); };
        typed_->onFocusLost = [this] { finish(true); };
        addAndMakeVisible(*typed_);
        typed_->setBounds(getLocalBounds().removeFromBottom(plain_ ? 17 : 18));
        typed_->selectAll();
        typed_->grabKeyboardFocus();
    }
    void finish(bool use) {
        if (!typed_ || closing_) return;
        closing_ = true;
        int v = 0;
        if (use && parse(*item.field, typed_->getText().toStdString(), v)) page.set(item, v);
        juce::MessageManager::callAsync([self = SafePointer<Knob>(this)] {  // not from inside of its own callback
            if (!self) return;
            self->typed_ = nullptr;
            self->closing_ = false;
        });
    }

private:
    std::pair<int, int> limits() const {
        auto l = page.edit_.program().limits(item.layer, *item.field);
        return l;
    }
    const bool plain_;
    int from_ = 0, gesture_ = 0, wheel_ = ProgramEdit::newGesture();
    float lastY_ = 0, moved_ = 0;
    bool closing_ = false;
    std::unique_ptr<juce::TextEditor> typed_;
};

// A choice from a list: click for the menu; the mouse wheel and the arrow keys go through it.
class EditorPage::Pick : public Control {
public:
    using Control::Control;
    void paint(Graphics& g) override {
        const int w = std::min(64, getWidth() * 2 / 5);
        write(g, *page.letters_, label, {2, 0, w - 4, getHeight()}, 12, kGrey, juce::Justification::centredLeft);
        const Rectangle<int> r(w, 1, getWidth() - w, getHeight() - 2);
        box(g, r.toFloat(), isMouseOver());
        write(g, *page.letters_, page.valueText(item, value()), r.reduced(6, 0).withTrimmedRight(9), 13, kWhite, juce::Justification::centredLeft);
        juce::Path arrow;
        arrow.addTriangle(-3.5f, -2, 3.5f, -2, 0, 3);
        g.setColour(kGrey);
        g.fillPath(arrow, juce::AffineTransform::translation(float(r.getRight()) - 8, float(r.getCentreY())));
        focusFrame(g, *this);
    }
    void mouseDown(const juce::MouseEvent& e) override { e.mods.isPopupMenu() ? page.learn(item) : show(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        if (const int n = notches(w)) page.step(item, -n);
    }
    bool keyPressed(const juce::KeyPress& k) override {
        if (k.isKeyCode(juce::KeyPress::upKey) || k.isKeyCode(juce::KeyPress::leftKey)) page.step(item, -1);
        else if (k.isKeyCode(juce::KeyPress::downKey) || k.isKeyCode(juce::KeyPress::rightKey)) page.step(item, 1);
        else if (k.isKeyCode(juce::KeyPress::returnKey) || k.isKeyCode(juce::KeyPress::spaceKey)) show();
        else return false;
        return true;
    }

private:
    void show() {
        const auto chosen = [page = SafePointer<EditorPage>(&page), i = item](int result) {
            if (page && result) page->set(i, result - 1);
        };
        page.menu(item).showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMaximumNumColumns(5).withDeletionCheck(page), chosen);
    }
};

class EditorPage::Switch : public Control {
public:
    using Control::Control;
    void paint(Graphics& g) override {
        const bool on = value() == item.field->on;
        const Rectangle<float> r(2, float(getHeight()) / 2 - 6, 22, 12);
        g.setColour(on ? accent().withMultipliedBrightness(.35f) : kField);
        g.fillRoundedRectangle(r, 6);
        g.setColour(on ? accent() : isMouseOver() ? Colour(0xff8b8e97) : Colour(0xff5b5d65));
        g.drawRoundedRectangle(r, 6, 1);
        g.fillEllipse(Rectangle<float>(8, 8).withCentre({on ? r.getRight() - 6 : r.getX() + 6, r.getCentreY()}));
        write(g, *page.letters_, label, {29, 0, getWidth() - 29, getHeight()}, 12.5f, on ? kWhite : kGrey, juce::Justification::centredLeft);
        focusFrame(g, *this);
    }
    void mouseDown(const juce::MouseEvent& e) override { e.mods.isPopupMenu() ? page.learn(item) : flip(); }
    bool keyPressed(const juce::KeyPress& k) override {
        if (!k.isKeyCode(juce::KeyPress::spaceKey) && !k.isKeyCode(juce::KeyPress::returnKey)) return false;
        flip();
        return true;
    }

private:
    void flip() { page.set(item, value() == item.field->on ? 1 - item.field->on : item.field->on); }
};

// ------------------------------------------------------------------------------------------------ an envelope to draw

class EditorPage::Envelope : public juce::Component {
public:
    Envelope(EditorPage& p, int which, int layer) : page_(p), layer_(layer), amp_(which == 0), times_(fields(Group(int(Group::AmpTimes) + 3 * which))),
                                                    levels_(fields(Group(int(Group::AmpLevels) + 3 * which))) {
        setTitle("Envelope");
        setRepaintsOnMouseActivity(true);
    }
    void paint(Graphics& g) override {
        g.setColour(kField);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 3);
        const auto s = points();
        const float zero = y(0);
        g.setColour(Colour(0x14ffffff));
        g.fillRect(Rectangle<float>::leftTopRightBottom(s.held, 2, s.released, float(getHeight()) - 2));
        g.setColour(Colour(0xff3a3b41));
        g.drawHorizontalLine(juce::roundToInt(zero), 2, float(getWidth()) - 2);
        const bool natural = isNatural();
        juce::Path line;
        line.startNewSubPath(kSide, zero);
        for (size_t i = 0; i < s.at.size(); ++i) {
            if (i == 4) line.lineTo(s.released, s.at[3].y);
            line.lineTo(s.at[i]);
        }
        auto fill = line;
        fill.lineTo(s.at.back().x, zero);
        fill.closeSubPath();
        g.setColour(accent().withAlpha(natural ? .05f : .16f));
        g.fillPath(fill);
        g.setColour(accent().withAlpha(natural ? .3f : 1.f));
        g.strokePath(line, juce::PathStrokeType(1.6f));
        for (size_t i = 0; i < s.at.size(); ++i) {
            const auto r = Rectangle<float>(7, 7).withCentre(s.at[i]);
            g.setColour(int(i) == point_ ? kWhite : kField);
            g.fillEllipse(r);
            g.setColour(accent().withAlpha(natural ? .4f : 1.f));
            g.drawEllipse(r, 1.3f);
        }
        if (natural) write(g, *page_.letters_, "Natural: as the sample has it. Move a point to draw your own.", getLocalBounds().reduced(6).removeFromTop(14), 12, kWhite, juce::Justification::centred);
    }
    void mouseMove(const juce::MouseEvent& e) override {
        const int p = near(e.position);
        if (std::exchange(point_, p) != p) repaint();
    }
    void mouseDown(const juce::MouseEvent& e) override {
        point_ = near(e.position);
        gesture_ = ProgramEdit::newGesture();
        if (point_ < 0) return;
        scale_ = points().scale;  // it stays so while the point moves
        time_ = page_.value(time(point_));
        level_ = point_ < levels_.count ? page_.value(level(point_)) : 0;
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if (point_ < 0) return;
        const float width = across(time_) + float(e.getDistanceFromDragStartX()) / scale_;
        const int t = juce::roundToInt(std::pow(std::max(0.f, width - kLeast) / 5, 2.f));
        const int l = level_ - juce::roundToInt(float(e.getDistanceFromDragStartY()) * (top() - low()) / (float(getHeight()) - 2 * kEdgeY));
        page_.edit([&](Program& p) {
            if (isNatural()) p.set(layer_, fields(Group::EnvelopeMode)[0], 0);
            const auto& f = *time(point_).field;
            p.set(layer_, f, t);
            if (point_ < levels_.count) p.set(layer_, *level(point_).field, l);
        }, gesture_);
    }
    void mouseUp(const juce::MouseEvent& e) override { mouseMove(e); }
    void mouseExit(const juce::MouseEvent&) override { point_ = -1; }

private:
    static constexpr float kSide = 7, kEdgeY = 9, kLeast = 9;
    struct Shape {
        std::vector<juce::Point<float>> at;
        float held = 0, released = 0, scale = 1;
    };
    Item time(int i) const { return {&times_[i], layer_, 0, {}}; }
    Item level(int i) const { return {&levels_[i], layer_, 0, {}}; }
    bool isNatural() const { return amp_ && page_.value({&fields(Group::EnvelopeMode)[0], layer_, 0, {}}) == 1; }
    float top() const { return amp_ ? 150.f : 100.f; }
    float low() const { return amp_ ? 0.f : -100.f; }
    float y(float v) const { return kEdgeY + (float(getHeight()) - 2 * kEdgeY) * (top() - v) / (top() - low()); }
    static float across(int t) { return kLeast + std::sqrt(float(std::max(0, t))) * 5; }  // the times are nearly logarithmic already
    Shape points() const {
        Shape s;
        constexpr float kHold = 34;
        float sum = kHold;
        for (int i = 0; i < times_.count; ++i) sum += across(page_.value(time(i)));
        s.scale = std::min(1.f, (float(getWidth()) - 2 * kSide) / sum);
        float x = kSide, last = 0;
        for (int i = 0; i < times_.count; ++i) {
            if (i == 4) {  // the key is held until here
                s.held = x;
                s.released = x += kHold * s.scale;
            }
            x += across(page_.value(time(i))) * s.scale;
            const bool skipped = (i == 1 || i == 2) && page_.value(time(i)) == 0;  // attack segments 2 and 3 without a time do nothing
            if (!skipped) last = i < levels_.count ? float(page_.value(level(i))) : 0;
            s.at.push_back({x, y(juce::jlimit(low(), top(), last))});
        }
        return s;
    }
    int near(juce::Point<float> p) const {
        const auto s = points();
        int best = -1;
        float most = 14;
        for (size_t i = 0; i < s.at.size(); ++i)
            if (const float d = s.at[i].getDistanceFrom(p); d < most) most = d, best = int(i);
        return best;
    }
    EditorPage& page_;
    const int layer_;
    const bool amp_;
    const Fields times_, levels_;
    int point_ = -1, gesture_ = 0, time_ = 0, level_ = 0;
    float scale_ = 1;
};

// ------------------------------------------------------------------------------------------------ the algorithm

// Its number, and its functions as blocks in the order of the sound. A click on a block shows its inputs, a second one what else
// can be there.
class EditorPage::Chain : public juce::Component {
public:
    Chain(EditorPage& p, int layer) : page_(p), layer_(layer) {
        setTitle("Algorithm");
        setRepaintsOnMouseActivity(true);
    }
    static constexpr int kHeight = 66;
    int algorithm() const { return page_.edit_.program().get(layer_, fields(Group::Algorithm)[0]); }
    void paint(Graphics& g) override {
        const auto& letters = *page_.letters_;
        const auto& program = page_.edit_.program();
        box(g, number().toFloat(), false);
        write(g, letters, "Algorithm " + String(algorithm()), number(), 13, kWhite, juce::Justification::centred);
        for (bool right : {false, true}) {
            juce::Path arrow;
            arrow.addTriangle(-3, -5, -3, 5, 5, 0);
            g.setColour(kWhite);
            g.fillPath(arrow, juce::AffineTransform::rotation(right ? 0 : juce::MathConstants<float>::pi).translated(float(right ? number().getRight() - 11 : number().getX() + 11), float(number().getCentreY())));
        }
        write(g, letters, program.twoOutputs(layer_) ? "two outputs" : program.usesKeymap(layer_) ? "" : "makes its own sound", {number().getRight() + 8, 0, getWidth() - number().getRight() - 10, kRow}, 12, kGrey, juce::Justification::centredLeft);
        for (const auto& [b, r] : blocks()) {
            const bool on = b.block == page_.block_;
            g.setGradientFill(juce::ColourGradient::vertical(on ? accent().withMultipliedBrightness(.48f) : Colour(0xff33353b), float(r.getY()), on ? accent().withMultipliedBrightness(.35f) : Colour(0xff1c1d21), float(r.getBottom())));
            g.fillRoundedRectangle(r.toFloat(), 4);
            g.setColour(on ? accent() : Colour(0xff565860));
            g.drawRoundedRectangle(r.toFloat().reduced(.5f), 4, 1);
            write(g, letters, "F" + String(b.block) + (b.width > 1 ? "-" + String(b.block + b.width - 1) : String()) + (on ? "  \xe2\x96\xbe" : ""), r.withHeight(16).translated(0, 2), 11, on ? kWhite : kGrey, juce::Justification::centred);
            g.setColour(kWhite);
            g.setFont(letters.bold(12));
            g.drawFittedText(Program::functionName(b.code), r.withTrimmedTop(15).reduced(3, 0), juce::Justification::centred, 2, .7f);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if (number().contains(e.getPosition())) {
            if (e.x < number().getX() + 24) return step(-1);
            if (e.x > number().getRight() - 24) return step(1);
            juce::PopupMenu m;
            for (int n = 1; n <= 31; ++n) m.addItem(n, String(n), true, n == algorithm());
            return m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(number())).withMinimumNumColumns(4).withDeletionCheck(page_),
                                   [page = SafePointer<EditorPage>(&page_), layer = layer_](int n) {
                                       if (page && n) page->edit([&](Program& p) { p.setAlgorithm(layer, n); });
                                   });
        }
        for (const auto& [b, r] : blocks()) {
            if (!r.contains(e.getPosition())) continue;
            if (b.block != page_.block_) {
                page_.block_ = b.block;
                page_.inputs_ = 0;
                juce::MessageManager::callAsync([page = SafePointer<EditorPage>(&page_)] { if (page) page->update(); });
                return repaint();
            }
            juce::PopupMenu m;
            for (const int code : b.choices) m.addItem(code + 1, Program::functionName(code), true, code == b.code);
            return m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(r)).withDeletionCheck(page_),
                                   [page = SafePointer<EditorPage>(&page_), layer = layer_, block = b.block](int n) {
                                       if (page && n) page->edit([&](Program& p) { p.setFunction(layer, block, n - 1); });
                                   });
        }
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        turned_ -= w.isSmooth ? w.deltaY * 5 : w.deltaY > 0 ? 1.f : w.deltaY < 0 ? -1.f : 0.f;
        const int n = int(turned_);
        turned_ -= float(n);
        if (!n) return;
        if (number().contains(e.getPosition())) return step(n);
        for (const auto& [b, r] : blocks()) {
            if (!r.contains(e.getPosition()) || b.choices.empty()) continue;
            const int count = int(b.choices.size()), at = int(std::find(b.choices.begin(), b.choices.end(), b.code) - b.choices.begin());
            const int code = b.choices[size_t(juce::jlimit(0, count - 1, at + n))];
            page_.edit([&, block = b.block](Program& p) { p.setFunction(layer_, block, code); });
        }
    }

private:
    void step(int by) { page_.edit([&](Program& p) { p.setAlgorithm(layer_, juce::jlimit(1, 31, algorithm() + by)); }); }
    Rectangle<int> number() const { return {0, 0, 132, kRow - 1}; }
    std::vector<std::pair<Program::Block, Rectangle<int>>> blocks() const {
        std::vector<std::pair<Program::Block, Rectangle<int>>> v;
        const auto all = page_.edit_.program().blocks(layer_);
        int total = 0;
        for (const auto& b : all) total += b.width;
        int x = 0;
        for (const auto& b : all) {
            const int w = (getWidth() + 4) * b.width / std::max(1, total);
            v.push_back({b, {x, kRow + 4, w - 4, kHeight - kRow - 4}});
            x += w;
        }
        return v;
    }
    EditorPage& page_;
    const int layer_;
    float turned_ = 0;
};

// ------------------------------------------------------------------------------------------------ a box with controls

struct EditorPage::Spec {
    String title;
    std::vector<Item> items;
    std::vector<String> tabs = {};
    int* tab = nullptr;
    int columns = 1;  // of menus
    int knobs = 4;    // in a row
    std::function<std::unique_ptr<juce::Component>()> extra = {};  // above the rest
    int extraHeight = 0;
    std::vector<Item> numbers = {};  // rows of seven small ones, under that
    String hint = {};
};

class EditorPage::Section : public juce::Component {
public:
    Section(EditorPage& p, Spec s) : page_(p), spec_(std::move(s)) {
        setTitle(spec_.title);
        if (spec_.extra) addAndMakeVisible(*(extra_ = spec_.extra()));
        for (const auto& i : spec_.numbers) addAndMakeVisible(*numbers_.emplace_back(std::make_unique<Knob>(page_, i, true)));
        for (const auto& i : spec_.items) {
            if (i.field->kind == Kind::Flag) switches_.push_back(std::make_unique<Switch>(page_, i));
            else if (isPick(*i.field)) picks_.push_back(std::make_unique<Pick>(page_, i));
            else knobs_.push_back(std::make_unique<Knob>(page_, i));
        }
        for (auto* list : {&picks_, &switches_, &knobs_})
            for (auto& c : *list) addAndMakeVisible(*c);
    }
    int place(int width) {  // returns the height
        int y = kTitle + 3;
        const int inner = width - 12;
        if (extra_) {
            extra_->setBounds(6, y, inner, spec_.extraHeight);
            y += spec_.extraHeight + 4;
        }
        if (!numbers_.empty()) {
            for (size_t i = 0; i < numbers_.size(); ++i) {
                const int c = int(i % 7), x = 6 + inner * c / 7;
                numbers_[i]->setBounds(x, y + (i < 7 ? 0 : 29), 6 + inner * (c + 1) / 7 - x, i < 7 ? 28 : 16);
            }
            y += 29 + 16 + 4;
        }
        const auto grid = [&](auto& list, int columns, int height) {
            for (size_t i = 0; i < list.size(); ++i) {
                const int c = int(i) % columns, x = 6 + inner * c / columns;
                list[i]->setBounds(x + (c ? 3 : 0), y + int(i) / columns * height, 6 + inner * (c + 1) / columns - x - (c ? 3 : 0), height);
            }
            y += (int(list.size()) + columns - 1) / columns * height;
        };
        grid(picks_, spec_.columns, kRow);
        grid(switches_, 2, kRow);
        grid(knobs_, spec_.knobs, kKnob);
        if (spec_.hint.isNotEmpty()) y += 34;
        return y + 4;
    }
    void paint(Graphics& g) override {
        g.setColour(kCard);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 4);
        g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff3b3d43), 0, Colour(0xff2a2b30), kTitle));
        g.fillRoundedRectangle(0, 0, float(getWidth()), kTitle, 4);
        write(g, *page_.letters_, spec_.title, {8, 0, getWidth() - 8, kTitle}, 13, accent(), juce::Justification::centredLeft, true);
        for (int i = 0; i < int(spec_.tabs.size()); ++i) {
            const auto r = tab(i);
            const bool on = *spec_.tab == i;
            if (on) {
                g.setColour(accent().withMultipliedBrightness(.35f));
                g.fillRoundedRectangle(r.toFloat().reduced(1, 2), 3);
            }
            write(g, *page_.letters_, spec_.tabs[size_t(i)], r, 12, on ? kWhite : kGrey, juce::Justification::centred, on);
        }
        if (spec_.hint.isNotEmpty()) {
            g.setColour(kGrey);
            g.setFont(page_.letters_->regular(12.5f));
            g.drawFittedText(spec_.hint, getLocalBounds().removeFromBottom(38).reduced(8, 2), juce::Justification::centredLeft, 2, .9f);
        }
    }
    void mouseDown(const juce::MouseEvent& e) override {
        for (int i = 0; i < int(spec_.tabs.size()); ++i)
            if (tab(i).contains(e.getPosition()) && *spec_.tab != i) {
                *spec_.tab = i;
                juce::MessageManager::callAsync([page = SafePointer<EditorPage>(&page_)] { if (page) page->update(); });
                return;
            }
    }

private:
    Rectangle<int> tab(int i) const {
        const int n = int(spec_.tabs.size()), w = std::min(56, (getWidth() - 74) / std::max(1, n));
        return {getWidth() - 3 - (n - i) * w, 0, w, kTitle};
    }
    EditorPage& page_;
    Spec spec_;
    std::unique_ptr<juce::Component> extra_;
    std::vector<std::unique_ptr<Control>> numbers_, picks_, switches_, knobs_;
};

// ------------------------------------------------------------------------------------------------ the list of layers

class EditorPage::Layers : public juce::Component {
public:
    explicit Layers(EditorPage& p) : page_(p) {
        setTitle("Layers");
        for (auto* b : {&add_, &copy_, &remove_}) addAndMakeVisible(b);
        add_.onClick = [this] { change([](Program& p, int) { return p.addLayer() ? p.layers() - 1 : -1; }); };
        copy_.onClick = [this] { change([](Program& p, int l) { return p.copyLayer(l) ? l + 1 : -1; }); };
        remove_.onClick = [this] { change([](Program& p, int l) { return p.removeLayer(l) ? std::max(0, l - 1) : -1; }); };
    }
    void resized() override {
        const int w = (getWidth() - 8) / 3;
        int x = 0;
        for (auto* b : {&add_, &copy_, &remove_}) b->setBounds(std::exchange(x, x + w + 4), getHeight() - 24, w, 23);
    }
    void paint(Graphics& g) override {
        const auto& p = page_.edit_.program();
        write(g, *page_.letters_, "Layers", {2, 0, 100, 18}, 13, accent(), juce::Justification::centredLeft, true);
        write(g, *page_.letters_, String(p.layers()), {0, 0, getWidth() - 4, 18}, 12, kGrey, juce::Justification::centredRight);
        copy_.setEnabled(p.layers() < Program::kMostLayers);
        remove_.setEnabled(p.layers() > 1);
        scroll_ = juce::jlimit(0, std::max(0, p.layers() - shown()), scroll_);
        const auto range = fields(Group::Range);
        for (int i = scroll_; i < std::min(p.layers(), scroll_ + shown()); ++i) {
            const auto r = card(i);
            const bool on = i == page_.layer_;
            const int enable = p.get(i, fields(Group::Enable)[0]);
            g.setGradientFill(juce::ColourGradient::vertical(on ? accent().withMultipliedBrightness(.48f) : Colour(0xff2b2d32), float(r.getY()), on ? accent().withMultipliedBrightness(.35f) : Colour(0xff1c1d21), float(r.getBottom())));
            g.fillRoundedRectangle(r.toFloat(), 4);
            if (on) {
                g.setColour(accent());
                g.drawRoundedRectangle(r.toFloat().reduced(.5f), 4, 1);
            }
            write(g, *page_.letters_, String(i + 1), {r.getX(), r.getY(), 24, 26}, 16, on ? kWhite : accent(), juce::Justification::centred, true);
            const int keymap = p.get(i, fields(Group::Keymap)[0]);
            const auto name = p.usesKeymap(i) ? page_.valueText({&fields(Group::Keymap)[0], i, 0, {}}, keymap).fromFirstOccurrenceOf(" ", false, false) : String("Oscillators");
            write(g, *page_.letters_, name.isEmpty() ? String(keymap) : name, {r.getX() + 25, r.getY() + 2, r.getWidth() - 62, 18}, 13, enable ? kWhite : Colour(0xff8b8e97), juce::Justification::centredLeft);
            const int lo = p.get(i, range[0]), hi = p.get(i, range[1]);
            write(g, *page_.letters_, String(text(range[0], lo)) + " - " + String(text(range[1], hi)), {r.getX() + 25, r.getY() + 19, 90, 14}, 11.5f, on ? kWhite : kGrey, juce::Justification::centredLeft);
            const Rectangle<float> bar(float(r.getX()) + 8, float(r.getBottom()) - 7, float(r.getWidth()) - 16, 3);
            g.setColour(Colour(0xff0a0a0c));
            g.fillRect(bar);
            g.setColour(enable ? accent() : Colour(0xff5b5d65));
            g.fillRect(bar.withX(bar.getX() + bar.getWidth() * float(lo) / 128).withWidth(std::max(1.f, bar.getWidth() * float(hi - lo + 1) / 128)));
            const auto s = toggle(i);
            g.setColour(enable == kOn ? accent().withMultipliedBrightness(.23f) : kField);
            g.fillRoundedRectangle(s.toFloat(), 3);
            write(g, *page_.letters_, enable == kOn ? "ON" : enable ? "CTL" : "OFF", s, 11, enable == kOn ? accent() : enable ? kWhite : kGrey, juce::Justification::centred);
        }
        if (p.layers() > shown()) write(g, *page_.letters_, "Scroll for more", {0, card(scroll_ + shown()).getY(), getWidth(), 16}, 11.5f, kGrey, juce::Justification::centred);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        for (int i = scroll_; i < std::min(page_.edit_.program().layers(), scroll_ + shown()); ++i) {
            if (!card(i).contains(e.getPosition())) continue;
            const Item enable{&fields(Group::Enable)[0], i, 0, {}};
            if (toggle(i).contains(e.getPosition()) && (page_.value(enable) == kOn || !page_.value(enable))) return page_.set(enable, page_.value(enable) ? 0 : kOn);
            page_.layer_ = i;
            return page_.update();
        }
    }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) override {
        scroll_ += w.deltaY > 0 ? -1 : w.deltaY < 0 ? 1 : 0;
        repaint();
    }
    void reveal(int layer) { scroll_ = juce::jlimit(std::max(0, layer - shown() + 1), layer, scroll_); }

private:
    static constexpr int kOn = 127, kCard = 47;  // the source ON
    int shown() const { return (getHeight() - 20 - 46) / kCard; }
    Rectangle<int> card(int i) const { return {0, 20 + (i - scroll_) * kCard, getWidth(), kCard - 4}; }
    Rectangle<int> toggle(int i) const { return {getWidth() - 34, card(i).getY() + 5, 29, 15}; }
    void change(const std::function<int(Program&, int)>& how) {
        int next = -1;
        page_.edit([&](Program& p) { next = how(p, page_.layer_); });
        if (next < 0) return;
        page_.layer_ = next;
        reveal(next);
        page_.update();
    }
    EditorPage& page_;
    FlatButton add_{"Add", FlatButton::Word}, copy_{"Copy", FlatButton::Word}, remove_{"Delete", FlatButton::Word};
    int scroll_ = 0;
};

// ------------------------------------------------------------------------------------------------ keys to try it with

class EditorPage::Keys : public juce::Component {  // 36 to 96; lit where the chosen layer plays
public:
    explicit Keys(EditorPage& p) : page_(p) { setTitle("Keyboard"); }
    void paint(Graphics& g) override {
        const auto& p = page_.edit_.program();
        const auto range = fields(Group::Range);
        const int lo = page_.edit_.ready() ? p.get(page_.layer_, range[0]) : 0, hi = page_.edit_.ready() ? p.get(page_.layer_, range[1]) : 127;
        for (bool black : {false, true})
            for (int k = 36; k <= 96; ++k) {
                if (isBlack(k) != black) continue;
                const bool in = k >= lo && k <= hi;
                g.setColour(k == key_ ? accent() : black ? Colour(in ? 0xff17181b : 0xff3a3b41) : Colour(in ? 0xfff3f1ea : 0xff85868b));
                g.fillRoundedRectangle(area(k).reduced(.6f, 0), 1.5f);
            }
    }
    void mouseDown(const juce::MouseEvent& e) override { play(e.position); }
    void mouseDrag(const juce::MouseEvent& e) override { play(e.position); }
    void mouseUp(const juce::MouseEvent&) override { release(); }
    void release() {
        if (key_ >= 0) page_.onKey(std::exchange(key_, -1), 0);
        repaint();
    }

private:
    static bool isBlack(int key) { return 0x54A >> key % 12 & 1; }
    Rectangle<float> area(int key) const {
        const float w = float(getWidth()) / 36;
        int white = 0;
        for (int k = 36; k < key; ++k) white += !isBlack(k);
        return isBlack(key) ? Rectangle<float>(float(white) * w - .3f * w, 0, .6f * w, float(getHeight()) * .6f) : Rectangle<float>(float(white) * w, 0, w, float(getHeight()));
    }
    void play(juce::Point<float> p) {
        for (bool black : {true, false})
            for (int k = 36; k <= 96; ++k) {
                if (isBlack(k) != black || !area(k).contains(p)) continue;
                if (k == key_) return;
                release();
                page_.onKey(key_ = k, juce::jlimit(1, 127, int(127 * (p.y + 8) / area(k).getHeight())));
                return repaint();
            }
    }
    EditorPage& page_;
    int key_ = -1;
};

// ------------------------------------------------------------------------------------------------ what kind of sound it is

class EditorPage::Type : public juce::Component {  // for the browser's list; the K2000 itself knows no such thing
public:
    explicit Type(EditorPage& p) : page_(p) {
        setTitle("Type");
        setRepaintsOnMouseActivity(true);
        setWantsKeyboardFocus(true);
    }
    void paint(Graphics& g) override {
        const auto* p = page_.processor_.patches().find(page_.edit_.id());
        write(g, *page_.letters_, "Type", {2, 0, 60, 16}, 13, accent(), juce::Justification::centredLeft, true);
        if (!p) return;
        if (!p->given) write(g, *page_.letters_, "by its name", {60, 0, getWidth() - 64, 16}, 11.5f, kGrey, juce::Justification::centredRight);
        const Rectangle<int> r(0, 18, getWidth(), 21);
        box(g, r.toFloat(), isMouseOver());
        write(g, *page_.letters_, kSoundNames[int(p->sound)], r.reduced(7, 0).withTrimmedRight(10), 13, kWhite, juce::Justification::centredLeft);
        juce::Path arrow;
        arrow.addTriangle(-3.5f, -2, 3.5f, -2, 0, 3);
        g.setColour(kGrey);
        g.fillPath(arrow, juce::AffineTransform::translation(float(r.getRight()) - 9, float(r.getCentreY())));
        focusFrame(g, *this);
    }
    void mouseDown(const juce::MouseEvent&) override { show(); }
    bool keyPressed(const juce::KeyPress& k) override {
        if (!k.isKeyCode(juce::KeyPress::returnKey) && !k.isKeyCode(juce::KeyPress::spaceKey)) return false;
        return show(), true;
    }

private:
    void show() {
        if (auto menu = page_.typeMenu(); menu.getNumItems()) menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withDeletionCheck(page_));
    }
    EditorPage& page_;
};

juce::PopupMenu EditorPage::typeMenu() {
    juce::PopupMenu menu;
    auto& patches = processor_.patches();
    const int id = edit_.id();
    const auto* p = patches.find(id);
    if (!p) return menu;
    for (int i = 0; i < int(std::size(kSoundNames)); ++i)
        menu.addItem(kSoundNames[i], true, p->given && int(p->sound) == i, [&patches, id, i] { patches.setSound(id, k2::app::Sound(i)); });
    menu.addSeparator();
    menu.addItem("Guess by the name (" + String(kSoundNames[int(soundOf(p->name.toStdString()))]) + ")", true, !p->given, [&patches, id] { patches.guessSound(id); });
    return menu;
}

juce::Component& EditorPage::type() { return *type_; }

// ------------------------------------------------------------------------------------------------ the page

EditorPage::EditorPage(K2Processor& p) : processor_(p), edit_(p.edit()), layers_(std::make_unique<Layers>(*this)), keys_(std::make_unique<Keys>(*this)), type_(std::make_unique<Type>(*this)) {
    setOpaque(true);
    setWantsKeyboardFocus(true);
    setSize(kWidth, kHeight);
    int x = 186;
    for (auto* b : {&sound_, &layerPage_, &whole_}) {
        addAndMakeVisible(b);
        const int w = b == &whole_ ? 140 : 104;
        b->setBounds(x, 2, w, 26);
        x += w + 4;
    }
    sound_.onClick = [this] { choose(Sound, layer_); };
    layerPage_.onClick = [this] { choose(Layer, layer_); };
    whole_.onClick = [this] { choose(Whole, layer_); };
    constexpr int kButton = 70;
    x = 1190 - 7 * (kButton + 5) + 5;
    for (auto* b : {&undo_, &redo_, &back_, &rename_, &save_, &saveAs_, &close_}) {
        addAndMakeVisible(b);
        b->setBounds(x, 4, kButton, 23);
        x += kButton + 5;
    }
    undo_.onClick = [this] { edit_.undo(); };
    redo_.onClick = [this] { edit_.redo(); };
    back_.onClick = [this] { edit_.goBack(); };
    save_.onClick = [this] { if (onSave) onSave(); };
    rename_.onClick = [this] { if (onRename) onRename(); };
    saveAs_.onClick = [this] { if (onSaveAs) onSaveAs(); };
    close_.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible(*layers_);
    layers_->setBounds(10, 6, 166, kBottom - 56);
    addAndMakeVisible(*type_);
    type_->setBounds(10, kBottom - 40, 166, 40);
    addAndMakeVisible(*keys_);
    keys_->setBounds(186, kBottom + 8, 1004, 44);
    edit_.addChangeListener(this);
    processor_.patches().addChangeListener(this);  // for the keymaps' names
}

EditorPage::~EditorPage() {
    edit_.removeChangeListener(this);
    processor_.patches().removeChangeListener(this);
}

void EditorPage::open() {
    setVisible(true);
    edit_.open();
    if (processor_.patches().keymaps().empty()) processor_.patches().refresh();
    update();
    if (isShowing()) grabKeyboardFocus();
}

void EditorPage::close() {
    keys_->release();
    setVisible(false);
    edit_.close();
}

void EditorPage::choose(Tab tab, int layer) {
    tab_ = tab;
    layer_ = layer;
    update();
}

void EditorPage::changeListenerCallback(juce::ChangeBroadcaster*) {
    if (isVisible()) update();
}

juce::Component* EditorPage::control(const String& title) const {
    for (const auto& s : sections_)
        for (auto* c : s->getChildren())
            if (c->getTitle() == title) return c;
    return nullptr;
}

std::vector<EditorPage::Item> EditorPage::items(Group g, int layer, int block) const {
    std::vector<Item> v;
    const bool stereo = layer >= 0 && edit_.program().get(layer, fields(Group::Keymap)[1]) == 1;
    for (const auto& f : fields(g))
        if (!f.stereoOnly || stereo) v.push_back({&f, layer, block, {}});
    return v;
}

int EditorPage::value(const Item& i) const { return edit_.program().get(i.layer, *i.field, i.block); }

void EditorPage::set(const Item& i, int v, int gesture) {
    edit([&](Program& p) { p.set(i.layer, *i.field, v, i.block); }, gesture);
}

void EditorPage::edit(const std::function<void(Program&)>& change, int gesture) {
    if (!edit_.ready()) return;
    Program next = edit_.program();
    change(next);
    edit_.change(next, gesture);
}

String EditorPage::valueText(const Item& i, int v) const {
    const auto& patches = processor_.patches();
    if (i.field->kind == Kind::Keymap) return v ? String(v) + " " + patches.keymapName(v) : String("None");
    if (i.field->kind == Kind::Effect) return String(effectNumber(v)) + " " + patches.effectName(effectNumber(v));
    return juce::CharPointer_UTF8(text(*i.field, v).c_str());
}

juce::PopupMenu EditorPage::menu(const Item& i) const {  // the results are the values + 1
    juce::PopupMenu m;
    const int now = value(i);
    const auto& patches = processor_.patches();
    switch (i.field->kind) {
        case Kind::List:
            for (int v = 0; v < i.field->optionCount; ++v)
                if (i.field->options[v]) m.addItem(v + 1, juce::CharPointer_UTF8(i.field->options[v]), true, v == now);
            break;
        case Kind::Source:
            for (const auto& group : sourceMenu(i.field->scope)) {
                juce::PopupMenu part;
                bool here = false;
                for (const int v : group.sources) {
                    part.addItem(v + 1, sourceName(v), true, v == now);
                    here = here || v == now;
                }
                if (group.sources.size() <= 3) for (const int v : group.sources) m.addItem(v + 1, sourceName(v), true, v == now);
                else m.addSubMenu(group.name, part, true, nullptr, here);
            }
            break;
        case Kind::Keymap: {
            m.addItem(1, "None", true, now == 0);
            std::map<int, juce::PopupMenu> parts;
            for (const auto& [id, name] : patches.keymaps()) parts[id / 50].addItem(id + 1, String(id) + " " + name, true, id == now);
            for (const auto& [n, part] : parts) m.addSubMenu(String(std::max(1, n * 50)) + " to " + String(n * 50 + 49), part, true, nullptr, now > 0 && now / 50 == n);
            break;
        }
        case Kind::Effect:
            for (int v = i.field->min; v <= i.field->max; ++v)
                if (const auto& name = patches.effectName(effectNumber(v)); name.isNotEmpty()) m.addItem(v + 1, String(effectNumber(v)) + " " + name, true, v == now);
            break;
        default: break;
    }
    return m;
}

String EditorPage::keyOf(const Item& i) const {
    for (int g = 0; g <= int(Group::Output); ++g)
        for (const auto& f : fields(Group(g)))
            if (&f == i.field) return String(g) + "." + f.id + "." + String(i.block);
    return "dsp." + String(i.field->id) + "." + String(i.block);
}

EditorPage::Item EditorPage::itemOf(const String& key) const {
    const auto parts = juce::StringArray::fromTokens(key, ".", "");
    if (parts.size() != 3 || !edit_.ready()) return {};
    const auto& p = edit_.program();
    const int block = parts[2].getIntValue();
    const auto in = [&](Fields all, int layer) {
        for (const auto& f : all)
            if (parts[1] == f.id) return Item{&f, layer, block, {}};
        return Item{};
    };
    if (parts[0] == "dsp") {
        for (const auto& b : p.blocks(layer_))
            if (block >= b.block && block - b.block < int(b.pages.size()) && b.pages[size_t(block - b.block)] >= 0) return in(Program::inputFields(b.pages[size_t(block - b.block)]), layer_);
        return {};
    }
    const int g = parts[0].getIntValue();
    if (g < 0 || g > int(Group::Output)) return {};
    const auto group = Group(g);
    const bool shared = group == Group::GlobalAsr2 || group == Group::GlobalLfo2 || group == Group::GlobalFun2 || group == Group::GlobalFun4;
    if (shared && !p.globals()) return {};
    return in(fields(group), shared || group == Group::Common || group == Group::Effect || group == Group::EffectMod1 || group == Group::EffectMod2 ? Program::kWhole : layer_);
}

void EditorPage::learn(const Item& i, juce::PopupMenu first) { onLearn("edit:" + keyOf(i), i.label.trim().isNotEmpty() ? i.label : String(i.field->label), std::move(first)); }

void EditorPage::turn(const String& key, int v) {
    if (!isVisible()) return;
    const auto i = itemOf(key);
    if (!i.field) return;
    auto& [gesture, at] = gestures_[key];
    const auto now = juce::Time::getMillisecondCounter();
    if (!gesture || now - at > 800) gesture = ProgramEdit::newGesture();
    at = now;
    if (i.field->kind == Kind::Flag) return set(i, v >= 64 ? i.field->on : 1 - i.field->on, gesture);
    if (const auto all = choices(i); !all.empty()) return set(i, all[size_t(juce::roundToInt(float(v) / 127 * float(all.size() - 1)))], gesture);
    const auto [lo, hi] = edit_.program().limits(i.layer, *i.field);
    set(i, lo + juce::roundToInt(float(v) / 127 * float(hi - lo)), gesture);
}

std::vector<int> EditorPage::choices(const Item& i) const {
    std::vector<int> all;
    const auto& patches = processor_.patches();
    switch (i.field->kind) {
        case Kind::List:
            for (int v = 0; v < i.field->optionCount; ++v)
                if (i.field->options[v]) all.push_back(v);
            break;
        case Kind::Source:
            for (const auto& group : sourceMenu(i.field->scope)) all.insert(all.end(), group.sources.begin(), group.sources.end());
            break;
        case Kind::Keymap:
            all.push_back(0);
            for (const auto& k : patches.keymaps()) all.push_back(k.first);
            break;
        case Kind::Effect:
            for (int v = i.field->min; v <= i.field->max; ++v)
                if (patches.effectName(effectNumber(v)).isNotEmpty()) all.push_back(v);
            break;
        default: break;
    }
    return all;
}

void EditorPage::step(const Item& i, int by) {
    const auto all = choices(i);
    if (all.empty()) return;
    const int at = int(std::find(all.begin(), all.end(), value(i)) - all.begin());
    set(i, all[size_t(juce::jlimit(0, int(all.size()) - 1, at == int(all.size()) ? 0 : at + by))]);
}

void EditorPage::addSection(Spec spec, Rectangle<int>& column) {
    auto& s = *sections_.emplace_back(std::make_unique<Section>(*this, std::move(spec)));
    addAndMakeVisible(s);
    const int height = s.place(column.getWidth());
    lowest_ = std::max(lowest_, column.getY() + height);
    s.setBounds(column.getX(), column.getY(), column.getWidth(), height);
    column.removeFromTop(height);
    column.removeFromTop(kGap);
}

String EditorPage::shape() const {
    if (!edit_.ready()) return "none";
    const auto& p = edit_.program();
    String s;
    s << edit_.id() << ' ' << int(tab_) << ' ' << layer_ << ' ' << block_ << ' ' << inputs_ << ' ' << env_ << ' ' << control_ << ' ' << lfo_ << ' ' << asr_ << ' ' << fun_ << ' ' << output_ << ' '
      << int(p.globals()) << ' ' << p.get(layer_, fields(Group::Keymap)[1]) << ' ' << p.get(layer_, fields(Group::Algorithm)[0]);
    for (const auto& b : p.blocks(layer_)) s << ' ' << b.code;
    return s;
}

void EditorPage::update() {
    if (edit_.ready()) layer_ = juce::jlimit(0, edit_.program().layers() - 1, layer_);
    sound_.setToggleState(tab_ == Sound, juce::dontSendNotification);
    layerPage_.setToggleState(tab_ == Layer, juce::dontSendNotification);
    whole_.setToggleState(tab_ == Whole, juce::dontSendNotification);
    undo_.setEnabled(edit_.canUndo());
    redo_.setEnabled(edit_.canRedo());
    back_.setEnabled(edit_.canGoBack() != ProgramEdit::Back::None);
    back_.setButtonText(edit_.canGoBack() == ProgramEdit::Back::Factory ? "To factory" : "Revert");
    save_.setEnabled(edit_.ready());
    saveAs_.setEnabled(edit_.ready());
    rename_.setEnabled(edit_.ready());
    layers_->setVisible(edit_.ready());
    type_->setVisible(edit_.ready());
    if (const auto now = shape(); now != built_) {
        rebuild();
        built_ = shape();  // it may have put block_ and the like right
    }
    repaint();
}

void EditorPage::rebuild() {
    sections_.clear();
    lowest_ = 0;
    if (!edit_.ready()) return;
    const auto& p = edit_.program();
    const int l = layer_;
    const bool globals = p.globals();
    const auto join = [](std::vector<Item> a, const std::vector<Item>& b) {
        a.insert(a.end(), b.begin(), b.end());
        return a;
    };
    const auto column = [](int x, int w) { return Rectangle<int>(x, kTop, w, kBottom - kTop); };
    // One of two (or four) modulators; those that the program shares are its own.
    const auto modulator = [&](Group own, Group shared, bool isShared) { return isShared && globals ? items(shared, Program::kWhole) : items(own, l); };

    if (tab_ == Sound) {
        auto a = column(186, 240), b = column(432, 302), c = column(740, 238), d = column(984, 206);
        if (p.usesKeymap(l)) {
            addSection({"Sample", items(Group::Keymap, l)}, a);
            addSection({"Pitch", items(Group::Pitch, l)}, a);
        } else {
            Spec s{"Sample", {}};
            s.hint = "Algorithms 26 to 31 make their own sound: pitch is set in their blocks, and no keymap plays.";
            addSection(s, a);
        }

        const auto blocks = p.blocks(l);
        if (std::none_of(blocks.begin(), blocks.end(), [&](const auto& x) { return x.block == block_; })) block_ = blocks.empty() ? 1 : blocks.front().block;
        Spec chain{"Filter & DSP", {}};
        chain.extra = [this, l] { return std::make_unique<Chain>(*this, l); };
        chain.extraHeight = Chain::kHeight;
        for (const auto& x : blocks) {
            if (x.block != block_) continue;
            const int count = int(x.pages.size());
            if (count > 2) {
                chain.tabs = {"1-2", "3" + (count > 3 ? String("-4") : String())};
                chain.tab = &inputs_;
            } else {
                inputs_ = 0;
            }
            if (!count) chain.hint = "This block is empty. Click it again to put a filter or another function there.";
            addSection(chain, b);
            for (int i = inputs_ * 2; i < std::min(count, inputs_ * 2 + 2); ++i) {
                Spec s{"F" + String(x.block + i) + " " + Program::pageName(x.pages[size_t(i)]), {}};
                for (const auto& f : Program::inputFields(x.pages[size_t(i)])) s.items.push_back({&f, l, x.block + i, {}});
                s.columns = 2;
                s.knobs = 6;
                addSection(s, b);
            }
        }

        {
            const int e = env_ * 3;
            Spec s{"Envelope", env_ ? std::vector<Item>() : items(Group::EnvelopeMode, l)};
            s.items = join(s.items, items(Group(int(Group::AmpLoop) + e), l));
            s.tabs = {"Amp", "Env2", "Env3"};
            s.tab = &env_;
            s.columns = 2;
            s.extra = [this, l] { return std::make_unique<Envelope>(*this, env_, l); };
            s.extraHeight = 92;
            static constexpr const char* names[] = {"Att1", "Att2", "Att3", "Dec", "Rel1", "Rel2", "Rel3"};
            for (const auto& i : items(Group(int(Group::AmpTimes) + e), l)) {
                s.numbers.push_back(i);
                s.numbers.back().label = names[s.numbers.size() - 1];
            }
            for (const auto& i : items(Group(int(Group::AmpLevels) + e), l)) {
                s.numbers.push_back(i);
                s.numbers.back().label = " ";
            }
            addSection(s, c);
        }
        {
            Spec s{"Env control", items(Group(int(Group::AttackControl) + control_), l)};
            s.tabs = {"Att", "Dec", "Rel"};
            s.tab = &control_;
            addSection(s, c);
        }
        {
            const bool two = p.twoOutputs(l);
            if (!two) output_ = 0;
            Spec s{"Output", items(Group::Output, l, two && !output_ ? 3 : 4)};
            if (two) s.tabs = {"Upper", "Lower"}, s.tab = &output_;
            s.columns = 2;
            addSection(s, c);
        }

        const auto g = [globals](const char* name) { return globals ? "G" + String(name) : String(name); };
        Spec lfo{"LFO", lfo_ ? modulator(Group::Lfo2, Group::GlobalLfo2, true) : items(Group::Lfo1, l)};
        lfo.tabs = {"LFO1", g("LFO2")};
        lfo.tab = &lfo_;
        lfo.knobs = 3;
        addSection(lfo, d);
        Spec asr{"Ramp", asr_ ? modulator(Group::Asr2, Group::GlobalAsr2, true) : items(Group::Asr1, l)};
        asr.tabs = {"ASR1", g("ASR2")};
        asr.tab = &asr_;
        asr.knobs = 3;
        addSection(asr, d);
        Spec fun{"Function", modulator(Group(int(Group::Fun1) + fun_), fun_ == 3 ? Group::GlobalFun4 : Group::GlobalFun2, fun_ == 1 || fun_ == 3)};
        fun.tabs = {"1", g("2"), "3", g("4")};
        fun.tab = &fun_;
        addSection(fun, d);
        addSection({"Crossfade", items(Group::Crossfade, l)}, d);
        return;
    }
    auto a = column(186, 330), b = column(523, 330), c = column(860, 330);
    if (tab_ == Layer) {
        addSection({"Key and velocity range", items(Group::Range, l)}, a);
        addSection({"Playing", items(Group::Playing, l)}, a);
        addSection({"When the layer plays", items(Group::Enable, l)}, b);
        addSection({"Pedals and release", items(Group::Pedals, l)}, b);
        Spec vtrig{"Velocity triggers", items(Group::Vtrig, l)};
        vtrig.items[0].label = "VTRIG1";
        vtrig.items[1].label = "Sense 1";
        vtrig.items[2].label = "VTRIG2";
        vtrig.items[3].label = "Sense 2";
        vtrig.columns = 2;
        addSection(vtrig, c);
        Spec about{"About this page", {}};
        about.hint = "The layer sounds while its Enable source is between Minimum and Maximum, for keys and velocities in its range.";
        addSection(about, c);
        return;
    }
    Spec playing{"Playing", items(Group::Common, Program::kWhole)};
    addSection(playing, a);
    Spec about{"Globals", {}};
    about.hint = globals ? "On: LFO2, ASR2, FUN2 and FUN4 are one each for all layers, here and on the Sound page." : "Off: every layer has its own LFO2, ASR2, FUN2 and FUN4.";
    addSection(about, a);
    addSection({"Effect", items(Group::Effect, Program::kWhole)}, b);
    addSection({"Effect control A", items(Group::EffectMod1, Program::kWhole)}, b);
    addSection({"Effect control B", items(Group::EffectMod2, Program::kWhole)}, b);
    if (!globals) return;
    addSection({"Global LFO2", items(Group::GlobalLfo2, Program::kWhole)}, c);
    addSection({"Global ASR2", items(Group::GlobalAsr2, Program::kWhole)}, c);
    addSection({"Global FUN2", items(Group::GlobalFun2, Program::kWhole)}, c);
    addSection({"Global FUN4", items(Group::GlobalFun4, Program::kWhole)}, a);
}

void EditorPage::paint(Graphics& g) {
    g.fillAll(kBack);
    g.setColour(Colour(0xff2b2c31));
    g.fillRect(186, 28, 1004, 1);
    const auto note = edit_.note();
    g.setColour(note.startsWith("Sav") ? accent() : Colour(0xffffc83c));
    g.setFont(letters_->regular(12.5f));
    g.drawFittedText(note, {552, 1, 184, 27}, juce::Justification::centredLeft, 2, .8f);
    if (edit_.ready()) return;
    write(g, *letters_, note.isNotEmpty() ? String() : processor_.os().isEmpty() ? "No synth yet: choose the ROM folder in Settings" : "Reading the program...", {186, 200, 1004, 40}, 18, kGrey, juce::Justification::centred);
}

bool EditorPage::keyPressed(const juce::KeyPress& k) {
    const auto mods = k.getModifiers();
    const bool z = mods.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z'), y = mods.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y');
    if (z && !mods.isShiftDown()) edit_.undo();
    else if (y || z) edit_.redo();
    else if (k.isKeyCode(juce::KeyPress::escapeKey) && onClose) onClose();
    else return false;
    return true;
}
