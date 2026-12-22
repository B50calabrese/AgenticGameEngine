# Demos CMakeLists — Three-Tier Demo Structure

# -----------------------------------------------------------------------------
# 1. Quick Tech Demos (Focused Feature Sandboxes)
# -----------------------------------------------------------------------------

add_executable(tech_lighting
    tech/lighting_postprocess/main.cpp
)
target_link_libraries(tech_lighting PRIVATE engine::engine)

add_executable(tech_visuals_audio
    tech/visuals_audio/main.cpp
)
target_link_libraries(tech_visuals_audio PRIVATE engine::engine)

add_executable(tech_ui_camera_physics
    tech/ui_camera_physics/main.cpp
)
target_link_libraries(tech_ui_camera_physics PRIVATE engine::engine)

add_executable(tech_sprites_tilemaps
    tech/sprites_tilemaps/main.cpp
)
target_link_libraries(tech_sprites_tilemaps PRIVATE engine::engine)

add_executable(tech_gameplay_sandbox
    tech/gameplay_sandbox/main.cpp
)
target_link_libraries(tech_gameplay_sandbox PRIVATE engine::engine)

add_executable(tech_composite_sprites
    tech/composite_sprites/main.cpp
)
target_link_libraries(tech_composite_sprites PRIVATE engine::engine)
add_executable(tech_world_rendering
    tech/world_rendering/main.cpp
)
target_link_libraries(tech_world_rendering PRIVATE engine::engine)

add_executable(tech_fps_25d_sandbox
    tech/fps_25d_sandbox/main.cpp
)
target_link_libraries(tech_fps_25d_sandbox PRIVATE engine::engine)

# -----------------------------------------------------------------------------
# 2. Guided Tutorial Demos (Paired 1:1 with docs/tutorials/)
# -----------------------------------------------------------------------------

add_executable(tut_01_hello_app
    tutorials/01_hello_app/main.cpp
)
target_link_libraries(tut_01_hello_app PRIVATE engine::engine)

add_executable(tut_02_ecs_physics_camera
    tutorials/02_ecs_physics_camera/main.cpp
)
target_link_libraries(tut_02_ecs_physics_camera PRIVATE engine::engine)

add_executable(tut_03_lua_hierarchy_events
    tutorials/03_lua_hierarchy_events/main.cpp
)
target_link_libraries(tut_03_lua_hierarchy_events PRIVATE engine::engine)

add_executable(tut_04_tilemap_and_lighting
    tutorials/04_tilemap_and_lighting/main.cpp
)
target_link_libraries(tut_04_tilemap_and_lighting PRIVATE engine::engine)

add_executable(tut_05_virtual_res_and_ui
    tutorials/05_virtual_res_and_ui/main.cpp
)
target_link_libraries(tut_05_virtual_res_and_ui PRIVATE engine::engine)

add_executable(tut_06_composite_sprites_audio
    tutorials/06_composite_sprites_audio/main.cpp
)
target_link_libraries(tut_06_composite_sprites_audio PRIVATE engine::engine)

add_executable(tut_07_astar_and_serialization
    tutorials/07_astar_and_serialization/main.cpp
)
target_link_libraries(tut_07_astar_and_serialization PRIVATE engine::engine)

add_executable(tut_08_debug_draw_and_console
    tutorials/08_debug_draw_and_console/main.cpp
)
target_link_libraries(tut_08_debug_draw_and_console PRIVATE engine::engine)

# -----------------------------------------------------------------------------
# 3. End-to-End Game Demos (Full Playable Showcases)
# -----------------------------------------------------------------------------

add_executable(game_action_adventure
    games/action_adventure/main.cpp
    games/action_adventure/game_app.cpp
    games/action_adventure/world_state.cpp
    games/action_adventure/gameplay_systems.cpp
    games/action_adventure/renderer.cpp
)
target_link_libraries(game_action_adventure PRIVATE engine::engine)

add_executable(game_platformer
    games/platformer/main.cpp
    games/platformer/game_app.cpp
    games/platformer/level.cpp
    games/platformer/physics_controller.cpp
    games/platformer/renderer.cpp
)
target_link_libraries(game_platformer PRIVATE engine::engine)

add_executable(game_emberkeep
    games/emberkeep/main.cpp
    games/emberkeep/emberkeep_app.cpp
    games/emberkeep/emberkeep_assets.cpp
    games/emberkeep/room_builder.cpp
    games/emberkeep/scenes/title_scene.cpp
    games/emberkeep/scenes/dungeon_scene.cpp
    games/emberkeep/scenes/result_scene.cpp
)
target_include_directories(game_emberkeep PRIVATE games/emberkeep)
target_link_libraries(game_emberkeep PRIVATE engine::engine)
