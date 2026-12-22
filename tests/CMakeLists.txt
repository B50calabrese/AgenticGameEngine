add_executable(core_test
    core_test.cpp
)
target_link_libraries(core_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(window_test
    window_test.cpp
)
target_link_libraries(window_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(renderer_test
    renderer_test.cpp
)
target_link_libraries(renderer_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(math_test
    math_test.cpp
)
target_link_libraries(math_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(input_test
    input_test.cpp
)
target_link_libraries(input_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(texture_test
    texture_test.cpp
)
target_link_libraries(texture_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(font_test
    font_test.cpp
)
target_link_libraries(font_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(ui_test
    ui_test.cpp
)
target_link_libraries(ui_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(lua_test
    lua_test.cpp
)
target_link_libraries(lua_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(scene_tween_test
    scene_tween_test.cpp
)
target_link_libraries(scene_tween_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(ecs_test
    ecs_test.cpp
)
target_link_libraries(ecs_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(audio_serialization_test
    audio_serialization_test.cpp
)
target_link_libraries(audio_serialization_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(debug_test
    debug_test.cpp
)
target_link_libraries(debug_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(m11_test
    m11_test.cpp
)
target_link_libraries(m11_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(hierarchy_test
    hierarchy_test.cpp
)
target_link_libraries(hierarchy_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(physics_test
    physics_test.cpp
)
target_link_libraries(physics_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(m12_test
    m12_test.cpp
)
target_link_libraries(m12_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(m13_test
    m13_test.cpp
)
target_link_libraries(m13_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(lighting_postprocess_test
    lighting_postprocess_test.cpp
)
target_link_libraries(lighting_postprocess_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(tilemap_ecs_test
    tilemap_ecs_test.cpp
)
target_link_libraries(tilemap_ecs_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(tileset_test
    tileset_test.cpp
)
target_link_libraries(tileset_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(sprite_sheet_test
    sprite_sheet_test.cpp
)
target_link_libraries(sprite_sheet_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(composite_sprite_test
    composite_sprite_test.cpp
)
target_link_libraries(composite_sprite_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(world_rendering_test
    world_rendering_test.cpp
)
target_link_libraries(world_rendering_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

add_executable(render25d_test
    render25d_test.cpp
)
target_link_libraries(render25d_test
    PRIVATE
        engine::engine
        GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(core_test)
gtest_discover_tests(window_test)
gtest_discover_tests(renderer_test)
gtest_discover_tests(math_test)
gtest_discover_tests(input_test)
gtest_discover_tests(texture_test)
gtest_discover_tests(font_test)
gtest_discover_tests(ui_test)
gtest_discover_tests(lua_test)
gtest_discover_tests(scene_tween_test)
gtest_discover_tests(ecs_test)
gtest_discover_tests(audio_serialization_test)
gtest_discover_tests(debug_test)
gtest_discover_tests(m11_test)
gtest_discover_tests(hierarchy_test)
gtest_discover_tests(physics_test)
gtest_discover_tests(m12_test)
gtest_discover_tests(m13_test)
gtest_discover_tests(lighting_postprocess_test)
gtest_discover_tests(tilemap_ecs_test)
gtest_discover_tests(tileset_test)
gtest_discover_tests(sprite_sheet_test)
gtest_discover_tests(composite_sprite_test)
gtest_discover_tests(world_rendering_test)
gtest_discover_tests(render25d_test)
