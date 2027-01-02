#include "Settings.h"

#include "FlatButton.h"
#include "Processor.h"
#include "app/rom_id.h"

namespace {
constexpr const char *kSkins[] = {"black", "indigo", "k2500", "k2000"}, *kScreens[] = {"light", "blue", "darkblue", "cyan"};
int oneOf(const juce::PropertySet& s, const char* key, const char* const (&names)[4]) {
    const auto value = s.getValue(key);
    for (int i = 0; i < 4; ++i)
        if (value == names[i]) return i;
    return -1;
}
constexpr juce::uint32 kAccents[] = {0xff00ff6e, 0xff00d8ff, 0xff4f8cff, 0xffb36bff, 0xffff4f5a, 0xffffb000};  // the editor's colours
}  // namespace

// Before there were four of each, these were kept in other words.
Skin skinOf(const juce::PropertySet& s) {
    if (const int i = oneOf(s, "skin", kSkins); i >= 0) return Skin(i);
    return s.getBoolValue("indigo") ? Skin::Indigo : Skin::Black;
}
Screen screenOf(const juce::PropertySet& s) {
    if (const int i = oneOf(s, "screen", kScreens); i >= 0) return Screen(i);
    return s.getBoolValue("darkDisplay") ? Screen::Blue : Screen::Light;
}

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
        looks_[i].setButtonText(std::array{"Light", "Blue", "Dark blue", "Cyan"}[i]);
        looks_[i].onClick = [this, i] {
            auto& s = processor_.settings();
            processor_.reloadSettings();
            s.setValue("screen", kScreens[i]);
            showChoices();
        };
    }
    for (size_t i = 0; i < colours_.size(); ++i) {
        colours_[i].setButtonText(std::array{"Black", "Indigo", "Rack", "Flat rack"}[i]);
        colours_[i].onClick = [this, i] {
            auto& s = processor_.settings();
            processor_.reloadSettings();
            s.setValue("screen", kScreens[size_t(screenOf(s))]);  // which stays as it is, whatever the case
            s.setValue("skin", kSkins[i]);
            showChoices();
            repaint();
        };
    }
    for (size_t i = 0; i < pads_.size(); ++i) {
        pads_[i].setButtonText(i ? "7 8 9 on top" : "1 2 3 on top");
        pads_[i].onClick = [this, i] {
            processor_.reloadSettings();
            processor_.settings().setValue("flipPad", i > 0);
            showChoices();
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
    add(pads_);
    add(boosts_);
    accent() = juce::Colour::fromString(processor_.settings().getValue("editorColour", "ff00ff6e"));
    for (size_t i = 0; i < accents_.size(); ++i) {
        addAndMakeVisible(accents_[i]);
        accents_[i].setColour(juce::TextButton::buttonColourId, juce::Colour(kAccents[i]).withAlpha(.3f));  // lit when chosen
        accents_[i].setColour(juce::TextButton::buttonOnColourId, juce::Colour(kAccents[i]));
        accents_[i].setTitle(std::array{"Green", "Cyan", "Blue", "Violet", "Red", "Amber"}[i]);
        accents_[i].onClick = [this, i] {
            auto& s = processor_.settings();
            processor_.reloadSettings();
            accent() = juce::Colour(kAccents[i]);
            s.setValue("editorColour", accent().toString());
            showChoices();
        };
    }
}

SettingsPage::~SettingsPage() { setLookAndFeel(nullptr); }

void SettingsPage::showChoices() {
    for (size_t i = 0; i < looks_.size(); ++i) looks_[i].setToggleState(screenOf(processor_.settings()) == Screen(i), juce::dontSendNotification);
    for (size_t i = 0; i < colours_.size(); ++i) colours_[i].setToggleState(skinOf(processor_.settings()) == Skin(i), juce::dontSendNotification);
    for (size_t i = 0; i < pads_.size(); ++i) pads_[i].setToggleState(processor_.settings().getBoolValue("flipPad") == (i > 0), juce::dontSendNotification);
    const auto* boost = processor_.params().getRawParameterValue("boost");
    for (size_t i = 0; i < accents_.size(); ++i) accents_[i].setToggleState(accent() == juce::Colour(kAccents[i]), juce::dontSendNotification);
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
    for (size_t i = 0; i < pads_.size(); ++i) pads_[i].setBounds(770 + 115 * int(i), 490, 105, 32);
    for (size_t i = 0; i < accents_.size(); ++i) accents_[i].setBounds(160 + 50 * int(i), 490, 40, 32);
    restart_.setBounds(80, 288, 220, 32);
    erase_.setBounds(80, 326, 220, 32);
    close_.setBounds(1000, 490, 120, 32);
}

void SettingsPage::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(skinOf(processor_.settings()) == Skin::Indigo ? 0xf81f2446 : 0xf8202328));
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
    line("Editor", 80, 497, 15, 0xfff2eddc);
    line("Its color.", 465, 497, 15, 0xfff2eddc);
    line("Number pad", 660, 497, 15, 0xfff2eddc);
    line(processor_.isStandalone() ? "Audio and MIDI devices: the Options button at the top of the window. The memory is saved every minute and on closing."
                                   : "The K2000's memory and samples are saved in the DAW's project, and which disks are in the drives.", 80, 366, 15, 0xfff2eddc);
    line("On the panel: drag a held key downward to press it harder. A right click opens a menu: MIDI learn, a button together with its neighbour (arrows, Chan/Bank, plus and minus, soft 1+2, 3+4, 5+6), "
         "or a foot switch held down. The mouse wheel over the display turns the Alpha Wheel. "
         "Disks: click a drive below the keyboard, or drop files on the window; then load on the Disk page.", 80, 390, 15, 0xfff2eddc);
    line("K2000 Reborn " K2_VERSION ". Copyright (C) 2026 Anthony C. Bartman. Free software under the AGPLv3, without any warranty. "
         "Not affiliated with Kurzweil or Young Chang.", 80, 450, 14, 0xff9aa0aa);
}

