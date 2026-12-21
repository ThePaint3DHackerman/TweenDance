#include "PluginEditor.h"
#include <BinaryData.h>
#include <algorithm>
#include <cmath>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <dwmapi.h>
#endif

namespace
{
std::vector<std::byte> toBytes (const char* data, int size)
{
    const auto* ptr = reinterpret_cast<const std::byte*> (data);
    return { ptr, ptr + size };
}

juce::File getSharedWebViewDataFolder()
{
    return juce::File::getSpecialLocation (juce::File::SpecialLocationType::tempDirectory)
        .getChildFile ("TweenDanceVST3_v11");
}

#if JUCE_WINDOWS
void configureTransparentOverlayHwnd (void* nativeHandle, bool clickThrough)
{
    auto* hwnd = static_cast<HWND> (nativeHandle);
    if (hwnd == nullptr || ! IsWindow (hwnd))
        return;

    // Strip any stray window frame/caption
    LONG_PTR style = GetWindowLongPtrW (hwnd, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_BORDER);
    style |= WS_POPUP;
    SetWindowLongPtrW (hwnd, GWL_STYLE, style);

    // Extend DWM glass across the entire client area so WebView2's transparent pixels show FL Studio cleanly
    MARGINS margins { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea (hwnd, &margins);

    LONG_PTR exStyle = GetWindowLongPtrW (hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TOOLWINDOW;
    if (clickThrough)
    {
        exStyle |= (WS_EX_LAYERED | WS_EX_TRANSPARENT);
        SetWindowLongPtrW (hwnd, GWL_EXSTYLE, exStyle);
        SetLayeredWindowAttributes (hwnd, 0, 255, LWA_ALPHA);
    }
    else
    {
        exStyle &= ~(WS_EX_TRANSPARENT | WS_EX_LAYERED);
        SetWindowLongPtrW (hwnd, GWL_EXSTYLE, exStyle);
    }

    SetWindowPos (hwnd, nullptr, 0, 0, 0, 0,
                  SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

bool isLeftMouseButtonPhysicallyDown()
{
    return (GetAsyncKeyState (VK_LBUTTON) & 0x8000) != 0;
}
#endif
} // namespace

// ==============================================================================
// Transparent always-on-top desktop overlay hosting the popped-out 3D character
// ==============================================================================
class TweenDanceAudioProcessorEditor::FloatingStageWindow : public juce::Component
{
public:
    explicit FloatingStageWindow (TweenDanceAudioProcessorEditor& ownerIn)
        : owner (ownerIn)
    {
        // Keep opaque=true so JUCE does NOT use UpdateLayeredWindow (which hides WebView2 child HWNDs).
        // True transparency is provided by DwmExtendFrameIntoClientArea(-1) + WebView2 transparent background.
        setOpaque (true);

        auto options = juce::WebBrowserComponent::Options{}
            .withResourceProvider ([this] (const juce::String& url) { return owner.getResource (url); });

       #if JUCE_WINDOWS
        options = options
            .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
            .withWinWebView2Options (
                juce::WebBrowserComponent::Options::WinWebView2{}
                    .withUserDataFolder (getSharedWebViewDataFolder())
                    .withBackgroundColour (juce::Colours::transparentBlack)
                    .withStatusBarDisabled()
                    .withBuiltInErrorPageDisabled());
       #endif

        webView = std::make_unique<juce::WebBrowserComponent> (options);
        addAndMakeVisible (*webView);

        setSize (270, 290);
        addToDesktop (juce::ComponentPeer::windowIsTemporary);
        setAlwaysOnTop (true);

       #if JUCE_WINDOWS
        configureTransparentOverlayHwnd (getWindowHandle(), false);
       #endif

        webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot() + "overlay.html");
    }

    ~FloatingStageWindow() override
    {
        webView.reset();
        removeFromDesktop();
    }

    void paint (juce::Graphics& g) override
    {
        // Black (0,0,0) on a 24-bit GDI surface under DWM glass sheet = 100% transparent!
        g.fillAll (juce::Colours::black);
    }

    void resized() override
    {
        if (webView != nullptr)
            webView->setBounds (getLocalBounds());
    }

    void visibilityChanged() override
    {
       #if JUCE_WINDOWS
        if (isVisible())
            configureTransparentOverlayHwnd (getWindowHandle(), clickThroughState);
       #endif
    }

    void setClickThrough (bool shouldClickThrough)
    {
        clickThroughState = shouldClickThrough;
       #if JUCE_WINDOWS
        configureTransparentOverlayHwnd (getWindowHandle(), clickThroughState);
       #endif
    }

    void evaluateJavascript (const juce::String& js)
    {
        if (webView != nullptr)
            webView->evaluateJavascript (js);
    }

private:
    TweenDanceAudioProcessorEditor& owner;
    std::unique_ptr<juce::WebBrowserComponent> webView;
    bool clickThroughState = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FloatingStageWindow)
};

// ==============================================================================
// Main Plugin Editor
// ==============================================================================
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
                .withUserDataFolder (getSharedWebViewDataFolder())
                .withBackgroundColour (juce::Colour (0xff262c31))
                .withStatusBarDisabled()
                .withBuiltInErrorPageDisabled());
   #endif

    webView = std::make_unique<juce::WebBrowserComponent> (options);
    addAndMakeVisible (*webView);
    webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    setResizable (true, true);
    setResizeLimits (720, 360, 1440, 920);
    setSize (880, 440);

    startTimerHz (60);
}

TweenDanceAudioProcessorEditor::~TweenDanceAudioProcessorEditor()
{
    stopTimer();
    floatingWindow.reset();
    webView.reset();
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

void TweenDanceAudioProcessorEditor::ensureFloatingWindow()
{
    if (floatingWindow == nullptr)
        floatingWindow = std::make_unique<FloatingStageWindow> (*this);
}

void TweenDanceAudioProcessorEditor::popOutAt (juce::Point<int> screenPos)
{
    ensureFloatingWindow();
    const int w = floatSize;
    const int h = static_cast<int> (std::round (floatSize * 1.08));
    floatingWindow->setSize (w, h);
    floatingWindow->setTopLeftPosition (screenPos.x - w / 2, screenPos.y - h / 2);
    floatingWindow->setAlwaysOnTop (keepInFront);
    floatingWindow->setClickThrough (clickThrough && ! isGrabbed);
    floatingWindow->setVisible (true);
    floatingWindow->toFront (false);
    isFloating = true;
}

void TweenDanceAudioProcessorEditor::dockBack()
{
    isFloating = false;
    isGrabbed = false;
    dragVelX = 0.0f;
    dragVelY = 0.0f;
    if (floatingWindow != nullptr)
        floatingWindow->setVisible (false);
}

void TweenDanceAudioProcessorEditor::applyFloatingOptions()
{
    if (floatingWindow == nullptr)
        return;

    const int w = floatSize;
    const int h = static_cast<int> (std::round (floatSize * 1.08));
    const auto center = floatingWindow->getBounds().getCentre();
    floatingWindow->setBounds (center.x - w / 2, center.y - h / 2, w, h);
    floatingWindow->setAlwaysOnTop (keepInFront);
    floatingWindow->setClickThrough (clickThrough && ! isGrabbed);
}

void TweenDanceAudioProcessorEditor::handleApiCall (const juce::String& cleanPath)
{
    juce::Component::SafePointer<TweenDanceAudioProcessorEditor> safeThis (this);
    juce::MessageManager::callAsync ([safeThis, cleanPath]
    {
        if (safeThis == nullptr)
            return;

        auto& self = *safeThis;
        const auto mousePos = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();

        if (cleanPath.startsWith ("/api/grab/start/"))
        {
            self.isGrabbed = true;
            self.grabStartedInFloat = cleanPath.contains ("/float/");
            self.grabOriginScreen = mousePos;
            self.lastMouseScreen = mousePos;
            self.grabGraceTicks = 5;
            self.dragVelX = 0.0f;
            self.dragVelY = 0.0f;

            // Pre-create floating window on first grab so popping out is instant
            self.ensureFloatingWindow();
            if (self.isFloating)
                self.floatingWindow->setClickThrough (false);
        }
        else if (cleanPath.startsWith ("/api/grab/end/"))
        {
            if (self.isGrabbed)
            {
                self.isGrabbed = false;
                if (self.isFloating && self.getScreenBounds().contains (mousePos))
                    self.dockBack();
                else if (self.isFloating && self.floatingWindow != nullptr)
                    self.floatingWindow->setClickThrough (self.clickThrough);
            }
        }
        else if (cleanPath.startsWith ("/api/popout/"))
        {
            const auto edBounds = self.getScreenBounds();
            juce::Point<int> spawnPos (std::max (160, edBounds.getX() - self.floatSize / 2 - 16),
                                       edBounds.getCentreY());
            self.isGrabbed = false;
            self.popOutAt (spawnPos);
        }
        else if (cleanPath.startsWith ("/api/dock/"))
        {
            self.dockBack();
        }
        else if (cleanPath.startsWith ("/api/clickthrough/"))
        {
            self.clickThrough = cleanPath.contains ("/1/");
            self.applyFloatingOptions();
        }
        else if (cleanPath.startsWith ("/api/ontop/"))
        {
            self.keepInFront = cleanPath.contains ("/1/");
            self.applyFloatingOptions();
        }
        else if (cleanPath.startsWith ("/api/floatsize/"))
        {
            auto rest = cleanPath.fromFirstOccurrenceOf ("/api/floatsize/", false, false);
            int sz = rest.upToFirstOccurrenceOf ("/", false, false).getIntValue();
            if (sz >= 150 && sz <= 520)
            {
                self.floatSize = sz;
                self.applyFloatingOptions();
            }
        }
    });
}

std::optional<juce::WebBrowserComponent::Resource>
TweenDanceAudioProcessorEditor::getResource (const juce::String& url)
{
    const auto cleanUrl = url.upToFirstOccurrenceOf ("?", false, false);

    if (cleanUrl.startsWith ("/api/"))
    {
        handleApiCall (cleanUrl);
        static const char okJson[] = "{\"ok\":true}";
        return juce::WebBrowserComponent::Resource {
            toBytes (okJson, static_cast<int> (sizeof (okJson) - 1)),
            "application/json; charset=utf-8"
        };
    }

    if (cleanUrl == "/" || cleanUrl == "/index.html" || cleanUrl == "/overlay.html")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::index_html, BinaryData::index_htmlSize),
            "text/html; charset=utf-8"
        };
    }

    if (cleanUrl == "/three.js")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::three_js, BinaryData::three_jsSize),
            "application/javascript; charset=utf-8"
        };
    }

    if (cleanUrl == "/GLTFLoader.js")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::GLTFLoader_js, BinaryData::GLTFLoader_jsSize),
            "application/javascript; charset=utf-8"
        };
    }

    if (cleanUrl == "/TestbiBasic.glb")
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
    const auto mousePos = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();

    if (isGrabbed)
    {
        bool stillDown = true;
       #if JUCE_WINDOWS
        if (grabGraceTicks > 0)
            --grabGraceTicks;
        else
            stillDown = isLeftMouseButtonPhysicallyDown();
       #endif

        if (! stillDown)
        {
            isGrabbed = false;
            dragVelX = 0.0f;
            dragVelY = 0.0f;

            // If dropped back onto the plugin window, pop him right back inside!
            if (isFloating && getScreenBounds().contains (mousePos))
                dockBack();
            else if (isFloating && floatingWindow != nullptr)
                floatingWindow->setClickThrough (clickThrough);
        }
        else
        {
            const float rawVx = static_cast<float> (mousePos.x - lastMouseScreen.x);
            const float rawVy = static_cast<float> (mousePos.y - lastMouseScreen.y);
            dragVelX = dragVelX * 0.6f + std::clamp (rawVx, -60.0f, 60.0f) * 0.4f;
            dragVelY = dragVelY * 0.6f + std::clamp (rawVy, -60.0f, 60.0f) * 0.4f;
            lastMouseScreen = mousePos;

            // If grabbed inside main window and dragged outside the stage or far enough, pull him out!
            if (! isFloating && ! grabStartedInFloat)
            {
                auto stageBounds = getScreenBounds();
                stageBounds.setWidth (static_cast<int> (stageBounds.getWidth() * 0.36f));
                const int dist = mousePos.getDistanceFrom (grabOriginScreen);
                if (! stageBounds.contains (mousePos) || dist > 56)
                {
                    popOutAt (mousePos);
                }
            }

            if (isFloating && floatingWindow != nullptr)
            {
                const int w = floatingWindow->getWidth();
                const int h = floatingWindow->getHeight();
                // Anchor slightly above center so he dangles under your cursor naturally
                floatingWindow->setTopLeftPosition (mousePos.x - w / 2, mousePos.y - static_cast<int> (h * 0.42f));
            }
        }
    }
    else
    {
        dragVelX *= 0.8f;
        dragVelY *= 0.8f;
    }

    const auto s = processorRef.getTransportSnapshot();
    const bool overDockZone = isFloating && isGrabbed && getScreenBounds().contains (mousePos);

    const juce::String js =
        "if(window.__onDAWState)window.__onDAWState({"
        "isPlaying:"    + juce::String (s.isPlaying ? "true" : "false") + ","
        "bpm:"          + juce::String (s.bpm, 3) + ","
        "ppq:"          + juce::String (s.ppq, 6) + ","
        "barStart:"     + juce::String (s.barStartPpq, 6) + ","
        "barCount:"     + juce::String (s.barCount) + ","
        "sigNum:"       + juce::String (s.timeSigNum) + ","
        "sigDen:"       + juce::String (s.timeSigDen) + ","
        "rms:"          + juce::String (s.rms, 4) + ","
        "kick:"         + juce::String (s.kick, 4) + ","
        "floating:"     + juce::String (isFloating ? "true" : "false") + ","
        "grabbed:"      + juce::String (isGrabbed ? "true" : "false") + ","
        "overDock:"     + juce::String (overDockZone ? "true" : "false") + ","
        "vx:"           + juce::String (dragVelX, 2) + ","
        "vy:"           + juce::String (dragVelY, 2) +
        "});";

    if (webView != nullptr)
        webView->evaluateJavascript (js);

    if (floatingWindow != nullptr && isFloating)
        floatingWindow->evaluateJavascript (js);
}
