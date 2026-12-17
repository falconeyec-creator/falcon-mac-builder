#include "HexPadMatrix.h"
#include "SonicAtlasLookAndFeel.h"
#include <cmath>

namespace panchathurya
{

HexPadMatrix::HexPadMatrix()
{
    for (int i = 0; i < kNumSlots; ++i)
        slots[static_cast<size_t>(i)].name = PackManager::getDefaultSlotName(i);
}

void HexPadMatrix::setSlots(const std::array<SlotData, kNumSlots>& newSlots)
{
    slots = newSlots;
    repaint();
}

void HexPadMatrix::setActiveMask(uint64_t mask)
{
    if (activeMask != mask)
    {
        activeMask = mask;
        repaint();
    }
}

void HexPadMatrix::setPlayheads(const std::array<float, kNumSlots>& newPlayheads)
{
    bool changed = false;
    for (size_t i = 0; i < kNumSlots; ++i)
    {
        if (std::abs(playheads[i] - newPlayheads[i]) > 0.008f)
        {
            changed = true;
            break;
        }
    }
    if (changed)
    {
        playheads = newPlayheads;
        repaint();
    }
}

void HexPadMatrix::setSelectedSlot(int slotIndex)
{
    selectedSlot = juce::jlimit(0, kNumSlots - 1, slotIndex);
    repaint();
}

void HexPadMatrix::resized()
{
    rebuildGeometry();
}

void HexPadMatrix::rebuildGeometry()
{
    modButtons.clear();
    const float w = static_cast<float>(getWidth());
    const float h = static_cast<float>(getHeight());
    if (w < 100.0f || h < 60.0f) return;

    const float sidePad = 24.0f;
    const float groupGap = w * 0.032f;
    const float groupWidth = (w - sidePad * 2.0f - groupGap * 2.0f) / 3.0f;

    // 7 lower hexagons span width -> stepX = groupWidth / 7.2
    const float hexR = juce::jmin(groupWidth / 14.5f, h * 0.145f);
    const float dx = hexR * 1.88f;
    const float lowerY = h * 0.67f;
    const float upperY = lowerY - hexR * 1.56f;
    const float modY = h * 0.09f;
    const float modH = juce::jmin(26.0f, h * 0.18f);
    const float modW = juce::jmin(34.0f, hexR * 1.48f);

    // 12 chromatic keys per octave: 7 natural notes (C,D,E,F,G,A,B) + 5 accidentals (C#,D#,F#,G#,A#)
    struct KeyOffset { float xUnits; bool upper; };
    static const KeyOffset keyOffsets[12] = {
        { 0.0f, false }, // C
        { 0.5f, true  }, // C#
        { 1.0f, false }, // D
        { 1.5f, true  }, // D#
        { 2.0f, false }, // E
        { 3.0f, false }, // F
        { 3.5f, true  }, // F#
        { 4.0f, false }, // G
        { 4.5f, true  }, // G#
        { 5.0f, false }, // A
        { 5.5f, true  }, // A#
        { 6.0f, false }  // B
    };

    static const char* modLabels[3][5] = {
        { "/2", "x2", "REV", "DN", "UP" },
        { "<",  "<<", "I",   "II", "III" },
        { "STP","RIS","It",  "IIt","IIIt" }
    };

    for (int g = 0; g < 3; ++g)
    {
        const float gx = sidePad + g * (groupWidth + groupGap);
        const float spanW = 6.0f * dx;
        const float startX = gx + (groupWidth - spanW) * 0.5f;

        for (int k = 0; k < 12; ++k)
        {
            const int idx = g * 12 + k;
            auto& pad = hexPads[static_cast<size_t>(idx)];
            pad.slotIndex = idx;
            pad.radius = hexR;
            pad.isUpper = keyOffsets[k].upper;
            pad.centre = { startX + keyOffsets[k].xUnits * dx,
                           keyOffsets[k].upper ? upperY : lowerY };
        }

        // Top modifier buttons positioned over the octave (2 on left, 3 on right like Sonic Atlas)
        const float modXPositions[5] = {
            startX + 0.0f * dx,
            startX + 1.2f * dx,
            startX + 3.8f * dx,
            startX + 4.9f * dx,
            startX + 6.0f * dx
        };

        for (int m = 0; m < 5; ++m)
        {
            ModButtonRect mb;
            mb.group = g;
            mb.index = m;
            mb.label = modLabels[g][m];
            mb.bounds = juce::Rectangle<float>(modXPositions[m] - modW * 0.5f, modY, modW, modH);
            modButtons.push_back(mb);
        }
    }
}

juce::Path HexPadMatrix::makeRoundedHexagon(juce::Point<float> c, float r)
{
    juce::Path p;
    juce::Point<float> pts[6];
    for (int i = 0; i < 6; ++i)
    {
        // Pointy-top hexagon (like Sonic Atlas)
        const float angle = juce::MathConstants<float>::pi / 6.0f + i * (juce::MathConstants<float>::pi / 3.0f);
        pts[i] = { c.x + std::cos(angle) * r, c.y + std::sin(angle) * r };
    }
    p.startNewSubPath(pts[0]);
    for (int i = 1; i < 6; ++i)
        p.lineTo(pts[i]);
    p.closeSubPath();
    return p.createPathWithRoundedCorners(4.5f);
}

void HexPadMatrix::drawPadIcon(juce::Graphics& g, juce::Point<float> c, float r, int group, juce::Colour col)
{
    g.setColour(col);
    const float s = r * 0.36f;

    if (group == 0)
    {
        // Engraved double-beamed eighth-note pair
        g.fillEllipse(c.x - s * 0.95f, c.y + s * 0.12f, s * 0.62f, s * 0.44f);
        g.fillEllipse(c.x + s * 0.25f, c.y - s * 0.02f, s * 0.62f, s * 0.44f);
        g.drawLine(c.x - s * 0.36f, c.y + s * 0.32f, c.x - s * 0.36f, c.y - s * 0.72f, 1.45f);
        g.drawLine(c.x + s * 0.84f, c.y + s * 0.18f, c.x + s * 0.84f, c.y - s * 0.86f, 1.45f);
        g.drawLine(c.x - s * 0.36f, c.y - s * 0.72f, c.x + s * 0.84f, c.y - s * 0.86f, 2.0f);
        g.drawLine(c.x - s * 0.36f, c.y - s * 0.42f, c.x + s * 0.84f, c.y - s * 0.56f, 1.3f);
    }
    else if (group == 1)
    {
        // Angled Sri Lankan Panchathurya Barrel Drum (Geta Bera silhouette + V lacing)
        g.saveState();
        g.addTransform(juce::AffineTransform::rotation(-0.30f, c.x, c.y));
        const float bw = s * 1.75f, bh = s * 0.96f;
        juce::Path shell;
        shell.startNewSubPath(c.x - bw * 0.5f, c.y - bh * 0.45f);
        shell.quadraticTo(c.x, c.y - bh * 0.65f, c.x + bw * 0.5f, c.y - bh * 0.45f);
        shell.startNewSubPath(c.x - bw * 0.5f, c.y + bh * 0.45f);
        shell.quadraticTo(c.x, c.y + bh * 0.65f, c.x + bw * 0.5f, c.y + bh * 0.45f);
        g.strokePath(shell, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawEllipse(c.x - bw * 0.5f - s * 0.16f, c.y - bh * 0.45f, s * 0.32f, bh * 0.90f, 1.3f);
        g.drawEllipse(c.x + bw * 0.5f - s * 0.16f, c.y - bh * 0.45f, s * 0.32f, bh * 0.90f, 1.2f);
        g.drawLine(c.x - bw * 0.35f, c.y - bh * 0.46f, c.x - bw * 0.05f, c.y + bh * 0.46f, 1.0f);
        g.drawLine(c.x - bw * 0.05f, c.y + bh * 0.46f, c.x + bw * 0.25f, c.y - bh * 0.46f, 1.0f);
        g.drawLine(c.x + bw * 0.25f, c.y - bh * 0.46f, c.x + bw * 0.44f, c.y + bh * 0.38f, 1.0f);
        g.restoreState();
    }
    else
    {
        // 7-bar symmetrical studio waveform crest
        const float heights[7] = { 0.24f, 0.52f, 0.78f, 1.0f, 0.78f, 0.52f, 0.24f };
        for (int i = 0; i < 7; ++i)
        {
            const float bx = c.x + (i - 3) * s * 0.31f;
            const float bh = s * 1.34f * heights[i];
            g.drawLine(bx, c.y - bh * 0.5f, bx, c.y + bh * 0.5f, 1.55f);
        }
    }
}

bool HexPadMatrix::isModActive(int group, int index) const
{
    if (group == 0)
    {
        if (index == 0) return mods.halfTime;
        if (index == 1) return mods.doubleTime;
        if (index == 2) return mods.reverse;
        if (index == 3) return mods.pitchDrop;
        if (index == 4) return mods.octaveUp;
    }
    else if (group == 1)
    {
        if (index == 0) return mods.stutter8;
        if (index == 1) return mods.stutter16;
        if (index >= 2) return mods.variation == (index - 2);
    }
    else if (group == 2)
    {
        if (index == 0) return mods.tapeStop;
        if (index == 1) return mods.pitchRise;
        if (index >= 2) return mods.articulation == (index - 2);
    }
    return false;
}

void HexPadMatrix::paint(juce::Graphics& g)
{
    // Subtle dark footer floor gradient
    juce::ColourGradient footerGrad(juce::Colour(0x00090b0f), 0.0f, 0.0f,
                                    juce::Colour(0xf006070a), 0.0f, static_cast<float>(getHeight()), false);
    g.setGradientFill(footerGrad);
    g.fillRect(getLocalBounds());

    // Draw modifier buttons with precision vector arrows & glide curves
    for (size_t i = 0; i < modButtons.size(); ++i)
    {
        const auto& mb = modButtons[i];
        const bool active = isModActive(mb.group, mb.index);
        const bool hovered = (hoveredMod == static_cast<int>(i));

        g.setColour(active ? Palette::gold.withAlpha(0.28f)
                           : (hovered ? juce::Colour(0xff2b2f3a) : juce::Colour(0xff1e212a)));
        g.fillRoundedRectangle(mb.bounds, 7.0f);

        g.setColour(active ? Palette::goldBright : Palette::glassBorder);
        g.drawRoundedRectangle(mb.bounds, 7.0f, active ? 1.4f : 1.0f);

        const auto fgCol = active ? Palette::goldBright : Palette::textPrimary.withAlpha(0.88f);
        g.setColour(fgCol);
        const auto c = mb.bounds.getCentre();
        const float r = 4.6f;

        if (mb.group == 0 && mb.index == 2) // Reverse Arrow Left
        {
            juce::Path p;
            p.startNewSubPath(c.x + r, c.y); p.lineTo(c.x - r, c.y);
            p.startNewSubPath(c.x - r * 0.25f, c.y - r * 0.75f); p.lineTo(c.x - r, c.y); p.lineTo(c.x - r * 0.25f, c.y + r * 0.75f);
            g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }
        else if (mb.group == 0 && mb.index == 3) // Pitch Drop Arrow Down
        {
            juce::Path p;
            p.startNewSubPath(c.x, c.y - r); p.lineTo(c.x, c.y + r);
            p.startNewSubPath(c.x - r * 0.75f, c.y + r * 0.25f); p.lineTo(c.x, c.y + r); p.lineTo(c.x + r * 0.75f, c.y + r * 0.25f);
            g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }
        else if (mb.group == 0 && mb.index == 4) // Octave Arrow Up
        {
            juce::Path p;
            p.startNewSubPath(c.x, c.y + r); p.lineTo(c.x, c.y - r);
            p.startNewSubPath(c.x - r * 0.75f, c.y - r * 0.25f); p.lineTo(c.x, c.y - r); p.lineTo(c.x + r * 0.75f, c.y - r * 0.25f);
            g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
        }
        else if (mb.group == 2 && mb.index == 0) // Tape Stop Glide Down Curve
        {
            juce::Path p;
            p.startNewSubPath(c.x - r * 1.2f, c.y - r * 0.7f);
            p.cubicTo(c.x - r * 0.1f, c.y - r * 0.7f, c.x + r * 0.1f, c.y + r * 0.7f, c.x + r * 1.2f, c.y + r * 0.7f);
            g.strokePath(p, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else if (mb.group == 2 && mb.index == 1) // Pitch Rise Glide Up Curve
        {
            juce::Path p;
            p.startNewSubPath(c.x - r * 1.2f, c.y + r * 0.7f);
            p.cubicTo(c.x - r * 0.1f, c.y + r * 0.7f, c.x + r * 0.1f, c.y - r * 0.7f, c.x + r * 1.2f, c.y - r * 0.7f);
            g.strokePath(p, juce::PathStrokeType(1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
            g.drawText(mb.label, mb.bounds, juce::Justification::centred, false);
        }
    }

    // Draw 36 hexagonal keys
    for (int i = 0; i < kNumSlots; ++i)
    {
        const auto& pad = hexPads[static_cast<size_t>(i)];
        const bool isActive = ((activeMask & (1ULL << i)) != 0) || (pressedSlot == i);
        const bool isSelected = (selectedSlot == i);
        const bool isHovered = (hoveredSlot == i);
        const bool isDragOver = (dragOverSlot == i);

        auto hexPath = makeRoundedHexagon(pad.centre, pad.radius);

        // Outer glow when active or drag target
        if (isActive || isDragOver)
        {
            auto glowPath = makeRoundedHexagon(pad.centre, pad.radius + 3.5f);
            g.setColour((isDragOver ? Palette::teal : Palette::goldBright).withAlpha(0.32f));
            g.fillPath(glowPath);
        }

        juce::Colour fillCol = pad.isUpper ? Palette::hexUpperFill : Palette::hexFill;
        if (isActive)        fillCol = Palette::gold.withAlpha(0.24f);
        else if (isHovered)  fillCol = fillCol.brighter(0.14f);

        g.setColour(fillCol);
        g.fillPath(hexPath);

        // Live animated playback liquid fill inside hexagon while sample plays
        const float playPct = isActive ? juce::jlimit(0.06f, 1.0f, playheads[static_cast<size_t>(i)]) : 0.0f;
        if (playPct > 0.01f)
        {
            g.saveState();
            g.reduceClipRegion(hexPath);
            const float topY = pad.centre.y - pad.radius;
            const float botY = pad.centre.y + pad.radius;
            const float fillY = botY - playPct * (botY - topY);
            juce::ColourGradient fillGrad(Palette::goldBright.withAlpha(0.56f), pad.centre.x, fillY,
                                          Palette::gold.withAlpha(0.28f), pad.centre.x, botY, false);
            g.setGradientFill(fillGrad);
            g.fillRect(pad.centre.x - pad.radius - 2.0f, fillY,
                       pad.radius * 2.0f + 4.0f, botY - fillY + 2.0f);
            g.setColour(Palette::goldBright.withAlpha(0.9f));
            g.drawHorizontalLine(static_cast<int>(fillY), pad.centre.x - pad.radius, pad.centre.x + pad.radius);
            g.restoreState();
        }

        juce::Colour strokeCol = juce::Colour(0x28ffffff);
        if (isDragOver)      strokeCol = Palette::teal;
        else if (isActive)   strokeCol = Palette::goldBright;
        else if (isSelected) strokeCol = Palette::gold.withAlpha(0.85f);
        else if (isHovered)  strokeCol = Palette::goldDim;

        g.setColour(strokeCol);
        g.strokePath(hexPath, juce::PathStrokeType((isActive || isSelected || isDragOver) ? 1.8f : 1.0f));

        const int group = i / 12;
        const bool hasCustomWav = !slots[static_cast<size_t>(i)].isBuiltInFallback && slots[static_cast<size_t>(i)].hasAudio();
        const juce::Colour iconCol = isActive ? Palette::goldBright
                                              : (hasCustomWav ? Palette::gold : Palette::gold.withAlpha(0.72f));
        drawPadIcon(g, pad.centre.translated(0.0f, -3.5f), pad.radius * 0.88f, group, iconCol);

        // Crisp MIDI note label inside each hexagon (C2, C#2, D2...)
        const auto noteLbl = juce::MidiMessage::getMidiNoteName(slots[static_cast<size_t>(i)].midiNote, true, true, 3);
        g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
        g.setColour(isActive ? Palette::goldBright : (hasCustomWav ? Palette::teal : Palette::textMuted.withAlpha(0.72f)));
        g.drawText(noteLbl,
                   static_cast<int>(pad.centre.x - pad.radius * 0.7f),
                   static_cast<int>(pad.centre.y + pad.radius * 0.25f),
                   static_cast<int>(pad.radius * 1.4f), 12,
                   juce::Justification::centred, false);
    }

    // Draw octave labels C2, C3, C4
    const char* octLabels[3] = { "C2", "C3", "C4" };
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
    g.setColour(Palette::textMuted.withAlpha(0.8f));
    for (int gIdx = 0; gIdx < 3; ++gIdx)
    {
        const auto& cPad = hexPads[static_cast<size_t>(gIdx * 12)];
        g.drawText(octLabels[gIdx],
                   static_cast<int>(cPad.centre.x - cPad.radius),
                   static_cast<int>(cPad.centre.y + cPad.radius + 3.0f),
                   static_cast<int>(cPad.radius * 2.0f), 16,
                   juce::Justification::centred, false);
    }

    // Hover status pill showing hovered or selected slot's sample name
    const int displayIdx = hoveredSlot >= 0 ? hoveredSlot : selectedSlot;
    if (displayIdx >= 0 && displayIdx < kNumSlots)
    {
        const auto& s = slots[static_cast<size_t>(displayIdx)];
        const juce::String info = juce::MidiMessage::getMidiNoteName(s.midiNote, true, true, 3)
                                  + "  •  " + s.name
                                  + (s.isBuiltInFallback ? " (Synth Demo)" : " (WAV)");
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::plain)));
        g.setColour(Palette::textMuted);
        g.drawText(info, 24, getHeight() - 20, getWidth() - 48, 16, juce::Justification::centredRight, true);
    }
}

int HexPadMatrix::hitTestHex(juce::Point<float> pt) const
{
    for (int i = 0; i < kNumSlots; ++i)
    {
        if (hexPads[static_cast<size_t>(i)].centre.getDistanceFrom(pt) <= hexPads[static_cast<size_t>(i)].radius * 0.96f)
            return i;
    }
    return -1;
}

int HexPadMatrix::hitTestMod(juce::Point<float> pt) const
{
    for (size_t i = 0; i < modButtons.size(); ++i)
    {
        if (modButtons[i].bounds.contains(pt))
            return static_cast<int>(i);
    }
    return -1;
}

void HexPadMatrix::toggleMod(int group, int index, bool isMouseDown)
{
    // Latched toggles for variation/articulation & /2, x2, REV; momentary or toggle for others
    if (!isMouseDown) return;

    if (group == 0)
    {
        if (index == 0) { mods.halfTime = !mods.halfTime; if (mods.halfTime) mods.doubleTime = false; }
        else if (index == 1) { mods.doubleTime = !mods.doubleTime; if (mods.doubleTime) mods.halfTime = false; }
        else if (index == 2) mods.reverse = !mods.reverse;
        else if (index == 3) { mods.pitchDrop = !mods.pitchDrop; if (mods.pitchDrop) mods.octaveUp = false; }
        else if (index == 4) { mods.octaveUp = !mods.octaveUp; if (mods.octaveUp) mods.pitchDrop = false; }
    }
    else if (group == 1)
    {
        if (index == 0) { mods.stutter8 = !mods.stutter8; if (mods.stutter8) mods.stutter16 = false; }
        else if (index == 1) { mods.stutter16 = !mods.stutter16; if (mods.stutter16) mods.stutter8 = false; }
        else if (index >= 2) mods.variation = index - 2;
    }
    else if (group == 2)
    {
        if (index == 0) mods.tapeStop = !mods.tapeStop;
        else if (index == 1) mods.pitchRise = !mods.pitchRise;
        else if (index >= 2) mods.articulation = index - 2;
    }

    if (onModifiersChanged)
        onModifiersChanged(mods);
    repaint();
}

void HexPadMatrix::mouseDown(const juce::MouseEvent& e)
{
    const auto pt = e.position;
    const int modIdx = hitTestMod(pt);
    if (modIdx >= 0)
    {
        const auto& mb = modButtons[static_cast<size_t>(modIdx)];
        toggleMod(mb.group, mb.index, true);
        return;
    }

    const int slotIdx = hitTestHex(pt);
    if (slotIdx >= 0)
    {
        selectedSlot = slotIdx;
        if (onPadSelected)
            onPadSelected(slotIdx);

        if (e.mods.isPopupMenu())
        {
            if (!customerLocked && onRequestLoadWav)
                onRequestLoadWav(slotIdx);
            return;
        }

        pressedSlot = slotIdx;
        if (onPadTrigger)
            onPadTrigger(slotIdx, true);
        repaint();
    }
}

void HexPadMatrix::mouseUp(const juce::MouseEvent&)
{
    if (pressedSlot >= 0)
    {
        const int released = pressedSlot;
        pressedSlot = -1;
        if (onPadTrigger && slots[static_cast<size_t>(released)].isLoop)
            onPadTrigger(released, false);
        repaint();
    }
}

void HexPadMatrix::mouseMove(const juce::MouseEvent& e)
{
    const int newHex = hitTestHex(e.position);
    const int newMod = hitTestMod(e.position);
    if (newHex != hoveredSlot || newMod != hoveredMod)
    {
        hoveredSlot = newHex;
        hoveredMod = newMod;
        setMouseCursor((newHex >= 0 || newMod >= 0) ? juce::MouseCursor::PointingHandCursor
                                                    : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void HexPadMatrix::mouseExit(const juce::MouseEvent&)
{
    hoveredSlot = -1;
    hoveredMod = -1;
    repaint();
}

bool HexPadMatrix::isInterestedInFileDrag(const juce::StringArray& files)
{
    if (customerLocked) return false;
    for (const auto& f : files)
    {
        juce::File jf(f);
        if (jf.isDirectory() || f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif")
            || f.endsWithIgnoreCase(".aiff") || f.endsWithIgnoreCase(".flac"))
            return true;
    }
    return false;
}

void HexPadMatrix::fileDragEnter(const juce::StringArray&, int x, int y)
{
    dragOverSlot = hitTestHex({ static_cast<float>(x), static_cast<float>(y) });
    repaint();
}

void HexPadMatrix::fileDragMove(const juce::StringArray&, int x, int y)
{
    const int hit = hitTestHex({ static_cast<float>(x), static_cast<float>(y) });
    if (hit != dragOverSlot)
    {
        dragOverSlot = hit;
        repaint();
    }
}

void HexPadMatrix::fileDragExit(const juce::StringArray&)
{
    dragOverSlot = -1;
    repaint();
}

void HexPadMatrix::filesDropped(const juce::StringArray& files, int x, int y)
{
    if (customerLocked)
    {
        dragOverSlot = -1;
        repaint();
        return;
    }
    int target = hitTestHex({ static_cast<float>(x), static_cast<float>(y) });
    if (target < 0) target = selectedSlot;
    dragOverSlot = -1;
    repaint();

    if (onWavDropped)
    {
        for (int i = 0; i < files.size() && (target + i) < kNumSlots; ++i)
            onWavDropped(target + i, juce::File(files[i]));
    }
}

} // namespace panchathurya
