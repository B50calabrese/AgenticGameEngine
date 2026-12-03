# Renderer Subsystem

The **Renderer** subsystem provides hardware-accelerated graphics capabilities for the Agentic Game Engine. It is architected in two clean layers:
1. **Hardware Abstraction Layer (HAL)**: Platform-agnostic C++ abstractions over GPU buffers, vertex arrays, shaders, and draw execution commands.
2. **2D Primitive Renderer**: High-performance, zero-allocation batched drawing of 2D geometric shapes (quads, rotated quads, triangles, lines, rect outlines, and circles).

---

## 1. Architecture & Layering

```text
┌───────────────────────────────────────────────────────────────┐
│                    Downstream Game / Demo                     │
└───────────────────────────────┬───────────────────────────────┘
                                │
┌───────────────────────────────▼───────────────────────────────┐
│              High-Level: PrimitiveRenderer                    │
│   (DrawQuad, DrawRotatedQuad, DrawTriangle, DrawLine, etc.)   │
└───────────────────────────────┬───────────────────────────────┘
                                │
┌───────────────────────────────▼───────────────────────────────┐
│            Hardware Abstraction Layer (HAL)                   │
│   ┌──────────────┐  ┌──────────────┐  ┌───────────────────┐   │
│   │ VertexArray  │  │ VertexBuffer │  │    IndexBuffer    │   │
│   └──────────────┘  └──────────────┘  └───────────────────┘   │
│   ┌──────────────┐  ┌──────────────┐  ┌───────────────────┐   │
│   │    Shader    │  │ RenderCommand│  │    Framebuffer    │   │
│   └──────────────┘  └──────────────┘  └───────────────────┘   │
└───────────────────────────────┬───────────────────────────────┘
                                │
┌───────────────────────────────▼───────────────────────────────┐
│           Platform Driver / OpenGL 3.3 Core Profile           │
│                   (GLAD Function Loader)                      │
└───────────────────────────────────────────────────────────────┘
```

---

## 2. Public API Surface

Public headers live exclusively in `include/engine/renderer/`:

| Header | Class / Struct | Description |
| :--- | :--- | :--- |
| `color.h` | `Color` | Normalized RGBA float representation [0.0, 1.0] with hex parsing, clamping arithmetic, and color presets (`Red()`, `Cyan()`, etc.). |
| `buffer.h` | `VertexBuffer`, `IndexBuffer`, `BufferLayout` | RAII GPU buffer interfaces with dynamic memory upload and automatic stride/offset calculation. |
| `vertex_array.h` | `VertexArray` | VAO state binding vertex buffers with attribute pointers and index buffer. |
| `shader.h` | `Shader` | GLSL program compilation, linking, and uniform dispatch (`SetInt`, `SetFloat`, `SetMat4`). |
| `texture.h` | `Texture2D`, `TextureSpecification` | 2D GPU texture abstraction supporting procedural memory upload (`SetData`) and image file loading (`stb_image`). |
| `framebuffer.h` | `Framebuffer`, `FramebufferSpecification` | Off-screen render target (FBO) abstraction for render-to-texture, picture-in-picture cameras, post-processing, and editor viewports (`REND-05`). |
| `material.h` | `Material2D`, `MaterialPreset` | Reusable 2D shader material with typed uniform overrides, 6 built-in presets, batch-flush switching (`PrimitiveRenderer::SetMaterial`), and fragment shader hot-reload (`REND-06`). |
| `particle_system.h` | `Particle`, `ParticleEmitterConfig`, `ParticleEmitterComponent`, `ParticleSystem` | Pooled zero-allocation 2D particle emitters (burst + continuous) with hierarchy-aware world emission (`REND-07`). |
| `tilemap.h` | `TileColliderRect`, `TilemapComponent`, `TilemapSystem` | Grid-based 2D tilemap rendering and greedy horizontal+vertical AABB collider baking (`REND-08`). |
| `camera_2d.h` | `Camera2DComponent`, `Camera2DSystem` | First-class 2D camera with smooth damped deadzone follow, world bounds clamping, zoom, trauma screen shake, `GetViewProjection`, and `ScreenToWorld`/`WorldToScreen` (`REND-09`). |
| `sprite_animation.h` | `SpriteAnimation` | Single-row and multi-row sprite-sheet frame stepping, UV sub-rectangle calculation, completion detection (`finished` / `just_finished`), and `next_clip` auto-transitions (`REND-10`). |
| `render_command.h` | `RenderCommand` | Low-level context initialization (GLAD), clear color, viewport, and indexed/line draw execution. |
| `primitive_renderer.h`| `PrimitiveRenderer` | Batched 2D geometry & textured quad renderer (up to 16 texture slots per batch) with frame statistics. |
| `render_queue.h` | `RenderQueue` | Z-sorted submission queue that orders draw calls back-to-front before flushing through `PrimitiveRenderer`. |
| `font.h` | `Font`, `GlyphMetrics` | TrueType font loading (`stb_truetype`) and bitmap/rotated string rendering (`DrawString`). |

---

## 3. Data-Oriented Batching Strategy

`PrimitiveRenderer` implements data-oriented batching:
* **Preallocated Memory**: A pre-allocated CPU buffer (`std::vector<PrimitiveVertex>`) with pre-calculated quad indices $(0, 1, 2, 2, 3, 0)$ eliminates heap allocation churn during the game loop.
* **Unified Geometry**: Triangles are submitted with degenerate fourth vertices and discarded by the GPU with zero overhead, allowing quads and triangles to batch together into a single draw call.
* **Arbitrary Thickness Lines**: Drawn as oriented quads with computed normals, ensuring cross-platform line thickness support without relying on deprecated `glLineWidth`.
* **Zero Vendor Leakage**: Downstream consumers never include GLAD, OpenGL, or GLFW headers.

---

## 4. Off-Screen Framebuffer HAL (`REND-05`)

`include/engine/renderer/framebuffer.h` defines the platform-agnostic `Framebuffer` interface backed by `OpenGLFramebuffer` (`src/engine/renderer/opengl_framebuffer.h/.cpp`):

- **`FramebufferSpecification`**: `{ std::uint32_t width = 1280; std::uint32_t height = 720; bool swap_chain_target = false; }`.
- **Factory & Lifecycle**: `Framebuffer::Create(spec)` instantiates `OpenGLFramebuffer`, allocating an `RGBA8` color texture attachment (`GL_LINEAR`, `GL_CLAMP_TO_EDGE`) and a `GL_DEPTH24_STENCIL8` depth/stencil renderbuffer.
- **Methods**:
  - `Bind()` — binds the FBO as the active render target and updates `glViewport` to `(0, 0, spec.width, spec.height)`.
  - `Unbind()` — unbinds the FBO, returning rendering to the default backbuffer (FBO `0`). Callers should restore the main window viewport via `RenderCommand::SetViewport(...)`.
  - `Resize(width, height)` — validates dimensions (`1..8192`) and recreates attachments.
  - `GetColorAttachmentRendererId()` — returns the GPU texture ID of the RGBA8 color attachment.
  - `GetColorAttachmentTexture()` — returns a non-owning `std::shared_ptr<Texture2D>` view wrapping the color attachment so it can be drawn directly with `PrimitiveRenderer::DrawTexturedQuad(...)`.
  - `GetSpecification()` / `IsComplete()` — inspects current dimensions and `GL_FRAMEBUFFER_COMPLETE` status.

---

## 5. 2D Materials, Particles, Tilemaps & Multi-Row Sprite Animation (Milestone 12)

### A. `Material2D` & Batch-Flush Switching (`REND-06`, `material.h`)
- **Presets (`MaterialPreset`)**:
  - `Default` — standard textured/colored batch shader.
  - `HitFlash` — `u_FlashAmount` (`[0..1]`), `u_FlashColor` (`Color`).
  - `Outline` — `u_OutlineColor` (`Color`), `u_OutlineThickness` (`float`).
  - `Grayscale` — `u_Intensity` (`[0..1]`).
  - `Dissolve` — `u_Threshold` (`[0..1]`), `u_EdgeColor` (`Color`).
  - `WaveDistort` — `u_Time` (`float`), `u_Amplitude` (`float`), `u_Frequency` (`float`).
- **Key API**:
  - `Material2D::CreatePreset(MaterialPreset)` / `Material2D::CreateFromFragmentFile(fragment_path, name)`
  - Uniform setters/getters: `SetFloat`, `SetFloat2`, `SetColor`, `SetInt`, `GetFloat`, `GetInt`
  - `ReloadIfModified()` — checks file modification timestamp on file-backed fragment shaders and recompiles automatically.
  - `PrimitiveRenderer::SetMaterial(material)` / `PrimitiveRenderer::ResetMaterial()` — flushes pending geometry only when the active material changes, preserving batching across consecutive draws sharing a material.

### B. Pooled 2D Particles (`REND-07`, `particle_system.h`)
- `ParticleEmitterComponent` embeds a pre-allocated `std::vector<Particle> pool` sized to `config.max_particles` (default `256`), supporting continuous `emit_rate`, on-demand `EmitBurst(count)`, gravity, size/color interpolation, and deterministic per-emitter PRNG (`rng_state`).
- `ParticleSystem::Update(registry, dt)` and `ParticleSystem::Render(registry)` emit from `WorldTransform2DComponent` when attached to ECS hierarchies (falling back to `Transform2DComponent`).

### C. Grid Tilemaps & Greedy Collider Baking (`REND-08`, `tilemap.h`)
- `TilemapComponent` stores a `width * height` grid (`Resize`, `SetTile`, `GetTile`, `IsSolid`), `solid_tiles` set, optional UV-sliced `tileset` (`tileset_columns`, `tileset_rows`), and per-tile `tile_colors` fallback.
- `TilemapSystem::Render(map, origin)` submits all non-empty tiles in a single `PrimitiveRenderer` batch.
- `TilemapSystem::BakeMergedColliders(map, origin)` greedily merges adjacent solid tiles horizontally and vertically into minimal world-space `TileColliderRect` AABBs.

### D. Multi-Row `SpriteAnimation` (`REND-10`, `sprite_animation.h`)
- Supports multi-row sprite sheets via `row` and `total_rows` in `GetFrameUVs(out_uv_min, out_uv_max)`.
- Non-looping clips (`loop = false`) set `finished = true` and single-frame `just_finished = true` on completion, and can specify `next_clip` for automatic transitions driven by `engine::ecs::AnimationSystem` (see [ECS Subsystem](ecs.md)).

---

## 6. Usage Example

```cpp
#include "engine/engine.h"

// 1. Initialize context & primitive renderer
engine::renderer::PrimitiveRenderer::Initialize();
engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(), window->GetHeight());

// 2. Clear frame buffer
engine::renderer::RenderCommand::SetClearColor(engine::renderer::Color(0.1f, 0.12f, 0.16f, 1.0f));
engine::renderer::RenderCommand::Clear();

// 3. Begin batch in pixel space (e.g. 960x540)
engine::renderer::PrimitiveRenderer::BeginBatch(960.0f, 540.0f);

// 4. Draw geometric primitives
engine::renderer::PrimitiveRenderer::DrawQuad(100.0f, 100.0f, 200.0f, 150.0f, engine::renderer::Color::Red());
engine::renderer::PrimitiveRenderer::DrawCircle(480.0f, 270.0f, 60.0f, engine::renderer::Color::Cyan());
engine::renderer::PrimitiveRenderer::DrawLine(0.0f, 0.0f, 960.0f, 540.0f, engine::renderer::Color::Yellow(), 3.0f);

// 5. Flush batch to GPU
engine::renderer::PrimitiveRenderer::EndBatch();
```

### Textures, Z-Sorted RenderQueue & Font Rendering

```cpp
// Load a texture from disk or create a procedural texture
auto sprite = engine::renderer::Texture2D::Create("assets/textures/card.png");

// Load a TrueType font
auto font = engine::renderer::Font::Load("assets/fonts/Roboto-Regular.ttf", 24);

// Submit Z-ordered quads to RenderQueue (back-to-front)
engine::renderer::RenderQueue queue;
queue.SubmitQuad({100.0f, 100.0f}, {200.0f, 150.0f},
                 engine::renderer::Color::DarkGray(), /*z_order=*/0.0f);
queue.SubmitTexturedQuad({120.0f, 120.0f}, {128.0f, 128.0f}, sprite,
                         engine::renderer::Color::White(), /*z_order=*/1.0f);
queue.Flush(engine::math::Matrix4::Orthographic(0.0f, 960.0f, 0.0f, 540.0f, -1.0f, 1.0f));

// Draw horizontal or rotated text
engine::renderer::PrimitiveRenderer::BeginBatch(960.0f, 540.0f);
font->DrawString("Score: 100", {20.0f, 500.0f}, engine::renderer::Color::White());
font->DrawString("Rotated!", {480.0f, 270.0f}, engine::renderer::Color::Yellow(), 0.25f);
engine::renderer::PrimitiveRenderer::EndBatch();
```

### Off-Screen Render-to-Texture (`Framebuffer`)

```cpp
engine::renderer::FramebufferSpecification fbo_spec;
fbo_spec.width = 320;
fbo_spec.height = 180;
auto fbo = engine::renderer::Framebuffer::Create(fbo_spec);

if (fbo->IsComplete()) {
  // Render scene into off-screen texture
  fbo->Bind();
  engine::renderer::RenderCommand::SetClearColor(engine::renderer::Color(0.08f, 0.1f, 0.14f, 1.0f));
  engine::renderer::RenderCommand::Clear();
  engine::renderer::PrimitiveRenderer::BeginBatch(320.0f, 180.0f);
  engine::renderer::PrimitiveRenderer::DrawCircle(160.0f, 90.0f, 40.0f, engine::renderer::Color::Cyan());
  engine::renderer::PrimitiveRenderer::EndBatch();
  fbo->Unbind();

  // Composite FBO color attachment onto the main backbuffer
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(), window->GetHeight());
  engine::renderer::PrimitiveRenderer::BeginBatch(960.0f, 540.0f);
  engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
      600.0f, 320.0f, 320.0f, 180.0f, fbo->GetColorAttachmentTexture());
  engine::renderer::PrimitiveRenderer::EndBatch();
}
```

---

## 7. Demo Validation & Related ADRs

Run the renderer demos:
```bash
make primitives-demo
make textures-demo
make font-demo
make m11-demo   # demos/m11_demo/main.cpp (off-screen Framebuffer PIP preview)
make m12-demo   # demos/m12_demo/main.cpp (Material2D, Particles, Tilemap, Animation, Audio)
```
For automated headless testing:
```bash
./build/demos/primitives_demo --frames 60
./build/demos/textures_demo --frames 10
./build/demos/font_demo --frames 10
./build/demos/m11_demo --frames 10
./build/demos/m12_demo --frames 10
```

* **Related ADRs**: [ADR 0004 - Rendering Primitives & HAL](../adr/0004-rendering-primitives-and-hardware-abstraction.md), [ADR 0013 - Materials, Particles, Tilemaps & Miniaudio](../adr/0013-materials-particles-tilemaps-and-miniaudio.md), [ADR 0014 - Responsive UI, Physics Queries & Camera2D](../adr/0014-responsive-ui-physics-queries-and-camera2d.md)
