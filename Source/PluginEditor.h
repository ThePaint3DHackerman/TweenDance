#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <atomic>
#include <memory>

class TweenDanceAudioProcessorEditor : public juce::AudioProcessorEditor,
                                       private juce::Timer
{
public:
    explicit TweenDanceAudioProcessorEditor (TweenDanceAudioProcessor&);
    ~TweenDanceAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

private:
    class FloatingStageWindow;

    void timerCallback() override;
    std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url);
    juce::WebBrowserComponent::Options makeBaseWebOptions (bool isOverlayWindow);

    void onUiEvent (const juce::String& eventName, const juce::var& payload, bool fromOverlay);
    void ensureFloatingWindow();
    void positionOverlayDefault();
    void updateOverlayVisibility();
    void applyFloatingOptions();
    juce::Point<int> getOverlayDimensions() const;

    TweenDanceAudioProcessor& processorRef;
    std::unique_ptr<juce::WebBrowserComponent> webView;
    std::unique_ptr<FloatingStageWindow> floatingWindow;

    std::atomic<bool> isDestroying { false };
    std::atomic<bool> mainPageReady { false };
    std::atomic<bool> floatPageReady { false };

    bool overlayPositioned = false;
    bool overlayVisible = true;
    bool isGrabbed = false;
    bool clickThrough = false;
    bool keepInFront = true;
    bool onDesktop = true;
    int  floatSize = 250;
    int  grabGraceTicks = 0;

    juce::Point<int> lastMouseScreen { 0, 0 };
    float dragVelX = 0.0f;
    float dragVelY = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TweenDanceAudioProcessorEditor)
};
