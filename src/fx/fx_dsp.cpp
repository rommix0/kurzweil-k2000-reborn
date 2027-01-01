#include "fx/fx_dsp.h"

#include <algorithm>

namespace k2 {

namespace {

enum Source : uint8_t { TermAgain, Memory, Sum, Input, OldSum, MemoryKept, Kept, OldSumKept };

// The low digit of an operation: the term that the next one adds or subtracts. 7 makes that nothing, but the term is shifted on
// behind it, and a later 8, 9 or B goes on from there: this gives the coefficients of the firmware's filters exactly.
struct Next {
    Source source;
    double gain;
};
constexpr Next kNext[16] = {{Memory, 1}, {Memory, .5}, {MemoryKept, .5}, {Input, 1}, {TermAgain, 0}, {TermAgain, 0},
                            {TermAgain, 0}, {TermAgain, .125}, {TermAgain, .25}, {TermAgain, .5}, {OldSum, 1}, {TermAgain, .125},
                            {OldSumKept, 1}, {OldSum, .5}, {Kept, 1}, {Memory, .25}};

}  // namespace

FxDsp::Op FxDsp::decode(uint16_t word) {
    const uint8_t op = uint8_t(word);
    const Next& next = kNext[op & 15];
    return {(op & 0x20) != 0, (op & 0x10) != 0, (op & 0x80) || (op & 15) == 3, (op & 0x40) != 0, (op & 0x80) != 0, (op & 15) == 7,
            next.source, next.gain};
}

void FxDsp::reset() {
    microcode_.fill(0);
    ops_.fill(decode(0));
    memory_.fill(0);
    std::fill(latch_, latch_ + 4, uint8_t(0));
    count_ = 0;
    counterOn_ = false;
    base_ = last_ = 0;
    skip_ = false;
    sum_ = term_ = read_ = store_ = kept_ = 0;
}

void FxDsp::latch(int n, uint8_t v) {
    if (n == 3 && v & 0x20 && !(latch_[3] & 0x20)) {
        const size_t at = size_t((v & 7) << 8 | latch_[2]);
        microcode_[at] = uint16_t(latch_[0] << 8 | latch_[1]);
        ops_[at] = decode(microcode_[at]);
    }
    latch_[n] = v;
}

// ponytail: doubles, the chip's 20-bit rounding is left out. Tried (decode/NOTES.md, EFFECTS, Open): rounding the RAM to 20 bits
// freezes the input DC blocker (operation 238, leak 1/512) at up to 255 steps, and the effects lift that to 0.03 DC at the output;
// rounding toward zero ends reverb tails early. Either fails fx_response. Needs the chip's real word widths first.
template <bool second>
void FxDsp::step(const Op& o, double in, double& left, double& right, double& sum, double& term, double& read, double& store,
                 double& kept, bool& skip, uint16_t& last, int k, const uint16_t* code) {
    const double old = sum;
    sum = std::clamp((o.keep ? sum : 0) + (skip ? 0 : o.plus ? term : -term), -1., 1.);
    if constexpr (!second) {
        if (o.write) memory_[last] = store;
        if (o.out) right = sum;
    } else {
        if (o.out) left = sum;
        if (o.store) store = sum > 1e-20 || sum < -1e-20 ? sum : 0;  // a tail must not fade into slow denormals
    }
    skip = o.skip;
    switch (o.source) {
        case TermAgain: term *= o.gain; break;
        case Memory: term = read * o.gain; break;
        case Sum: term = sum * o.gain; break;
        case Input: term = in * o.gain; break;
        case OldSum: term = old * o.gain; break;
        case MemoryKept: kept = read; term = read * o.gain; break;
        case Kept: term = kept * o.gain; break;
        case OldSumKept: kept = old; term = old; break;
    }
    if constexpr (second) {
        last = uint16_t((code[k] & 0xFF00) + (code[k - 1] >> 8) + base_);
        read = memory_[last];
    }
}

void FxDsp::sample(double in, double out[2]) {
    const size_t bankAt = size_t(latch_[3] >> 3 & 3) * 256;
    const uint16_t* code = &microcode_[bankAt];
    const Op* ops = &ops_[bankAt];
    // The first 16 operations, not their addresses, come from the counter's row while the chorus is on.
    const Op* first = latch_[3] & 0x40 ? ops : &ops_[4 * 256 + size_t(count_ >> 2) * 16];
    double left = 0, right = 0, sum = sum_, term = term_, read = read_, store = store_, kept = kept_;
    uint16_t last = last_;
    bool skip = skip_;
    for (int k = 0; k < 240; k += 2) {  // pairs: the first writes the store, the second reads the memory
        const Op* o = k < 16 ? first : ops;
        step<false>(o[k], in, left, right, sum, term, read, store, kept, skip, last, k, code);
        step<true>(o[k + 1], in, left, right, sum, term, read, store, kept, skip, last, k + 1, code);
    }
    sum_ = sum;
    term_ = term;
    read_ = read;
    store_ = store;
    kept_ = kept;
    last_ = last;
    skip_ = skip;
    ++base_;
    out[0] = left;
    out[1] = right;
    for (int i = 0; i < 4 && counterOn_ && !atEnd(); ++i) count_ = uint8_t(count_ + (latch_[3] & 0x80 ? -1 : 1));
}

}  // namespace k2
