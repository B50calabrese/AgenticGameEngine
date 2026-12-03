# Demos CMakeLists

# Sandbox demo
add_executable(sandbox_demo
    sandbox/main.cpp
)
target_link_libraries(sandbox_demo
    PRIVATE
        engine::engine
)

# Window demo
add_executable(window_demo
    window/main.cpp
)
target_link_libraries(window_demo
    PRIVATE
        engine::engine
)

# Primitives demo
add_executable(primitives_demo
    primitives/main.cpp
)
target_link_libraries(primitives_demo
    PRIVATE
        engine::engine
)

# Breakout demo
add_executable(breakout_demo
    breakout/main.cpp
)
target_link_libraries(breakout_demo
    PRIVATE
        engine::engine
)

# Platformer demo
add_executable(platformer_demo
    platformer/main.cpp
)
target_link_libraries(platformer_demo
    PRIVATE
        engine::engine
)

# Textures demo
add_executable(textures_demo
    textures/main.cpp
)
target_link_libraries(textures_demo
    PRIVATE
        engine::engine
)

# Font demo
add_executable(font_demo
    font_demo/main.cpp
)
target_link_libraries(font_demo
    PRIVATE
        engine::engine
)

# UI demo
add_executable(ui_demo
    ui_demo/main.cpp
)
target_link_libraries(ui_demo
    PRIVATE
        engine::engine
)

# Lua demo
add_executable(lua_demo
    lua_demo/main.cpp
)
target_link_libraries(lua_demo
    PRIVATE
        engine::engine
)

# Scene & Tweening demo
add_executable(scene_demo
    scene_demo/main.cpp
)
target_link_libraries(scene_demo
    PRIVATE
        engine::engine
)

# ECS demo
add_executable(ecs_demo
    ecs_demo/main.cpp
)
target_link_libraries(ecs_demo
    PRIVATE
        engine::engine
)

# Audio demo
add_executable(audio_demo
    audio_demo/main.cpp
)
target_link_libraries(audio_demo
    PRIVATE
        engine::engine
)

# Save State demo
add_executable(save_demo
    save_demo/main.cpp
)
target_link_libraries(save_demo
    PRIVATE
        engine::engine
)

# ECS + Lua Hot-Reload demo
add_executable(ecs_lua_demo
    ecs_lua_demo/main.cpp
)
target_link_libraries(ecs_lua_demo
    PRIVATE
        engine::engine
)

# Debug Console & Stats Overlay demo
add_executable(debug_demo
    debug_demo/main.cpp
)
target_link_libraries(debug_demo
    PRIVATE
        engine::engine
)

# Top-Down Action Adventure (GAME-03)
add_executable(action_adventure
    action_adventure/main.cpp
)
target_link_libraries(action_adventure
    PRIVATE
        engine::engine
)

# Sprite Animation demo
add_executable(sprite_anim_demo
    sprite_anim_demo/main.cpp
)
target_link_libraries(sprite_anim_demo
    PRIVATE
        engine::engine
)

# 2D Game Editor (Dear ImGui)
add_executable(editor
    editor/main.cpp
)
target_link_libraries(editor
    PRIVATE
        engine::engine
        imgui_docking
)

# Standalone Game Runtime
add_executable(age_runtime
    runtime/main.cpp
)
target_link_libraries(age_runtime
    PRIVATE
        engine::engine
)

# Milestone 11 Foundations Demo (Lua _ENV, EventBus, Input Actions, FBO, AssetManager)
add_executable(m11_demo
    m11_demo/main.cpp
)
target_link_libraries(m11_demo
    PRIVATE
        engine::engine
)

# ECS Object Trees & Hierarchical EntityEvents Demo (ECS-04)
add_executable(hierarchy_demo
    hierarchy_demo/main.cpp
)
target_link_libraries(hierarchy_demo
    PRIVATE
        engine::engine
)

# Milestone 12 Indie Visuals & Real Audio Demo
add_executable(m12_demo
    m12_demo/main.cpp
)
target_link_libraries(m12_demo
    PRIVATE
        engine::engine
)

# Milestone 13 Production UI, Physics & Camera2D Demo
add_executable(m13_demo
    m13_demo/main.cpp
)
target_link_libraries(m13_demo
    PRIVATE
        engine::engine
)
