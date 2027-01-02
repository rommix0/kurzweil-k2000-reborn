#include "Browser.h"

#include <algorithm>

#include "Processor.h"

namespace {

using juce::Colour;
using juce::Rectangle;
const Colour kWhite(0xfff6f6f8), kGrey(0xffa9acb4), kBack(0xff1b1c20), kField(0xff0e0e11), kEdge(0xff3a3b41);

void surface(juce::Graphics& g, Rectangle<int> r) {
    g.setGradientFill(juce::ColourGradient::vertical(Colour(0xff2b2c31), float(r.getY()), kBack, float(r.getBottom())));
    g.fillRect(r);
}

juce::Path star(juce::Point<float> c, float size) {
    juce::Path p;
    p.addStar(c, 5, size * .45f, size);
    return p;
}

void words(juce::Graphics& g, const Lettering& letters, const juce::String& text, Rectangle<int> r, float size, Colour colour, bool bold = false,
           juce::Justification j = juce::Justification::centredLeft) {
    g.setColour(colour);
    g.setFont(bold ? letters.bold(size) : letters.regular(size));
    g.drawText(text, r, j, true);
}

}  // namespace

void NoticeButton::paintButton(juce::Graphics& g, bool over, bool) {
    const auto r = getLocalBounds();
    g.setColour(Colour(over ? 0xff4a3a10 : 0xff33290e));
    g.fillRoundedRectangle(r.toFloat(), 4);
    g.setColour(Colour(0xffffc83c));
    g.setFont(letters->regular(13.5f));
    g.drawFittedText(getButtonText(), r.reduced(8, 0), juce::Justification::centred, 1, .8f);
}

// ------------------------------------------------------------------------------------------------ the bar

TopBar::TopBar(K2Processor& p) : processor_(p) {
    for (auto* b : {&main_, &editor_, &browser_, &back_, &forward_, &star_, &write_, &more_, &less_}) {
        addAndMakeVisible(b);
        b->setWantsKeyboardFocus(false);  // the keys go on working the panel
        b->setMouseClickGrabsKeyboardFocus(false);
    }
    main_.setTooltip("The K2000's panel");
    browser_.setTooltip("All programs by name");
    editor_.setTooltip("The program's parameters as knobs and menus");
    main_.onClick = [this] { onPage(Main); };
    editor_.onClick = [this] { onPage(Editor); };
    browser_.onClick = [this] { onPage(Browser); };
    back_.onClick = [this] { processor_.patches().step(-1); };
    forward_.onClick = [this] { processor_.patches().step(1); };
    write_.setTooltip("Write: saves the program over itself, as Save in the Editor does");
    write_.onClick = [this] { if (onWrite) onWrite(); };
    star_.onClick = [this] {
        auto& patches = processor_.patches();
        patches.setFavourite(program_, !patches.isFavourite(program_));
        repaint();
    };
    back_.onMenu = [this] { onLearnStep(false); };
    forward_.onMenu = [this] { onLearnStep(true); };
    more_.onClick = [this] { onChannel(1); };
    less_.onClick = [this] { onChannel(-1); };
    addChildComponent(notice_);
    notice_.setWantsKeyboardFocus(false);
    notice_.setMouseClickGrabsKeyboardFocus(false);
    notice_.onClick = [this] { if (onNotice) onNotice(); };
    addChildComponent(newName_);
    newName_.setFont(letters_->regular(15.5f));
    newName_.setTitle("New name of the program");
    newName_.setIndents(5, 4);
    juce::String allowed;  // the characters that the K2000 has
    for (char c = ' '; c <= 'z'; ++c) allowed << c;
    newName_.setInputRestrictions(16, allowed);
    for (const auto& [id, colour] : {std::pair{int(juce::TextEditor::backgroundColourId), kField}, {int(juce::TextEditor::textColourId), kWhite}, {int(juce::TextEditor::outlineColourId), kField},
                                     {int(juce::TextEditor::focusedOutlineColourId), kField}, {int(juce::TextEditor::highlightColourId), accent().withMultipliedBrightness(.35f)}, {int(juce::CaretComponent::caretColourId), accent()}})
        newName_.setColour(id, colour);
    newName_.onEscapeKey = newName_.onFocusLost = [this] { stopRename(); };
    newName_.onReturnKey = [this] {
        const auto text = newName_.getText().trim();
        const auto* p = processor_.patches().find(program_);
        const bool other = p && text.isNotEmpty() && text != p->name;
        stopRename();
        if (other) onRename(text);
    };
    setPage(Main);
}

void TopBar::startRename() {
    stopTimer();
    const auto* p = processor_.patches().find(program_);
    if (!p) return;
    newName_.setText(p->name, false);
    newName_.setVisible(true);
    showSigns();
    if (isShowing()) newName_.grabKeyboardFocus();
    newName_.selectAll();
    repaint();
}

void TopBar::stopRename() {
    if (!newName_.isVisible()) return;
    newName_.setVisible(false);
    showSigns();
    repaint();
}

void TopBar::showSigns() {
    for (auto* b : {&star_, &write_}) b->setVisible(find_.isEmpty() && !newName_.isVisible());
}

void TopBar::timerCallback() {
    stopTimer();
    onPage(browser_.getToggleState() ? Main : Browser);
}

void TopBar::setNotice(const juce::String& text) {
    if (text == notice()) return;
    notice_.setButtonText(text);
    notice_.setTitle(text);
    notice_.setVisible(text.isNotEmpty());
    repaint();
}

void TopBar::setPage(Page page) {
    main_.setToggleState(page == Main, juce::dontSendNotification);
    editor_.setToggleState(page == Editor, juce::dontSendNotification);
    browser_.setToggleState(page == Browser, juce::dontSendNotification);
}

void TopBar::show(int channel, int program) {
    star_.setToggleState(processor_.patches().isFavourite(program), juce::dontSendNotification);
    const auto* p = processor_.patches().find(program);
    const auto label = p ? p->name + (p->inRam ? " *" : "") : juce::String(program ? "Reading the name..." : "");
    if (channel == channel_ && program == program_ && label == label_) return;
    label_ = label;
    if (program != program_) stopRename();  // it is another one now
    channel_ = channel;
    program_ = program;
    repaint();
}

void TopBar::resized() {
    main_.setBounds(10, 4, 96, kHeight - 4);
    editor_.setBounds(110, 4, 96, kHeight - 4);
    browser_.setBounds(210, 4, 100, kHeight - 4);
    back_.setBounds(330, 6, 34, 24);
    forward_.setBounds(780, 6, 34, 24);
    star_.setBounds(744, 6, 24, 24);
    write_.setBounds(699, 9, 42, 18);
    newName_.setBounds(name().withTrimmedLeft(50).withTrimmedRight(4).reduced(0, 1));
    notice_.setBounds(822, 6, 190, 24);
    more_.setBounds(1157, 4, 32, 14);
    less_.setBounds(1157, 18, 32, 14);
}

void TopBar::setFind(const juce::String& text, const juce::String& where) {
    if (text == find_ && where == where_) return;
    find_ = text;
    where_ = where;
    showSigns();
    repaint();
}

void TopBar::paint(juce::Graphics& g) {
    surface(g, getLocalBounds());
    g.setColour(Colour(0xff000000));
    g.fillRect(0, kHeight - 1, kWidth, 1);
    g.setColour(kField);
    g.fillRoundedRectangle(name().toFloat(), 4);
    g.setColour(find_.isEmpty() && !newName_.isVisible() ? kEdge : accent());
    g.drawRoundedRectangle(name().toFloat().reduced(.5f), 4, 1);
    if (!program_) return;
    const auto c = channelBox();
    g.setColour(kField);
    g.fillRoundedRectangle(c.toFloat(), 4);
    g.setColour(kEdge);
    g.drawRoundedRectangle(c.toFloat().reduced(.5f), 4, 1);
    words(g, *letters_, "Channel", c.withTrimmedLeft(12), 14, kGrey);
    words(g, *letters_, juce::String(channel_ + 1), c.withTrimmedLeft(63), 15, accent(), true);
    juce::Path arrow;
    arrow.addTriangle(-4.5f, -2.5f, 4.5f, -2.5f, 0, 3);
    g.setColour(kGrey);
    g.fillPath(arrow, juce::AffineTransform::translation(float(c.getRight()) - 13, float(c.getCentreY())));
    if (find_.isNotEmpty()) {
        words(g, *letters_, "Find:", name().withTrimmedLeft(12), 14, accent(), true);
        words(g, *letters_, find_, name().withTrimmedLeft(50).withTrimmedRight(150), 15.5f, kWhite);
        g.setColour(accent());
        g.fillRect(float(name().getX()) + 51.5f + juce::GlyphArrangement::getStringWidth(letters_->regular(15.5f), find_), 11.f, 1.2f, 14.f);
        return words(g, *letters_, where_, name().withTrimmedLeft(200).withTrimmedRight(10), 13, kGrey, false, juce::Justification::centredRight);
    }
    words(g, *letters_, juce::String(program_), name().withWidth(46), 15, accent(), true, juce::Justification::centredRight);
    words(g, *letters_, label_, name().withTrimmedLeft(56).withTrimmedRight(78), 15.5f, processor_.patches().find(program_) ? kWhite : kGrey);
}

void TopBar::mouseDown(const juce::MouseEvent& e) {
    if (program_ && channelBox().contains(e.getPosition())) return onChannels();
    if (!name().contains(e.getPosition()) || newName_.isVisible()) return;
    if (e.getNumberOfClicks() > 1) startRename();
    else startTimer(juce::jlimit(200, 500, juce::MouseEvent::getDoubleClickTimeout()));
}

void TopBar::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const auto p = e.getEventRelativeTo(this).getPosition();
    const bool channels = p.x >= channelBox().getX() - 2 && program_;
    if (!channels && !name().expanded(44, 0).contains(p)) return;
    turned_ -= w.isSmooth ? w.deltaY * 5 : w.deltaY > 0 ? 1.f : w.deltaY < 0 ? -1.f : 0.f;
    if (const int n = int(turned_)) {
        turned_ -= float(n);
        if (channels) onChannel(-n);  // up: a higher one
        else processor_.patches().step(n);
    }
}

// ------------------------------------------------------------------------------------------------ the channels

void ChannelList::open(const std::vector<std::pair<int, juce::String>>& programs, int channel, int played) {
    programs_ = programs;
    channel_ = channel;
    played_ = played;
    pointed_ = -1;
    setVisible(true);
    toFront(false);
    setWantsKeyboardFocus(true);
    if (isShowing()) grabKeyboardFocus();
    repaint();
}

void ChannelList::paint(juce::Graphics& g) {
    const auto b = box().toFloat();
    for (int i = 6; i > 0; --i) {
        g.setColour(Colour(0x12000000));
        g.fillRoundedRectangle(b.expanded(float(i)).translated(1, 3), 6);
    }
    g.setColour(Colour(0xff18191d));
    g.fillRoundedRectangle(b, 4);
    g.setColour(Colour(0xff46474e));
    g.drawRoundedRectangle(b.reduced(.5f), 4, 1);
    for (int i = 0; i < int(programs_.size()); ++i) {
        const auto r = row(i);
        const bool on = i == channel_;
        if (on || i == pointed_) {
            g.setColour(on ? accent().withMultipliedBrightness(.35f) : Colour(0xff32343b));
            g.fillRoundedRectangle(r.toFloat().reduced(0, 1), 3);
        }
        const auto& [id, name] = programs_[size_t(i)];
        words(g, *letters_, juce::String(i + 1), r.withWidth(25), 14, on ? kWhite : accent(), true, juce::Justification::centredRight);
        words(g, *letters_, id ? juce::String(id) : juce::String(), r.withWidth(60), 13, on ? Colour(0xffd0d3da) : kGrey, false, juce::Justification::centredRight);
        words(g, *letters_, id ? name : juce::String("None"), r.withTrimmedLeft(69).withTrimmedRight(18), 14, id ? kWhite : kGrey);
        if (i == played_) {
            g.setColour(Colour(0xffff3228));
            g.fillEllipse(juce::Rectangle<float>(7, 7).withCentre({float(r.getRight()) - 11, float(r.getCentreY())}));
        }
    }
}

void ChannelList::mouseDown(const juce::MouseEvent& e) {
    setVisible(false);
    if (const int i = rowAt(e.getPosition()); i >= 0) onChoose(i);
}

void ChannelList::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& w) {
    point(juce::jlimit(0, 15, (pointed_ < 0 ? channel_ : pointed_) + (w.deltaY < 0 ? 1 : w.deltaY > 0 ? -1 : 0)));
}

bool ChannelList::keyPressed(const juce::KeyPress& k) {
    const int from = pointed_ < 0 ? channel_ : pointed_;
    if (k.isKeyCode(juce::KeyPress::upKey)) point(std::max(0, from - 1));
    else if (k.isKeyCode(juce::KeyPress::downKey)) point(std::min(15, from + 1));
    else if (k.isKeyCode(juce::KeyPress::escapeKey)) setVisible(false);
    else if (k.isKeyCode(juce::KeyPress::returnKey)) setVisible(false), onChoose(from);
    return true;
}

// ------------------------------------------------------------------------------------------------ the page

void BrowserPage::Filter::paint(juce::Graphics& g) {
    words(g, *letters, heading, {8, 0, getWidth() - 8, kTop - 2}, 13, accent(), true);
    const int kRow = rowHeight();
    for (int i = 0; i < int(rows.size()); ++i) {
        const Rectangle<int> r(0, kTop + i * kRow, getWidth(), kRow);
        if (i == chosen) {
            g.setColour(accent().withMultipliedBrightness(.35f));
            g.fillRoundedRectangle(r.toFloat().reduced(0, 1), 3);
        }
        const auto& row = rows[size_t(i)];
        words(g, *letters, row.text, r.withTrimmedLeft(8).withTrimmedRight(34), 14, i == chosen ? kWhite : row.count ? Colour(0xffdcdde2) : Colour(0xff6c6f78), i == chosen);
        words(g, *letters, juce::String(row.count), r.withTrimmedRight(7), 12, i == chosen ? kWhite : kGrey, false, juce::Justification::centredRight);
    }
}

void BrowserPage::Filter::mouseDown(const juce::MouseEvent& e) {
    const int i = (e.y - kTop) / rowHeight();
    if (e.y < kTop || i >= int(rows.size()) || i == chosen) return;
    chosen = i;
    onChange();
}

int BrowserPage::Grid::indexOf(int id) const {
    for (size_t i = 0; i < patches.size(); ++i)
        if (patches[i].id == id) return int(i);
    return -1;
}

void BrowserPage::Grid::paint(juce::Graphics& g) {
    const auto clip = g.getClipBounds();
    for (int i = 0; i < int(patches.size()); ++i) {
        const auto r = cell(i);
        if (!r.intersects(clip)) continue;
        const auto& p = patches[size_t(i)];
        const bool on = p.id == current;
        g.setColour(on ? accent().withMultipliedBrightness(.35f) : i / kColumns % 2 ? Colour(0xff17181b) : Colour(0xff1f2024));
        g.fillRect(r.reduced(1, 1));
        if (on) {
            g.setColour(accent());
            g.fillRect(r.getX() + 1, r.getY() + 1, 3, r.getHeight() - 2);
        }
        words(g, *letters, juce::String(p.id), r.withWidth(36), 12.5f, on ? kWhite : accent(), false, juce::Justification::centredRight);
        words(g, *letters, p.name + (p.inRam ? " *" : ""), r.withTrimmedLeft(44).withTrimmedRight(24), 14, kWhite, on);
        const auto c = r.withLeft(r.getRight() - 22).toFloat().getCentre();
        if (stars[size_t(i)]) {
            g.setColour(Colour(0xffffc83c));
            g.fillPath(star(c, 7));
        } else {
            g.setColour(Colour(0xff4a4c53));
            g.strokePath(star(c, 6.5f), juce::PathStrokeType(1));
        }
    }
}

void BrowserPage::Grid::mouseDown(const juce::MouseEvent& e) {
    for (int i = 0; i < int(patches.size()); ++i) {
        if (!cell(i).contains(e.getPosition())) continue;
        const int id = patches[size_t(i)].id;  // the callbacks can fill the grid again
        return e.x > cell(i).getRight() - 24 ? onStar(id) : onChoose(id);
    }
}

BrowserPage::Style::Style() {
    setColour(juce::ScrollBar::thumbColourId, Colour(0xff5b5d65));
    setColour(juce::ScrollBar::trackColourId, kField);
    setColour(juce::TextEditor::backgroundColourId, kField);
    setColour(juce::TextEditor::textColourId, kWhite);
    setColour(juce::TextEditor::outlineColourId, kEdge);
    setColour(juce::TextEditor::focusedOutlineColourId, accent());
    setColour(juce::TextEditor::highlightColourId, accent().withMultipliedBrightness(.35f));
    setColour(juce::CaretComponent::caretColourId, accent());
}

BrowserPage::BrowserPage(K2Processor& p) : processor_(p) {
    setLookAndFeel(&style_);
    setOpaque(true);
    setWantsKeyboardFocus(true);
    show_.heading = "Show";
    sounds_.heading = "Type";
    for (auto* f : {&show_, &sounds_}) {
        addAndMakeVisible(f);
        f->setTitle(f->heading);
        f->onChange = [this] {
            fill();
            view_.setViewPosition(0, 0);
        };
    }
    search_.setFont(letters_->regular(15));
    search_.setTextToShowWhenEmpty("Search by name or number", Colour(0xff8b8e97));
    search_.setTitle("Search programs");
    search_.setIndents(8, 4);
    search_.setBorder({1, 1, 1, 26});  // of the cross
    search_.onTextChange = [this] {
        cross_.setVisible(!search_.isEmpty());
        fill();
        view_.setViewPosition(0, 0);
    };
    search_.onEscapeKey = [this] { onClose(); };
    search_.onReturnKey = [this] {
        if (grid_.indexOf(grid_.current) < 0) move(0);  // the first one found
        grabKeyboardFocus();
    };
    addAndMakeVisible(search_);
    addChildComponent(cross_);
    cross_.setWantsKeyboardFocus(false);
    cross_.setMouseClickGrabsKeyboardFocus(false);
    cross_.onClick = [this] {
        search_.setText({}, true);
        if (isShowing()) search_.grabKeyboardFocus();
    };
    view_.setViewedComponent(&grid_, false);
    view_.setScrollBarsShown(true, false);
    view_.setScrollBarThickness(12);
    addAndMakeVisible(view_);
    grid_.onChoose = [this](int id) {
        processor_.patches().choose(id);
        show(id);
        grabKeyboardFocus();  // so that the arrows go on from here
    };
    grid_.onStar = [this](int id) { processor_.patches().setFavourite(id, !processor_.patches().isFavourite(id)); };
    processor_.patches().addChangeListener(this);
}

BrowserPage::~BrowserPage() {
    processor_.patches().removeChangeListener(this);
    view_.setViewedComponent(nullptr, false);
    setLookAndFeel(nullptr);
}

void BrowserPage::open() {
    processor_.patches().refresh();
    fill();
    setVisible(true);
    if (const int i = grid_.indexOf(grid_.current); i >= 0) view_.setViewPosition(0, std::max(0, i / Grid::kColumns - 4) * Grid::kRow);
    if (isShowing()) grabKeyboardFocus();
}

void BrowserPage::show(int program) {
    if (program == grid_.current) return;
    grid_.current = program;
    grid_.repaint();
}

void BrowserPage::changeListenerCallback(juce::ChangeBroadcaster*) {
    fill();
    repaint();
}

void BrowserPage::fill() {
    auto& patches = processor_.patches();
    const auto& all = patches.all();
    int favourites = 0, users = 0;
    ranges_.clear();
    for (const auto& p : all) {
        favourites += patches.isFavourite(p.id);
        users += p.inRam;
        const int from = p.id / 100 * 100;
        if (ranges_.empty() || ranges_.back().first != from) ranges_.push_back({from, 0});
        ++ranges_.back().second;
    }
    show_.rows = {{"All programs", int(all.size())}, {"Favorites", favourites}, {"Yours (*)", users}};
    for (const auto& [from, count] : ranges_) show_.rows.push_back({juce::String(std::max(1, from)) + " to " + juce::String(from + 99), count});
    show_.chosen = std::min(show_.chosen, int(show_.rows.size()) - 1);

    const auto inShow = [&](const Patch& p) {
        switch (show_.chosen) {
            case 0: return true;
            case 1: return patches.isFavourite(p.id);
            case 2: return p.inRam;
            default: return p.id / 100 * 100 == ranges_[size_t(show_.chosen - 3)].first;
        }
    };
    const auto text = search_.getText().trim();
    const auto found = [&](const Patch& p) { return text.isEmpty() || p.name.containsIgnoreCase(text) || juce::String(p.id).startsWith(text); };
    constexpr int kSounds = int(std::size(k2::app::kSoundNames));
    std::array<int, size_t(kSounds)> counts{};
    grid_.patches.clear();
    grid_.stars.clear();
    for (const auto& p : all) {
        if (!inShow(p) || !found(p)) continue;
        ++counts[size_t(p.sound)];
        if (sounds_.chosen && int(p.sound) != sounds_.chosen - 1) continue;
        grid_.patches.push_back(p);
        grid_.stars.push_back(patches.isFavourite(p.id));
    }
    sounds_.rows = {{"All types", 0}};
    for (int i = 0; i < kSounds; ++i) {
        sounds_.rows[0].count += counts[size_t(i)];
        sounds_.rows.push_back({k2::app::kSoundNames[i], counts[size_t(i)]});
    }
    const int rows = (int(grid_.patches.size()) + Grid::kColumns - 1) / Grid::kColumns;
    grid_.setSize(view_.getWidth() - view_.getScrollBarThickness() - 2, std::max(rows * Grid::kRow, 1));
    show_.repaint();
    sounds_.repaint();
    grid_.repaint();
    repaint();
}

std::vector<int> BrowserPage::shown() const {
    std::vector<int> v;
    for (const auto& p : grid_.patches) v.push_back(p.id);
    return v;
}

void BrowserPage::choose(int show, int sound) {
    show_.chosen = show;
    sounds_.chosen = sound;
    fill();
}

void BrowserPage::resized() {
    show_.setBounds(14, 8, 148, getHeight() - 12);
    sounds_.setBounds(174, 8, 150, getHeight() - 12);
    search_.setBounds(338, 10, 420, 28);
    cross_.setBounds(search_.getRight() - 27, search_.getY() + 1, 26, 26);
    view_.setBounds(338, 46, kWidth - 338 - 12, (getHeight() - 50) / Grid::kRow * Grid::kRow);
    fill();
}

void BrowserPage::paint(juce::Graphics& g) {
    g.fillAll(kBack);
    const auto& patches = processor_.patches();
    const int n = int(grid_.patches.size());
    juce::String text = juce::String(n) + (n == 1 ? " program" : " programs");
    if (patches.reading()) text = patches.all().empty() ? "Reading the programs..." : text + ", reading again...";
    else if (patches.all().empty()) text = "No programs yet: choose the ROM folder in Settings";
    words(g, *letters_, text, {772, 10, 412, 28}, 13.5f, kGrey);
}

void BrowserPage::move(int by) {
    if (grid_.patches.empty()) return;
    const int i = grid_.indexOf(grid_.current), last = int(grid_.patches.size()) - 1;
    const int to = i < 0 ? 0 : juce::jlimit(0, last, i + by);
    const int id = grid_.patches[size_t(to)].id;
    processor_.patches().choose(id);
    show(id);
    const auto r = grid_.cell(to);
    if (r.getY() < view_.getViewPositionY()) view_.setViewPosition(0, r.getY());
    else if (r.getBottom() > view_.getViewPositionY() + view_.getHeight()) view_.setViewPosition(0, r.getBottom() - view_.getHeight());
}

bool BrowserPage::keyPressed(const juce::KeyPress& k) {
    const int page = Grid::kColumns * std::max(1, view_.getHeight() / Grid::kRow - 1);
    if (k.isKeyCode(juce::KeyPress::upKey)) move(-Grid::kColumns);
    else if (k.isKeyCode(juce::KeyPress::downKey)) move(Grid::kColumns);
    else if (k.isKeyCode(juce::KeyPress::leftKey)) move(-1);
    else if (k.isKeyCode(juce::KeyPress::rightKey)) move(1);
    else if (k.isKeyCode(juce::KeyPress::pageUpKey)) move(-page);
    else if (k.isKeyCode(juce::KeyPress::pageDownKey)) move(page);
    else if (k.isKeyCode(juce::KeyPress::escapeKey)) onClose();
    else if (!k.getModifiers().isAnyModifierKeyDown() && k.getTextCharacter() > ' ' && !search_.hasKeyboardFocus(true)) {  // typing searches
        search_.grabKeyboardFocus();
        search_.setText(juce::String::charToString(k.getTextCharacter()));
        search_.moveCaretToEnd();
    } else return false;
    return true;
}
