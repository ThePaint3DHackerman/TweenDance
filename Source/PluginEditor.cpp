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

std::vector<std::byte> stringToBytes (const juce::String& s)
{
    const auto utf8 = s.toRawUTF8();
    const auto len  = static_cast<int> (std::strlen (utf8));
    return toBytes (utf8, len);
}

juce::File getSharedWebViewDataFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::SpecialLocationType::userApplicationDataDirectory)
                   .getChildFile ("TweenPose")
                   .getChildFile ("TweenDanceWebView2");
    dir.createDirectory();
    return dir;
}

#if JUCE_WINDOWS
void configureTransparentOverlayHwnd (void* nativeHandle, bool clickThrough)
{
    auto* hwnd = static_cast<HWND> (nativeHandle);
    if (hwnd == nullptr || ! IsWindow (hwnd))
        return;

    LONG_PTR style = GetWindowLongPtrW (hwnd, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_BORDER);
    style |= WS_POPUP;
    SetWindowLongPtrW (hwnd, GWL_STYLE, style);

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
        setOpaque (true);

        auto options = owner.makeBaseWebOptions (true);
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
        if (isVisible())
            configureTransparentOverlayHwnd (getWindowHandle(), clickThroughState);
       #endif
    }

    void evaluateJavascript (const juce::String& js)
    {
        if (webView != nullptr && isVisible())
            webView->evaluateJavascript (js);
    }

private:
    TweenDanceAudioProcessorEditor& owner;
    std::unique_ptr<juce::WebBrowserComponent> webView;
    bool clickThroughState = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FloatingStageWindow)
};

// ==============================================================================
// Shared WebBrowserComponent Options Builder (FL Studio stability hardened)
// ==============================================================================
juce::WebBrowserComponent::Options
TweenDanceAudioProcessorEditor::makeBaseWebOptions (bool isOverlayWindow)
{
    juce::Component::SafePointer<TweenDanceAudioProcessorEditor> safeThis (this);

    auto bindEvt = [safeThis, isOverlayWindow] (const juce::String& name)
    {
        return [safeThis, name, isOverlayWindow] (const juce::var& payload)
        {
            if (safeThis != nullptr && ! safeThis->isDestroying.load())
                safeThis->onUiEvent (name, payload, isOverlayWindow);
        };
    };

    auto options = juce::WebBrowserComponent::Options{}
        // CRITICAL FOR FL STUDIO: keeps the page loaded instead of wiping to about:blank when hidden/unfocused!
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withNativeIntegrationEnabled()
        .withEventListener ("uiReady",       bindEvt ("uiReady"))
        .withEventListener ("saveState",     bindEvt ("saveState"))
        .withEventListener ("saveDances",    bindEvt ("saveDances"))
        .withEventListener ("saveGlb",       bindEvt ("saveGlb"))
        .withEventListener ("grabStart",     bindEvt ("grabStart"))
        .withEventListener ("grabEnd",       bindEvt ("grabEnd"))
        .withEventListener ("popOut",        bindEvt ("popOut"))
        .withEventListener ("dock",          bindEvt ("dock"))
        .withEventListener ("overlayConfig", bindEvt ("overlayConfig"))
        .withResourceProvider ([safeThis] (const juce::String& url)
            -> std::optional<juce::WebBrowserComponent::Resource>
        {
            if (safeThis == nullptr || safeThis->isDestroying.load())
                return std::nullopt;
            return safeThis->getResource (url);
        });

   #if JUCE_WINDOWS
    options = options
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options (
            juce::WebBrowserComponent::Options::WinWebView2{}
                .withUserDataFolder (getSharedWebViewDataFolder())
                .withBackgroundColour (isOverlayWindow ? juce::Colours::transparentBlack
                                                       : juce::Colour (0xff262c31))
                .withStatusBarDisabled()
                .withBuiltInErrorPageDisabled());
   #endif

    return options;
}

// ==============================================================================
// Main Plugin Editor
// ==============================================================================
TweenDanceAudioProcessorEditor::TweenDanceAudioProcessorEditor (TweenDanceAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p)
{
    setOpaque (true);

    webView = std::make_unique<juce::WebBrowserComponent> (makeBaseWebOptions (false));
    addAndMakeVisible (*webView);
    webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    setResizable (true, true);
    setResizeLimits (720, 360, 1440, 920);
    setSize (880, 440);

    // 30Hz C++->JS transport sync (Three.js smoothly renders at 60 FPS using local delta interpolation)
    // Timer will NOT call evaluateJavascript() until JS explicitly fires "uiReady"!
    startTimerHz (30);
}

TweenDanceAudioProcessorEditor::~TweenDanceAudioProcessorEditor()
{
    // Strict teardown order so FL Studio never crashes on Wrapper tab switch, Reload, or close!
    isDestroying.store (true);
    mainPageReady.store (false);
    floatPageReady.store (false);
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

void TweenDanceAudioProcessorEditor::visibilityChanged()
{
    // If the plugin editor is hidden while a grab was in progress inside main window, release safely
    if (! isVisible() && isGrabbed && ! isFloating)
    {
        isGrabbed = false;
        dragVelX = 0.0f;
        dragVelY = 0.0f;
    }
}

void TweenDanceAudioProcessorEditor::ensureFloatingWindow()
{
    if (floatingWindow == nullptr && ! isDestroying.load())
    {
        floatPageReady.store (false);
        floatingWindow = std::make_unique<FloatingStageWindow> (*this);
    }
}

void TweenDanceAudioProcessorEditor::popOutAt (juce::Point<int> screenPos)
{
    ensureFloatingWindow();
    if (floatingWindow == nullptr)
        return;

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

void TweenDanceAudioProcessorEditor::onUiEvent (const juce::String& eventName,
                                                const juce::var& payload,
                                                bool fromOverlay)
{
    if (isDestroying.load())
        return;

    const auto mousePos = juce::Desktop::getInstance().getMainMouseSource().getScreenPosition().roundToInt();

    if (eventName == "uiReady")
    {
        if (fromOverlay)
            floatPageReady.store (true);
        else
            mainPageReady.store (true);
        return;
    }

    if (eventName == "saveState")
    {
        if (payload.isString())
            processorRef.setSavedUiStateJson (payload.toString());
        else if (payload.isObject())
            processorRef.setSavedUiStateJson (juce::JSON::toString (payload, true));
        return;
    }

    if (eventName == "saveDances")
    {
        if (payload.isString())
            processorRef.setSavedCustomDancesJson (payload.toString());
        else
            processorRef.setSavedCustomDancesJson (juce::JSON::toString (payload, true));
        return;
    }

    if (eventName == "saveGlb")
    {
        if (auto* obj = payload.getDynamicObject())
        {
            const auto name = obj->getProperty ("name").toString();
            const auto b64  = obj->getProperty ("b64").toString();
            if (b64.isNotEmpty())
            {
                juce::MemoryOutputStream decoded;
                if (juce::Base64::convertFromBase64 (decoded, b64) && decoded.getDataSize() > 0)
                    processorRef.setSavedCustomGlb (name, decoded.getMemoryBlock());
            }
        }
        return;
    }

    if (eventName == "grabStart")
    {
        isGrabbed = true;
        grabStartedInFloat = fromOverlay;
        grabOriginScreen = mousePos;
        lastMouseScreen = mousePos;
        grabGraceTicks = 4;
        dragVelX = 0.0f;
        dragVelY = 0.0f;

        ensureFloatingWindow();
        if (isFloating && floatingWindow != nullptr)
            floatingWindow->setClickThrough (false);
        return;
    }

    if (eventName == "grabEnd")
    {
        if (isGrabbed)
        {
            isGrabbed = false;
            if (isFloating && isShowing() && getScreenBounds().contains (mousePos))
                dockBack();
            else if (isFloating && floatingWindow != nullptr)
                floatingWindow->setClickThrough (clickThrough);
        }
        return;
    }

    if (eventName == "popOut")
    {
        const auto edBounds = getScreenBounds();
        juce::Point<int> spawnPos (std::max (160, edBounds.getX() - floatSize / 2 - 16),
                                   edBounds.getCentreY());
        isGrabbed = false;
        popOutAt (spawnPos);
        return;
    }

    if (eventName == "dock")
    {
        dockBack();
        return;
    }

    if (eventName == "overlayConfig")
    {
        if (auto* obj = payload.getDynamicObject())
        {
            if (obj->hasProperty ("onTop"))
                keepInFront = static_cast<bool> (obj->getProperty ("onTop"));
            if (obj->hasProperty ("clickThrough"))
                clickThrough = static_cast<bool> (obj->getProperty ("clickThrough"));
            if (obj->hasProperty ("floatSize"))
                floatSize = std::clamp (static_cast<int> (obj->getProperty ("floatSize")), 150, 520);
            applyFloatingOptions();
        }
        return;
    }
}

std::optional<juce::WebBrowserComponent::Resource>
TweenDanceAudioProcessorEditor::getResource (const juce::String& url)
{
    const auto cleanUrl = url.upToFirstOccurrenceOf ("?", false, false);

    if (cleanUrl == "/" || cleanUrl == "/index.html" || cleanUrl == "/overlay.html")
    {
        return juce::WebBrowserComponent::Resource {
            toBytes (BinaryData::index_html, BinaryData::index_htmlSize),
            "text/html; charset=utf-8"
        };
    }

    if (cleanUrl == "/state.json")
    {
        auto* rootObj = new juce::DynamicObject();
        const auto uiJson = processorRef.getSavedUiStateJson();
        if (uiJson.isNotEmpty())
            rootObj->setProperty ("ui", juce::JSON::parse (uiJson));
        rootObj->setProperty ("dances", juce::JSON::parse (processorRef.getSavedCustomDancesJson()));
        rootObj->setProperty ("hasCustomGlb", processorRef.hasSavedCustomGlb());
        rootObj->setProperty ("customGlbName", processorRef.getSavedCustomGlbName());
        rootObj->setProperty ("keepInFront", keepInFront);
        rootObj->setProperty ("clickThrough", clickThrough);
        rootObj->setProperty ("floatSize", floatSize);

        const auto jsonOut = juce::JSON::toString (juce::var (rootObj), true);
        return juce::WebBrowserComponent::Resource {
            stringToBytes (jsonOut),
            "application/json; charset=utf-8"
        };
    }

    if (cleanUrl == "/custom.glb")
    {
        const auto bytes = processorRef.getSavedCustomGlbBytes();
        if (bytes.getSize() > 0)
        {
            return juce::WebBrowserComponent::Resource {
                toBytes (static_cast<const char*> (bytes.getData()), static_cast<int> (bytes.getSize())),
                "model/gltf-binary"
            };
        }
        return std::nullopt;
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
    if (isDestroying.load())
        return;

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

            if (isFloating && isShowing() && getScreenBounds().contains (mousePos))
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

            if (! isFloating && ! grabStartedInFloat && isShowing())
            {
                auto stageBounds = getScreenBounds();
                stageBounds.setWidth (static_cast<int> (stageBounds.getWidth() * 0.36f));
                const int dist = mousePos.getDistanceFrom (grabOriginScreen);
                if (! stageBounds.contains (mousePos) || dist > 56)
                    popOutAt (mousePos);
            }

            if (isFloating && floatingWindow != nullptr)
            {
                const int w = floatingWindow->getWidth();
                const int h = floatingWindow->getHeight();
                floatingWindow->setTopLeftPosition (mousePos.x - w / 2,
                                                    mousePos.y - static_cast<int> (h * 0.42f));
            }
        }
    }
    else
    {
        dragVelX *= 0.8f;
        dragVelY *= 0.8f;
    }

    const bool sendToMain  = (webView != nullptr && mainPageReady.load() && isShowing());
    const bool sendToFloat = (floatingWindow != nullptr && isFloating && floatPageReady.load() && floatingWindow->isVisible());

    if (! sendToMain && ! sendToFloat)
        return;

    const auto s = processorRef.getTransportSnapshot();
    const bool overDockZone = isFloating && isGrabbed && isShowing() && getScreenBounds().contains (mousePos);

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

    if (sendToMain)
        webView->evaluateJavascript (js);

    if (sendToFloat)
        floatingWindow->evaluateJavascript (js);
}
