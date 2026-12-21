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
    void popOutAt (juce::Point<int> screenPos);
    void dockBack();
    void applyFloatingOptions();
    juce::Point<int> getOverlayDimensions() const;

    TweenDanceAudioProcessor& processorRef;
    std::unique_ptr<juce::WebBrowserComponent> webView;
    std::unique_ptr<FloatingStageWindow> floatingWindow;

    std::atomic<bool> isDestroying { false };
    std::atomic<bool> mainPageReady { false };
    std::atomic<bool> floatPageReady { false };

    bool isFloating = false;
    bool isGrabbed = false;
    bool grabStartedInFloat = false;
    bool clickThrough = false;
    bool keepInFront = true;
    int  floatSize = 270;
    int  grabGraceTicks = 0;

    juce::Point<int> grabOriginScreen { 0, 0 };
    juce::Point<int> lastMouseScreen  { 0, 0 };
    float dragVelX = 0.0f;
    float dragVelY = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TweenDanceAudioProcessorEditor)
};
