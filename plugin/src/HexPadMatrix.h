#pragma once
#include <JuceHeader.h>
#include "PackManager.h"
#include "SampleEngine.h"
#include <array>
#include <functional>

namespace panchathurya
{

class HexPadMatrix : public juce::Component,
                     public juce::FileDragAndDropTarget
{
public:
    HexPadMatrix();

    void paint(juce::Graphics& g) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragMove(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    void setSlots(const std::array<SlotData, kNumSlots>& newSlots);
    void setActiveMask(uint64_t mask);
    void setPlayheads(const std::array<float, kNumSlots>& newPlayheads);
    void setSelectedSlot(int slotIndex);
    void setCustomerLocked(bool locked) noexcept { customerLocked = locked; }
    int getSelectedSlot() const noexcept { return selectedSlot; }
    const PerformanceModifiers& getModifiers() const noexcept { return mods; }

    std::function<void(int slotIndex, bool noteOn)> onPadTrigger;
    std::function<void(int slotIndex)> onPadSelected;
    std::function<void(int slotIndex, const juce::File& wavFile)> onWavDropped;
    std::function<void(int slotIndex)> onRequestLoadWav;
    std::function<void(const PerformanceModifiers&)> onModifiersChanged;

private:
    struct HexPadRect
    {
        int slotIndex = 0;
        juce::Point<float> centre;
        float radius = 20.0f;
        bool isUpper = false;
    };

    struct ModButtonRect
    {
        int group = 0;      // 0=C2, 1=C3, 2=C4
        int index = 0;      // 0..4
        juce::Rectangle<float> bounds;
        juce::String label;
    };

    void rebuildGeometry();
    int hitTestHex(juce::Point<float> pt) const;
    int hitTestMod(juce::Point<float> pt) const;
    bool isModActive(int group, int index) const;
    void toggleMod(int group, int index, bool isMouseDown);

    static juce::Path makeRoundedHexagon(juce::Point<float> c, float r);
    static void drawPadIcon(juce::Graphics& g, juce::Point<float> c, float r, int group, juce::Colour col);

    std::array<SlotData, kNumSlots> slots;
    std::array<HexPadRect, kNumSlots> hexPads;
    std::array<float, kNumSlots> playheads {};
    std::vector<ModButtonRect> modButtons;

    uint64_t activeMask = 0;
    int selectedSlot = 0;
    int hoveredSlot = -1;
    int pressedSlot = -1;
    int hoveredMod = -1;
    int dragOverSlot = -1;
    bool customerLocked = false;
    PerformanceModifiers mods;
};

} // namespace panchathurya
