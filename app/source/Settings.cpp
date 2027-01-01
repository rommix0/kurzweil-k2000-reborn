#include "Settings.h"

#include "Processor.h"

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
    for (size_t i = 0; i < os_.size(); ++i) {
        addAndMakeVisible(os_[i]);
        os_[i].setButtonText(std::array{"VP + ROM", "v1.0", "K2000 + ROM", "v6.0", "v4.0", "v3.0", "v1.0C", "v2.08J"}[i]);
        os_[i].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3f74b5));
        os_[i].onClick = [this, i] {
            processor_.setOs(osOf(i));
            setVisible(false);
        };
    }
    for (size_t e = 0; e < engines_.size(); ++e) {
        addAndMakeVisible(engines_[e]);
        engines_[e].setButtonText(kEngines[e]);
        engines_[e].setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3f74b5));
        engines_[e].onClick = [this, e] {  // the same setup ROM on the other OS, else the first that is there
            const auto now = juce::StringArray(kOsVersions, int(std::size(kOsVersions))).indexOf(processor_.os());
            const size_t setup = now >= 0 && size_t(now) % kJ < kJ - 1 ? size_t(now) % kJ : 2;
            const size_t from = e * kJ;
            juce::String os = processor_.hasOs(kOsVersions[from + setup]) ? kOsVersions[from + setup] : juce::String();
            for (size_t i = 0; os.isEmpty() && i < kJ - 1; ++i)
                if (processor_.hasOs(kOsVersions[from + i])) os = kOsVersions[from + i];
            if (os.isEmpty()) return;
            processor_.setOs(os);
            setVisible(false);
        };
    }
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
    for (size_t i = 0; i < os_.size(); ++i) {
        const char* os = osOf(i);
        os_[i].setEnabled(on && processor_.hasOs(os));
        os_[i].setToggleState(processor_.os() == os, juce::dontSendNotification);
    }
    for (size_t e = 0; e < engines_.size(); ++e) {
        bool any = false;
        for (size_t i = 0; i < kJ - 1; ++i) any = any || processor_.hasOs(kOsVersions[e * kJ + i]);
        engines_[e].setEnabled(on && any);
        engines_[e].setToggleState(engine() == int(e), juce::dontSendNotification);
    }
    showChoices();
    setVisible(true);
    repaint();
}

int SettingsPage::engine() const {
    for (size_t e = 0; e < engines_.size(); ++e)
        if (processor_.os().startsWith(kEngines[e])) return int(e);
    return -1;
}

const char* SettingsPage::osOf(size_t button) const {
    if (button == kJ - 1) return kOsVersions[kJ - 1];  // v1.0C
    if (button == kJ) return kOsVersions[2 * kJ - 1];  // v2.08J
    return kOsVersions[button + size_t(std::max(engine(), 0)) * kJ];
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
    for (size_t i = 0; i < os_.size(); ++i) os_[i].setBounds(std::array{274, 377, 274, 575, 509, 443, 162, 218}[i], std::array{248, 210, 210, 210, 210, 210, 286, 286}[i], std::array{97, 60, 97, 60, 60, 60, 52, 52}[i], 32);
    for (size_t e = 0; e < engines_.size(); ++e) engines_[e].setBounds(106 + 56 * int(e), 210, 52, 32);
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setBounds(740 + 95 * int(i), 210, 85, 32);
    for (size_t i = 0; i < boosts_.size(); ++i) boosts_[i].setBounds(740 + 95 * int(i), 255, 85, 32);
    for (size_t i = 0; i < colours_.size(); ++i) colours_[i].setBounds(740 + 95 * int(i), 318, 85, 32);
    restart_.setBounds(80, 326, 220, 32);
    erase_.setBounds(80, 364, 220, 32);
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
    line(folder == juce::File() ? "None chosen yet. The files of one OS version are enough, v3.87C, v3.87J, v3.54J, v2.08J or v1.0C; their names don't matter." : folder.getFullPathName(), 80, 142, 15, 0xfff2eddc);
    if (error_.isNotEmpty()) line(error_, 80, 170, 15, 0xffffc060);
    else {
        const auto silent = processor_.missingSamples();
        if (silent.isNotEmpty()) line(silent, 80, 164, 15, 0xffffc060);
        line(processor_.addForOther(), 80, silent.isEmpty() ? 170 : 184, 15, 0xfff2eddc);
    }
    line("OS", 80, 219, 15, 0xfff2eddc);
    line("and setup ROM", 80, 257, 15, 0xfff2eddc);
    line("Each has its own memory.", 385, 257, 15, 0xfff2eddc);
    line("Older OS", 80, 295, 15, 0xfff2eddc);
    line("Power off and on. The memory stays.", 320, 335, 15, 0xfff2eddc);
    line("Back to the factory's memory.", 320, 373, 15, 0xfff2eddc);
    line("Display", 660, 219, 15, 0xfff2eddc);
    line("Level", 660, 264, 15, 0xfff2eddc);
    line("Of the mix. The peaks are held below full scale, except at 0 dB.", 740, 294, 15, 0xfff2eddc);
    line("Color", 660, 327, 15, 0xfff2eddc);
    line("Indigo as on the K2VX.", 940, 327, 15, 0xfff2eddc);
    line(processor_.isStandalone() ? "Audio and MIDI devices: the Options button at the top of the window. The memory is saved every minute and on closing."
                                   : "The K2000's memory and samples are saved in the DAW's project, and which disks are in the drives.", 80, 404, 15, 0xfff2eddc);
    line("On the panel: drag a held key downward to press it harder. A right click presses a button together with its neighbour (arrows, Chan/Bank, plus and minus, soft 1+2, 3+4, 5+6), "
         "or holds a foot switch. The mouse wheel over the display turns the Alpha Wheel. "
         "Disks: click a drive below the keyboard, or drop files on the window; then load on the Disk page.", 80, 428, 15, 0xfff2eddc);
    line("K2000 Reborn " K2_VERSION ". Copyright (C) 2026 Anthony C. Bartman. Free software under the AGPLv3, without any warranty. "
         "Not affiliated with Kurzweil or Young Chang.", 80, 478, 14, 0xff9aa0aa);
}
