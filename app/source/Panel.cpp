#include "Panel.h"

#include <cmath>

#include "PanelParts.h"

using namespace panel_parts;

namespace {

using juce::Colour;
using juce::Rectangle;

enum Kind { Main, Second, Bold };
struct Label {
    const char* text;
    float x, y;  // the middle of the baseline
    Kind kind;
};

constexpr PanelItem kItems[] = {
    {"chan+", 40, 84, 38, 18}, {"chan-", 40, 120, 38, 18}, {"edit", 40, 232, 38, 18}, {"exit", 676, 232, 38, 18},
    {"soft1", 148, 232, 38, 18}, {"soft2", 238, 232, 38, 18}, {"soft3", 328, 232, 38, 18},
    {"soft4", 418, 232, 38, 18}, {"soft5", 508, 232, 38, 18}, {"soft6", 598, 232, 38, 18},
    {"program", 122, 268, 38, 18}, {"setup", 190, 268, 38, 18}, {"quickaccess", 258, 268, 38, 18},
    {"effects", 326, 268, 38, 18}, {"midi", 394, 268, 38, 18}, {"master", 462, 268, 38, 18},
    {"song", 530, 268, 38, 18}, {"disk", 598, 268, 38, 18}, {"up", 773, 70, 38, 18}, {"left", 744, 98, 38, 18},
    {"right", 802, 98, 38, 18}, {"down", 773, 126, 38, 18}, {"minus", 883, 180, 38, 18}, {"plus", 939, 180, 38, 18},
    {"1", 1010, 56, 38, 18}, {"2", 1068, 56, 38, 18}, {"3", 1126, 56, 38, 18}, {"4", 1010, 96, 38, 18},
    {"5", 1068, 96, 38, 18}, {"6", 1126, 96, 38, 18}, {"7", 1010, 136, 38, 18}, {"8", 1068, 136, 38, 18},
    {"9", 1126, 136, 38, 18}, {"plusminus", 1010, 176, 38, 18}, {"0", 1068, 176, 38, 18},
    {"clear", 1126, 176, 38, 18}, {"cancel", 1010, 222, 56, 20}, {"enter", 1108, 222, 56, 20},
    {"hideKeyboard", 1006, 276, 74, 18}, {"settings", 1090, 276, 74, 18}, {"volume", 20, 330, 32, 20}, {"dataSlider", 66, 490, 32, 20},
    {"pitchWheel", 112, 406, 24, 28}, {"modWheel", 150, 476, 24, 28}, {"pressure", 188, 490, 32, 20}, {"controlPedal", 234, 490, 32, 20},
    {"footSwitch1", 282, 362, 44, 22}, {"footSwitch2", 282, 420, 44, 22},
    {"floppy", 390, 530, 220, 20}, {"scsi0", 662, 530, 230, 20}, {"scsi1", 944, 530, 230, 20},
};

constexpr Label kLabels[] = {
    {"Chan/Bank", 59, 76, Main}, {"Edit", 59, 226, Main}, {"Exit", 695, 226, Main}, {"Program", 141, 299, Main},
    {"Setup", 209, 299, Main}, {"Q Access", 277, 299, Main}, {"Effects", 345, 299, Main},
    {"MIDI", 413, 299, Bold}, {"Master", 481, 299, Main}, {"Song", 549, 299, Main}, {"Disk", 617, 299, Main},
    {"\xe2\x88\x92", 902, 193, Bold}, {"+", 958, 193, Bold}, 
    {"+/\xe2\x88\x92", 1029, 189, Bold}, {"UPPER/lower", 1029, 206, Second}, {"0", 1087, 189, Bold},
    {"0-9", 1087, 206, Second}, {"CLR", 1145, 189, Bold}, {"Space", 1145, 206, Second}, {"Cancel", 1038, 236.5f, Main},
    {"Enter", 1136, 236.5f, Main}, {"Keyboard", 1043, 289.5f, Main}, {"Settings", 1127, 289.5f, Main}, {"Volume", 36, 532, Main},
    {"Data", 82, 532, Main}, {"Pitch", 124, 532, Main}, {"Mod", 162, 532, Main}, {"Pressure", 204, 532, Main}, {"Pedal", 250, 532, Main},
    {"1", 304, 377, Bold}, {"2", 304, 435, Bold}, {"Switch", 304, 356, Main}, {"Pedals", 304, 532, Main},
    {"Floppy", 367, 544, Main}, {"SCSI 0", 639, 544, Main}, {"SCSI 1", 921, 544, Main}, {"MIDI", 792, 196, Main},
};

// The green lines: left and right end of each, over the display, the arrows, the wheel and the numbers.
constexpr float kLines[][2] = {{28, 728}, {742, 862}, {876, 992}, {1006, 1180}};
constexpr float kLineTop = 43, kLineEnd = 246;

// What the synth is made of: the K2000's black, and the K2VX's indigo, whose wheel, sliders and buttons are black.
struct Case {
    Colour back, panel, rim;       // the case, the panel in it, and its edge
    Colour line, second, letters;  // the green lines, the green lettering, and the other
    Colour slot, slider, wheel, mark;  // where a slider or wheel moves, these two, and the line on them
    Colour button;
    Colour ring, ringEnd, dimple, dimpleEnd, hollow, hollowEnd;  // of the Alpha Wheel, from above to below
};
const Case kCases[] = {
    {Colour(0xff1b1d21), Colour(0xff26292e), Colour(0xff26292e), Colour(0xff4db071), Colour(0xff4db071), Colour(0xfff2eddc),
     Colour(0xff0c0d0f), Colour(0xff8b919b), Colour(0xff6d737d), Colour(0xff0b0c0e), Colour(0xff2d3138),
     Colour(0xffd2d5d8), Colour(0xffa4a8ad), Colour(0xffd2d5d8), Colour(0xffc4c8cc), Colour(0xff8d9296), Colour(0xffd4d8dc)},
    {Colour(0xff2e2c72), Colour(0xff1f2950), Colour(0xff151838), Colour(0xff3c8f80), Colour(0xff62b5a4), Colour(0xffeef0f4),
     Colour(0xff12152f), Colour(0xff1c1d22), Colour(0xff1c1d22), Colour(0xffe4e6ea), Colour(0xff1b1c21),
     Colour(0xff34363c), Colour(0xff1a1b1f), Colour(0xff5a5d64), Colour(0xff34363c), Colour(0xff08090a), Colour(0xff2a2c31)},
};
constexpr float kPress = 8, kPressed = 80;  // from where a key was struck, downward: pressure begins, and is full

}  // namespace

const PanelLayout& Panel::layout(Skin skin, bool flipped) {
    static const PanelLayout reborn{std::vector<PanelItem>(std::begin(kItems), std::end(kItems)), {122, 62, 540, 144}, {346, 330, 830, 190}, {880, 62, 100, 100}, {1020, 15, 156, 17}, {792, 208}, 4,
                                    118, 330, 510, 336, 504, 310, 522,
                                    {122, 268, 540, 20}, {0, 50, kWidth, 250}, {20, 325, 320, 190}, {340, 525, 850, 30}};
    static const PanelLayout upsideDown = flippedPad(reborn);
    if (skin >= Skin::K2500) return rackLayout(skin, flipped);
    return flipped ? upsideDown : reborn;
}

Panel::Panel(K2Processor& p) : AudioProcessorEditor(p), processor_(p), top_(p), browser_(p), editor_(p), card_(p.patches()), settings_(p) {
    post = [this](const k2::app::PanelEvent& e) { processor_.withEngine([&](k2::app::Engine& engine) { engine.post(e); }); };
    setOpaque(true);
    addAndMakeVisible(top_);
    addChildComponent(browser_);
    addChildComponent(editor_);
    addChildComponent(channels_);
    addChildComponent(card_);
    addChildComponent(settings_);
    top_.onPage = [this](TopBar::Page page) { openPage(page); };
    top_.onNotice = [this] { putRight(); };
    top_.onRename = [this](const juce::String& name) { saveAs("Rename the program", name, 0); };
    top_.onWrite = editor_.onSave = [this] { store(); };
    editor_.onRename = [this] { saveAs("Rename the program", {}, 0); };
    editor_.onSaveAs = [this] { saveAs("Save the program as", {}, card_.nextFree()); };
    card_.onClosed = [this] {
        instead_ = false;
        if (!isShowing()) return;
        if (browser_.isVisible()) browser_.grabKeyboardFocus();
        else if (editor_.isVisible()) editor_.grabKeyboardFocus();
        else grabKeyboardFocus();
    };
    top_.onChannel = [this](int by) { goToChannel((goal_ == Goal::Channel ? aim_ : top_.channel()) + by + 16); };
    top_.onChannels = [this] { openChannels(); };
    top_.onLearnStep = [this](bool next) {
        learnMenu(next ? "patch:next" : "patch:previous", next ? "Next patch" : "Previous patch").showMenuAsync(juce::PopupMenu::Options().withDeletionCheck(*this));
    };
    channels_.onChoose = [this](int channel) { goToChannel(channel); };
    editor_.onLearn = [this](const juce::String& target, const juce::String& name, juce::PopupMenu first) {
        learnMenu(target, name, std::move(first)).showMenuAsync(juce::PopupMenu::Options().withDeletionCheck(*this));
    };
    processor_.learn().onEdit = [this](const juce::String& key, int value) { editor_.turn(key, value); };
    processor_.learn().onLearned = [this](const juce::String& target) { say("Learned: " + processor_.learn().source(target)); };
    processor_.learn().load();
    browser_.onClose = editor_.onClose = [this] { openPage(TopBar::Main); };
    editor_.onKey = [this](int key, int velocity) { post({k2::app::PanelEvent::Key, uint8_t(key), int16_t(velocity)}); };
    setResizable(true, true);
    hidden_ = p.settings().getBoolValue("hideKeyboard");
    skin_ = skinOf(p.settings());
    dial_ = dialAtFirst(skin_);
    if (p.patches().all().empty()) p.patches().refresh();  // for the bar's names
    fit(juce::jlimit(int(kWidth * .6f), int(kWidth * 2), p.settings().getIntValue("panelWidth", int(kWidth))));
    settings_.onVisibility = [this] {
        releaseTyped();
        fit(getWidth());
    };
    setWantsKeyboardFocus(true);
    startTimerHz(30);
    timerCallback();
}

Panel::~Panel() {
    processor_.learn().stop();
    processor_.learn().onEdit = nullptr;
    processor_.learn().onLearned = nullptr;
    if (editor_.isVisible()) editor_.close();  // what it has still to send goes
    if (holds_ >= 0) post({k2::app::PanelEvent::Button, uint8_t(holds_), 0});
    release();
    releaseTyped();
    auto& s = processor_.settings();
    if (s.getIntValue("panelWidth", int(kWidth)) != getWidth()) {
        processor_.reloadSettings();
        s.setValue("panelWidth", getWidth());
    }
}

void Panel::fit(int width) {
    auto& c = *getConstrainer();
    c.setFixedAspectRatio(double(kWidth) / double(height()));
    c.setSizeLimits(int(kWidth * .6f), int(height() * .6f), int(kWidth * 2), int(height() * 2));
    setSize(width, juce::roundToInt(float(width) * height() / kWidth));
}

void Panel::redraw(Rectangle<float> r) { repaint(onScreen(r).getSmallestIntegerContainer().expanded(2)); }

void Panel::timerCallback() {
    if (!focused_ && isShowing()) {
        focused_ = true;
        grabKeyboardFocus();
    }
    k2::app::Picture p;
    bool fresh = false;
    const auto skin = skinOf(processor_.settings());
    const auto screen = screenOf(processor_.settings());
    const bool turned = std::exchange(screen_, screen) != screen;
    if (skin != skin_) {
        release();  // what the mouse holds may not be there in the other drawing
        skin_ = skin;
        dial_ = dialAtFirst(skin);
        face_ = {};
        fit(getWidth());
        resized();
        repaint();
    }
    if (const bool flipped = processor_.settings().getBoolValue("flipPad"); flipped != flipped_) {
        release();
        flipped_ = flipped;
        face_ = {};
        repaint();
    }
    if (turned) redraw(now().display);
    const bool on = processor_.withEngine([&](k2::app::Engine& e) { fresh = e.picture(p, turned || !image_.isValid()); });
    if (fresh) {
        if (p.leds != picture_.leds) redraw(now().leds);
        picture_ = p;
        const auto look = displayLook(screen);
        const Colour paper = look.paper, ink = paper.interpolatedWith(look.ink, juce::jlimit(.1f, 1.f, float(p.contrast) / 64));
        constexpr int n = 6;  // each pixel of the K2000 is n x n here, so that scaling leaves it sharp
        image_ = juce::Image(juce::Image::RGB, 240 * n, 64 * n, false);
        juce::Image::BitmapData bits(image_, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 64 * n; ++y)
            for (int x = 0; x < 240 * n; ++x) {
                const int column = x / n;
                bits.setPixelColour(x, y, p.pixels[size_t(y / n * 30 + column / 8)] >> (7 - column % 8) & 1 ? ink : paper);
            }
        redraw(now().display);
    }
    if (const uint32_t seen = processor_.midiIn(); seen != midiSeen_) {
        midiSeen_ = seen;
        if (!midiLit_) redraw(Rectangle<float>(28, 28).withCentre(now().midi));
        midiLit_ = 3;  // 100 ms at least
    } else if (midiLit_ && !--midiLit_) {
        redraw(Rectangle<float>(28, 28).withCentre(now().midi));
    }
    const auto message = processor_.message();
    const auto os = processor_.os();
    if (on != on_ || message != message_ || os != os_) {
        on_ = on;
        os_ = os;
        message_ = message;
        repaint();
    }
    for (size_t d = 0; d < disks_.size(); ++d)
        if (auto text = processor_.drives().text(k2::Drive(d)); text != disks_[d]) {
            disks_[d] = std::move(text);
            redraw(now().disks);
        }
    const auto& parameters = processor_.getParameters();
    for (int i = 0; i < parameters.size(); ++i)
        if (const float v = parameters[i]->getValue(); v != shown_[size_t(i)]) {
            shown_[size_t(i)] = v;
            redraw(now().sliders);
            if (rack()) redraw(itemOf(now(), "volume").area().expanded(4));  // it is a knob on the panel there
        }
    updateLights();
    work();
    processor_.edit().tick();  // also when the editor is closed: what it has still to send
    const bool isNaming = on_ && naming();
    if (isNaming && !wasNaming_) freshName_ = true;
    wasNaming_ = isNaming;
    askInstead();
    if (const auto& target = processor_.learn().learning(); target != learningShown_) {
        learningShown_ = target;
        repaint();
    }
    if (ticks_++ % 3) return;
    int channel = 0, program = 0;
    if (!processor_.patches().now(channel, program)) program = 0;
    else if (processor_.patches().os() != os && !processor_.patches().reading()) processor_.patches().refresh();  // another OS or setup ROM
    look(program);
    if (card_.saves() && !instead_ && program != cardOf_) card_.close();  // it is another one now
    top_.show(goal_ == Goal::Channel ? aim_ : channel, program);
    top_.setChanged(panelChanged_ || (processor_.edit().changed() && processor_.edit().id() == program));
    browser_.show(program);
    watch(channel, program);
}

std::string Panel::line(int row) const {
    std::string s;
    processor_.withEngine([&](k2::app::Engine& e) {
        const juce::ScopedLock callback(processor_.getCallbackLock());
        s = e.machine().lcd.line(row);
    });
    return s;
}

static bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

void Panel::say(const juce::String& text) {
    said_ = text;
    saidAt_ = juce::Time::getMillisecondCounter();
}

// A chosen program is not always what plays: the OS takes no program changes in its own editor, a setup has programs of its own, and
// the notes may come in on another channel than the one that is shown.
void Panel::watch(int channel, int program) {
    const auto title = line(0);
    const int played = processor_.notesOn(channel);
    const bool isNaming = wasNaming_;
    if (const auto note = processor_.edit().note(); note != noteSeen_) {  // the editor shows it itself
        noteSeen_ = note;
        if (!editor_.isVisible() && note.isNotEmpty()) say(note);
    }
    if (find_.isNotEmpty() && (juce::Time::getMillisecondCounter() - findAt_ > 5000 || !starts(title, "ProgramMode"))) endFind();
    if (said_.isNotEmpty() && juce::Time::getMillisecondCounter() - saidAt_ > 4000) said_ = {};

    mode_ = Mode::Fine;
    if (processor_.learn().learning().isNotEmpty()) mode_ = Mode::Learning;
    else if (goal_ != Goal::None || isNaming) mode_ = Mode::Fine;
    else if (program && starts(title, "Edit")) mode_ = Mode::Editing;
    else if (program && played >= 0 && played != channel) mode_ = Mode::OtherChannel;
    else if (starts(title, "SetupMode")) mode_ = Mode::Setup;
    if (said_.isNotEmpty() && mode_ != Mode::Learning) return top_.setNotice(said_);
    switch (mode_) {
        case Mode::Learning: return top_.setNotice("Move a knob or press a button");
        case Mode::Editing: return top_.setNotice("LCD is editing: click to exit");
        case Mode::OtherChannel: return top_.setNotice("Your keyboard is on " + juce::String(played + 1));
        case Mode::Setup: return top_.setNotice("Setup mode: back to patches");
        case Mode::Fine: return top_.setNotice(goal_ == Goal::None && !instead_ && asksWhere() ? juce::String("Press Enter to save") : isNaming ? juce::String("Type a name, then Enter") : juce::String());
    }
}

void Panel::putRight() {
    int channel = 0, program = 0;
    if (said_.isNotEmpty() && mode_ != Mode::Learning) {
        said_ = {};
        return;
    }
    switch (mode_) {
        case Mode::Learning: return processor_.learn().stop();
        case Mode::Editing:
            return go(Goal::LeaveEditor);  // it may ask whether to save
        case Mode::OtherChannel:
            if (processor_.patches().now(channel, program)) goToChannel(processor_.notesOn(channel));
            return;
        case Mode::Setup: return go(Goal::Programs);
        case Mode::Fine:
            if (asksWhere()) tap(k2::Button::Enter);
    }
}

void Panel::go(Goal goal, int aim) {
    goal_ = goal;
    aim_ = aim;
    presses_ = 24;
    if (int channel = 0; !processor_.patches().now(channel, storeOf_)) storeOf_ = 0;
    seen_.clear();
}

void Panel::goToChannel(int channel) {
    endFind();
    go(Goal::Channel, channel & 15);
}

void Panel::work() {
    if (holds_ >= 0) {
        post({k2::app::PanelEvent::Button, uint8_t(holds_), 0});
        holds_ = -1;
        return;
    }
    if (goal_ == Goal::None) return;
    int channel = 0, program = 0;
    const bool known = processor_.patches().now(channel, program);
    const auto title = line(0), middle = line(3), soft = line(7);
    const auto now = title + middle + soft + char('A' + channel);
    if (now == seen_ && --pause_ > 0) return;            // the synth has not done it yet
    // Or is drawing it, which can take some rounds: half of a page must not be taken for a page. The channel's number is there at once.
    steady_ = std::exchange(read_, now) == now ? steady_ + 1 : 0;
    if (steady_ < (goal_ == Goal::Channel && starts(title, "ProgramMode") ? 1 : goal_ == Goal::Store && storing_ && starts(title, "EditProg") ? 2 : 5)) return;
    const auto done = [this] {
        const auto was = std::exchange(goal_, Goal::None);
        if (was == Goal::Store || was == Goal::StoreOther || was == Goal::Number) say("Can't save just now");
    };
    const auto press = [&](int code) {
        seen_ = now;
        pause_ = 15;
        steady_ = 0;
        holds_ = code;
        post({k2::app::PanelEvent::Button, uint8_t(code), 1});
    };
    const auto softly = [&](const char* name) {  // the soft button with that name over it
        const auto at = soft.find(name);
        if (at == std::string::npos) return false;
        press(int(k2::Button::Soft1) + int(at) * 6 / 40);
        return true;
    };
    const auto number = [&] {  // says which one, and then Save or Replace
        if (juce::String(middle.substr(middle.find("ID#") + 3)).getIntValue() == aim_) {
            storing_ = true;
            presses_ = 30;
            return press(int(k2::Button::Enter));
        }
        for (const char c : std::to_string(aim_)) tap(k2::Button(c - '0'));
        tap(k2::Button::Enter);
        seen_ = now;
        pause_ = 15;
        steady_ = 0;
    };
    const bool busy = middle.find(" as:") != std::string::npos || starts(middle, "Please wait") || (title + middle).find_first_not_of(' ') == std::string::npos;
    seeEditor(title);
    if ((--presses_ < 0 && !(goal_ == Goal::Store && storing_ && starts(title, "EditProg"))) || (goal_ == Goal::Channel && !known)) return done();
    const bool programs = starts(title, "ProgramMode"), editor = starts(title, "Edit"), mode = title.find("Mode") != std::string::npos;
    switch (goal_) {
        case Goal::None: return;
        case Goal::LeaveEditor: return editor ? press(int(k2::Button::Exit)) : done();
        case Goal::Programs: return programs || !mode ? done() : press(int(k2::Button::Program));
        case Goal::Channel:
            if (programs && channel == aim_) return done();
            if (programs) return press(int((aim_ - channel + 16) % 16 <= 8 ? k2::Button::ChanUp : k2::Button::ChanDown));
            return editor ? press(int(k2::Button::Exit)) : mode ? press(int(k2::Button::Program)) : done();  // else it asks something
        case Goal::Store:
            if (naming()) return press(int(k2::Button::Soft5));  // OK
            if (starts(title, "EditProg")) {
                if (storing_ && presses_ > 0 && !titleBefore_.empty()) {  // it is done: back to where the user was
                    if (!said_.startsWith("Saved as " + juce::String(aim_))) say("Saved as " + juce::String(aim_) + ".");
                    const auto page = [](const std::string& t) { return t.substr(std::min<size_t>(9, t.size()), t.find("<>") - 9); };
                    const auto layer = [](const std::string& t) { return t.substr(std::min(t.find("<>"), t.size())); };
                    if (layer(title) != layer(titleBefore_)) return press(int(k2::Button::ChanUp));  // first: the buttons are the layer's
                    if (soft != softBefore_) return press(int(k2::Button::Soft6));
                    if (page(title) != page(titleBefore_)) {
                        const auto name = juce::String(page(titleBefore_)).trim().substring(0, 6).trim().toStdString();
                        titleBefore_.clear();  // once: some pages have no button here
                        if (!name.empty() && softly(name.c_str())) return;
                    }
                }
                if (!storing_ && !stay_) return press(int(k2::Button::Exit));
                if (!storing_) {
                    if (softly("Save")) return;
                    if (starts(soft, "<more")) return press(int(k2::Button::Soft1));
                    return stay_ = false, press(int(k2::Button::Exit));
                }
            } else {
                if (middle.find("before exiting?") != std::string::npos && softly("Yes")) return;
                if (asksWhere()) return number();
                if (!programs) return busy ? void() : done();
            }
            goal_ = Goal::None;
            if (!storing_) return processor_.edit().store(aim_, storeName_);  // nothing was changed there
            if (const auto* p = processor_.patches().find(storeOf_)) {
                const auto as = p->name;
                processor_.patches().mark(aim_, as, true);
                processor_.patches().copySound(storeOf_, aim_);
            }
            processor_.patches().refresh();
            touched_ = false;
            if (editor_.isVisible()) processor_.edit().open();  // it reads it again
            if (storeName_.isNotEmpty()) processor_.edit().store(aim_, storeName_);
            else if (!said_.startsWith("Saved as " + juce::String(aim_))) say("Saved as " + juce::String(aim_) + ".");
            return;
        case Goal::StoreOther:  // a keymap, a setup...: up to its question, which has its own number in it if it has one
            if (naming()) return press(int(k2::Button::Soft5));
            if (starts(title, edits_.c_str()) && !edits_.empty()) {
                if (softly("Save")) return;
                return press(int(starts(soft, "<more") ? k2::Button::Soft1 : k2::Button::Exit));
            }
            if (middle.find("before exiting?") != std::string::npos && softly("Yes")) return;
            if (!asksWhere()) return busy ? void() : done();
            if (const auto name = middle.substr(5, middle.find(" as: ID#") - 5); line(4).find("(Replace " + name + ")") != std::string::npos) {  // over itself
                aim_ = juce::String(middle.substr(middle.find("ID#") + 3)).getIntValue();
                storing_ = false;
                goal_ = Goal::Number;
                return number();
            }
            goal_ = Goal::None;  // now the user says where: there, or on a card
            return;
        case Goal::Number:  // the answer to that
            if (asksWhere()) return number();
            if (busy) return;
            goal_ = Goal::None;
            if (!storing_) return say("Can't save just now");
            processor_.patches().refresh();
            say("Saved as " + juce::String(aim_) + ".");
    }
}

// Which of the synth's own editors is open, and whether it has something to save.
void Panel::seeEditor(const std::string& title) {
    if (starts(title, "Edit")) edits_ = title.substr(0, title.find_first_of(" :*"));
    else if (title.find("Mode") != std::string::npos) edits_.clear();
    const bool asks = line(3).find(" before exiting?") != std::string::npos || asksWhere();
    panelChanged_ = on_ && (asks || (!edits_.empty() && processor_.patches().changedOnPanel()));
}

bool Panel::editsProgram(const std::string& question, int program) const {
    if (!edits_.empty()) return edits_ == "EditProg";
    const auto* p = processor_.patches().find(program);  // the window was opened when it asked already
    return p && starts(question, ("Save " + p->name).toRawUTF8());
}

// What the display says of the program is there before the list is, and also what was renamed or saved on the panel itself.
void Panel::look(int program) {
    const auto title = line(0), row = line(3);
    const bool programs = starts(title, "ProgramMode"), same = title == title_ && row == row_;
    title_ = title;
    row_ = row;
    if (!on_ || !same) return;  // it may be half drawn
    seeEditor(title);
    if (!programs) {
        const bool harmless = starts(title, "Edit") || (title.find("Mode") != std::string::npos && !starts(title, "Disk") && !starts(title, "Master"));
        if (sawPrograms_ && !harmless) touched_ = true;
        return;
    }
    sawPrograms_ = true;
    if (std::exchange(touched_, false)) processor_.patches().refresh();
    if (!processor_.edit().settled()) return;  // it is a little behind
    if (!program || row.size() < 40 || (row[23] != ' ' && row[23] != '*')) return;
    const juce::String number(row.substr(20, 3)), name = juce::String(row.substr(24, 16)).trimEnd();
    if (!number.trim().containsOnly("0123456789") || number.getIntValue() != program || name.isEmpty()) return;
    processor_.patches().mark(program, name, row[23] == '*');
}

void Panel::store(int id, const juce::String& name) {
    endFind();
    int channel = 0, program = 0;
    if (!processor_.patches().now(channel, program) || !program) return;
    const auto title = line(0), middle = line(3);
    const auto* p = processor_.patches().find(program);
    const bool asks = middle.find(" before exiting?") != std::string::npos || asksWhere();
    if (!asks) seeEditor(title);
    if (asks || starts(title, "Edit") || (naming() && !edits_.empty())) {
        storing_ = false;
        titleBefore_ = title;
        softBefore_ = line(7);
        if (!editsProgram(middle, program)) return id || name.isNotEmpty() ? say("LCD is editing something else") : go(Goal::StoreOther);
        storeName_ = p && name == p->name ? juce::String() : name;
        const int to = id ? id : program;
        if (!asks && !naming() && !processor_.patches().changedOnPanel() && to == program && storeName_.isEmpty()) return say("Saved already.");
        stay_ = !asks && to == program && storeName_.isEmpty() && !editor_.isVisible();  // on the panel the user goes on where he was
        return go(Goal::Store, to);
    }
    processor_.edit().store(id, name);
}

void Panel::saveAs(const juce::String& heading, const juce::String& name, int id) {
    int channel = 0, program = 0;
    const auto* p = processor_.patches().now(channel, program) ? processor_.patches().find(program) : nullptr;
    if (!p) return;
    cardOf_ = program;
    juce::String has;  // what the K2000 has of it
    for (const auto c : name)
        if (c >= ' ' && c <= 'z' && has.length() < k2::app::sysex::kMostName) has << c;
    card_.save(heading, has.isEmpty() ? p->name : has, id ? id : program, program, [this](int to, const juce::String& as) { store(to, as); });
}

void Panel::askInstead() {
    if (quiet_ > 0) --quiet_;
    const auto middle = line(3);
    const bool exits = starts(middle, "Save ") && middle.find(" before exiting?") != std::string::npos, where = asksWhere();
    if (instead_ && ((!exits && !where) || !(browser_.isVisible() || editor_.isVisible()))) return card_.close();  // answered there
    if (card_.isVisible() || quiet_ || goal_ != Goal::None || !(exits || where) || !(browser_.isVisible() || editor_.isVisible())) return;
    if (std::exchange(read_, middle) != middle) return;  // half drawn
    const auto tell = [this](k2::Button b) {
        tap(b);
        quiet_ = 20;
    };
    if (where) {
        const juce::String name(middle.substr(5, middle.find(" as: ID#") - 5)), number(middle.substr(middle.find("ID#") + 3));
        int channel = 0, program = 0;
        const bool mine = processor_.patches().now(channel, program) && editsProgram(middle, program);  // then a number of its own; over itself is what Save is for
        card_.save("Save as", name, mine ? card_.nextFree() : number.getIntValue(), mine ? program : 0, [this, mine](int id, const juce::String&) {
            storeName_ = {};
            storing_ = stay_ = false;
            go(mine ? Goal::Store : Goal::Number, id);
        }, [tell] { tell(k2::Button::Soft6); }, true);
    } else {
        const juce::String name(middle.substr(5, middle.find(" before exiting?") - 5));
        int channel = 0, program = 0;
        const bool mine = processor_.patches().now(channel, program) && editsProgram(middle, program);
        card_.ask("Save " + name + "?", "It was changed in the synth's own editor, on its display.", mine ? juce::StringArray{"Cancel", "Don't save", "Save as...", "Save"} : juce::StringArray{"Cancel", "Don't save", "Save as..."},
                  [this, tell](int i) {
                      if (i == 0) tell(k2::Button::Soft4);
                      else if (i == 1) tell(k2::Button::Soft6);
                      else if (i == 2) tell(k2::Button::Soft5);  // Yes: and then it asks where
                      else store();
                  });
    }
    instead_ = true;
}

bool Panel::covered(juce::Point<int> p) const {
    return settings_.isVisible() || channels_.isVisible() || card_.isVisible() || editor_.isVisible() || (browser_.isVisible() && browser_.getBoundsInParent().contains(p));
}

void Panel::openChannels() {
    endFind();
    const auto& patches = processor_.patches();
    std::vector<std::pair<int, juce::String>> list;
    for (const int id : patches.programs()) {
        const auto* p = patches.find(id);
        list.push_back({id, p ? p->name : juce::String()});
    }
    resized();
    channels_.open(list, top_.channel(), processor_.notesOn(top_.channel()));
}

juce::PopupMenu Panel::learnMenu(const juce::String& target, const juce::String& name, juce::PopupMenu menu) {
    auto& learn = processor_.learn();
    const juce::Component::SafePointer<Panel> self(this);
    if (menu.getNumItems()) menu.addSeparator();
    const auto source = learn.source(target);
    menu.addSectionHeader(source.isEmpty() ? name : name + ": " + source);
    menu.addItem("MIDI learn", [self, target] { if (self) self->processor_.learn().learn(target); });
    menu.addItem("Forget MIDI", source.isNotEmpty(), false, [self, target] { if (self) self->processor_.learn().forget(target); });
    if (learn.any()) menu.addItem("Forget MIDI for all controls", [self] { if (self) self->processor_.learn().forgetAll(); });
    return menu;
}

juce::PopupMenu Panel::menuAt(juce::Point<float> p) {
    juce::PopupMenu first;
    juce::String target, name;
    if (now().wheel.contains(p)) {
        target = "dial";
        name = "Alpha Wheel";
    }
    for (const auto& i : now().items) {
        if (!i.area().expanded(3).contains(p) && !((isSlider(i) || isWheel(i)) && column(now(), i).contains(p))) continue;
        target = targetOf(i);
        name = nameOf(i);
        const auto* b = button(i.id);
        if (isSwitch(i)) {
            auto* pedal = parameter(i.id);
            const bool down = pedal->getValue() > .5f;
            first.addItem(down ? "Let go" : "Hold down", [pedal, down] {
                pedal->beginChangeGesture();
                pedal->setValueNotifyingHost(down ? 0.f : 1.f);
                pedal->endChangeGesture();
            });
        }
        if (const int pair = b ? k2::pairCode(b->code) : -1; pair >= 0) {
            juce::String other;
            for (const auto& o : k2::kButtons)
                if (o.code != b->code && k2::pairCode(o.code) == pair)
                    for (const auto& x : now().items)
                        if (is(x, o.name)) other = nameOf(x);
            first.addItem("Press together with " + other, [self = SafePointer<Panel>(this), pair] { if (self) self->tap(k2::Button(pair)); });
        }
    }
    return target.isEmpty() ? juce::PopupMenu() : learnMenu(target, name, first);
}

Rectangle<float> Panel::handle(const PanelItem& i) const {
    if (!isWheel(i) && !isSlider(i)) return i.area();
    const auto c = column(now(), i);
    return i.area().withY(c.getY() + (1 - parameter(i.id)->getValue()) * (c.getHeight() - i.h));
}

float Panel::travel(const PanelItem& i) const { return rack() && is(i, "volume") ? 150 : column(now(), i).getHeight() - i.h; }

void Panel::paint(juce::Graphics& g) {
    if (rack()) return paintRack(g);  // which has its own scale
    g.addTransform(juce::AffineTransform::scale(float(getWidth()) / kWidth).translated(0, std::round(bar() * float(getWidth()) / kWidth)));
    g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
    if (!cut()) return paintDrawing(g);
    g.fillAll(kCases[skin_ == Skin::Indigo].back);
    {
        const juce::Graphics::ScopedSaveState whole(g);
        g.reduceClipRegion(0, 0, int(kWidth), int(now().cutTop));
        paintDrawing(g);
    }
    g.addTransform(juce::AffineTransform::translation(0, now().cutTop - now().cutEnd));
    g.reduceClipRegion(336, int(now().cutEnd), int(kWidth) - 336, int(kHeight - now().cutEnd));  // the drives, without the sliders' names
    paintDrawing(g);
}

void Panel::paintDrawing(juce::Graphics& g) {
    const Case& skin = kCases[skin_ == Skin::Indigo];
    const auto look = displayLook(screen_);
    g.fillAll(skin.back);
    g.setColour(skin.rim);
    g.fillRoundedRectangle(8, 8, 1184, 300, 6);
    g.setColour(skin.panel);
    g.fillRoundedRectangle(9, 9, 1182, 298, 5);
    g.setColour(skin.line);
    for (const auto [left, right] : kLines) {
        juce::Path line, tab;
        line.startNewSubPath(left + 3, kLineTop);
        line.lineTo(right - 8, kLineTop);
        line.quadraticTo(right, kLineTop, right, kLineTop + 8);
        line.lineTo(right, kLineEnd);
        g.strokePath(line, juce::PathStrokeType(1.5f));
        tab.addQuadrilateral(left + 4, kLineTop, left + 18, kLineTop, left + 14, kLineTop + 6, left, kLineTop + 6);
        g.fillPath(tab);
    }
    g.setColour(skin.letters);
    letters_->draw(g, "K2000", 28, 36, 24, false);
    letters_->draw(g, "Reborn", 92, 36, 24, false);
    if (os_.isNotEmpty()) {
        g.setColour(skin.second);
        g.setFont(letters_->regular(14));
        g.drawSingleLineText("OS v" + os_, 172, 36);
    }

    g.setColour(Colour(0xff08090a));
    g.fillRoundedRectangle(110, 50, 564, 168, 4);
    if (on_ && image_.isValid()) {
        g.drawImage(image_, display());
    } else {
        g.setColour(look.paper);
        g.fillRect(display());
        g.setColour(look.ink);
        g.setFont(letters_->regular(17));
        g.drawFittedText(message_, display().reduced(16).toNearestInt(), juce::Justification::centred, 5);
    }
    if (on_ && message_.isNotEmpty()) {
        g.setColour(Colour(0xffffc060));
        g.setFont(letters_->regular(14));
        g.drawFittedText(message_, 250, 9, 750, 32, juce::Justification::centredLeft, 2);
    }

    for (const auto& i : kItems) {
        const auto* b = button(i.id);
        if (isSlider(i) || isWheel(i)) {
            const auto c = column(now(), i);
            g.setColour(skin.slot);
            if (isWheel(i)) g.fillRoundedRectangle(c.expanded(3, 0), 8);
            else g.fillRoundedRectangle(c.withSizeKeepingCentre(6, c.getHeight()), 3);
            const auto h = handle(i);
            g.setColour(isWheel(i) ? skin.wheel : skin.slider);
            g.fillRoundedRectangle(h, 4);
            g.setColour(skin.mark);
            g.fillRect(h.withSizeKeepingCentre(h.getWidth() - 6, 1.5f));
            continue;
        }
        if (const int d = driveOf(i); d >= 0) {
            const auto& name = disks_[size_t(d)];
            g.setColour(skin.slot);
            g.fillRoundedRectangle(i.area(), 3);
            g.setColour(name.isEmpty() ? Colour(0xff6d737d) : skin.letters);
            g.setFont(letters_->regular(13));
            g.drawText(name.isEmpty() ? "Empty" : name, i.area().reduced(8, 0), juce::Justification::centredLeft);
            continue;
        }
        const bool down = b ? isDown(int(b->code)) : isSwitch(i) && parameter(i.id)->getValue() > .5f;
        drawKeycap(g, i.area(), down, skin.button);
        if (b && int(b->code) >> 3 == 8) {
            g.setColour(on_ && picture_.leds >> (int(b->code) & 7) & 1 ? Colour(0xffff4030) : Colour(0xff4a1712));
            g.fillEllipse(i.x + 45, i.y + 5, 8, 8);
        }
        const auto c = i.area().getCentre().translated(0, capShift(down));  // on the cap
        const int turn = is(i, "up") || is(i, "chan+") ? 0 : is(i, "right") ? 1 : is(i, "down") || is(i, "chan-") ? 2 : is(i, "left") ? 3 : -1;
        if (turn < 0) continue;
        const auto place = juce::AffineTransform::rotation(float(turn) * juce::MathConstants<float>::halfPi).translated(c);
        juce::Path arrow;
        g.setColour(skin.letters);
        if (is(i, "chan+") || is(i, "chan-")) {  // wide and hollow
            arrow.addTriangle(0, -4, 9, 4, -9, 4);
            g.strokePath(arrow, juce::PathStrokeType(1.4f), place);
        } else {
            arrow.addTriangle(0, -5, 5.5f, 4.5f, -5.5f, 4.5f);
            g.fillPath(arrow, place);
        }
    }
    g.setColour(midiLit_ ? Colour(0xffff4030) : Colour(0xff4a1712));  // as the mode buttons' lights
    g.fillEllipse(Rectangle<float>(8, 8).withCentre(now().midi));
    paintMeter(g);
    std::vector<Label> labels(std::begin(kLabels), std::end(kLabels));
    for (const auto& i : now().items)  // 1 to 9 where they are now, each with its letters
        if (i.id[0] >= '1' && i.id[0] <= '9' && !i.id[1]) {
            labels.push_back({i.id, i.x + i.w / 2, i.y + 13, Bold});
            labels.push_back({kPadLetters[i.id[0] - '1'], i.x + i.w / 2, i.y + 30, Second});
        }
    for (auto l : labels) {
        for (const auto& i : now().items)  // on a button it sits on its cap, and goes down with it
            if (driveOf(i) < 0 && !isSlider(i) && !isWheel(i) && i.area().contains(l.x, l.y - 4)) {
                const auto* b = button(i.id);
                l.y += capShift(b ? isDown(int(b->code)) : isSwitch(i) && parameter(i.id)->getValue() > .5f);
            }
        const juce::String words = juce::CharPointer_UTF8(l.text);
        g.setColour(l.kind == Second ? skin.second : skin.letters);
        if (l.kind == Main) {
            letters_->draw(g, words, l.x, l.y, 13);
            continue;
        }
        g.setFont(l.kind == Bold ? letters_->bold(13) : letters_->regular(11.5f));
        g.drawSingleLineText(words, juce::roundToInt(l.x), juce::roundToInt(l.y), juce::Justification::horizontallyCentred);
    }

    const auto disc = [&](Rectangle<float> r, Colour top, Colour bottom) {
        g.setGradientFill(juce::ColourGradient::vertical(top, r.getY(), bottom, r.getBottom()));
        g.fillEllipse(r);
    };
    disc(wheel(), Colour(0xff060708), Colour(0xff0e1013));                // its side
    disc(wheel().reduced(3), skin.ring, skin.ringEnd);
    disc(wheel().reduced(6.5f), Colour(0xff1d2024), Colour(0xff131518));  // the face
    const auto dimple = Rectangle<float>(33, 33).withCentre(wheel().getCentre().getPointOnCircumference(28, dial_));
    disc(dimple, skin.dimple, skin.dimpleEnd);
    disc(dimple.reduced(1.2f), skin.hollow, skin.hollowEnd);  // with the light from above

    paintKeys(g, now(), key_);
    paintLearning(g);
}

void Panel::paintLearning(juce::Graphics& g) {
    if (const auto& target = processor_.learn().learning(); target.isNotEmpty()) {
        g.setColour(Colour(0xffffc83c));
        if (target == "dial") g.drawEllipse(now().wheel.expanded(3), 2);
        for (const auto& i : now().items)
            if (targetOf(i) == target) is(i, "volume") && rack() ? g.drawEllipse(i.area().expanded(3), 2) : g.drawRoundedRectangle((isSlider(i) || isWheel(i) ? handle(i) : i.area()).expanded(2.5f), 5, 2);
    }
}

void Panel::resized() {
    const auto scale = juce::AffineTransform::scale(float(getWidth()) / kWidth);
    settings_.setBounds(0, 0, int(kWidth), int(kHeight + bar()));
    top_.setBounds(0, 0, TopBar::kWidth, TopBar::kHeight);
    browser_.setBounds(0, TopBar::kHeight, BrowserPage::kWidth, std::min(BrowserPage::kHeight, int(now().cutTop) + 4));  // down to the keyboard, or to the drives
    editor_.setTopLeftPosition(0, TopBar::kHeight);
    channels_.setBounds(0, 0, int(kWidth), juce::roundToInt(height()));
    card_.setBounds(channels_.getBounds());
    for (juce::Component* c : {(juce::Component*)&settings_, (juce::Component*)&top_, (juce::Component*)&browser_, (juce::Component*)&editor_, (juce::Component*)&channels_, (juce::Component*)&card_})
        c->setTransform(scale);
}

void Panel::playKey(juce::Point<float> p) {
    const int key = keyAt(now(), p);
    if (key < 0 || key == key_) return;  // past the end of the keyboard the last one stays held
    if (key_ >= 0) post({k2::app::PanelEvent::Key, uint8_t(key_), 0});
    key_ = key;
    const auto r = keyArea(now(), key);
    post({k2::app::PanelEvent::Key, uint8_t(key), int16_t(juce::jlimit(1, 127, 1 + int(127 * (p.y - r.getY()) / r.getHeight())))});
    redraw(now().keys);
}

void Panel::release() {
    if (code_ >= 0) post({k2::app::PanelEvent::Button, uint8_t(code_), 0});
    if (key_ >= 0) post({k2::app::PanelEvent::Key, uint8_t(key_), 0});
    if (held_) {
        const auto id = held_->paramID;
        if (id == "pressure" && key_ >= 0) held_->setValueNotifyingHost(from_);
        if (id == "pitchWheel") held_->setValueNotifyingHost(.5f);
        if (id.startsWith("footSwitch")) held_->setValueNotifyingHost(0);
        held_->endChangeGesture();
    }
    code_ = key_ = -1;
    held_ = nullptr;
    turning_ = false;
    pressed_.clear();
    repaint();
}

void Panel::mouseDown(const juce::MouseEvent& e) {
    if (covered(e.getPosition())) return;
    release();  // of a second mouse button
    endFind();
    freshName_ = false;  // the cursor may go elsewhere
    grabKeyboardFocus();
    const auto p = uncut(at(e));
    if (e.mods.isPopupMenu()) {
        if (auto menu = menuAt(p); menu.getNumItems()) menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(juce::Rectangle<int>(e.getScreenX(), e.getScreenY(), 1, 1)).withDeletionCheck(*this));
        return;
    }
    if (now().wheel.contains(p)) {
        turning_ = true;
        angle_ = now().wheel.getCentre().getAngleToPoint(p);
        turned_ = 0;
        return;
    }
    if (now().keys.contains(p)) {
        fromY_ = p.y;
        return playKey(p);
    }
    const PanelItem* hit = itemAt(now(), p);
    for (const auto& i : now().items)
        if ((isSlider(i) || isWheel(i)) && column(now(), i).contains(p)) hit = &i;
    if (!hit) return;
    if (is(*hit, "settings")) {
        settings_.open();
    } else if (is(*hit, "hideKeyboard")) {
        auto& s = processor_.settings();
        processor_.reloadSettings();
        s.setValue("hideKeyboard", hidden_ = !hidden_);
        fit(getWidth());
    } else if (const int d = driveOf(*hit); d >= 0) {
        diskMenu(*hit, k2::Drive(d));
    } else if (const auto* b = button(hit->id)) {
        code_ = int(b->code);
        pressed_.push_back(code_);
        post({k2::app::PanelEvent::Button, uint8_t(code_), 1});
        redraw(now().buttons);
    } else if (auto* parameterHit = parameter(hit->id)) {
        parameterHit->beginChangeGesture();
        held_ = parameterHit;
        if (isSwitch(*hit)) held_->setValueNotifyingHost(1);
        from_ = held_->getValue();
        fromY_ = p.y;
    }
}

void Panel::mouseDrag(const juce::MouseEvent& e) {
    const auto p = at(e);
    if (key_ >= 0) {
        playKey({p.x, juce::jlimit(now().keys.getY(), now().keys.getBottom() - 1, p.y)});
        if (!held_ && p.y > fromY_ + kPress) {
            held_ = parameter("pressure");
            held_->beginChangeGesture();
            from_ = held_->getValue();
        }
        if (held_) held_->setValueNotifyingHost(juce::jlimit(from_, 1.f, from_ + (1 - from_) * (p.y - fromY_ - kPress) / kPressed));
        return;
    }
    if (turning_) {
        const float angle = now().wheel.getCentre().getAngleToPoint(p), pi = juce::MathConstants<float>::pi;
        const float moved = std::remainder(angle - angle_, 2 * pi);
        angle_ = angle;
        turned_ += moved;
        dial_ += moved;
        constexpr float click = juce::MathConstants<float>::twoPi / 36;  // the real wheel has 36 in a turn
        const int clicks = int(turned_ / click + (turned_ > 0 ? .01f : -.01f));
        turned_ -= float(clicks) * click;
        if (clicks) post({k2::app::PanelEvent::Wheel, 0, int16_t(clicks)});
        return redraw(now().wheel);
    }
    if (!held_ || held_->paramID.startsWith("footSwitch")) return;
    for (const auto& i : now().items)
        if (held_->paramID == i.id) held_->setValueNotifyingHost(juce::jlimit(0.f, 1.f, from_ + (fromY_ - p.y) / travel(i)));
}

void Panel::mouseUp(const juce::MouseEvent&) { release(); }

void Panel::mouseMove(const juce::MouseEvent& e) {
    const auto* hit = rack() && !covered(e.getPosition()) ? itemAt(now(), uncut(at(e))) : nullptr;
    point(hit ? driveOf(*hit) : -1);
}

void Panel::point(int drive) {
    if (std::exchange(over_, drive) != drive) redraw(now().disks);
}

void Panel::openPage(TopBar::Page page) {
    top_.setPage(page);
    const auto shown = browser_.isVisible() ? TopBar::Browser : editor_.isVisible() ? TopBar::Editor : TopBar::Main;
    if (page == shown) return;
    release();
    releaseTyped();
    endFind();
    if (shown == TopBar::Browser) browser_.setVisible(false);
    if (shown == TopBar::Editor) editor_.close();
    if (page == TopBar::Browser) {
        if (int channel = 0, program = 0; processor_.patches().now(channel, program)) browser_.show(program);
        browser_.open();
    }
    if (page == TopBar::Editor) editor_.open();
    fit(getWidth());  // the editor needs the whole height
    if (page == TopBar::Main && isShowing()) grabKeyboardFocus();
}

bool Panel::keyPressed(const juce::KeyPress& k) {
    using Key = juce::KeyPress;
    using B = k2::Button;
    if (settings_.isVisible()) return false;
    if (card_.isVisible()) return card_.keyPressed(k);
    if (k.isKeyCode(Key::F2Key) && on_) {
        endFind();
        return top_.startRename(), true;
    }
    if (browser_.isVisible()) return browser_.keyPressed(k);
    if (processor_.learn().learning().isNotEmpty() && k.isKeyCode(Key::escapeKey)) return processor_.learn().stop(), true;
    if (editor_.isVisible()) return false;
    const auto mods = k.getModifiers();
    if (mods.isCtrlDown() || mods.isAltDown() || mods.isCommandDown()) return false;  // the DAW's
    const int key = k.getKeyCode();
    if (naming()) {
        if (typeName(k)) return true;
    } else if (typeFind(k)) {
        return true;
    } else if (line(3).find("before exiting?") != std::string::npos && (key == Key::returnKey || key == Key::escapeKey)) {
        tap(key == Key::returnKey ? B::Soft5 : B::Soft4);  // Yes, or Cancel
        return true;
    }
    static const std::pair<int, B> keys[] = {
        {Key::upKey, B::Minus}, {Key::downKey, B::Plus}, {Key::leftKey, B::Left}, {Key::rightKey, B::Right},
        {Key::returnKey, B::Enter}, {Key::escapeKey, B::Cancel}, {Key::backspaceKey, B::Clear}, {Key::numberPadDecimalPoint, B::Clear}, {Key::numberPadDelete, B::Clear},
        {Key::numberPadAdd, B::Plus}, {Key::numberPadSubtract, B::Minus}, {Key::numberPadMultiply, B::PlusMinus}, {Key::numberPadDivide, B::PlusMinus},
        {Key::numberPad0, B::Digit0}, {Key::numberPad1, B::Digit1}, {Key::numberPad2, B::Digit2}, {Key::numberPad3, B::Digit3}, {Key::numberPad4, B::Digit4},
        {Key::numberPad5, B::Digit5}, {Key::numberPad6, B::Digit6}, {Key::numberPad7, B::Digit7}, {Key::numberPad8, B::Digit8}, {Key::numberPad9, B::Digit9}};
    int code = key >= '0' && key <= '9' && !mods.isShiftDown() ? key - '0' : -1;
    for (const auto& [from, to] : keys)
        if (key == from) code = int(to);
    if (code < 0) return false;
    for (const auto& held : typed_)
        if (held.first == key) return true;  // the computer repeats it; the K2000 does so by itself
    if (key == Key::upKey || key == Key::downKey)  // the other arrow is let go first: plus and minus together are another button
        for (size_t i = typed_.size(); i-- > 0;)
            if (typed_[i].first == (key == Key::upKey ? Key::downKey : Key::upKey)) {
                post({k2::app::PanelEvent::Button, uint8_t(typed_[i].second), 0});
                typed_.erase(typed_.begin() + std::ptrdiff_t(i));
            }
    typed_.push_back({key, code});
    post({k2::app::PanelEvent::Button, uint8_t(code), 1});
    redraw(now().buttons);
    return true;
}

void Panel::tap(k2::Button b) {
    for (int down : {1, 0}) post({k2::app::PanelEvent::Button, uint8_t(b), int16_t(down)});
}

bool Panel::asksWhere() const {
    const auto s = line(3);
    return starts(s, "Save ") && s.find(" as: ID#") != std::string::npos;
}

bool Panel::naming() const { return line(3).find("Name:") != std::string::npos && starts(line(7), "Delete Insert"); }

// A letter goes in by write(): the synth's own Insert makes room, the Alpha Wheel goes from the space to it in the order of ASCII, up to z, and the
// cursor goes on. The OS takes all of that within some milliseconds.
bool Panel::typeName(const juce::KeyPress& k) {
    using Key = juce::KeyPress;
    using B = k2::Button;
    const int key = k.getKeyCode();
    if (!wasNaming_) wasNaming_ = freshName_ = true;
    const bool fresh = std::exchange(freshName_, false);
    const auto clear = [this] {
        for (int i = 0; i < 16; ++i) tap(B::Soft1);
    };
    if (key == Key::returnKey) return tap(B::Soft5), true;
    if (key == Key::escapeKey) return tap(B::Soft6), true;
    if (key == Key::leftKey) return tap(B::Left), true;
    if (key == Key::rightKey) return tap(B::Right), true;
    if (key == Key::homeKey || key == Key::endKey) {
        for (int i = 0; i < 16; ++i) tap(key == Key::homeKey ? B::Left : B::Right);
        return true;
    }
    if (key == Key::deleteKey || key == Key::backspaceKey) {
        if (fresh) return clear(), true;
        if (key == Key::backspaceKey) tap(B::Left);
        return tap(B::Soft1), true;
    }
    auto c = k.getTextCharacter();
    if (key >= Key::numberPad0 && key <= Key::numberPad9) c = juce::juce_wchar('0' + key - Key::numberPad0);
    if (c < ' ') return false;
    if (c > 'z') return true;  // the K2000 has no more
    if (fresh) clear();
    else if (const auto name = line(3); name.size() > 31 && name[31] != ' ') return true;  // full
    write(c);
    return true;
}

void Panel::write(juce::juce_wchar c) {
    tap(k2::Button::Soft2);
    if (c > ' ') post({k2::app::PanelEvent::Wheel, 0, int16_t(c - ' ')});
    tap(k2::Button::Right);
}

bool Panel::typeFind(const juce::KeyPress& k) {
    using Key = juce::KeyPress;
    const int key = k.getKeyCode();
    const bool finding = find_.isNotEmpty();
    if (!on_ || (!finding && !juce::CharacterFunctions::isLetter(k.getTextCharacter()))) return false;
    if (!starts(line(0), "ProgramMode")) return false;
    findAt_ = juce::Time::getMillisecondCounter();
    if (finding && (key == Key::returnKey || key == Key::escapeKey)) return endFind(), true;
    if (finding && (key == Key::upKey || key == Key::downKey)) {
        if (const int n = int(found_.size())) at_ = (at_ + (key == Key::downKey ? 1 : n - 1)) % n;
        return find(), true;
    }
    if (finding && key == Key::backspaceKey) {
        find_ = find_.dropLastCharacters(1);
    } else {
        const auto c = k.getTextCharacter();
        if (c < ' ' || c > '~') return false;
        find_ << c;
    }
    found_.clear();
    at_ = 0;
    if (find_.isEmpty()) return endFind(), true;
    const auto& all = processor_.patches().all();
    for (const int rank : {0, 1, 2})  // at the start of the name, of a word in it, anywhere
        for (const auto& p : all) {
            const int i = p.name.indexOfIgnoreCase(find_);
            if (i >= 0 && rank == (i == 0 ? 0 : (" " + p.name).containsIgnoreCase(" " + find_) ? 1 : 2)) found_.push_back(p.id);
        }
    return find(), true;
}

void Panel::find() {
    if (!found_.empty()) processor_.patches().choose(found_[size_t(at_)]);
    top_.setFind(find_, found_.empty() ? juce::String("no patch") : juce::String(at_ + 1) + " of " + juce::String(found_.size()) + (found_.size() > 1 ? "   Up/Down: next" : ""));
}

void Panel::endFind() {
    find_ = {};
    found_.clear();
    top_.setFind({}, {});
}

bool Panel::keyStateChanged(bool) {
    bool any = false;
    for (size_t i = typed_.size(); i-- > 0;) {
        if (juce::KeyPress::isKeyCurrentlyDown(typed_[i].first)) continue;
        post({k2::app::PanelEvent::Button, uint8_t(typed_[i].second), 0});
        typed_.erase(typed_.begin() + std::ptrdiff_t(i));
        any = true;
    }
    if (any) redraw(now().buttons);
    return any;
}

void Panel::releaseTyped() {
    for (const auto& held : typed_) post({k2::app::PanelEvent::Button, uint8_t(held.second), 0});
    if (!typed_.empty()) redraw(now().buttons);
    typed_.clear();
}

void Panel::tell(const juce::String& text) {
    if (text.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "K2000 Reborn", text, {}, this);
}

void Panel::choose(const juce::String& title, const juce::String& pattern, int mode, std::function<bool(const juce::Array<juce::File>&, juce::String&)> use) {
    auto& s = processor_.settings();
    chooser_ = std::make_unique<juce::FileChooser>(title, juce::File(s.getValue("diskFolder", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getFullPathName())), pattern);
    chooser_->launchAsync(mode, [this, use = std::move(use)](const juce::FileChooser& c) {
        const auto files = c.getResults();
        if (files.isEmpty()) return;
        auto& settings = processor_.settings();
        processor_.reloadSettings();
        settings.setValue("diskFolder", files[0].getParentDirectory().getFullPathName());
        juce::String err;
        use(files, err);
        tell(err);
    });
}

void Panel::diskMenu(const PanelItem& item, k2::Drive d) {
    using Browser = juce::FileBrowserComponent;
    using Files = juce::Array<juce::File>;
    auto& drives = processor_.drives();
    const bool floppy = d == k2::Drive::Floppy;
    juce::PopupMenu menu;
    menu.addItem(floppy ? "Open a floppy image..." : "Open a hard disk or CD image...", [this, d, &drives] {
        choose("Open a disk image", "*", Browser::openMode | Browser::canSelectFiles, [d, &drives](const Files& f, juce::String& err) { return drives.insert(d, f[0], err); });
    });
    if (d == k2::Drive::Scsi1)
        menu.addItem("Open K2000 files...", [this, &drives] {
            choose("Open K2000 files", "*.krz;*.k25;*.k26;*.mid;*.wav;*.aif;*.aiff;*.KRZ;*.K25;*.K26;*.MID;*.WAV;*.AIF", Browser::openMode | Browser::canSelectFiles | Browser::canSelectMultipleItems,
                   [&drives](const Files& f, juce::String& err) { return drives.insertFiles(f, err); });
        });
    menu.addItem(floppy ? "New floppy..." : "New hard disk (32 MB)...", [this, d, &drives] {
        choose("Name of the new disk image", "*.img", Browser::saveMode | Browser::canSelectFiles, [d, &drives](const Files& f, juce::String& err) {
            return drives.createEmpty(d, f[0].getFileExtension().isEmpty() ? f[0].withFileExtension("img") : f[0], err);
        });
    });
    menu.addSeparator();
    menu.addItem("Eject", drives.text(d).isNotEmpty() || drives.problem().isNotEmpty(), false, [this, d, &drives] {
        juce::String err;
        if (!drives.eject(d, err)) tell(err);
    });
    const auto area = onScreen(item.area()).getSmallestIntegerContainer();
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withTargetScreenArea(localAreaToGlobal(area)).withDeletionCheck(*this));
}

// On a drive: into that one. Elsewhere it goes by what it is.
void Panel::filesDropped(const juce::StringArray& names, int x, int y) {
    juce::Array<juce::File> files;
    for (const auto& n : names) files.add(juce::File(n));
    const PanelItem* hit = covered({x, y}) ? nullptr : itemAt(now(), uncut(juce::Point<int>(x, y).toFloat() / (float(getWidth()) / kWidth) - juce::Point<float>(0, bar())));
    const int d = hit ? driveOf(*hit) : -1;
    auto& drives = processor_.drives();
    juce::String err;
    if (d >= 0 && files.size() == 1 && !files[0].isDirectory() && !Drives::isK2000File(files[0])) drives.insert(k2::Drive(d), files[0], err);
    else drives.drop(files, err);
    tell(err);
}

// Over the wheel or the display: one click a notch, down for the next program, as in any list. A touchpad's small steps are added up.
void Panel::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    if (covered(e.getPosition())) return;  // it comes here from the pages too, when they have no use for it
    const auto p = at(e);
    if (const auto& volume = itemOf(now(), "volume"); rack() && volume.area().contains(p)) {
        auto* v = parameter("volume");
        v->beginChangeGesture();
        v->setValueNotifyingHost(juce::jlimit(0.f, 1.f, v->getValue() + w.deltaY * .1f));
        v->endChangeGesture();
        return;
    }
    if (!now().wheel.contains(p) && !now().display.contains(p)) return;
    int clicks = w.deltaY > 0 ? -1 : w.deltaY < 0 ? 1 : 0;
    if (w.isSmooth) {
        turned_ -= w.deltaY * 10;
        clicks = int(turned_);
        turned_ -= float(clicks);
    }
    if (!clicks) return;
    post({k2::app::PanelEvent::Wheel, 0, int16_t(clicks)});
    dial_ += float(clicks) * juce::MathConstants<float>::twoPi / 36;
    redraw(now().wheel);
}
