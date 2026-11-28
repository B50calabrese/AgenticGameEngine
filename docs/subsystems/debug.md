# Developer & Debugging Tools (`engine::debug`)

## 1. Developer Console (`DevConsole`)
Defined in `include/engine/debug/dev_console.h`:
- `RegisterCommand(name, description, fn)`
- `Execute(command_line)`
- `Toggle()`, `Render(w, h, font)`

## 2. Performance & Render Stats Overlay (`StatsOverlay`)
Defined in `include/engine/debug/stats_overlay.h`:
- `Update(dt_seconds)`
- `Toggle()`, `Render(w, h, font)` (displays FPS, frame time ms, draw calls, quad/line counts).

## 3. Demo Validation
```bash
make debug-demo
./build/demos/debug_demo --frames 10
```
