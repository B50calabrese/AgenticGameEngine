---
feature: world-rendering-primitives
status: APPROVED
owner: orchestrator
allowed_paths:
  - CMakeLists.txt
  - demos/CMakeLists.txt
  - demos/README.md
  - demos/assets/
  - demos/tech/world_rendering/
  - include/engine/engine.h
  - include/engine/math/spatial_hash.h
  - include/engine/renderer/material.h
  - include/engine/renderer/primitive_renderer.h
  - include/engine/renderer/render_queue.h
  - include/engine/renderer/texture_atlas.h
  - src/engine/renderer/
  - tests/CMakeLists.txt
  - tests/world_rendering_test.cpp
  - docs/adr/
---

# Feature Spec: `world-rendering-primitives`

## Goal & Acceptance Criteria

* **Summary**:
  * Introduce generic, mechanism-only world-rendering primitives and terrain/surface shader hooks across math, textures/atlases, batched primitive rendering, 2D materials, and layered render queues.
* **Functional Requirements**:
  * [x] Header-only `spatial_hash.h` provides deterministic `Hash2D`, `Hash2DFloat01` in `[0.0f, 1.0f)`, and quintic `ValueNoise2D` in `[0.0f, 1.0f]`.
  * [x] `TextureAtlas` stores a shared `Texture2D` and named `SpriteRegion` sub-rects, converting top-left pixel rects to bottom-left OpenGL UVs (`stbi_set_flip_vertically_on_load(1)`) with optional half-texel inset; `PrimitiveRenderer::DrawRegion` renders regions cleanly.
  * [x] `PrimitiveRenderer::SetBlendMode` auto-flushes only when `mode != active_blend_mode`, resetting to `BlendMode::kAlpha` on `EndBatch()`; opt-in `SetCullBounds` / `ClearCullBounds` skips off-screen quads with zero heap allocations.
  * [x] Both batch vertex shaders emit `out vec2 v_WorldPos;` (`v_WorldPos = a_Position;`); `Material2D::SetAuxTexture` maps slots `{0, 1}` to GPU units `14` and `15` (`u_AuxTexture0`, `u_AuxTexture1`), capping dynamic batch slots in `PrimitiveRenderer` to `14` (`0..13`) when bound.
  * [x] `MaterialPreset` adds `WorldSpaceModulate`, `UVScroll`, and `FoliageSway` mechanism shaders.
  * [x] `RenderQueue` stably sorts by `(layer, z_index)`, adds `SubmitRegion`, preserves backward-compatible defaults, and batches `(material, blend_mode)` transitions in `Flush()`, resetting both before `EndBatch()`.
* **Non-Functional Constraints & Edge Cases**:
  * Zero GLFW, OpenGL/GLAD, Dear ImGui, Lua, `miniaudio`, or `src/` includes in `include/engine/`; zero `using namespace` in headers.
  * Zero per-frame heap allocations in `PrimitiveRenderer` and `RenderQueue::Flush()`.
* **Acceptance Criteria**:
  * [x] Public headers pass `.clang-format` and vendor-isolation grep checks.
  * [x] `tests/world_rendering_test.cpp` registered in `tests/CMakeLists.txt` and passing via `make test`.
  * [x] `make format`, `make build`, `make test`, and `./scripts/check_spec_gate.sh` pass with zero edits outside `allowed_paths`.

---

## Architecture & Public API Contract

*(Locked by `systems` on 2026-12-14 alongside [ADR 0017](../adr/0017-texture-atlas-layered-queue-and-world-space-materials.md).)*

* **Subsystem & Header Surface**:
  * `include/engine/math/spatial_hash.h`
  * `include/engine/renderer/texture_atlas.h`
  * `include/engine/renderer/material.h`
  * `include/engine/renderer/primitive_renderer.h`
  * `include/engine/renderer/render_queue.h`
  * `include/engine/engine.h`

* **Locked Public Declarations & Shader Contract**:
  1. **Spatial Hash (`include/engine/math/spatial_hash.h`)**:
     * `Hash2D(int x, int y, std::uint32_t seed = 0u)`
     * `Hash2DFloat01(int x, int y, std::uint32_t seed = 0u)` -> `[0.0f, 1.0f)`
     * `ValueNoise2D(float x, float y, std::uint32_t seed = 0u)` -> `[0.0f, 1.0f]`
  2. **`TextureAtlas` (`include/engine/renderer/texture_atlas.h`)**:
     * `SpriteRegion { uv_min, uv_max, pixel_size, default_pivot }`
     * `AddRegion`, `AddPixelRect` (with `half_texel_inset = true` default), `GetRegion`, `HasRegion`, `GetRegionCount`, `Clear`
     * Note on `AddPixelRect`: if `texture_width_` / `texture_height_` are unset (`0`), infer from `texture_->GetWidth()` / `texture_->GetHeight()` when loaded; reject non-positive sheet/rect dimensions and return `false`.
  3. **`Material2D` & Presets (`include/engine/renderer/material.h`)**:
     * `MaterialPreset::{..., WorldSpaceModulate, UVScroll, FoliageSway}`
     * `Material2D::kMaxAuxTextures = 2`, `Material2D::kAuxTextureSlotBase = 14`
     * `SetAuxTexture(aux_slot, texture)` for `aux_slot` in `{0, 1}` binds GPU units `14` (`u_AuxTexture0`) and `15` (`u_AuxTexture1`) inside `Material2D::Apply()`.
     * Vertex shaders (`kPrimitiveVertexShader` in `primitive_renderer.cpp` and `kBatchVertexShaderSrc` in `material.cpp`) declare and assign `out vec2 v_WorldPos; v_WorldPos = a_Position;`.
     * Fragment presets:
       * `WorldSpaceModulate`: samples `u_AuxTexture0` (`v_WorldPos * u_NoiseScale`, default `0.004f`) and `u_AuxTexture1` (`v_WorldPos * u_ShadowScale`, default `0.002f`), modulated by `u_NoiseStrength` / `u_ShadowStrength` (both default `0.0f` for safe no-op).
       * `UVScroll`: wraps `fract(v_TexCoord + u_ScrollSpeed * u_Time)` and applies optional `u_ShimmerAmount` (default `0.0f`).
       * `FoliageSway`: shifts UV horizontally by `sin(u_Time * u_SwaySpeed + v_WorldPos.x * 0.05) * u_SwayAmount * clamp(v_TexCoord.y, 0.0, 1.0)`.
  4. **`PrimitiveRenderer` (`include/engine/renderer/primitive_renderer.h`)**:
     * `SetBlendMode(BlendMode mode)` flushes only on change; `EndBatch()` resets to `BlendMode::kAlpha`.
     * `SetCullBounds(min_pt, max_pt)` / `ClearCullBounds()` rejects off-screen quads before vertex emission (incrementing `stats.culled_quad_count`); handle rotated quads conservatively via expanded bounding box.
     * Dynamic batch texture slot limit in `GetOrAssignTextureSlot`: `14` (`0..13`) when `s_data.active_material && s_data.active_material->HasAuxTextures()`, otherwise `16` (`0..15`).
     * `DrawRegion(position, size, atlas, region_name, params)` resolves region and forwards to `DrawTexturedQuad`.
  5. **`RenderQueue` (`include/engine/renderer/render_queue.h`)**:
     * `RenderCommandItem` adds `layer` (`std::uint16_t = 0`), `blend_mode` (`BlendMode::kAlpha`), `material` (`nullptr`).
     * `Sort()` calls `std::stable_sort` comparing `std::tie(a.layer, a.z_index) < std::tie(b.layer, b.z_index)`.
     * `Flush()` sorts, iterates queued commands switching `PrimitiveRenderer::SetMaterial` / `SetBlendMode` only when changed, and calls `SetMaterial(nullptr)` + `SetBlendMode(BlendMode::kAlpha)` before `EndBatch()`.

* **Phase 2 Execution Slices (for `coding`)**:
  1. **Slice 1 — `spatial_hash.h` & `TextureAtlas`**: Implement `src/engine/renderer/texture_atlas.cpp`, register in `CMakeLists.txt`, and implement `PrimitiveRenderer::DrawRegion`.
  2. **Slice 2 — `PrimitiveRenderer` `BlendMode` & Viewport AABB Culling**: Implement `active_blend_mode` tracking + `SetCullBounds` / `ClearCullBounds` in `primitive_renderer.cpp`.
  3. **Slice 3 — `v_WorldPos`, `SetAuxTexture` & New `MaterialPreset` Shaders**: Update vertex shaders (`primitive_renderer.cpp`, `material.cpp`), implement `SetAuxTexture` & new preset fragment shaders (`material.cpp`), and cap batch texture slots at `14` when aux textures are bound (`primitive_renderer.cpp`).
  4. **Slice 4 — Layered `RenderQueue` & Unit Tests**: Update `render_queue.cpp` and add `tests/world_rendering_test.cpp` registered in `tests/CMakeLists.txt`.

* **Build / ADR Impact**:
  * CMake: Hydrogen adds `src/engine/renderer/texture_atlas.cpp` to `CMakeLists.txt` (Slice 1) and `world_rendering_test` to `tests/CMakeLists.txt` (Slice 4).
  * ADR: [0017 - Texture Atlas, Layered Render Queue, and World-Space Materials](../adr/0017-texture-atlas-layered-queue-and-world-space-materials.md).

---

## Implementation & Verification Log

* **Files Modified**:
  * `CMakeLists.txt`, `tests/CMakeLists.txt` — Registered `src/engine/renderer/texture_atlas.cpp` and `tests/world_rendering_test.cpp`.
  * `include/engine/engine.h`, `include/engine/math/spatial_hash.h`, `include/engine/renderer/{texture_atlas.h,material.h,primitive_renderer.h,render_queue.h}` — Locked public APIs.
  * `src/engine/renderer/texture_atlas.cpp` — Top-left pixel rects to bottom-left OpenGL UVs with optional half-texel inset.
  * `src/engine/renderer/primitive_renderer.cpp` — `v_WorldPos`, `SetBlendMode`/`GetBlendMode`, opt-in `SetCullBounds`/`ClearCullBounds`, `DrawRegion`, and dynamic batch slot cap (`14`) when aux textures are bound.
  * `src/engine/renderer/material.cpp` — `v_WorldPos`, `SetAuxTexture` on units `14..15`, headless `RenderCommand::IsInitialized()` guard in `CreatePreset`/`CreateFromFragmentFile`, and `WorldSpaceModulate` / `UVScroll` / `FoliageSway` presets.
  * `src/engine/renderer/render_queue.cpp` — `SubmitRegion`, `(layer, z_index)` `std::stable_sort`, and `(material, blend_mode)` batch switching + reset on `Flush()`.
  * `tests/world_rendering_test.cpp` — Headless unit tests (`SpatialHashTest`, `TextureAtlasTest`, `PrimitiveRendererWorldTest`, `MaterialWorldTest`, `RenderQueueLayeredTest`) plus GL shader compilation & flush integration test (`Z_WorldRenderingGpuTest`).
  * `demos/tech/world_rendering/main.cpp`, `demos/CMakeLists.txt`, `demos/README.md`, `demos/assets/` — Interactive `tech_world_rendering` demo showcasing `TextureAtlas`, `ValueNoise2D`, `WorldSpaceModulate` (`macro_noise` + `canopy_shadow`), `UVScroll` (`water_tile`), `FoliageSway`, `BlendMode::kAdditive` (`glow.png`), layered `RenderQueue`, and `Camera2D` viewport culling (`SetCullBounds`).
* **Verification Outputs**:
  * `make format` & `clang-format --dry-run --Werror`: **PASS**
  * `make build`: **PASS** (zero warnings)
  * `make test`: **100% tests passed, 0 tests failed out of 151** (`0.94 sec`)
  * `./build/demos/tech_world_rendering --frames 10`: **PASS** (`Regions=27 Props=167`, zero warnings)
  * `make docs-check`: **PASS** (`67 markdown files checked, 24 headers verified`)
  * Header hygiene grep check (`include/engine/`): **PASS** (`0` vendor includes or `using namespace`)

---

## Review Findings

* Audited `git diff` against `REVIEW.md` and `allowed_paths`: **0 Blocker / 0 Major / 0 Nit findings.** All 16 touched/created paths strictly match `allowed_paths` (`docs/specs/world-rendering-primitives.md` excluded per spec gate). Transitioned to `status: APPROVED`, `owner: orchestrator`.
