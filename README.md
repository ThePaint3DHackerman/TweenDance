# TweenDance VST3 v1.3

## What's Fixed & Added in v1.3
- **Fixed Model Clipping:** Expanded the transparent detached overlay buffer (`1.65x x 1.75x`) while pulling the overlay camera back (`z = 8.2`) and docked camera back (`z = 6.2`) so bouncing, rubber squash-and-stretch, and wide models never get sliced off by the viewport edge. Replaced the hard floor disc with a smooth radial-fade contact shadow.
- **Clean DAW-Native Interface:** Removed emojis and casual placeholder text, widened the `Scale` readout (`460px` no longer clips), and added automatic rig detection that labels models accurately as `rigged .glb` (skinned or multi-part) or `.glb` (single unrigged mesh).
- **Animation Cycle Pool (Skip List + Multi-Import):** Added a dedicated `Cycle Pool` tab where you can import one or multiple `.json` animations, uncheck any built-in or custom animation to skip it during sequential/random auto-switch, preview moves directly, or delete imported `.json` items. Skipped animations are saved in FL Studio project state.
