// The panel as a rack of three units (1200 x 348), with the keyboard below it, from James Whittaker's fork: one large and bright,
// and one plain and flat after the real K2000R. Without a name on it, for now. What never changes is drawn once for each size of the window (face_); lights, knobs and the like
// go on top of that.
#include <cmath>
#include <utility>

#include "PanelParts.h"

using namespace panel_parts;

namespace {

using juce::Colour;
using juce::Graphics;
struct Colours { static Colour white() { return Colour(0xffffffff); } };
using juce::Rectangle;
using Gradient = juce::ColourGradient;

constexpr float kRack = 348;  // its height

enum Kind { Main, Second, SecondSlanted, Bold };
struct Label {
    const char* text;
    float x, y;  // the middle of the baseline
    Kind kind;
};

// What is different in the two. Where the buttons are is in their layouts, at the end of this file.
struct Rack {
    bool flat;  // the K2000's way to draw a button, the display's frame and the lines
    float osY, osRight;  // the OS version, above the lines: its baseline and right end
    std::vector<Label> labels;
    std::vector<std::array<float, 3>> lines;  // the green ones: left and right end of each, and how far down it goes
    float digitY, lettersY;                   // the baselines of both, from the top of the button
    Rectangle<float> drive;
    float lightX;                // of a mode button, from its left
    float dimpleAt, dialAt;      // how far from the wheel's middle, and the angle at first
    float markFrom, markTo;      // of the volume knob
    float shade, shadeBelow, blue;  // of the metal: the rack, the keyboard's strip, and how bluish (as the panel's grey)
    Colour sign, second;
};

const Rack kK2500{
    false, 33, 614,
    {{"Chan/Bank", 48, 121, Main}, {"Layer/Zone", 48, 167, Second}, {"Edit", 60, 213, SecondSlanted}, {"Exit", 598, 213, Main},
     {"Program", 78, 301, Main}, {"Setup", 146, 301, Main}, {"Q Access", 214, 301, Main}, {"Effects", 282, 301, Main},
     {"MIDI", 350, 301, Bold}, {"Master", 418, 301, Main}, {"Song", 486, 301, Main}, {"Disk", 554, 301, Main},
     {"Mute 1", 78, 319, Second}, {"Mute 2", 146, 319, Second}, {"Mute 3", 214, 319, Second}, {"FX Bypass", 282, 319, Second},
     {"Previous Pg", 350, 319, Second}, {"Mark", 418, 319, Second}, {"Jump", 486, 319, Second}, {"Compare", 554, 319, Second},
     {"MIDI", 715, 224, Bold}, {"Volume", 957, 333, Main}, {"+/\xe2\x88\x92", 1028, 215.5f, Bold}, {"0", 1086, 215.5f, Bold}, {"CLR", 1144, 215.5f, Bold},
     {"UPPER/lower", 1028, 235, Second}, {"0-9", 1086, 235, Second}, {"Space", 1144, 235, Second},
     {"Cancel", 1048, 266.5f, Main}, {"Enter", 1124, 266.5f, Main}, {"Keyboard", 1048, 309.5f, Main}, {"Settings", 1138, 309.5f, Main},
     // Beside the keyboard:
     {"Data", 46, 544, Main}, {"Pitch", 98, 544, Main}, {"Mod", 144, 544, Main}, {"Pressure", 192, 544, Main}, {"Pedal", 244, 544, Main},
     {"Switch", 304, 385, Main}, {"1", 304, 408, Bold}, {"2", 304, 456, Bold}, {"Pedals", 304, 485, Main}},
    {{48, 628, 232}, {640, 790, 232}, {806, 960, 232}, {1006, 1178, 232}},
    15.5f, 35, {640, 258, 270, 82}, 51.5f, 37, 0, 9, 19.5f, 38, 27, 8, Colour(0xff00ff6e), Colour(0xff00ff6e)};

const Rack kK2000{
    true, 25, 628,
    {{"Chan/Bank", 62, 122, Main}, {"Layer/Zone", 62, 167, Second}, {"Edit", 92, 213, Second}, {"Exit", 600, 213, Main},
     {"Program", 106, 298, Main}, {"Setup", 172, 298, Main}, {"Q Access", 238, 298, Main}, {"Effects", 304, 298, Main},
     {"MIDI", 370, 298, Main}, {"Master", 436, 298, Main}, {"Song", 502, 298, Main}, {"Disk", 568, 298, Main},
     {"Mute 1", 106, 314, Second}, {"Mute 2", 172, 314, Second}, {"Mute 3", 238, 314, Second}, {"FX Bypass", 304, 314, Second},
     {"Previous Pg", 370, 314, Second}, {"Mark", 436, 314, Second}, {"Jump", 502, 314, Second}, {"Compare", 568, 314, Second},
     {"MIDI", 718, 222, Main}, {"Volume", 1012, 337, Main}, {"+/\xe2\x88\x92", 1008, 210.3f, Bold}, {"0", 1073, 210.3f, Bold}, {"CLR", 1138, 210.3f, Bold},
     {"UPPER/lower", 1008, 228.5f, Second}, {"0-9", 1073, 228.5f, Second}, {"Space", 1138, 228.5f, Second},
     {"Cancel", 1023, 254, Main}, {"Enter", 1123, 254, Main}, {"Keyboard", 1106, 295.5f, Main}, {"Settings", 1106, 320.5f, Main},
     {"Data", 46, 544, Main}, {"Pitch", 98, 544, Main}, {"Mod", 144, 544, Main}, {"Pressure", 192, 544, Main}, {"Pedal", 244, 544, Main},
     {"Switch", 304, 385, Main}, {"1", 304, 408, Bold}, {"2", 304, 456, Bold}, {"Pedals", 304, 485, Main}},
    {{24, 628, 232}, {646, 790, 226}, {806, 954, 226}, {970, 1176, 264}},
    14.8f, 33, {646, 258, 308, 82}, 47, 35, 2.5f, 7, 15.5f, 38, 27, 8, Colour(0xff5fc79a), Colour(0xff6aa78c)};

const Rack& rackOf(Skin s) { return s == Skin::K2000 ? kK2000 : kK2500; }

constexpr float kLineTop = 43;
constexpr int kBars = 12;
constexpr float kBarLevels[kBars] = {-42, -36, -30, -24, -19, -15, -12, -9, -6, -4, -2, -.5f};  // dB, from which each is lit

const Colour kWhite(0xffffffff), kCap(0xff34363b);

// In the panel's lettering, as the K2000 Reborn drawing has it. down: on a pressed button, which shows it lower.
void drawLabel(Graphics& g, const Lettering& letters, const Rack& rack, const Label& label, float down = 0) {
    const juce::String words = juce::CharPointer_UTF8(label.text);
    g.setColour(label.kind == Second || label.kind == SecondSlanted ? rack.second : kWhite);
    if (label.kind == Main || label.kind == SecondSlanted) return letters.draw(g, words, label.x, label.y + down, 13);
    juce::GlyphArrangement line;  // not drawSingleLineText: that puts it at whole pixels
    const auto font = label.kind == Bold ? letters.bold(13) : letters.regular(11.5f);
    line.addLineOfText(font, words, label.x - juce::GlyphArrangement::getStringWidth(font, words) / 2, label.y + down);
    line.draw(g);
}

std::vector<Label> labelsOf(const Rack& rack, const PanelLayout& l) {
    auto labels = rack.labels;
    for (const auto& i : l.items)  // 1 to 9 where they are now, each with its letters
        if (i.id[0] >= '1' && i.id[0] <= '9' && !i.id[1]) {
            labels.push_back({i.id, i.x + i.w / 2, i.y + rack.digitY, Bold});
            labels.push_back({kPadLetters[i.id[0] - '1'], i.x + i.w / 2, i.y + rack.lettersY, Second});
        }
    return labels;
}

bool onButton(const PanelItem& i) { return driveOf(i) < 0 && !isSlider(i) && !isWheel(i); }

// A button, with what is written or drawn on it.
void drawCap(Graphics& g, const Lettering& letters, const Rack& rack, const PanelLayout& l, const PanelItem& i, bool down) {
    drawKeycap(g, i.area(), down, kCap);
    const float shift = capShift(down);
    for (const auto& label : labelsOf(rack, l))
        if (i.area().contains(label.x, label.y - 4)) drawLabel(g, letters, rack, label, shift);
    const int turn = is(i, "up") || is(i, "chan+") ? 0 : is(i, "right") ? 1 : is(i, "down") || is(i, "chan-") ? 2 : is(i, "left") ? 3 : -1;
    if (turn < 0) return;
    const auto place = juce::AffineTransform::rotation(float(turn) * juce::MathConstants<float>::halfPi).translated(i.area().getCentre().translated(0, shift));
    juce::Path arrow;
    g.setColour(kWhite);
    if (is(i, "chan+") || is(i, "chan-")) {  // wide and hollow
        arrow.addTriangle(0, -4, 9, 4, -9, 4);
        g.strokePath(arrow, juce::PathStrokeType(1.4f), place);
    } else {
        arrow.addTriangle(0, -5, 5.5f, 4.5f, -5.5f, 4.5f);
        g.fillPath(arrow, place);
    }
}

// Dark metal, brushed from side to side: fine streaks of a few shades, over broad soft bands.
void brushed(juce::Image& image, const Rack& rack) {
    juce::Image::BitmapData to(image, juce::Image::BitmapData::writeOnly);
    juce::Random random(2000);
    const int width = image.getWidth(), height = image.getHeight();
    const float scale = float(width) / Panel::kWidth, keep = std::pow(.975f, 1 / scale), rough = 2.3f * std::sqrt(1 / scale);
    for (int y = 0; y < height; ++y) {
        const float at = float(y) / scale, line = (random.nextFloat() - .5f) * 5.6f;
        const float shade = (at < kRack ? rack.shade : rack.shadeBelow) + 1.8f * std::sin(at * .052f + .6f) + 1.2f * std::sin(at * .173f + 2);
        float streak = 0;
        for (int x = 0; x < width; ++x) {
            streak = streak * keep + (random.nextFloat() - .5f) * rough;
            const float v = shade + line + juce::jlimit(-6.f, 6.f, streak);
            const auto level = [v](float more) { return juce::uint8(juce::jlimit(0.f, 255.f, v + more)); };
            to.setPixelColour(x, y, Colour(level(0), level(rack.blue / 5), level(rack.blue)));
        }
    }
}

// Light on the upper lip of something rounded: what is left of it when it is moved down, again and again, ever fainter.
template <class Shape> void lip(Graphics& g, Shape add, float depth, float strength) {
    for (const float part : {.28f, .5f, .75f, 1.f}) {
        juce::Path p;
        add(p, 0.f);
        add(p, depth * part);
        p.setUsingNonZeroWinding(false);
        const Graphics::ScopedSaveState whole(g);
        juce::Path face;
        add(face, 0.f);
        g.reduceClipRegion(face);
        g.setColour(Colours::white().withAlpha(strength * (1.15f - part)));
        g.fillPath(p);
    }
}

void disc(Graphics& g, Rectangle<float> r, Colour top, Colour bottom) {
    g.setGradientFill(Gradient::vertical(top, r.getY(), bottom, r.getBottom()));
    g.fillEllipse(r);
}
Rectangle<float> around(float x, float y, float radius) { return {x - radius, y - radius, 2 * radius, 2 * radius}; }

void drawLight(Graphics& g, float x, float y, float size, bool on) {
    const auto r = around(x, y, size);
    if (on) {
        g.setGradientFill(Gradient(Colour(0xa0ff1010), x, y, Colour(0x00ff1010), x + size * 2.3f, y, true));
        g.fillEllipse(around(x, y, size * 2.3f));
    } else {
        g.setColour(Colour(0xff050202));
        g.fillEllipse(r.expanded(.9f));
    }
    disc(g, r, on ? Colour(0xffff3030) : Colour(0xff3a0c0d), on ? Colour(0xffff0808) : Colour(0xff571214));
    const auto gloss = Rectangle<float>(size * 1.5f, size * 1.05f).withCentre({x, y - size * .42f});
    disc(g, gloss, Colours::white().withAlpha(on ? .66f : .78f), Colours::white().withAlpha(0.f));
}

// Light round a rim: shade(a) for the angle a from the top, 0 to pi, the same on both sides.
template <class Shade> void rim(Graphics& g, juce::Point<float> c, float radius, float width, Shade shade) {
    constexpr int kSteps = 120;
    const float step = juce::MathConstants<float>::pi / kSteps;
    for (int side : {-1, 1})
        for (int i = 0; i < kSteps; ++i) {
            juce::Path arc;
            const float a = float(i) * step, b = a + step * 1.35f;
            arc.addCentredArc(c.x, c.y, radius, radius, 0, float(side) * a, float(side) * b, true);
            g.setColour(Colour(0xff0a0a0c).interpolatedWith(Colours::white(), juce::jlimit(0.f, 1.f, float(shade(a + step / 2)))));  // not see-through, or the joints show
            g.strokePath(arc, juce::PathStrokeType(width));
        }
}
float between(float a, std::initializer_list<std::pair<int, float>> points) {  // a line through points (whole degrees, value)
    a *= 180 / juce::MathConstants<float>::pi;
    auto last = *points.begin();
    for (const auto& p : points) {
        if (a <= p.first) return p.first > last.first ? last.second + (p.second - last.second) * (a - last.first) / (p.first - last.first) : p.second;
        last = p;
    }
    return last.second;
}

// The Alpha Wheel and the volume knob, without the dimple or the mark.
void drawDial(Graphics& g, Rectangle<float> r, float width) {
    const auto c = r.getCentre();
    const float radius = r.getWidth() / 2;
    g.setColour(Colour(0xff000000));
    g.fillEllipse(r);
    g.setColour(Colour(0xff060608));
    g.fillEllipse(r.reduced(width * .55f));
    rim(g, c, radius - width * 1.1f, width, [](float a) { return between(a, {{0, .34f}, {22, .4f}, {52, .66f}, {78, .36f}, {94, .03f}, {180, .01f}}); });
    rim(g, c, radius - width * .78f, width * .36f, [](float a) { return between(a, {{0, .2f}, {22, .26f}, {52, .46f}, {78, .22f}, {94, .02f}, {180, .01f}}); });
    const auto face = r.reduced(width * 1.62f);
    Gradient fill(Colour(0xff0f0f13), c.x, c.y, Colour(0xff26262b), c.x, face.getBottom(), true);
    fill.addColour(.5, Colour(0xff0f0f13));
    g.setGradientFill(fill);
    g.fillEllipse(face);
    rim(g, c, face.getWidth() / 2, width * .2f, [](float a) { return between(a, {{0, .62f}, {35, .4f}, {80, .12f}, {100, .16f}, {135, .52f}, {165, .42f}, {180, .3f}}); });
}

constexpr float kDimple = 15, kLip = 1.3f;  // the radius of the wheel's dimple, and of the rounded edge round it

// A hollow ball pressed into the wheel for the finger, lit from above and a little from the right: each pixel gets the light
// that a surface leaning as it does there would. So it is dark under its upper edge and bright low down, as a ball is not.
juce::Image makeDimple(float scale) {
    const int size = int(std::ceil(2 * (kDimple + kLip + 1) * scale));
    juce::Image image(juce::Image::ARGB, size, size, true);
    juce::Image::BitmapData to(image, juce::Image::BitmapData::writeOnly);
    const float lx = .28f, ly = -.74f, lz = std::sqrt(1 - lx * lx - ly * ly);              // to the light
    const float hl = std::sqrt(lx * lx + ly * ly + (lz + 1) * (lz + 1)), hx = lx / hl, hy = ly / hl, hz = (lz + 1) / hl;  // halfway to the eye
    const auto smooth = [](float a, float b, float v) {
        v = juce::jlimit(0.f, 1.f, (v - a) / (b - a));
        return v * v * (3 - 2 * v);
    };
    for (int py = 0; py < size; ++py)
        for (int px = 0; px < size; ++px) {
            const float x = ((float(px) + .5f) - float(size) / 2) / scale, y = ((float(py) + .5f) - float(size) / 2) / scale;
            const float r = std::sqrt(x * x + y * y), outer = kDimple + kLip;
            const float cover = juce::jlimit(0.f, 1.f, (outer - r) * scale + .5f);
            if (cover <= 0) continue;
            const float ux = r > 0 ? x / r : 0, uy = r > 0 ? y / r : 0;
            // How steep it is: a ball's inside up to its edge, then the lip, which rounds off to the flat face.
            const float in = std::min(1.f, r / kDimple), steep = .86f * (r < kDimple ? in : 1 - smooth(kDimple, outer, r));
            const float nx = -ux * steep, ny = -uy * steep, nz = std::sqrt(1 - steep * steep);
            const float lit = std::max(0.f, nx * lx + ny * ly + nz * lz), shine = std::max(0.f, nx * hx + ny * hy + nz * hz);
            // The upper edge keeps the light from what is right below it.
            const float towards = (x * lx + y * ly) / std::sqrt(lx * lx + ly * ly) / kDimple;  // 1 at the edge next to the light
            const float shadow = r < kDimple ? 1 - .8f * smooth(-.3f, .75f, towards) : 1;
            float v = 8 + shadow * (74 * lit * lit + 52 * std::pow(shine, 7.f) + 64 * std::pow(shine, 24.f));
            const float lip = std::exp(-std::pow((r - kDimple - .15f) / .62f, 2.f));  // a thin line of light on the far edge
            v += lip * 105 * smooth(.3f, .98f, -towards);
            v *= 1 - .55f * lip * smooth(.1f, .9f, towards);
            const auto level = [v](float more) { return juce::uint8(juce::jlimit(0.f, 255.f, v + more)); };
            to.setPixelColour(px, py, Colour(level(0), level(.5f), level(4)).withAlpha(cover));
        }
    return image;
}

constexpr float kGlassX = 8, kGlassY = 6;  // of the display, round its picture

void drawDisplayFrame(Graphics& g, Rectangle<float> picture) {
    const auto f = picture.expanded(29, 14);
    g.setColour(Colour(0xff000000));
    g.fillRoundedRectangle(f.expanded(1.6f), 1.5f);
    g.setGradientFill(Gradient::vertical(Colour(0xff0e0e10), f.getY(), Colour(0xff1f1f21), f.getBottom()));
    g.fillRect(f);
    juce::Path top, left, right, bottom;  // the edges, mitred
    top.addQuadrilateral(f.getX(), f.getY(), f.getRight(), f.getY(), f.getRight() - 2.6f, f.getY() + 2.6f, f.getX() + 2.6f, f.getY() + 2.6f);
    left.addQuadrilateral(f.getX(), f.getY(), f.getX() + 2.6f, f.getY() + 2.6f, f.getX() + 2.6f, f.getBottom() - 2.6f, f.getX(), f.getBottom());
    right.addQuadrilateral(f.getRight(), f.getY(), f.getRight() - 2.6f, f.getY() + 2.6f, f.getRight() - 2.6f, f.getBottom() - 2.6f, f.getRight(), f.getBottom());
    bottom.addQuadrilateral(f.getX(), f.getBottom(), f.getX() + 2.6f, f.getBottom() - 2.6f, f.getRight() - 2.6f, f.getBottom() - 2.6f, f.getRight(), f.getBottom());
    g.setColour(Colour(0xfff4f4f4));
    g.fillPath(top);
    g.setGradientFill(Gradient::vertical(Colour(0xff4a4a4d), f.getY(), Colour(0xff2c2c2f), f.getBottom()));
    g.fillPath(left);
    g.setColour(Colour(0xff030304));
    g.fillPath(right);
    g.fillPath(bottom);
}

void drawGlass(Graphics& g, Rectangle<float> picture) {  // the K2000's: a flat dark pane, and the display set into it
    const auto f = picture.expanded(19, 15);
    g.setColour(Colour(0xff000000));
    g.fillRoundedRectangle(f.expanded(1.2f), 2.4f);
    g.setGradientFill(Gradient::vertical(Colour(0xff161617), f.getY(), Colour(0xff0b0b0c), f.getBottom()));
    g.fillRoundedRectangle(f, 1.6f);
    g.setColour(Colour(0x58ffffff));
    g.fillRect(f.getX() + 1, f.getY(), f.getWidth() - 2, .9f);
    g.setColour(Colour(0x22ffffff));
    g.fillRect(f.getX() + 1, f.getBottom() + 1.2f, f.getWidth() - 2, .7f);
    g.setColour(Colour(0xff000000));
    g.fillRoundedRectangle(picture.expanded(kGlassX + 2.2f, kGlassY + 2.2f), 2);
}

void drawDrive(Graphics& g, const PanelLayout& l, Rectangle<float> body) {  // the floppy drive's case, with a box for each of the three drives in it
    g.setColour(Colour(0xff000000));
    g.fillRoundedRectangle(body.expanded(1.5f), 2.6f);
    g.setGradientFill(Gradient::vertical(Colour(0xff1b1b1c), body.getY(), Colour(0xff2a2a2b), body.getBottom()));
    g.fillRoundedRectangle(body, 1.6f);
    g.setColour(Colour(0xff87878a));
    g.fillRect(body.getX() + 1, body.getY(), body.getWidth() - 2, 1.f);
    g.setColour(Colour(0xff3c3c3e));
    g.fillRect(body.getX(), body.getY() + 1, .8f, body.getHeight() - 2);
    for (const char* id : {"floppy", "scsi0", "scsi1"}) {
        const auto r = itemOf(l, id).area();
        g.setColour(Colour(0xff000000));
        g.fillRoundedRectangle(r.expanded(1), 2.5f);
        g.setColour(Colour(0xff545457));  // the case's edge below it takes the light
        g.fillRect(r.getX() + 1, r.getBottom() + 1, r.getWidth() - 2, .7f);
        g.setGradientFill(Gradient::vertical(Colour(0xff09090b), r.getY(), Colour(0xff121214), r.getBottom()));
        g.fillRoundedRectangle(r, 1.8f);
    }
}

void drawFace(juce::Image& image, const PanelLayout& l, const Rack& rack, const Lettering& letters) {
    brushed(image, rack);
    Graphics g(image);
    g.addTransform(juce::AffineTransform::scale(float(image.getWidth()) / Panel::kWidth));
    g.setColour(Colour(0xff5b5d62));  // the rack's edges
    g.fillRect(0.f, 0.f, Panel::kWidth, 1.f);
    g.setGradientFill(Gradient::vertical(Colour(0xff000000), kRack - 1, Colour(0x00000000), kRack + 12));
    g.fillRect(0.f, kRack - 1, Panel::kWidth, 13.f);
    g.setColour(Colour(0xff46484d));
    g.fillRect(0.f, kRack - 2.5f, Panel::kWidth, 1.2f);

    letters.logo(g, rack.flat ? Rectangle<float>(28, 7, 184, 25) : Rectangle<float>(28, 9, 213, 29), kWhite);  // the flat one's lines are higher
    for (const auto& [left, right, end] : rack.lines) {
        juce::Path line, tab;
        if (rack.flat) {  // a short thick one, and a thin grey frame that is open below
            g.setColour(Colour(0xff2f9a6c));
            g.fillRect(left, 34.5f, right - left, 2.2f);
            line.startNewSubPath(left + .5f, end);
            line.lineTo(left + .5f, kLineTop + 8);
            line.quadraticTo(left + .5f, kLineTop, left + 8.5f, kLineTop);
            line.lineTo(right - 8.5f, kLineTop);
            line.quadraticTo(right - .5f, kLineTop, right - .5f, kLineTop + 8);
            line.lineTo(right - .5f, end);
            g.setColour(Colour(0xff62666a));
            g.strokePath(line, juce::PathStrokeType(.9f));
            continue;
        }
        g.setColour(rack.sign);
        line.startNewSubPath(left + 3, kLineTop);
        line.lineTo(right - 11, kLineTop);
        line.quadraticTo(right, kLineTop, right, kLineTop + 11);
        line.lineTo(right, end);
        g.strokePath(line, juce::PathStrokeType(1.4f));
        tab.addQuadrilateral(left + 4, kLineTop - .7f, left + 15.5f, kLineTop - .7f, left + 12.5f, kLineTop + 4.2f, left, kLineTop + 4.2f);
        g.fillPath(tab);
    }
    if (rack.flat) {
        const auto [left, right, end] = rack.lines.back();
        juce::Path line;  // round the volume, below the numbers
        line.startNewSubPath(left + .5f, 330);
        line.lineTo(left + .5f, 283);
        line.quadraticTo(left + .5f, 275, left + 8.5f, 275);
        line.lineTo(right - 8.5f, 275);
        line.quadraticTo(right - .5f, 275, right - .5f, 283);
        line.lineTo(right - .5f, 330);
        g.strokePath(line, juce::PathStrokeType(.9f));
        g.setColour(Colour(0xff2f9a6c));
        g.fillRect(84.f, 329.f, 544.f, 1.6f);
    }

    rack.flat ? drawGlass(g, l.display) : drawDisplayFrame(g, l.display);
    drawDrive(g, l, rack.drive);

    for (const auto& i : l.items) {
        if (driveOf(i) >= 0) continue;
        if (is(i, "volume")) {
            drawDial(g, i.area().expanded(1.5f), 2.6f);
            continue;
        }
        if (isSlider(i) || isWheel(i)) {
            const auto c = column(l, i), slot = isWheel(i) ? c.expanded(3, 0) : c.withSizeKeepingCentre(6, c.getHeight());
            g.setColour(Colour(0x20ffffff));
            g.fillRoundedRectangle(slot.translated(0, 1), isWheel(i) ? 8.f : 3.f);
            g.setColour(Colour(0xff060607));
            g.fillRoundedRectangle(slot, isWheel(i) ? 8.f : 3.f);
            continue;
        }
        drawCap(g, letters, rack, l, i, false);
        if (const auto* b = button(i.id); b && int(b->code) >> 3 == 8) drawLight(g, i.x + rack.lightX, i.y + i.h / 2 - .5f, l.light, false);
    }
    drawLight(g, l.midi.x, l.midi.y, l.light, false);

    drawDial(g, l.wheel.expanded(1.5f), 4);

    for (const auto& label : labelsOf(rack, l)) {  // those on the buttons are drawn with them
        bool on = false;
        for (const auto& i : l.items) on = on || (onButton(i) && i.area().contains(label.x, label.y - 4));
        if (!on) drawLabel(g, letters, rack, label);
    }
    g.setColour(kWhite);
    for (const char* id : {"minus", "plus"}) {
        const auto r = itemOf(l, id).area();
        const float half = rack.flat ? 4.f : 6.f, thick = rack.flat ? 1.6f : 2.f, y = r.getY() - (rack.flat ? 8.2f : 9.5f);
        g.fillRect(r.getCentreX() - half, y - thick / 2, 2 * half, thick);
        if (is(itemOf(l, id), "plus")) g.fillRect(r.getCentreX() - thick / 2, y - half, thick, 2 * half);
    }
}

}  // namespace

const PanelLayout& panel_parts::rackLayout(Skin skin, bool flipped) {
    static const PanelLayout k2500{
        {{"chan+", 28, 85, 40, 21}, {"chan-", 28, 131, 40, 21}, {"edit", 40, 219, 40, 21}, {"exit", 578, 219, 40, 21},
         {"soft1", 133.5f, 219, 40, 21}, {"soft2", 208.5f, 219, 40, 21}, {"soft3", 283.5f, 219, 40, 21},
         {"soft4", 358.5f, 219, 40, 21}, {"soft5", 433.5f, 219, 40, 21}, {"soft6", 508.5f, 219, 40, 21},
         {"program", 58, 264, 40, 21}, {"setup", 126, 264, 40, 21}, {"quickaccess", 194, 264, 40, 21}, {"effects", 262, 264, 40, 21},
         {"midi", 330, 264, 40, 21}, {"master", 398, 264, 40, 21}, {"song", 466, 264, 40, 21}, {"disk", 534, 264, 40, 21},
         {"up", 695, 77, 40, 21}, {"left", 649, 118, 40, 21}, {"right", 741, 118, 40, 21}, {"down", 695, 159, 40, 21},
         {"minus", 821, 203, 40, 21}, {"plus", 905, 203, 40, 21},
         {"1", 1008, 62, 40, 21}, {"2", 1066, 62, 40, 21}, {"3", 1124, 62, 40, 21}, {"4", 1008, 108, 40, 21}, {"5", 1066, 108, 40, 21}, {"6", 1124, 108, 40, 21},
         {"7", 1008, 154, 40, 21}, {"8", 1066, 154, 40, 21}, {"9", 1124, 154, 40, 21},
         {"plusminus", 1008, 200, 40, 21}, {"0", 1066, 200, 40, 21}, {"clear", 1124, 200, 40, 21},
         {"cancel", 1022, 251, 52, 21}, {"enter", 1098, 251, 52, 21},
         {"floppy", 647, 263.5f, 256, 21.5f}, {"scsi0", 647, 288, 256, 21.5f}, {"scsi1", 647, 312.5f, 256, 21.5f}, {"volume", 935, 272, 44, 44},
         {"hideKeyboard", 1008, 294, 80, 21}, {"settings", 1098, 294, 80, 21},
         {"dataSlider", 30, 490, 32, 20}, {"pitchWheel", 86, 436, 24, 28}, {"modWheel", 132, 490, 24, 28}, {"pressure", 176, 490, 32, 20},
         {"controlPedal", 228, 490, 32, 20}, {"footSwitch1", 282, 392, 44, 22}, {"footSwitch2", 282, 440, 44, 22}},
        {116, 64, 450, 120}, {346, 368, 830, 176}, {821, 62, 124, 124}, {1012, 12, 156, 17}, {715, 239}, 5.6f,
        109, 368, 526, 372, 522, kRack, Panel::kHeight,
        {50, 255, 560, 40}, {0, 50, Panel::kWidth, 290}, {20, 360, 320, 176}, kK2500.drive};
    static const PanelLayout k2000{
        {{"chan+", 44, 87, 36, 19}, {"chan-", 44, 133, 36, 19}, {"edit", 74, 219, 36, 19}, {"exit", 582, 219, 36, 19},
         {"soft1", 141.5f, 219, 36, 19}, {"soft2", 216.5f, 219, 36, 19}, {"soft3", 291.5f, 219, 36, 19},
         {"soft4", 366.5f, 219, 36, 19}, {"soft5", 441.5f, 219, 36, 19}, {"soft6", 516.5f, 219, 36, 19},
         {"program", 88, 265, 36, 19}, {"setup", 154, 265, 36, 19}, {"quickaccess", 220, 265, 36, 19}, {"effects", 286, 265, 36, 19},
         {"midi", 352, 265, 36, 19}, {"master", 418, 265, 36, 19}, {"song", 484, 265, 36, 19}, {"disk", 550, 265, 36, 19},
         {"up", 700, 74, 36, 19}, {"left", 660, 115, 36, 19}, {"right", 740, 115, 36, 19}, {"down", 700, 156, 36, 19},
         {"minus", 822, 203, 36, 19}, {"plus", 902, 203, 36, 19},
         {"1", 988, 60, 40, 19}, {"2", 1053, 60, 40, 19}, {"3", 1118, 60, 40, 19}, {"4", 988, 105, 40, 19}, {"5", 1053, 105, 40, 19}, {"6", 1118, 105, 40, 19},
         {"7", 988, 150, 40, 19}, {"8", 1053, 150, 40, 19}, {"9", 1118, 150, 40, 19},
         {"plusminus", 988, 195.5f, 40, 19}, {"0", 1053, 195.5f, 40, 19}, {"clear", 1118, 195.5f, 40, 19},
         {"cancel", 988, 240, 70, 19}, {"enter", 1088, 240, 70, 19},
         {"floppy", 653, 263.5f, 294, 21.5f}, {"scsi0", 653, 288, 294, 21.5f}, {"scsi1", 653, 312.5f, 294, 21.5f}, {"volume", 994, 285, 36, 36},
         {"hideKeyboard", 1054, 281.5f, 104, 19}, {"settings", 1054, 306.5f, 104, 19},
         {"dataSlider", 30, 490, 32, 20}, {"pitchWheel", 86, 436, 24, 28}, {"modWheel", 132, 490, 24, 28}, {"pressure", 176, 490, 32, 20},
         {"controlPedal", 228, 490, 32, 20}, {"footSwitch1", 282, 392, 44, 22}, {"footSwitch2", 282, 440, 44, 22}},
        {122, 66, 450, 120}, {346, 368, 830, 176}, {821, 60, 118, 118}, {1016, 11, 156, 17}, {718, 238}, 4,
        109, 368, 526, 372, 522, kRack, Panel::kHeight,
        {80, 255, 530, 40}, {0, 50, Panel::kWidth, 290}, {20, 360, 320, 176}, kK2000.drive};
    static const PanelLayout upsideDown[] = {flippedPad(k2500), flippedPad(k2000)};
    if (flipped) return upsideDown[skin == Skin::K2000];
    return skin == Skin::K2000 ? k2000 : k2500;
}

// The peaks go down 24 dB in a second.
void Panel::updateLights() {
    for (size_t side = 0; side < 2; ++side) {
        level_[side] = std::max(level_[side] - .8f, juce::Decibels::gainToDecibels(processor_.takePeak(int(side))));
        int bars = 0;
        while (bars < kBars && level_[side] >= kBarLevels[bars]) ++bars;
        if (std::exchange(bars_[side], bars) != bars) redraw(now().meter);
    }
}

void Panel::paintDrives(Graphics& g) {
    for (const auto& i : now().items) {
        const int d = driveOf(i);
        if (d < 0) continue;
        const auto r = i.area();
        const auto& rack = rackOf(skin_);
        if (d == over_) {
            g.setColour(Colour(0x18ffffff));
            g.fillRoundedRectangle(r, 1.8f);
            g.setColour(Colour(0xff009646));
            g.drawRoundedRectangle(r.reduced(.5f), 1.8f, 1);
        }
        const auto& disk = disks_[size_t(d)];
        g.setColour(rack.sign);
        letters_->draw(g, std::array{"Floppy", "SCSI 0", "SCSI 1"}[size_t(d)], r.getX() + 8, r.getCentreY() + 4.5f, 13, false);
        g.setColour(Colour(0xff3c3c40));
        g.fillRect(r.getX() + 61, r.getY() + 4.5f, 1.f, r.getHeight() - 9);
        g.setColour(disk.isEmpty() ? Colour(0xffa4a7ae) : kWhite);
        g.setFont(letters_->regular(13));
        g.drawText(disk.isEmpty() ? juce::String("Empty") : disk, r.withTrimmedLeft(70).withTrimmedRight(24), juce::Justification::centredLeft, true);
        juce::Path arrow;
        arrow.addTriangle(-4, -2, 4, -2, 0, 3);
        g.setColour(Colour(0xffa4a7ae));
        g.fillPath(arrow, juce::AffineTransform::translation(r.getRight() - 13, r.getCentreY()));
    }
}

// The meter in its frame, which takes the light from below. Quiet to loud goes from right to left, as on the picture this is made after.
void Panel::paintMeter(Graphics& g) {
    const auto& meter = now().meter;
    const auto m = meter.expanded(3.4f);
    g.setColour(Colour(0xff070708));
    g.fillRect(m);
    juce::Path sill, edge;
    sill.addQuadrilateral(m.getX(), m.getBottom(), m.getX() + 3, m.getBottom() - 2.4f, m.getRight() - 3, m.getBottom() - 2.4f, m.getRight(), m.getBottom());
    edge.addQuadrilateral(m.getRight(), m.getY(), m.getRight() - 3, m.getY() + 2.4f, m.getRight() - 3, m.getBottom() - 2.4f, m.getRight(), m.getBottom());
    g.setColour(Colour(0xff1d1d1f));
    g.fillPath(edge);
    g.setColour(Colour(0xff929294));
    g.fillPath(sill);
    g.setColour(Colour(0xff111111));
    g.fillRect(meter);
    const float step = (meter.getWidth() - 1) / kBars;
    for (size_t side = 0; side < 2; ++side)
        for (int bar = 0; bar < kBars; ++bar) {
            const Colour colour = bar < 6 ? Colour(0xff00e850) : bar < 9 ? Colour(0xffffc400) : Colour(0xffff2418);
            const Rectangle<float> r(meter.getRight() - float(bar + 1) * step + .5f, meter.getY() + 1.4f + float(side) * 7.6f, step - 1.8f, 6.4f);
            const bool lit = bar < bars_[side];
            auto cell = Gradient::vertical(lit ? colour.interpolatedWith(kWhite, .65f) : colour.withMultipliedBrightness(.3f).interpolatedWith(kWhite, .42f), r.getY(),
                                           lit ? colour.darker(.25f) : colour.withMultipliedBrightness(.13f), r.getBottom());
            cell.addColour(.5, lit ? colour : colour.withMultipliedBrightness(.36f));
            cell.addColour(.62, lit ? colour.darker(.15f) : colour.withMultipliedBrightness(.17f));
            g.setGradientFill(cell);
            g.fillRect(r);
        }
}

void Panel::paintMidiLight(Graphics& g) { drawLight(g, now().midi.x, now().midi.y, now().light, midiLit_ > 0); }

float Panel::dialAtFirst(Skin s) { return s >= Skin::K2500 ? rackOf(s).dialAt : 2.4f; }

void Panel::paintRack(Graphics& g) {
    const auto& l = now();
    const auto& rack = rackOf(skin_);
    const float dots = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int width = juce::roundToInt(float(getWidth()) * dots), height = juce::roundToInt(float(width) * kHeight / kWidth);
    if (face_.getWidth() != width) {
        face_ = juce::Image(juce::Image::RGB, width, height, false);
        drawFace(face_, l, rack, *letters_);
        dimple_ = makeDimple(float(width) / kWidth);
    }
    g.setImageResamplingQuality(Graphics::highResamplingQuality);
    const float down = std::round(bar() * float(width) / kWidth) / dots;  // whole dots, so that it stays sharp
    g.fillAll(Colour(0xff1b1c20));
    g.drawImage(face_, Rectangle<float>(0, down, float(getWidth()), float(getWidth()) * kHeight / kWidth));
    g.addTransform(juce::AffineTransform::scale(float(getWidth()) / kWidth).translated(0, down));

    if (os_.isNotEmpty()) {  // as on the K2000 Reborn drawing
        g.setColour(rack.second);
        g.setFont(letters_->regular(14));
        g.drawSingleLineText("OS v" + os_, int(rack.osRight), int(rack.osY), juce::Justification::right);
    }
    const auto look = displayLook(screen_);
    g.setColour(look.paper);
    g.fillRoundedRectangle(l.display.expanded(kGlassX, kGlassY), 1.6f);
    if (on_ && image_.isValid()) {
        g.drawImage(image_, l.display);
    } else {
        g.setColour(look.ink);
        g.setFont(letters_->regular(16));
        g.drawFittedText(message_, l.display.reduced(14).toNearestInt(), juce::Justification::centred, 5);
    }
    if (on_ && message_.isNotEmpty()) {
        g.setColour(Colour(0xffffc060));
        g.setFont(letters_->regular(14));
        g.drawFittedText(message_, 640, 8, 350, 32, juce::Justification::centredLeft, 2);
    }

    for (const auto& i : l.items) {
        if (const auto* b = button(i.id)) {
            if (isDown(int(b->code))) drawCap(g, *letters_, rack, l, i, true);
            if (int(b->code) >> 3 == 8 && on_ && picture_.leds >> (int(b->code) & 7) & 1) drawLight(g, i.x + rack.lightX, i.y + i.h / 2 - .5f, l.light, true);
        } else if (isSwitch(i) && parameter(i.id)->getValue() > .5f) {
            drawCap(g, *letters_, rack, l, i, true);
        } else if (is(i, "volume")) {
            const auto centre = i.area().getCentre();
            const float angle = (parameter(i.id)->getValue() - .5f) * 1.5f * juce::MathConstants<float>::pi;
            const juce::Line<float> mark(centre.getPointOnCircumference(rack.markFrom, angle), centre.getPointOnCircumference(rack.markTo, angle));
            g.setColour(Colour(0xff000000));
            g.drawLine(mark, 3.2f);
            g.setColour(kWhite);
            g.drawLine(mark, 1.7f);
        } else if (isSlider(i) || isWheel(i)) {
            const auto h = handle(i);
            g.setColour(Colour(0xff030304));
            g.fillRoundedRectangle(h.expanded(1), 4);
            auto face = Gradient::vertical(Colour(0xff8a8c92), h.getY(), Colour(0xff2b2c31), h.getBottom());
            face.addColour(.2, Colour(0xff4b4d53));
            g.setGradientFill(face);
            g.fillRoundedRectangle(h, 3.5f);
            g.setColour(kWhite);
            g.fillRect(h.withSizeKeepingCentre(h.getWidth() - 6, 1.5f));
        }
    }
    paintDrives(g);
    if (midiLit_) paintMidiLight(g);

    paintMeter(g);
    paintLearning(g);

    const float across = float(dimple_.getWidth()) * kWidth / float(width);
    g.drawImage(dimple_, Rectangle<float>(across, across).withCentre(l.wheel.getCentre().getPointOnCircumference(rack.dimpleAt, dial_)));

    if (cut()) return;
    for (bool black : {false, true})
        for (int k = 36; k <= 96; ++k) {
            if (isBlack(k) != black) continue;
            const auto key = keyArea(l, k);
            if (!g.clipRegionIntersects(key.getSmallestIntegerContainer())) continue;
            const Colour held(0xff7fa8d8);
            if (!black) {
                g.setColour(Colour(0xff0a0a0c));
                g.fillRect(key);
                g.setGradientFill(Gradient::vertical(k == key_ ? held.darker(.2f) : Colour(0xffd9d9d6), key.getY(), k == key_ ? held : Colour(0xfff7f7f4), key.getY() + 26));
                g.fillRoundedRectangle(key.reduced(.6f, 0).withTrimmedBottom(1), 2);
                continue;
            }
            g.setColour(Colour(0xff000000));
            g.fillRoundedRectangle(key.withTrimmedTop(-2).expanded(.8f, .8f), 2);
            auto top = Gradient::vertical(k == key_ ? held.darker(.5f) : Colour(0xff0f0f13), key.getY(), k == key_ ? held : Colour(0xff3a3a3e), key.getBottom() - 9);
            g.setGradientFill(top);
            g.fillRoundedRectangle(key.reduced(2, 0).withTrimmedBottom(8), 1.6f);
            g.setColour(Colour(0x50ffffff));
            g.fillRect(key.getX() + 3, key.getBottom() - 9, key.getWidth() - 6, .9f);
        }
}
