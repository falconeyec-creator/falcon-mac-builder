#pragma once
#include <JuceHeader.h>

namespace panchathurya
{

namespace Palette
{
    inline const juce::Colour bgObsidian     { 0xff090b0f };
    inline const juce::Colour glassDark      { 0xd814171f };
    inline const juce::Colour glassLight     { 0x26ffffff };
    inline const juce::Colour glassBorder    { 0x28ffffff };
    inline const juce::Colour gold           { 0xffe4b448 };
    inline const juce::Colour goldBright     { 0xffffd878 };
    inline const juce::Colour goldDim        { 0x66e4b448 };
    inline const juce::Colour teal           { 0xff3ec4c4 };
    inline const juce::Colour tealDim        { 0x443ec4c4 };
    inline const juce::Colour hexFill        { 0xff1c1e24 };
    inline const juce::Colour hexUpperFill   { 0xff22252d };
    inline const juce::Colour textPrimary    { 0xfff3f4f6 };
    inline const juce::Colour textMuted      { 0xff9aa1ad };
}

class SonicAtlasLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SonicAtlasLookAndFeel();

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPosProportional, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    static void drawMacroIcon(juce::Graphics& g, juce::Rectangle<float> bounds, int iconType, juce::Colour col);
    static void drawButtonVectorIcon(juce::Graphics& g, juce::Rectangle<float> bounds, int btnIconType, juce::Colour col);
};

} // namespace panchathurya
