#include "FlatButton.h"

namespace {

using juce::Colour;
const Colour kWhite(0xfff6f6f8), kGrey(0xffa9acb4);

juce::Path star(juce::Point<float> c, float size) {
    juce::Path p;
    p.addStar(c, 5, size * .45f, size);
    return p;
}

}  // namespace

juce::Colour& accent() {
    static Colour colour(0xff00ff6e);
    return colour;
}

void FlatButton::paintButton(juce::Graphics& g, bool over, bool down) {
    const auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();
    const juce::Graphics::ScopedSaveState whole(g);
    if (!isEnabled()) g.setOpacity(.35f), g.beginTransparencyLayer(.35f);
    const Colour sign = shape == Star ? (on ? Colour(0xffffc83c) : over ? kWhite : Colour(0xff6c6f78)) : down ? accent() : kWhite;
    if (shape == Tab) {
        g.setColour(on ? Colour(0xff121316) : over ? Colour(0xff3a3b41) : Colour(0xff26272b));
        g.fillRoundedRectangle(r.withTrimmedBottom(-4).reduced(0, 1), 4);
        g.setColour(on ? accent() : Colour(0x00000000));
        g.fillRect(r.withTop(r.getBottom() - 2.5f).reduced(8, 0));
        g.setColour(on ? kWhite : kGrey);
        g.setFont(letters->bold(14.5f));
        g.drawText(getButtonText(), r, juce::Justification::centred);
    } else if (shape == Tag) {
        g.setColour(down ? accent().withMultipliedBrightness(.35f) : over ? Colour(0xff303238) : Colour(0xff1b1c20));
        g.fillRoundedRectangle(r, 3);
        g.setColour(on ? accent() : over ? kWhite : Colour(0xff6c6f78));
        g.drawRoundedRectangle(r.reduced(.6f), 3, 1.2f);
        g.setFont(letters->bold(12));
        g.drawText(getButtonText(), r, juce::Justification::centred);
    } else if (shape != Star && shape != Cross) {
        g.setColour(Colour(0xff050506));
        const float round = r.getHeight() < 16 ? 3.f : 5.f;
        g.fillRoundedRectangle(r, round);
        g.setGradientFill(juce::ColourGradient::vertical(Colour(over ? 0xff6c6d73 : 0xff4b4c51), 1, Colour(0xff17181b), r.getHeight() - 1));
        g.fillRoundedRectangle(r.reduced(1.2f), round - 1);
    }
    g.setColour(sign);
    if (shape == Word) {
        g.setFont(letters->slanted(13.5f));
        g.drawText(getButtonText(), r, juce::Justification::centred);
    } else if (shape == Star) {
        on ? g.fillPath(star(r.getCentre(), 8.5f)) : g.strokePath(star(r.getCentre(), 8), juce::PathStrokeType(1.3f));
    } else if (shape == Cross) {
        const auto c = r.getCentre();
        g.setColour(over || down ? Colour(0xff4a4c53) : Colour(0xff303238));
        g.fillEllipse(juce::Rectangle<float>(17, 17).withCentre(c));
        g.setColour(over ? kWhite : Colour(0xffc6c9d0));
        for (const float s : {-1.f, 1.f}) g.drawLine(c.x - 3.6f, c.y - 3.6f * s, c.x + 3.6f, c.y + 3.6f * s, 1.7f);
    } else if (shape == Up || shape == Down) {
        juce::Path arrow;
        arrow.addTriangle(-4, 2.5f, 4, 2.5f, 0, -3);
        g.fillPath(arrow, juce::AffineTransform::rotation(shape == Down ? juce::MathConstants<float>::pi : 0).translated(r.getCentre()));
    } else if (shape != Tab && shape != Tag) {
        juce::Path arrow;
        arrow.addTriangle(-4.5f, -6, -4.5f, 6, 6, 0);
        g.fillPath(arrow, juce::AffineTransform::rotation(shape == Back ? juce::MathConstants<float>::pi : 0).translated(r.getCentre()));
    }
    if (hasKeyboardFocus(true)) {
        g.setColour(accent());
        g.drawRoundedRectangle(r.reduced(1), 4, 1);
    }
    if (!isEnabled()) g.endTransparencyLayer();
}
