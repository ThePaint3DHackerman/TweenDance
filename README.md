# TweenDance VST3

A Fruity-Dance-inspired 3D beat-synced dancing VST3 plugin built with **JUCE 8 + WebView2 + Three.js r128**, designed specifically for **TweenPose Studio** models (`.glb`) and animation projects (`.json`).

## Features
- **100% Offline Ready**: Three.js r128, GLTFLoader, and your default `TestbiBasic.glb` character are compiled directly inside the `.vst3` binary.
- **DAW Beat Sync**: Reads live BPM, PPQ beat phase, bar count, time signature, and low-end kick energy from FL Studio (or any VST3 host).
- **Idle + 7 Beat-Synced Procedural Dances**: Gentle breathing & sway when paused; energetic squash-and-stretch, stepping, groove twist, arm wave, spinning star, headbang, and rubber transform when playing.
- **Auto-Switch**: Automatically cycles or shuffles dances every **1 Beat, 2 Beats, 1 Bar, 2 Bars, or 4 Bars**, snapping cleanly on the beat with **Sync changes** and smooth **Blend** crossfading.
- **TweenPose `.glb` & `.json` Importer**: Load new `.glb` characters (including Paint 3D `KHR_materials_pbrSpecularGlossiness` textures) and import TweenPose v2 `.json` animations directly into the dance list.

## How to Build the Windows `.vst3` (No Local Setup Needed)
1. Create a new GitHub repository and upload all files from this archive (keeping the folder structure, including `.github/workflows/build-vst3.yml`).
2. Go to your repository's **Actions** tab, select **Build TweenDance VST3 (Windows)**, and click **Run workflow** (it also runs automatically on every push to `main`).
3. Download **`TweenDance-Windows-VST3.zip`** from the completed run's **Artifacts** section.
4. Copy **`TweenDance.vst3`** into `C:\Program Files\Common Files\VST3\`.
5. In **FL Studio**: open **Options → Manage plugins → Find installed plugins**, then add **TweenDance** to your Master or any Mixer track.
