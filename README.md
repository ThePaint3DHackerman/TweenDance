# TweenDance VST3 v1.1

A Fruity-Dance-inspired 3D beat-synced dancing VST3 plugin built with **JUCE 8 + WebView2 + Three.js r128**, tailored for **TweenPose Studio** models (`.glb`) and animation projects (`.json`).

## What's New in v1.1
- **Click & Drag Out of the Window**: Grab your character right off the plugin stage and pull him anywhere across FL Studio or your desktop into a transparent, borderless always-on-top overlay!
- **Confused Grab Animation**: While you're holding or dragging him, he pauses dancing, dangles with mouse-drag inertia, cocks his head side-to-side, kicks his legs, and spawns floating `?` question marks above his head — then lands with a bouncy squish and immediately jumps back into beat-synced dancing when you let go!
- **Auto Re-Dock + Quick Controls**: Drop him back over the plugin window (or click **Dock**) to put him back inside, adjust **Float size**, toggle **Keep floating buddy in front**, or turn on **Click-through when floating** so you can edit your Playlist right underneath him.
- **Layout Fix**: Widened default window (`880x440`) and tightened toolbar/fader spacing so `.GLB`, `.JSON`, `Pop Out`, and all 4 faders (`Blend`, `Speed`, `Squash`, `Reflect`) fit cleanly with zero clipping.
- **Cross-Window Model & Animation Sync**: Imported `.glb` models and TweenPose `.json` animations stay automatically synced even when popped out onto your screen.

## How to Update Your GitHub Repo & Rebuild
1. Replace `CMakeLists.txt`, `Source/*`, `ui/index.html`, and `.github/workflows/build-vst3.yml` in your `TweenDance` repo with the files from this ZIP.
2. Push to `main` (or run **Build TweenDance VST3 (Windows)** in the **Actions** tab).
3. Download **`TweenDance-Windows-VST3.zip`** from the green run's **Artifacts**, unzip **`TweenDance.vst3`**, and replace the copy in `C:\Program Files\Common Files\VST3\`.
