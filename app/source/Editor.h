#pragma once
// The editor: all parameters of the program that the panel plays, on three pages, as knobs, menus, switches and envelopes that
// can be drawn. What it changes is heard at once (ProgramEdit.h).
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "FlatButton.h"
#include "ProgramEdit.h"

class EditorPage : public juce::Component, private juce::ChangeListener {
public:
    static constexpr int kWidth = 1200, kHeight = 560;
    explicit EditorPage(K2Processor&);
    ~EditorPage() override;
    void open();
    void close();
    std::function<void(int key, int velocity)> onKey;  // of the small keyboard at the bottom; 0: up
    std::function<void()> onClose;
    std::function<void(const juce::String& target, const juce::String& name, juce::PopupMenu first)> onLearn;  // the right mouse button
    void turn(const juce::String& key, int value);  // by a learned controller, 0 to 127, when this page is open

    enum Tab { Sound, Layer, Whole };
    void choose(Tab, int layer);
    void update();  // after a change; the message loop does it too
    juce::Component* control(const juce::String& title) const;  // for the checks: the first one with that title
    int lowest() const { return lowest_; }  // where the controls end, for the checks
    void paint(juce::Graphics&) override;
    bool keyPressed(const juce::KeyPress&) override;
    std::function<void()> onSave, onSaveAs, onRename;  // over the program itself, where the user wants, and a new name
    juce::PopupMenu typeMenu();  // what kind of sound the program is
    juce::Component& type();
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}  // the panel is not there now

    struct Item {  // one parameter, and where it is
        const k2::app::Field* field = nullptr;
        int layer = 0, block = 0;
        juce::String label;  // instead of the field's
    };

private:
    class Control;
    class Knob;
    class Pick;
    class Switch;
    class Envelope;
    class Section;
    class Layers;
    class Chain;
    class Keys;
    class Type;
    struct Spec;

    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void rebuild();
    juce::String shape() const;  // what the page has on it, so that it is made anew only when that changes
    void addSection(Spec spec, juce::Rectangle<int>& column);
    std::vector<Item> items(k2::app::Group g, int layer, int block = 0) const;
    int value(const Item&) const;
    void set(const Item&, int v, int gesture = 0);
    void edit(const std::function<void(k2::app::Program&)>&, int gesture = 0);
    juce::String valueText(const Item&, int v) const;
    juce::PopupMenu menu(const Item&) const;
    void step(const Item&, int by);
    std::vector<int> choices(const Item&) const;  // of a menu, in its order
    juce::String keyOf(const Item&) const;        // for MIDI learn: the parameter, of whatever layer is chosen
    Item itemOf(const juce::String& key) const;   // no field: not in this program
    void learn(const Item&, juce::PopupMenu first = {});
    std::map<juce::String, std::pair<int, juce::uint32>> gestures_;  // one turn of a controller is one step for undo

    K2Processor& processor_;
    ProgramEdit& edit_;
    juce::SharedResourcePointer<Lettering> letters_;
    FlatButton sound_{"Sound", FlatButton::Tab}, layerPage_{"Layer setup", FlatButton::Tab}, whole_{"Program & effects", FlatButton::Tab},
        undo_{"Undo", FlatButton::Word}, redo_{"Redo", FlatButton::Word}, back_{"Revert", FlatButton::Word}, rename_{"Rename", FlatButton::Word}, save_{"Save", FlatButton::Word}, saveAs_{"Save as...", FlatButton::Word}, close_{"Close", FlatButton::Word};
    Tab tab_ = Sound;
    int layer_ = 0, block_ = 1, inputs_ = 0, env_ = 0, control_ = 0, lfo_ = 0, asr_ = 0, fun_ = 0, output_ = 0;
    juce::String built_;
    int lowest_ = 0;
    std::vector<std::unique_ptr<Section>> sections_;
    std::unique_ptr<Layers> layers_;
    std::unique_ptr<Keys> keys_;
    std::unique_ptr<Type> type_;
};
