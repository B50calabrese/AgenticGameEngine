# Tools CMakeLists (Editor & Standalone Runtime)

add_executable(editor
    editor/main.cpp
    editor/editor_app.cpp
    editor/menu_bar.cpp
    editor/asset_browser_model.cpp
    editor/asset_browser_panel.cpp
    editor/hierarchy_panel.cpp
    editor/inspector_panel.cpp
    editor/sprite_editor_panel.cpp
    editor/viewport_panel.cpp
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
