# Demos CMakeLists

# -----------------------------------------------------------------------------
# 1. Tutorials (Subsystem & Milestone Showcases)
# -----------------------------------------------------------------------------

add_executable(sandbox_demo
    sandbox/main.cpp
)
target_link_libraries(sandbox_demo PRIVATE engine::engine)

add_executable(window_demo
    window/main.cpp
)
target_link_libraries(window_demo PRIVATE engine::engine)

add_executable(primitives_demo
    primitives/main.cpp
)
target_link_libraries(primitives_demo PRIVATE engine::engine)

add_executable(textures_demo
    textures/main.cpp
)
target_link_libraries(textures_demo PRIVATE engine::engine)

add_executable(font_demo
    font_demo/main.cpp
)
target_link_libraries(font_demo PRIVATE engine::engine)

add_executable(ui_demo
    ui_demo/main.cpp
)
target_link_libraries(ui_demo PRIVATE engine::engine)

add_executable(lua_demo
    lua_demo/main.cpp
)
target_link_libraries(lua_demo PRIVATE engine::engine)

add_executable(scene_demo
    scene_demo/main.cpp
)
target_link_libraries(scene_demo PRIVATE engine::engine)

add_executable(ecs_demo
    ecs_demo/main.cpp
)
target_link_libraries(ecs_demo PRIVATE engine::engine)

add_executable(audio_demo
    audio_demo/main.cpp
)
target_link_libraries(audio_demo PRIVATE engine::engine)

add_executable(save_demo
    save_demo/main.cpp
)
target_link_libraries(save_demo PRIVATE engine::engine)

add_executable(ecs_lua_demo
    ecs_lua_demo/main.cpp
)
target_link_libraries(ecs_lua_demo PRIVATE engine::engine)

add_executable(debug_demo
    debug_demo/main.cpp
)
target_link_libraries(debug_demo PRIVATE engine::engine)

add_executable(sprite_anim_demo
    sprite_anim_demo/main.cpp
)
target_link_libraries(sprite_anim_demo PRIVATE engine::engine)

add_executable(hierarchy_demo
    hierarchy_demo/main.cpp
)
target_link_libraries(hierarchy_demo PRIVATE engine::engine)

add_executable(m11_demo
    m11_demo/main.cpp
)
target_link_libraries(m11_demo PRIVATE engine::engine)

add_executable(m12_demo
    m12_demo/main.cpp
)
target_link_libraries(m12_demo PRIVATE engine::engine)

add_executable(m13_demo
    m13_demo/main.cpp
)
target_link_libraries(m13_demo PRIVATE engine::engine)

add_executable(lighting_demo
    lighting_demo/main.cpp
)
target_link_libraries(lighting_demo PRIVATE engine::engine)

# -----------------------------------------------------------------------------
# 2. Games (Playable Prototypes & Showcase Games)
# -----------------------------------------------------------------------------

add_executable(breakout_demo
    breakout/main.cpp
)
target_link_libraries(breakout_demo PRIVATE engine::engine)

add_executable(platformer_demo
    platformer/main.cpp
)
target_link_libraries(platformer_demo PRIVATE engine::engine)

add_executable(action_adventure
    action_adventure/main.cpp
)
target_link_libraries(action_adventure PRIVATE engine::engine)

# -----------------------------------------------------------------------------
# 3. Tools (Editor & Standalone Runtime)
# -----------------------------------------------------------------------------

add_executable(editor
    editor/main.cpp
    editor/hierarchy_panel.cpp
    editor/inspector_panel.cpp
    editor/sprite_editor_panel.cpp
)
target_link_libraries(editor
    PRIVATE
        engine::engine
        imgui_docking
)

add_executable(age_runtime
    runtime/main.cpp
)
target_link_libraries(age_runtime PRIVATE engine::engine)
