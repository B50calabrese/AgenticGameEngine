# Tutorial 06: `CompositeSprite` & Spatial `AudioEngine`

* **Source**: [`demos/tutorials/06_composite_sprites_audio/main.cpp`](../../demos/tutorials/06_composite_sprites_audio/main.cpp)
* **Run**: `make tut-06` (headless: `./build/demos/tut_06_composite_sprites_audio --frames 5`)
* **Systems**: `engine::renderer::sprites::{CompositeSprite, RigRegistry, VisualCatalog, EquipVisualByName, SetAnimationByName, AdvanceCompositeAnimation, BuildCompositeDrawList, SubmitCompositeQuads}` (ECS-agnostic!) and `engine::audio::AudioEngine` (`SetSfxVolume`, `SetListenerPosition`, `ComputeSpatialAudioParams`).

## Key Concepts

1. **ECS-Agnostic Layered Sprites**: `CompositeSprite` requires zero `Registry` or ECS components. Load socket rigs (`*.sockets.json`) into `RigRegistry` and equipment regions into `VisualCatalog`, then call `EquipVisualByName` and `SetAnimationByName`.
2. **Zero-Allocation Draw List**: Reuse `std::vector<CompositeQuad>` and `std::vector<CompositeAnimEvent>` across frames (`clear()` preserves capacity).
3. **2D Spatial Audio**: Set the listener position via `AudioEngine::SetListenerPosition(x, y)` each frame; `ComputeSpatialAudioParams` computes attenuation and stereo pan for `PlaySfxAt`.

## Related Docs

* [Composite Sprites & Packing Toolchain](../guides/composite_sprites_and_packing.md)
* [Audio & Serialization Subsystem](../subsystems/audio_serialization.md)
