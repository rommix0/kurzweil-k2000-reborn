#pragma once
// The pages over the panel: the settings (the ROM folder, the machine's memory, licence) and the program view.
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

#include "Lettering.h"

class K2Processor;

struct PageLook : juce::LookAndFeel_V4 {
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return letters->slanted(15); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return letters->slanted(15); }
    juce::Font getPopupMenuFont() override { return letters->slanted(15); }
    juce::SharedResourcePointer<Lettering> letters;
};

class SettingsPage : public juce::Component {
public:
    explicit SettingsPage(K2Processor&);
    ~SettingsPage() override;
    void open();
    std::function<void()> onVisibility;
    void visibilityChanged() override { if (onVisibility) onVisibility(); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}  // else the panel below gets it

private:
    void showChoices();
    juce::String version() const;  // of the OS running, without its setup ROM: "3.87C"
    juce::String choose(const juce::String& version) const;  // its OS with the setup ROM now used, else the first there; empty: none
    void chooseFolder();
    PageLook look_;
    K2Processor& processor_;
    juce::TextButton folder_{"Choose the ROM folder..."}, restart_{"Restart machine"}, erase_{"Erase memory..."}, close_{"Close"};
    juce::ComboBox versions_;  // k2::app::kEngines
    static constexpr const char* kSetups[] = {"VX", "1.0", "1.2TS", "6.0", "4.0", "3.0"};  // as in the names of kOsVersions
    std::array<juce::TextButton, 6> setups_;  // on the OS that versions_ shows
    std::array<juce::TextButton, 2> looks_;   // of the display: light, dark
    std::array<juce::TextButton, 2> colours_;  // of the case: black, indigo
    std::array<juce::TextButton, 4> boosts_;  // as the parameter's choices
    std::unique_ptr<juce::FileChooser> chooser_;
    juce::String error_;
};

// Read only: the program selected on the Program page, as the OS sends it over SysEx, asked again a second after each answer.
class ProgramPage : public juce::Component, private juce::Timer {
public:
    explicit ProgramPage(K2Processor&);
    ~ProgramPage() override;
    std::function<void()> onVisibility;
    void visibilityChanged() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}
    juce::String text() const { return view_.getText(); }
    void timerCallback() override;  // 10 times a second while shown

private:
    void ask();
    PageLook look_;
    K2Processor& processor_;
    juce::TextEditor view_;
    juce::TextButton close_{"Close"};
    bool asking_ = false;
    juce::uint32 since_ = 0;  // of the question, or of the answer
};
