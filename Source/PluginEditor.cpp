#include "PluginEditor.h"
#include <BinaryData.h>

namespace
{
std::vector<std::byte> toBytes (const char* data, int size)
{
    const auto* ptr = reinterpret_cast<const std::byte*> (data);
    return { ptr, ptr + size };
}
}

TweenDanceAudioProcessorEditor::TweenDanceAudioProcessorEditor (TweenDanceAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    auto options = juce::WebBrowserComponent::Options{}
        .withResourceProvider ([this] (const juce::String& url) { return getResource (url); });

   #if JUCE_WINDOWS
    options = options
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options (
            juce::WebBrowserComponent::Options::WinWebView2{}
                .withUserDataFolder (juce::File::getSpecialLocation (
                    juce::File::SpecialLocationType::tempDirectory).getChildFile ("TweenDanceVST3"))
                .withBackgroundColour (juce::Colour (0xff262c31))
                .withStatusBarDisabled()
                .withBuiltInErrorPageDisabled());
   #endif

    webView = std::make_unique<juce::WebBrowserComponent> (options);
    addAndMakeVisible (*webView);
    webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    setResizable (true, true);
    setResizeLimits (640, 340, 1400, 900);
    setSize (800, 430);

    startTimerHz (60);
}

void TweenDanceAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff262c31));
}

void TweenDanceAudioProcessorEditor::resized()
{
    if (webView != nullptr)
        webView->setBounds (getLocalBounds());
}

std::optional<juce::WebBrowserComponent::Resource>
TweenDanceAudioProcessorEditor::getResource (const juce::String& url)
{
    if (url == "/" || url == "/index.html")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::index_html, BinaryData::index_htmlSize),
            "text/html; charset=utf-8"
        };
    }

    if (url == "/three.js")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::three_js, BinaryData::three_jsSize),
            "application/javascript; charset=utf-8"
        };
    }

    if (url == "/GLTFLoader.js")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::GLTFLoader_js, BinaryData::GLTFLoader_jsSize),
            "application/javascript; charset=utf-8"
        };
    }

    if (url == "/TestbiBasic.glb")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::TestbiBasic_glb, BinaryData::TestbiBasic_glbSize),
            "model/gltf-binary"
        };
    }

    return std::nullopt;
}

void TweenDanceAudioProcessorEditor::timerCallback()
{
    if (webView == nullptr)
        return;

    const auto s = processorRef.getTransportSnapshot();
    const juce::String js =
        "if(window.__onDAWState)window.__onDAWState({"
        "isPlaying:"  + juce::String (s.isPlaying ? "true" : "false") + ","
        "bpm:"        + juce::String (s.bpm, 3) + ","
        "ppq:"        + juce::String (s.ppq, 6) + ","
        "barStart:"   + juce::String (s.barStartPpq, 6) + ","
        "barCount:"   + juce::String (s.barCount) + ","
        "sigNum:"     + juce::String (s.timeSigNum) + ","
        "sigDen:"     + juce::String (s.timeSigDen) + ","
        "rms:"        + juce::String (s.rms, 4) + ","
        "kick:"       + juce::String (s.kick, 4) +
        "});";

    webView->evaluateJavascript (js);
}
