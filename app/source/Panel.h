#pragma once
// The front panel, drawn 1200 x 560 as in docs/2026-12-24-panel.svg and scaled to the window, with James Whittaker's bar above it.
#include <algorithm>
#include <functional>
#include <vector>

#include "Browser.h"
#include "Card.h"
#include "Editor.h"
#include "Processor.h"
#include "Settings.h"
#include "k2/buttons.h"

struct PanelItem {
    const char* id;  // a name of src/k2/buttons.h, a parameter, "settings", or a drive
    float x, y, w, h;
    juce::Rectangle<float> area() const { return {x, y, w, h}; }
};

// Where everything is, for each of the three drawings: the K2000 Reborn one (black or indigo), and the two racks.
struct PanelLayout {
    std::vector<PanelItem> items;
    juce::Rectangle<float> display, keys, wheel, meter;
    juce::Point<float> midi;  // the light for incoming MIDI
    float light;              // the radius of the lights
    float blackKeys;                                     // their length
    float sliderTop, sliderEnd, travelTop, travelEnd;    // of the sliders, and the wheels
    float cutTop, cutEnd;                                // the strip that goes with the keyboard; what is below it moves up
    juce::Rectangle<float> leds, buttons, sliders, disks;  // what is drawn again together
};

class Panel : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    static constexpr float kWidth = 1200, kHeight = 560;
    explicit Panel(K2Processor&);
    ~Panel() override;

    static const PanelLayout& layout(Skin = Skin::Black, bool flipped = false);  // flipped: 7 8 9 on top, as on a computer
    static const std::vector<PanelItem>& items() { return layout().items; }
    static juce::Rectangle<float> display() { return layout().display; }
    static juce::Rectangle<float> keys() { return layout().keys; }
    static juce::Rectangle<float> wheel() { return layout().wheel; }
    std::function<void(const k2::app::PanelEvent&)> post;  // to the engine; the checks listen here
    static constexpr float kBar = TopBar::kHeight;  // above the panel; the coordinates of the drawing start below it
    static float bar() { return kBar; }
    SettingsPage& settingsPage() { return settings_; }
    BrowserPage& browserPage() { return browser_; }
    EditorPage& editorPage() { return editor_; }
    TopBar& topBar() { return top_; }
    ChannelList& channels() { return channels_; }
    Card& card() { return card_; }
    // The menu of the right mouse button: learn and forget, under what else there is for that control.
    juce::PopupMenu learnMenu(const juce::String& target, const juce::String& name, juce::PopupMenu first = {});
    juce::PopupMenu menuAt(juce::Point<float>);  // of the control there, in the drawing; empty: none
    void openPage(TopBar::Page);
    void timerCallback() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { point(-1); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    // The computer's Down and Up arrows hold the panel's plus and minus: in Program mode, the next or previous program.
    // Left and right, the digits with or without the number pad, Enter, Esc (Cancel), Backspace (CLR) are the panel's too.
    // Letters find a program by name. On a naming page of the synth everything is typed into it; F2 goes to that page.
    bool keyPressed(const juce::KeyPress&) override;
    bool keyStateChanged(bool isKeyDown) override;
    void focusLost(FocusChangeType) override { releaseTyped(); }
    bool isInterestedInFileDrag(const juce::StringArray&) override { return true; }
    void filesDropped(const juce::StringArray&, int x, int y) override;

private:
    const PanelLayout& now() const { return layout(skin_, flipped_); }
    // Without the keyboard a strip of the drawing is left out. It is as high in all drawings, so the window is the same.
    bool cut() const { return hidden_ && !settings_.isVisible() && !editor_.isVisible(); }  // the pages need the whole height
    float height() const { return bar() + (cut() ? kHeight - (now().cutEnd - now().cutTop) : kHeight); }
    void fit(int width);  // the window's shape to that
    juce::Point<float> at(const juce::MouseEvent& e) const { return e.position / (float(getWidth()) / kWidth) - juce::Point<float>(0, bar()); }
    juce::Point<float> uncut(juce::Point<float> p) const { return cut() && p.y >= now().cutTop ? p.translated(0, now().cutEnd - now().cutTop) : p; }
    juce::Rectangle<float> onScreen(juce::Rectangle<float> r) const {
        return (cut() && r.getY() >= now().cutEnd ? r.translated(0, now().cutTop - now().cutEnd) : r).translated(0, bar()) * (float(getWidth()) / kWidth);
    }
    void paintDrawing(juce::Graphics&);
    bool rack() const { return skin_ >= Skin::K2500; }
    void paintRack(juce::Graphics&);      // RackSkins.cpp, as all down to updateLights
    void paintMeter(juce::Graphics&);
    void paintMidiLight(juce::Graphics&);
    void paintLearning(juce::Graphics&);  // round the control that waits for a controller
    static float dialAtFirst(Skin);
    void paintDrives(juce::Graphics&);    // the three boxes in the floppy drive's case
    void point(int drive);                // the mouse is over it; -1: none
    void updateLights();                  // the meter
    float travel(const PanelItem&) const;  // how far the mouse goes from one end to the other
    juce::Rectangle<float> handle(const PanelItem&) const;  // where the slider or wheel is now
    juce::RangedAudioParameter* parameter(const juce::String& id) const { return processor_.params().getParameter(id); }
    void redraw(juce::Rectangle<float>);
    void playKey(juce::Point<float>);  // the key under the mouse, if there is one
    void release();
    void diskMenu(const PanelItem&, k2::Drive);
    void choose(const juce::String& title, const juce::String& pattern, int flags, std::function<bool(const juce::Array<juce::File>&, juce::String&)>);
    void tell(const juce::String& text);
    std::string line(int row) const;  // of the display, as text

    // All below is James Whittaker's: what the bar shows, and what it does by pressing the synth's buttons.
    enum class Mode { Fine, Learning, Editing, OtherChannel, Setup } mode_ = Mode::Fine;
    void watch(int channel, int program);
    void putRight();
    juce::String learningShown_;
    juce::String said_;  // a word for a few seconds
    juce::uint32 saidAt_ = 0;
    void say(const juce::String& text);
    int ticks_ = 0;

    // What takes several buttons of the synth, pressed one by one, each time with a look at what came of it.
    enum class Goal { None, LeaveEditor, Programs, Channel, Store, StoreOther, Number } goal_ = Goal::None;
    int aim_ = 0;                               // the channel, or the number to save to
    int presses_ = 0, holds_ = -1, pause_ = 0, steady_ = 0;  // how many are left, the button that is down, the rounds to wait and that it stays so
    std::string seen_, read_;                   // the display and the channel before the last press, and a round ago
    void go(Goal, int aim = 0);
    void work();
    void goToChannel(int channel);
    void openChannels();

    // Typing:
    void tap(k2::Button);
    bool naming() const;         // a naming page is open
    bool typeName(const juce::KeyPress&);
    void write(juce::juce_wchar);                // one letter of it
    bool asksWhere() const;                      // the question where to save it is on the display
    bool freshName_ = false, wasNaming_ = false;  // nothing typed yet: the first key replaces the old name

    // Saving, from any page. What is open in the synth's own editor goes its way, by its questions; all else by SysEx (ProgramEdit.h).
    void store(int id = 0, const juce::String& name = {});  // 0, no name: as they are
    void saveAs(const juce::String& heading, const juce::String& name, int id);
    void askInstead();  // the synth's questions on a card, while its display can't be seen
    void look(int program);  // at the display, for names that the list does not have yet
    juce::String storeName_, noteSeen_;
    int cardOf_ = 0;            // the program that the card is about
    bool storing_ = false;      // it has been told where to
    int storeOf_ = 0;           // the program that played when it began
    bool stay_ = false;         // in the synth's own editor, by its Save button instead of Exit
    std::string titleBefore_, softBefore_;  // and where the user was there: the OS opens it anew
    std::string edits_;         // which of the synth's own editors is open, or asks something: "EditProg", "EditKeyMap"... or none
    bool panelChanged_ = false; // and that it has something to save
    void seeEditor(const std::string& title);
    bool editsProgram(const std::string& question, int program) const;
    bool instead_ = false;      // the card stands for such a question
    int quiet_ = 0;             // rounds until the next card: the synth is at the answer
    std::string row_, title_;   // of the display, a look ago
    bool sawPrograms_ = false, touched_ = false;  // it has been on a page that can change what there is
    bool covered(juce::Point<int>) const;  // another page is over that point of the panel, or a question over all
    bool typeFind(const juce::KeyPress&);
    void find();                 // the programs with find_ in their name, and the first of them
    void endFind();
    juce::String find_;
    std::vector<int> found_;
    int at_ = 0;                 // in found_
    juce::uint32 findAt_ = 0;

    K2Processor& processor_;
    juce::SharedResourcePointer<Lettering> letters_;
    TopBar top_;
    BrowserPage browser_;
    EditorPage editor_;
    ChannelList channels_;
    Card card_;
    SettingsPage settings_;  // over all of it
    k2::app::Picture picture_;
    juce::Image image_;
    Screen screen_ = Screen::Light;
    Skin skin_ = Skin::Black;
    bool flipped_ = false;   // the number pad
    juce::Image face_;       // of a rack, all that never changes, in the window's size
    juce::Image dimple_;     // and the wheel's, which goes round but is lit from above all the same
    int over_ = -1;          // the drive under the mouse
    bool hidden_ = false;  // the keyboard, with the sliders, wheels and pedals
    juce::String message_;
    bool on_ = false;  // there is an engine
    juce::String os_;
    std::array<juce::String, 3> disks_;  // as the slots show them
    std::unique_ptr<juce::FileChooser> chooser_;
    std::array<float, 9> shown_{};  // of the parameters

    // What the mouse holds:
    std::vector<int> pressed_;  // codes of the buttons drawn as pressed
    std::vector<std::pair<int, int>> typed_;  // keys of the computer that are down, and the button of each
    bool isDown(int code) const {
        return std::find(pressed_.begin(), pressed_.end(), code) != pressed_.end() ||
               std::any_of(typed_.begin(), typed_.end(), [code](const auto& k) { return k.second == code; });
    }
    void releaseTyped();
    int code_ = -1;             // the button's code, or the pair's
    int key_ = -1;
    juce::RangedAudioParameter* held_ = nullptr;
    float from_ = 0, fromY_ = 0;  // of a key too: what the pressure was, and where it was struck
    bool turning_ = false;
    float angle_ = 0, turned_ = 0, dial_ = 2.4f;  // the wheel: of the mouse, not yet sent, as drawn
    bool focused_ = false;  // once shown, the panel takes the keyboard
    uint32_t midiSeen_ = 0;  // processor_.midiIn() when last looked at
    int midiLit_ = 0;        // timer ticks the MIDI light stays on
    std::array<float, 2> level_{-100, -100};  // dB
    std::array<int, 2> bars_{};
};
