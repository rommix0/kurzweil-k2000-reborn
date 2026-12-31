#pragma once
// Imitation of the panel processor (Mitsubishi M37450, ROM ks-can-2.1, decode/scanner.asm): what it sends to the OS.
#include <array>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace k2 {

enum class Control : uint8_t { PitchWheel, ModWheel, DataSlider, Pressure, ControlPedal, FootSwitch1, FootSwitch2 };
constexpr int kControls = 7;

class Scanner {
public:
    Scanner() { reset(); }
    void reset();                          // queues the power-up messages
    void button(uint8_t code, bool down);  // $10 to $17 (arrows, Chan/Bank, plus, minus) repeat while down, see buttonTask()
    static constexpr uint32_t kButtonTask = 170000;  // clocks from one buttonTask() to the next: 85 ticks of 250 us for two (service manual 5.1.1.2)
    void buttonTask();
    void wheel(int clicks);                // positive = clockwise
    void key(uint8_t note, uint8_t vel);   // velocity 0 = key up
    void control(Control c, int value);    // pitch wheel 0..16383, centre 8192; the others 0..127, switches on from 64
    bool waiting() const { return in_ != out_; }  // the OS has not taken everything yet
    int room() const { return int(queue_.size() - (in_ - out_)); }  // free bytes of what waits for the OS
    bool next(uint8_t& byte);              // next byte for the OS
    void fromOs(uint8_t byte);
    int dry() const { return volume_[1]; }     // of pair A, 0 to 127, see Fx::levels
    int effect() const { return volume_[0]; }  // of what the effects unit returns
    uint8_t switches() const { return switches_; }  // of the audio path, see Fx::switches
    uint8_t leds() const { return leds_; }          // bit n: the light of button $40 + n
    uint8_t contrast() const { return contrast_; }  // of the screen, 0 to 127, $40 normal (inferred)
    std::vector<uint8_t> heard() const;    // the last 4096 bytes from the OS, effects SysEx included

private:
    void report();  // battery and version
    void send(std::initializer_list<uint8_t> message);  // a message that doesn't fit is dropped whole

    std::array<uint8_t, 1024> queue_{};
    std::array<uint8_t, 4096> heard_{};
    uint32_t in_, out_, heardCount_;
    uint8_t last_;              // the previous byte from the OS
    uint8_t status_, number_;  // of the message from the OS; number_ $FF: a message's first data byte is next
    uint8_t volume_[2], switches_, leds_, contrast_;
    std::array<uint8_t, 8> repeat_;  // of buttons $10 to $17: calls of buttonTask() until the next message, 0: not held
};

}  // namespace k2
