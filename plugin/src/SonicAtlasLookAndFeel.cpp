#include "SonicAtlasLookAndFeel.h"
#include <cmath>

namespace panchathurya
{

SonicAtlasLookAndFeel::SonicAtlasLookAndFeel()
{
    setColour(juce::ComboBox::backgroundColourId, Palette::glassDark);
    setColour(juce::ComboBox::textColourId, Palette::textPrimary);
    setColour(juce::ComboBox::outlineColourId, Palette::glassBorder);
    setColour(juce::ComboBox::arrowColourId, Palette::textMuted);

    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff141720));
    setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::goldDim);
    setColour(juce::PopupMenu::highlightedTextColourId, Palette::goldBright);

    setColour(juce::Slider::textBoxTextColourId, Palette::textPrimary);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void SonicAtlasLookAndFeel::drawMacroIcon(juce::Graphics& g, juce::Rectangle<float> b, int iconType, juce::Colour col)
{
    g.setColour(col);
    const auto c = b.getCentre();
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.35f;

    if (iconType == 0)
    {
        // LOFI: Crisp 4-point star sparkle + orbiting micro-star & dust dots
        auto drawFourPointStar = [&g](float sx, float sy, float sr, float alpha) {
            juce::Path star;
            star.startNewSubPath(sx, sy - sr);
            star.quadraticTo(sx + sr * 0.22f, sy - sr * 0.22f, sx + sr, sy);
            star.quadraticTo(sx + sr * 0.22f, sy + sr * 0.22f, sx, sy + sr);
            star.quadraticTo(sx - sr * 0.22f, sy + sr * 0.22f, sx - sr, sy);
            star.quadraticTo(sx - sr * 0.22f, sy - sr * 0.22f, sx, sy - sr);
            star.closeSubPath();
            g.setColour(Palette::goldBright.withAlpha(alpha));
            g.fillPath(star);
        };
        drawFourPointStar(c.x, c.y, r * 0.88f, 0.95f);
        drawFourPointStar(c.x - r * 0.65f, c.y - r * 0.55f, r * 0.34f, 0.72f);
        g.setColour(col.withAlpha(0.75f));
        g.fillEllipse(c.x + r * 0.52f, c.y + r * 0.44f, 3.2f, 3.2f);
        g.fillEllipse(c.x + r * 0.45f, c.y - r * 0.62f, 2.4f, 2.4f);
    }
    else if (iconType == 1)
    {
        // TRANSIENT: Sharp impulse spike + forward arrow
        juce::Path p;
        p.startNewSubPath(c.x - r, c.y);
        p.lineTo(c.x - r * 0.48f, c.y);
        p.lineTo(c.x - r * 0.20f, c.y - r * 0.92f);
        p.lineTo(c.x + r * 0.14f, c.y + r * 0.62f);
        p.lineTo(c.x + r * 0.38f, c.y);
        p.lineTo(c.x + r * 0.95f, c.y);
        g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path arrow;
        arrow.startNewSubPath(c.x + r * 0.55f, c.y - r * 0.38f);
        arrow.lineTo(c.x + r * 0.98f, c.y);
        arrow.lineTo(c.x + r * 0.55f, c.y + r * 0.38f);
        g.strokePath(arrow, juce::PathStrokeType(2.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
    else if (iconType == 2)
    {
        // WIDTH: Interlocking stereo rings
        const float cr = r * 0.58f;
        g.drawEllipse(c.x - cr * 1.45f, c.y - cr, cr * 2.0f, cr * 2.0f, 1.9f);
        g.drawEllipse(c.x - cr * 0.55f, c.y - cr, cr * 2.0f, cr * 2.0f, 1.9f);
    }
    else
    {
        // REVERB: Sacred 8-petal lotus / mandala diffusion emblem (Sonic Atlas Stage style)
        g.setColour(col);
        g.fillEllipse(c.x - r * 0.16f, c.y - r * 0.16f, r * 0.32f, r * 0.32f);
        g.setColour(col.withAlpha(0.55f));
        g.drawEllipse(c.x - r * 0.94f, c.y - r * 0.94f, r * 1.88f, r * 1.88f, 1.05f);

        for (int i = 0; i < 8; ++i)
        {
            const float ang = i * juce::MathConstants<float>::twoPi / 8.0f;
            const float ux = std::cos(ang), uy = std::sin(ang);
            const float px = -uy, py = ux;
            const float innerDist = r * 0.24f;
            const float outerDist = r * 0.96f;
            const float midDist   = r * 0.62f;
            const float halfW     = r * 0.21f;

            juce::Path petal;
            petal.startNewSubPath(c.x + ux * innerDist, c.y + uy * innerDist);
            petal.quadraticTo(c.x + ux * midDist + px * halfW, c.y + uy * midDist + py * halfW,
                              c.x + ux * outerDist, c.y + uy * outerDist);
            petal.quadraticTo(c.x + ux * midDist - px * halfW, c.y + uy * midDist - py * halfW,
                              c.x + ux * innerDist, c.y + uy * innerDist);
            petal.closeSubPath();
            g.setColour(col.withAlpha((i % 2 == 0) ? 0.22f : 0.12f));
            g.fillPath(petal);
            g.setColour(col.withAlpha((i % 2 == 0) ? 0.90f : 0.68f));
            g.strokePath(petal, juce::PathStrokeType(1.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void SonicAtlasLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPosProportional, float rotaryStartAngle,
                                             float rotaryEndAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float>(static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(width), static_cast<float>(height)).reduced(6.0f);
    const float diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f;

    // Inner dark glass disc
    const float innerR = radius * 0.76f;
    g.setColour(juce::Colour(0xcc12141a));
    g.fillEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f);
    g.setColour(juce::Colour(0x33ffffff));
    g.drawEllipse(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

    // Background arc track
    const float strokeW = juce::jlimit(2.3f, 4.4f, radius * 0.145f);
    const float arcRadius = radius * 0.88f;
    juce::Path bgArc;
    bgArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                        rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0x44ffffff));
    g.strokePath(bgArc, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active glowing gold value arc
    const float toAngle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    if (sliderPosProportional > 0.005f)
    {
        juce::Path valArc;
        valArc.addCentredArc(centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                             rotaryStartAngle, toAngle, true);
        g.setColour(Palette::gold.withAlpha(0.32f));
        g.strokePath(valArc, juce::PathStrokeType(strokeW * 1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour(Palette::goldBright);
        g.strokePath(valArc, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Center icon or clean rotary indicator dot
    const int iconType = slider.getProperties().getWithDefault("macroIconType", -1);
    if (iconType >= 0)
    {
        drawMacroIcon(g, juce::Rectangle<float>(centre.x - innerR, centre.y - innerR, innerR * 2.0f, innerR * 2.0f),
                      iconType, Palette::goldBright);
    }
    else
    {
        const float dotR = innerR * 0.62f;
        const float dx = centre.x + std::sin(toAngle) * dotR;
        const float dy = centre.y - std::cos(toAngle) * dotR;
        g.setColour(Palette::goldBright);
        g.fillEllipse(dx - 2.6f, dy - 2.6f, 5.2f, 5.2f);
    }
}

void SonicAtlasLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                                         int buttonX, int buttonY, int buttonW, int buttonH,
                                         juce::ComboBox& /*box*/)
{
    auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
    g.setColour(juce::Colour(0xd0161922));
    g.fillRoundedRectangle(r, 7.0f);
    g.setColour(Palette::glassBorder);
    g.drawRoundedRectangle(r, 7.0f, 1.0f);

    juce::Path arrow;
    const float cx = static_cast<float>(buttonX) + static_cast<float>(buttonW) * 0.5f;
    const float cy = static_cast<float>(buttonY) + static_cast<float>(buttonH) * 0.5f;
    arrow.startNewSubPath(cx - 4.0f, cy - 1.8f);
    arrow.lineTo(cx, cy + 2.6f);
    arrow.lineTo(cx + 4.0f, cy - 1.8f);
    g.setColour(Palette::textMuted);
    g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void SonicAtlasLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height)
{
    g.fillAll(juce::Colour(0xff141720));
    g.setColour(Palette::glassBorder);
    g.drawRect(0, 0, width, height, 1);
}

void SonicAtlasLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                                 const juce::Colour& backgroundColour,
                                                 bool shouldDrawButtonAsHighlighted,
                                                 bool shouldDrawButtonAsDown)
{
    auto r = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool toggled = button.getToggleState();

    juce::Colour fill = backgroundColour;
    if (toggled)
        fill = Palette::gold.withAlpha(0.24f);
    else if (shouldDrawButtonAsDown)
        fill = fill.brighter(0.18f);
    else if (shouldDrawButtonAsHighlighted)
        fill = fill.brighter(0.08f);

    g.setColour(fill);
    g.fillRoundedRectangle(r, 7.0f);

    g.setColour(toggled ? Palette::goldBright.withAlpha(0.85f) : Palette::glassBorder);
    g.drawRoundedRectangle(r, 7.0f, 1.0f);
}

void SonicAtlasLookAndFeel::drawButtonVectorIcon(juce::Graphics& g, juce::Rectangle<float> b, int btnIconType, juce::Colour col)
{
    g.setColour(col);
    const auto c = b.getCentre();
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.36f;

    if (btnIconType == 1) // Globe Atlas
    {
        g.drawEllipse(c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.3f);
        g.drawEllipse(c.x - r * 0.44f, c.y - r, r * 0.88f, r * 2.0f, 1.15f);
        g.drawLine(c.x - r * 0.92f, c.y - r * 0.35f, c.x + r * 0.92f, c.y - r * 0.35f, 1.05f);
        g.drawLine(c.x - r * 0.92f, c.y + r * 0.35f, c.x + r * 0.92f, c.y + r * 0.35f, 1.05f);
    }
    else if (btnIconType == 2) // Piano Keys (Stage)
    {
        auto rect = juce::Rectangle<float>(c.x - r, c.y - r * 0.78f, r * 2.0f, r * 1.56f);
        g.drawRoundedRectangle(rect, 2.0f, 1.3f);
        g.fillRoundedRectangle(rect.getX() + rect.getWidth() * 0.23f, rect.getY(), rect.getWidth() * 0.19f, rect.getHeight() * 0.55f, 0.8f);
        g.fillRoundedRectangle(rect.getX() + rect.getWidth() * 0.58f, rect.getY(), rect.getWidth() * 0.19f, rect.getHeight() * 0.55f, 0.8f);
        g.drawLine(rect.getX() + rect.getWidth() * 0.325f, rect.getY() + rect.getHeight() * 0.55f, rect.getX() + rect.getWidth() * 0.325f, rect.getBottom(), 1.1f);
        g.drawLine(rect.getX() + rect.getWidth() * 0.675f, rect.getY() + rect.getHeight() * 0.55f, rect.getX() + rect.getWidth() * 0.675f, rect.getBottom(), 1.1f);
    }
    else if (btnIconType == 3) // Waveform Folder (+ Load WAVs)
    {
        juce::Path folder;
        folder.startNewSubPath(c.x - r, c.y - r * 0.72f);
        folder.lineTo(c.x - r * 0.25f, c.y - r * 0.72f);
        folder.lineTo(c.x - r * 0.05f, c.y - r * 0.45f);
        folder.lineTo(c.x + r, c.y - r * 0.45f);
        folder.lineTo(c.x + r, c.y + r * 0.75f);
        folder.lineTo(c.x - r, c.y + r * 0.75f);
        folder.closeSubPath();
        g.strokePath(folder.createPathWithRoundedCorners(2.0f), juce::PathStrokeType(1.3f));
        const float hs[4] = { 0.22f, 0.42f, 0.32f, 0.18f };
        for (int i = 0; i < 4; ++i)
        {
            const float x = c.x - r * 0.48f + i * r * 0.32f;
            const float h = r * hs[i];
            g.drawLine(x, c.y + r * 0.16f - h, x, c.y + r * 0.16f + h, 1.35f);
        }
    }
    else if (btnIconType == 4) // Mixer Faders (Edit) with hollow console caps
    {
        for (int i = 0; i < 3; ++i)
        {
            const float x = c.x + (i - 1) * r * 0.66f;
            const float ky = c.y + (i == 1 ? r * 0.32f : -r * 0.28f);
            g.drawLine(x, c.y - r * 0.95f, x, ky - 2.4f, 1.3f);
            g.drawLine(x, ky + 2.4f, x, c.y + r * 0.95f, 1.3f);
            g.drawRoundedRectangle(x - 2.3f, ky - 2.1f, 4.6f, 4.2f, 1.2f, 1.3f);
        }
    }
    else if (btnIconType == 5) // Precision Machined 8-Tooth Hardware Gear (Settings)
    {
        juce::Path gear;
        const int teeth = 8;
        const float outerR = r * 0.96f;
        const float rootR = r * 0.68f;
        for (int i = 0; i < teeth; ++i)
        {
            const float a0 = (i * juce::MathConstants<float>::twoPi / teeth);
            const float step = juce::MathConstants<float>::twoPi / teeth;
            const float t1 = a0 + step * 0.14f;
            const float t2 = a0 + step * 0.36f;
            const float t3 = a0 + step * 0.62f;
            const float t4 = a0 + step * 0.86f;
            if (i == 0) gear.startNewSubPath(c.x + std::cos(t1) * outerR, c.y + std::sin(t1) * outerR);
            else        gear.lineTo(c.x + std::cos(t1) * outerR, c.y + std::sin(t1) * outerR);
            gear.lineTo(c.x + std::cos(t2) * outerR, c.y + std::sin(t2) * outerR);
            gear.lineTo(c.x + std::cos(t3) * rootR, c.y + std::sin(t3) * rootR);
            gear.lineTo(c.x + std::cos(t4) * rootR, c.y + std::sin(t4) * rootR);
        }
        gear.closeSubPath();
        g.strokePath(gear, juce::PathStrokeType(1.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawEllipse(c.x - r * 0.30f, c.y - r * 0.30f, r * 0.60f, r * 0.60f, 1.25f);
    }
    else if (btnIconType == 6) // Sequencer Grid (3x3 Steps)
    {
        const float cell = r * 0.46f;
        const float gap = r * 0.24f;
        for (int row = 0; row < 3; ++row)
            for (int colIdx = 0; colIdx < 3; ++colIdx)
            {
                const float cx = c.x + (colIdx - 1) * (cell + gap) - cell * 0.5f;
                const float cy = c.y + (row - 1) * (cell + gap) - cell * 0.5f;
                if ((row + colIdx) % 2 == 1) g.fillRoundedRectangle(cx, cy, cell, cell, 1.0f);
                else                         g.drawRoundedRectangle(cx, cy, cell, cell, 1.0f, 1.1f);
            }
    }
    else if (btnIconType == 7 || btnIconType == 13) // Heart Outline (7) / Filled (13)
    {
        juce::Path h;
        h.startNewSubPath(c.x, c.y + r * 0.78f);
        h.cubicTo(c.x - r * 1.15f, c.y + r * 0.12f, c.x - r * 0.95f, c.y - r * 0.85f, c.x, c.y - r * 0.25f);
        h.cubicTo(c.x + r * 0.95f, c.y - r * 0.85f, c.x + r * 1.15f, c.y + r * 0.12f, c.x, c.y + r * 0.78f);
        h.closeSubPath();
        if (btnIconType == 13) g.fillPath(h);
        else                   g.strokePath(h, juce::PathStrokeType(1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else if (btnIconType == 8 || btnIconType == 9) // Sleek Chevron Left (8) / Right (9)
    {
        juce::Path chev;
        const float dir = (btnIconType == 8) ? -1.0f : 1.0f;
        chev.startNewSubPath(c.x - dir * r * 0.28f, c.y - r * 0.58f);
        chev.lineTo(c.x + dir * r * 0.34f, c.y);
        chev.lineTo(c.x - dir * r * 0.28f, c.y + r * 0.58f);
        g.strokePath(chev, juce::PathStrokeType(1.65f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
    else if (btnIconType == 10) // Crisp Vector Close X
    {
        const float k = r * 0.55f;
        g.drawLine(c.x - k, c.y - k, c.x + k, c.y + k, 1.75f);
        g.drawLine(c.x + k, c.y - k, c.x - k, c.y + k, 1.75f);
    }
    else if (btnIconType == 11) // Crisp Play Triangle
    {
        juce::Path tri;
        tri.startNewSubPath(c.x - r * 0.42f, c.y - r * 0.62f);
        tri.lineTo(c.x + r * 0.68f, c.y);
        tri.lineTo(c.x - r * 0.42f, c.y + r * 0.62f);
        tri.closeSubPath();
        g.fillPath(tri);
    }
    else if (btnIconType == 12 || btnIconType == 14) // Library Drawer Slanted Bars + Chevron (12=Closed, 14=Open)
    {
        g.drawLine(c.x - r * 0.72f, c.y - r * 0.55f, c.x - r * 0.72f, c.y + r * 0.55f, 1.55f);
        g.drawLine(c.x - r * 0.34f, c.y - r * 0.55f, c.x - r * 0.34f, c.y + r * 0.55f, 1.55f);
        g.drawLine(c.x + r * 0.04f, c.y - r * 0.50f, c.x + r * 0.22f, c.y + r * 0.55f, 1.55f);
        const float dir = (btnIconType == 14) ? -1.0f : 1.0f;
        juce::Path chev;
        chev.startNewSubPath(c.x + r * 0.56f - dir * r * 0.16f, c.y - r * 0.35f);
        chev.lineTo(c.x + r * 0.56f + dir * r * 0.22f, c.y);
        chev.lineTo(c.x + r * 0.56f - dir * r * 0.16f, c.y + r * 0.35f);
        g.strokePath(chev, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
}

void SonicAtlasLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                           bool /*shouldDrawButtonAsHighlighted*/, bool /*shouldDrawButtonAsDown*/)
{
    const auto font = getTextButtonFont(button, button.getHeight());
    g.setFont(font);
    const auto col = button.findColour(button.getToggleState()
                                           ? juce::TextButton::textColourOnId
                                           : juce::TextButton::textColourOffId)
                           .withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f);
    g.setColour(col);

    const int iconType = button.getProperties().getWithDefault("btnIconType", 0);
    auto textBounds = button.getLocalBounds();
    if (iconType > 0)
    {
        if (button.getButtonText().isEmpty())
        {
            drawButtonVectorIcon(g, textBounds.toFloat(), iconType, col);
        }
        else
        {
            auto iconArea = textBounds.removeFromLeft(22).toFloat().translated(3.0f, 0.0f);
            drawButtonVectorIcon(g, iconArea, iconType, col);
            g.setColour(col);
            g.drawFittedText(button.getButtonText(), textBounds.reduced(2, 0), juce::Justification::centredLeft, 1);
        }
    }
    else
    {
        g.drawFittedText(button.getButtonText(), textBounds.reduced(4, 0), juce::Justification::centred, 1);
    }
}

} // namespace panchathurya
