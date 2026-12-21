# Tutorial 07: `AStarGrid2D` & `SceneSerializer`

* **Source**: [`demos/tutorials/07_astar_and_serialization/main.cpp`](../../demos/tutorials/07_astar_and_serialization/main.cpp)
* **Run**: `make tut-07` (headless: `./build/demos/tut_07_astar_and_serialization --frames 5`)
* **Systems**: `engine::renderer::tilemap::{Tilemap, BuildAStarGridFromTilemap}`, `engine::math::AStarGrid2D::FindPath`, `engine::ecs::SceneSerializer::Save/Load`, and `engine::serialization::SaveState`.

## Key Concepts

1. **Tilemap → Pathfinding Grid**: Populate `Tilemap::solid_tiles`, then call `BuildAStarGridFromTilemap(tilemap_, &grid_)` and `grid_.FindPath(start, goal, false)` for clean 4-way or 8-way shortest paths.
2. **Layer Separation for Serialization**:
   * `engine::serialization::SaveState` (Layer 1) handles lightweight key/value prefs without ECS.
   * `engine::ecs::SceneSerializer` (Layer 2) saves/loads full ECS `Registry` entities and components.
3. **Temp Paths**: Always write scratch/demo saves into `std::filesystem::temp_directory_path()`, never hardcoded OS temp paths.

## Related Docs

* [Math Subsystem (`astar_2d.h`)](../subsystems/math.md)
* [ECS Subsystem (`scene_serializer.h`)](../subsystems/ecs.md)
* [Audio & Serialization Subsystem](../subsystems/audio_serialization.md)
