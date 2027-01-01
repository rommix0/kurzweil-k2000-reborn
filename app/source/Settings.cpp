#include "Settings.h"

#include "Processor.h"
#include "app/program_view.h"
#include "app/rom_id.h"

SettingsPage::SettingsPage(K2Processor& p) : processor_(p) {
    setLookAndFeel(&look_);
    for (auto* b : {&folder_, &restart_, &erase_, &close_}) addAndMakeVisible(b);
    folder_.onClick = [this] { chooseFolder(); };
    restart_.onClick = [this] {
        processor_.restartMachine();
        setVisible(false);
    };
    erase_.onClick = [this] {
        const juce::Component::SafePointer<SettingsPage> self(this);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::WarningIcon, "Erase memory",
                                           "Your own programs, setups and songs in the K2000's memory will be lost. This cannot be undone.",
                                           "Erase", "Cancel", this, juce::ModalCallbackFunction::create([self](int ok) {
                                               if (!ok || !self) return;
                                               self->processor_.eraseMemory();
                                               self->setVisible(false);
                                           }));
    };
    close_.onClick = [this] { setVisible(false); };
    for (size_t i = 0; i < setups_.size(); ++i) {
        addAndMakeVisible(setups_[i]);
        setups_[i].setButtonText(std::array{"VP + ROM", "v1.0", "K2000 + ROM", "v6.0", "v4.0", "v3.0"}[i]);
        setups_[i].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3f74b5));
        setups_[i].onClick = [this, i] {
            processor_.setOs(version() + "-" + kSetups[i]);
            setVisible(false);
        };
    }
    addAndMakeVisible(versions_);
    for (size_t e = 0; e < std::size(k2::app::kEngines); ++e) versions_.addItem(juce::String("v") + k2::app::kEngines[e], int(e) + 1);
    versions_.onChange = [this] {
        const int e = versions_.getSelectedId() - 1;
        if (e < 0) return;
        const auto os = choose(k2::app::kEngines[e]);
        if (os.isEmpty() || os == processor_.os()) return;
        processor_.setOs(os);
        setVisible(false);
    };
    for (size_t i = 0; i < looks_.size(); ++i) {
        looks_[i].setButtonText(i ? "Dark" : "Light");
        looks_[i].onClick = [this, i] {
            auto& s = processor_.settings();
            processor_.reloadSettings();
            s.setValue("darkDisplay", i > 0);
            showChoices();
        };
    }
    for (size_t i = 0; i < colours_.size(); ++i) {
        colours_[i].setButtonText(i ? "Indigo" : "Black");
        colours_[i].onClick = [this, i] {
            auto& s = processor_.settings();
            processor_.reloadSettings();
            s.setValue("indigo", i > 0);
            showChoices();
            repaint();
        };
    }
    auto* boost = processor_.params().getParameter("boost");
    for (size_t i = 0; i < boosts_.size(); ++i) {
        boosts_[i].setButtonText(boost->getAllValueStrings()[int(i)]);
        boosts_[i].onClick = [this, i, boost] {
            boost->beginChangeGesture();
            boost->setValueNotifyingHost(boost->convertTo0to1(float(i)));
            boost->endChangeGesture();
            showChoices();
        };
    }
    const auto add = [this](auto& buttons) {
        for (auto& b : buttons) {
            addAndMakeVisible(b);
            b.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3f74b5));
        }
    };
    add(looks_);
    add(colours_);
    add(boosts_);
}

SettingsPage::~SettingsPage() { setLookAndFeel(nullptr); }

void SettingsPage::showChoices() {
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setToggleState(processor_.settings().getBoolValue("darkDisplay") == (i > 0), juce::dontSendNotification);
    for (size_t i = 0; i < colours_.size(); ++i) colours_[i].setToggleState(processor_.settings().getBoolValue("indigo") == (i > 0), juce::dontSendNotification);
    const auto* boost = processor_.params().getRawParameterValue("boost");
    for (size_t i = 0; i < boosts_.size(); ++i) boosts_[i].setToggleState(juce::roundToInt(boost->load()) == int(i), juce::dontSendNotification);
}

void SettingsPage::open() {
    error_ = {};
    const bool on = processor_.withEngine([](k2::app::Engine&) {});
    restart_.setEnabled(on);
    erase_.setEnabled(on);
    const auto now = version();
    for (size_t i = 0; i < setups_.size(); ++i) {
        const auto os = now + "-" + kSetups[i];
        setups_[i].setEnabled(on && processor_.hasOs(os));
        setups_[i].setToggleState(processor_.os() == os, juce::dontSendNotification);
    }
    versions_.setEnabled(on);
    for (size_t e = 0; e < std::size(k2::app::kEngines); ++e) {
        versions_.setItemEnabled(int(e) + 1, choose(k2::app::kEngines[e]).isNotEmpty());
        if (now == k2::app::kEngines[e]) versions_.setSelectedId(int(e) + 1, juce::dontSendNotification);
    }
    showChoices();
    setVisible(true);
    repaint();
}

juce::String SettingsPage::version() const { return processor_.os().upToFirstOccurrenceOf("-", false, false); }

juce::String SettingsPage::choose(const juce::String& version) const {
    if (processor_.hasOs(version)) return version;  // v1.0C, v2.08J: no choice
    const auto now = processor_.os().fromFirstOccurrenceOf("-", false, false);
    for (const auto& setup : {now, juce::String("1.2TS"), juce::String("VX"), juce::String("1.0"), juce::String("6.0"), juce::String("4.0"), juce::String("3.0")})
        if (setup.isNotEmpty() && processor_.hasOs(version + "-" + setup)) return version + "-" + setup;
    return {};
}

void SettingsPage::chooseFolder() {
    chooser_ = std::make_unique<juce::FileChooser>("The folder with the K2000's ROM files", processor_.romFolder());
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this](const juce::FileChooser& c) {
        if (c.getResult() == juce::File()) return;
        error_ = {};
        if (processor_.setRomFolder(c.getResult(), error_)) setVisible(false);
        repaint();
    });
}

void SettingsPage::resized() {
    folder_.setBounds(80, 100, 220, 32);
    versions_.setBounds(106, 210, 100, 32);
    for (size_t i = 0; i < setups_.size(); ++i) setups_[i].setBounds(std::array{218, 321, 218, 519, 453, 387}[i], std::array{248, 210, 210, 210, 210, 210}[i], std::array{97, 60, 97, 60, 60, 60}[i], 32);
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setBounds(740 + 95 * int(i), 210, 85, 32);
    for (size_t i = 0; i < boosts_.size(); ++i) boosts_[i].setBounds(740 + 95 * int(i), 255, 85, 32);
    for (size_t i = 0; i < colours_.size(); ++i) colours_[i].setBounds(740 + 95 * int(i), 318, 85, 32);
    restart_.setBounds(80, 288, 220, 32);
    erase_.setBounds(80, 326, 220, 32);
    close_.setBounds(1000, 490, 120, 32);
}

void SettingsPage::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(processor_.settings().getBoolValue("indigo") ? 0xf81f2446 : 0xf8202328));
    const auto line = [&](const juce::String& text, int x, int y, int size, juce::uint32 colour) {
        g.setColour(juce::Colour(colour));
        g.setFont(look_.letters->regular(float(size)));
        g.drawFittedText(text, x, y, 1120 - x, 40, juce::Justification::topLeft, 2, 1);
    };
    const auto folder = processor_.romFolder();
    g.setColour(juce::Colour(0xfff2eddc));
    look_.letters->draw(g, "Settings", 80, 74, 28, false);
    line(folder == juce::File() ? "None chosen yet. The files of one OS version are enough; their names don't matter." : folder.getFullPathName(), 80, 142, 15, 0xfff2eddc);
    if (error_.isNotEmpty()) line(error_, 80, 170, 15, 0xffffc060);
    else {
        const auto silent = processor_.missingSamples();
        if (silent.isNotEmpty()) line(silent, 80, 164, 15, 0xffffc060);
        line(processor_.addForOther(), 80, silent.isEmpty() ? 170 : 184, 15, 0xfff2eddc);
    }
    line("OS", 80, 219, 15, 0xfff2eddc);
    line("and setup ROM", 80, 257, 15, 0xfff2eddc);
    line("Each has its own memory.", 321, 257, 15, 0xfff2eddc);
    line("Power off and on. The memory stays.", 320, 297, 15, 0xfff2eddc);
    line("Back to the factory's memory.", 320, 335, 15, 0xfff2eddc);
    line("Display", 660, 219, 15, 0xfff2eddc);
    line("Level", 660, 264, 15, 0xfff2eddc);
    line("Of the mix. The peaks are held below full scale, except at 0 dB.", 740, 294, 15, 0xfff2eddc);
    line("Color", 660, 327, 15, 0xfff2eddc);
    line("Indigo as on the K2VX.", 940, 327, 15, 0xfff2eddc);
    line(processor_.isStandalone() ? "Audio and MIDI devices: the Options button at the top of the window. The memory is saved every minute and on closing."
                                   : "The K2000's memory and samples are saved in the DAW's project, and which disks are in the drives.", 80, 366, 15, 0xfff2eddc);
    line("On the panel: drag a held key downward to press it harder. A right click presses a button together with its neighbour (arrows, Chan/Bank, plus and minus, soft 1+2, 3+4, 5+6), "
         "or holds a foot switch. The mouse wheel over the display turns the Alpha Wheel. "
         "Disks: click a drive below the keyboard, or drop files on the window; then load on the Disk page.", 80, 390, 15, 0xfff2eddc);
    line("K2000 Reborn " K2_VERSION ". Copyright (C) 2026 Anthony C. Bartman. Free software under the AGPLv3, without any warranty. "
         "Not affiliated with Kurzweil or Young Chang.", 80, 450, 14, 0xff9aa0aa);
}

ProgramPage::ProgramPage(K2Processor& p) : processor_(p) {
    setLookAndFeel(&look_);
    addAndMakeVisible(view_);
    addAndMakeVisible(close_);
    view_.setMultiLine(true);
    view_.setReadOnly(true);
    view_.setScrollbarsShown(true);
    view_.setCaretVisible(false);
    view_.setWantsKeyboardFocus(false);  // the arrow keys still choose the program
    view_.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 16, juce::Font::plain)));
    view_.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff14171b));
    view_.setColour(juce::TextEditor::textColourId, juce::Colour(0xfff2eddc));
    view_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    close_.onClick = [this] { setVisible(false); };
}

ProgramPage::~ProgramPage() { setLookAndFeel(nullptr); }

void ProgramPage::visibilityChanged() {
    if (isVisible()) {
        view_.setText("Asking the K2000...", false);
        ask();
        startTimerHz(10);
    } else stopTimer();
    if (onVisibility) onVisibility();
}

void ProgramPage::ask() {
    std::vector<uint8_t> old;
    asking_ = processor_.withEngine([&](k2::app::Engine& e) {
        e.answer(old);  // one that came after the page was closed
        e.askProgram();
    });
    since_ = juce::Time::getMillisecondCounter();
    if (!asking_) view_.setText("The K2000 isn't running.", false);
}

void ProgramPage::timerCallback() {
    const juce::uint32 waited = juce::Time::getMillisecondCounter() - since_;
    if (!asking_) {
        if (waited > 1000) ask();
        return;
    }
    std::vector<uint8_t> m;
    bool got = false;
    processor_.withEngine([&](k2::app::Engine& e) { got = e.answer(m); });
    if (!got && waited < 8000) return;  // a program of 32 layers takes about 5 s over MIDI
    const juce::String text = !got ? juce::String("The K2000 did not send the program.")
                              : m.empty() ? juce::String("Press Program on the panel: this page shows the program selected there.")
                                          : juce::String(k2::app::describeProgram(m.data(), m.size()));
    if (text != view_.getText()) view_.setText(text, false);
    asking_ = false;
    since_ = juce::Time::getMillisecondCounter();
}

void ProgramPage::resized() {
    view_.setBounds(80, 100, 1040, 380);
    close_.setBounds(1000, 490, 120, 32);
}

void ProgramPage::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(processor_.settings().getBoolValue("indigo") ? 0xf81f2446 : 0xf8202328));
    g.setColour(juce::Colour(0xfff2eddc));
    look_.letters->draw(g, "Program", 80, 74, 28, false);
    g.setFont(look_.letters->regular(15));
    g.drawText("Read only, from the K2000 over SysEx. It follows the program chosen on the Program page.", 80, 490, 900, 32,
               juce::Justification::centredLeft);
}
