# TweenDance VST3 v1.2 (FL Studio Stability + State Persistence + Drag-Out)

## What's Fixed in v1.2
- **Fixed FL Studio Crashes & Freezes on Wrapper Settings / Reload:**
  - Upgraded JUCE to **8.0.8** (includes the official Windows WebView2 DAW freeze & rapid destroy/recreate fixes).
  - Added an explicit `uiReady` handshake so C++ **never** calls `evaluateJavascript()` before WebView2 finishes loading, and never sends JS while the window is hidden or tearing down.
  - Added `withKeepPageLoadedWhenBrowserIsHidden()` so clicking off the plugin or opening FL Studio's Wrapper Settings gear icon no longer wipes the page to `about:blank`.
  - Moved WebView2 IPC to a guarded 30Hz sync with smooth 60 FPS local interpolation in Three.js, plus strict destructor cleanup ordering.
- **Fixed State Resetting When Clicking Off / Double-Clicking:**
  - All UI settings, selected dance move, imported `.glb` models, and TweenPose `.json` animations are now stored in C++ (`TweenDanceAudioProcessor`) and serialized inside `getStateInformation` / `setStateInformation` — surviving window close/reopen, Wrapper tab switching, and `.flp` project save/load!
- **Includes All v1.1 Features:**
  - Click-and-drag pull-out transparent overlay, confused dangling pose with floating `?` marks, landing squish, and full no-clipping `880x440` layout.
