#pragma once
// What the panel has above it (James Whittaker's): a bar with the program and two tabs, and the page where programs are chosen by name.
#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

#include "FlatButton.h"
#include "Lettering.h"
#include "Patches.h"

class K2Processor;

class NoticeButton : public juce::Button {  // a line of text that can be clicked
public:
    NoticeButton() : Button("Notice") {}
    void paintButton(juce::Graphics&, bool over, bool down) override;
    juce::SharedResourcePointer<Lettering> letters;
};

class TopBar : public juce::Component, private juce::Timer {
public:
    static constexpr int kWidth = 1200, kHeight = 36;
    explicit TopBar(K2Processor&);
    void show(int channel, int program);  // 0: none
    int channel() const { return channel_; }
    void setFind(const juce::String& text, const juce::String& where);  // what is typed to find a program; no text: nothing
    juce::String finding() const { return find_; }
    std::function<void(int by)> onChannel;  // another one, so many further
    std::function<void()> onChannels;       // the list of them
    std::function<void(bool next)> onLearnStep;  // the right mouse button on the arrows beside the name
    static juce::Rectangle<int> channelBox() { return {1018, 5, 134, 26}; }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;  // on the name: the browser, a moment later; twice: a new name
    void startRename();
    std::function<void(const juce::String&)> onRename;
    std::function<void()> onWrite;  // the program over itself
    void setChanged(bool on) { write_.setToggleState(on, juce::dontSendNotification); }  // there is something to write
    bool changed() const { return write_.getToggleState(); }
    juce::String label() const { return label_; }  // the name that is shown
    juce::TextEditor& newName() { return newName_; }  // visible while a name is typed
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    enum Page { Main, Editor, Browser };
    std::function<void(Page)> onPage;
    void setPage(Page);
    // Why a chosen program may not be heard, in the place of the channel; a click puts it right.
    void setNotice(const juce::String&);
    juce::String notice() const { return notice_.isVisible() ? notice_.getButtonText() : juce::String(); }
    std::function<void()> onNotice;

    static juce::Rectangle<int> name() { return {372, 5, 400, 26}; }

private:
    void timerCallback() override;  // it was one click
    void stopRename();
    juce::TextEditor newName_;
    K2Processor& processor_;
    juce::SharedResourcePointer<Lettering> letters_;
    FlatButton main_{"Main", FlatButton::Tab}, editor_{"Editor", FlatButton::Tab}, browser_{"Browser", FlatButton::Tab}, back_{"Previous program", FlatButton::Back},
        forward_{"Next program", FlatButton::Forward}, star_{"Favorite", FlatButton::Star}, write_{"Write", FlatButton::Tag};
    void showSigns();
    juce::String label_;
    NoticeButton notice_;
    FlatButton more_{"Next channel", FlatButton::Up}, less_{"Previous channel", FlatButton::Down};
    juce::String find_, where_;
    int channel_ = 0, program_ = 0;
    float turned_ = 0;
};

// All channels, with the program of each. It lies over the whole window; a click beside the list closes it.
class ChannelList : public juce::Component {
public:
    void open(const std::vector<std::pair<int, juce::String>>& programs, int channel, int played);  // played: where the notes come in, -1: none
    std::function<void(int channel)> onChoose;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent& e) override { point(rowAt(e.getPosition())); }
    void mouseExit(const juce::MouseEvent&) override { point(-1); }
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    juce::Rectangle<int> row(int i) const { return {box().getX() + 4, box().getY() + 4 + i * rowHeight(), box().getWidth() - 8, rowHeight()}; }

private:
    int rowHeight() const { return std::min(23, (getHeight() - TopBar::kHeight - 14) / 16); }
    juce::Rectangle<int> box() const { return {940, TopBar::kHeight - 2, 212, 16 * rowHeight() + 8}; }
    int rowAt(juce::Point<int> p) const { return box().reduced(4).contains(p) ? juce::jlimit(0, 15, (p.y - box().getY() - 4) / rowHeight()) : -1; }
    void point(int i) { if (std::exchange(pointed_, i) != i) repaint(); }
    juce::SharedResourcePointer<Lettering> letters_;
    std::vector<std::pair<int, juce::String>> programs_;
    int channel_ = 0, played_ = -1, pointed_ = -1;
};

class BrowserPage : public juce::Component, private juce::ChangeListener {
public:
    static constexpr int kWidth = 1200, kHeight = 348;
    explicit BrowserPage(K2Processor&);
    ~BrowserPage() override;
    void open();  // reads the list again, and the keys go to the search
    void show(int program);
    std::function<void()> onClose;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;
    std::vector<int> shown() const;  // the numbers in the grid, for the checks
    juce::TextEditor& search() { return search_; }
    juce::Button& cross() { return cross_; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}  // the panel is not there now
    void choose(int show, int sound);  // rows of the two lists, for the checks

private:
    struct Filter : juce::Component {
        struct Row {
            juce::String text;
            int count;
        };
        std::vector<Row> rows;
        int chosen = 0;
        juce::String heading;
        std::function<void()> onChange;
        juce::SharedResourcePointer<Lettering> letters;
        static constexpr int kTop = 24;
        int rowHeight() const { return std::min(22, (getHeight() - kTop) / std::max(1, int(rows.size()))); }
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
    };
    struct Grid : juce::Component {
        static constexpr int kColumns = 4, kRow = 26;
        std::vector<Patch> patches;
        std::vector<bool> stars;
        int current = 0;
        std::function<void(int)> onChoose, onStar;
        juce::SharedResourcePointer<Lettering> letters;
        juce::Rectangle<int> cell(int i) const { return {i % kColumns * (getWidth() / kColumns), i / kColumns * kRow, getWidth() / kColumns, kRow}; }
        int indexOf(int id) const;
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
    };
    struct Style : juce::LookAndFeel_V4 {
        Style();
    } style_;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void fill();
    void move(int by);

    K2Processor& processor_;
    juce::SharedResourcePointer<Lettering> letters_;
    Filter show_, sounds_;
    std::vector<std::pair<int, int>> ranges_;  // what the rows of show_ after the first three stand for
    juce::TextEditor search_;
    FlatButton cross_{"Clear the search", FlatButton::Cross};
    juce::Viewport view_;
    Grid grid_;
};
