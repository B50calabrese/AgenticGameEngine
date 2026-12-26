cmake_minimum_required(VERSION 3.16)
project(AgenticGameEngine
    VERSION 0.2.0
    DESCRIPTION "A modern, lightweight C++ OpenGL game engine designed for 2D+ and submodule embedding"
    LANGUAGES C CXX
)

# -----------------------------------------------------------------------------
# 1. Standard & Build Settings
# -----------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Check if this project is being built standalone or consumed as a submodule
if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    set(ENGINE_IS_TOP_LEVEL ON)
else()
    set(ENGINE_IS_TOP_LEVEL OFF)
endif()

option(ENGINE_BUILD_TESTS "Build unit tests" ${ENGINE_IS_TOP_LEVEL})
option(ENGINE_BUILD_DEMOS "Build demo applications" ${ENGINE_IS_TOP_LEVEL})
option(ENGINE_BUILD_TOOLS "Build editor and standalone runtime tools" ${ENGINE_IS_TOP_LEVEL})
option(ENGINE_DISABLE_DEPRECATED_SHIMS "Reject deprecated 0.1.x forwarding headers at compile time" OFF)

# -----------------------------------------------------------------------------
# 2. Dependencies (Option A: System package with FetchContent fallback)
# -----------------------------------------------------------------------------
include(FetchContent)

# OpenGL
find_package(OpenGL QUIET)
if(NOT OpenGL_FOUND)
    message(WARNING "[Engine] OpenGL development package not found on system. Looking for runtime libraries...")
    find_library(OPENGL_LIB NAMES GL OpenGL PATHS /usr/lib/x86_64-linux-gnu /usr/lib)
endif()

# GLFW (Windowing & Context)
option(ENGINE_ENABLE_WINDOWING "Enable windowing and input via GLFW" ON)

if(ENGINE_ENABLE_WINDOWING)
    find_package(glfw3 3.3 QUIET)
    if(NOT glfw3_FOUND)
        # Check if X11 development headers required to build GLFW from source exist
        find_package(X11 QUIET COMPONENTS Xrandr Xinerama Xcursor Xi)
        if(X11_Xrandr_FOUND)
            message(STATUS "[Engine] GLFW3 not found on system. Fetching via FetchContent...")
            FetchContent_Declare(
                glfw
                GIT_REPOSITORY https://github.com/glfw/glfw.git
                GIT_TAG 3.3.8
                GIT_SHALLOW TRUE
            )
            set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
            set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
            set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
            set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
            FetchContent_MakeAvailable(glfw)
        else()
            message(WARNING "[Engine] X11/RandR development packages missing on host. Disabling GLFW windowing until 'sudo apt install -y libglfw3-dev libgl-dev' is installed.")
            set(ENGINE_ENABLE_WINDOWING OFF CACHE BOOL "" FORCE)
        endif()
    endif()
endif()

# -----------------------------------------------------------------------------
# 3. Engine Target Definition
# -----------------------------------------------------------------------------
add_library(engine STATIC
    src/engine/app/application.cpp
    src/engine/assets/asset_manager.cpp
    src/engine/audio/audio_engine.cpp
    src/engine/core/clock.cpp
    src/engine/core/log.cpp
    src/engine/core/scene_manager.cpp
    src/engine/core/timer.cpp
    src/engine/core/version.cpp
    src/engine/debug/debug_draw_2d.cpp
    src/engine/debug/dev_console.cpp
    src/engine/debug/stats_overlay.cpp
    src/engine/ecs/animation_system.cpp
    src/engine/ecs/camera_2d_system.cpp
    src/engine/ecs/entity_events.cpp
    src/engine/ecs/hierarchy.cpp
    src/engine/ecs/lighting_2d_system.cpp
    src/engine/ecs/particle_system.cpp
    src/engine/ecs/scene_serializer.cpp
    src/engine/ecs/scene_serializer_read.cpp
    src/engine/ecs/tilemap_component.cpp
    src/engine/input/input.cpp
    src/engine/math/astar_2d.cpp
    src/engine/math/matrix4.cpp
    src/engine/math/transform.cpp
    src/engine/physics/physics_2d.cpp
    src/engine/physics/physics_2d_narrowphase.cpp
    src/engine/physics/physics_2d_queries.cpp
    src/engine/platform/glfw_window.cpp
    src/engine/renderer/composite_sprite_renderer.cpp
    src/engine/renderer/lighting_2d.cpp
    src/engine/renderer/material.cpp
    src/engine/internal/mini_json.cpp
    src/engine/renderer/opengl_buffer.cpp
    src/engine/renderer/opengl_framebuffer.cpp
    src/engine/renderer/opengl_shader.cpp
    src/engine/renderer/opengl_texture.cpp
    src/engine/renderer/opengl_vertex_array.cpp
    src/engine/renderer/post_processor.cpp
    src/engine/renderer/primitive_renderer.cpp
    src/engine/renderer/render_command.cpp
    src/engine/renderer/render_queue.cpp
    src/engine/renderer/render25d/billboard_renderer.cpp
    src/engine/renderer/render25d/camera_3d.cpp
    src/engine/renderer/render25d/static_mesh_3d.cpp
    src/engine/renderer/socket_rig.cpp
    src/engine/renderer/font.cpp
    src/engine/renderer/stb_image.cpp
    src/engine/renderer/stb_truetype.cpp
    src/engine/renderer/texture_atlas.cpp
    src/engine/renderer/tilemap.cpp
    src/engine/renderer/tileset.cpp
    src/engine/renderer/tileset_loader.cpp
    src/engine/renderer/tileset_loader_parse.cpp
    src/engine/renderer/visual_catalog.cpp
    src/engine/scripting/lua_bindings_events.cpp
    src/engine/scripting/lua_bindings_world.cpp
    src/engine/scripting/lua_state.cpp
    src/engine/scripting/script_system.cpp
    src/engine/serialization/project_manifest.cpp
    src/engine/serialization/save_state.cpp
    src/engine/ui/ui_context.cpp
    thirdparty/glad/src/glad.c
)

# Aliasing allows downstream submodule consumers and internal targets to use:
# target_link_libraries(MyTarget PRIVATE engine::engine)
add_library(engine::engine ALIAS engine)

# Header encapsulation:
# Public include directory is strictly for clean public API in include/
# Internal headers in src/ remain private to the engine
target_include_directories(engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/glad/include
        ${CMAKE_CURRENT_SOURCE_DIR}/thirdparty/stb/include
)

if(ENGINE_DISABLE_DEPRECATED_SHIMS)
    target_compile_definitions(engine PUBLIC ENGINE_DISABLE_DEPRECATED_SHIMS=1)
endif()

# Compiler warnings
if(MSVC)
    target_compile_options(engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Suppress compiler warnings for third-party GLAD C loader and stb_image
set_source_files_properties(
    thirdparty/glad/src/glad.c
    src/engine/audio/audio_engine.cpp
    src/engine/renderer/stb_image.cpp
    src/engine/renderer/stb_truetype.cpp
    src/engine/scripting/lua_bindings_events.cpp
    src/engine/scripting/lua_bindings_world.cpp
    src/engine/scripting/lua_state.cpp
    src/engine/scripting/script_system.cpp
    src/engine/serialization/project_manifest.cpp
    src/engine/serialization/save_state.cpp
    src/engine/ecs/scene_serializer.cpp
    src/engine/ecs/scene_serializer_read.cpp
    src/engine/ui/ui_context.cpp
    PROPERTIES COMPILE_OPTIONS "-w"
)

# Linking dependencies
if(TARGET OpenGL::GL)
    target_link_libraries(engine PUBLIC OpenGL::GL)
elseif(OPENGL_LIB)
    target_link_libraries(engine PUBLIC ${OPENGL_LIB} ${CMAKE_DL_LIBS})
else()
    target_link_libraries(engine PUBLIC ${CMAKE_DL_LIBS})
endif()

if(TARGET glfw OR glfw3_FOUND)
    target_compile_definitions(engine PUBLIC ENGINE_ENABLE_GLFW)
    target_link_libraries(engine PRIVATE glfw)
endif()

# Lua 5.4 (Scripting)
FetchContent_Declare(
    lua
    GIT_REPOSITORY https://github.com/lua/lua.git
    GIT_TAG v5.4.6
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(lua)
if(NOT lua_POPULATED)
    FetchContent_Populate(lua)
endif()
file(GLOB LUA_CORE_SOURCES "${lua_SOURCE_DIR}/*.c")
list(FILTER LUA_CORE_SOURCES EXCLUDE REGEX ".*(lua|luac|onelua)\\.c$")
add_library(lua_static STATIC ${LUA_CORE_SOURCES})
target_include_directories(lua_static PUBLIC ${lua_SOURCE_DIR})
set_target_properties(lua_static PROPERTIES COMPILE_OPTIONS "-w")
target_link_libraries(engine PRIVATE lua_static)

# miniaudio (Cross-platform real-time audio mixer, header-only, private to engine)
FetchContent_Declare(
    miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG 0.11.21
    GIT_SHALLOW TRUE
)
FetchContent_GetProperties(miniaudio)
if(NOT miniaudio_POPULATED)
    FetchContent_Populate(miniaudio)
endif()
target_include_directories(engine PRIVATE ${miniaudio_SOURCE_DIR})
if(UNIX AND NOT APPLE)
    target_link_libraries(engine PRIVATE pthread m ${CMAKE_DL_LIBS})
endif()

# -----------------------------------------------------------------------------
# 4. Tests & Demos (Gated for Submodule Consumption)
# -----------------------------------------------------------------------------
if(ENGINE_BUILD_TESTS)
    enable_testing()
    find_package(GTest QUIET)
    if(NOT GTest_FOUND)
        message(STATUS "[Engine] Google Test not found on system. Fetching via FetchContent...")
        FetchContent_Declare(
            googletest
            GIT_REPOSITORY https://github.com/google/googletest.git
            GIT_TAG v1.14.0
            GIT_SHALLOW TRUE
        )
        set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
        set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
        FetchContent_MakeAvailable(googletest)
    endif()
    add_subdirectory(tests)
endif()

if(ENGINE_BUILD_DEMOS)
    add_subdirectory(demos)
endif()

if(ENGINE_BUILD_TOOLS)
    add_subdirectory(tools)
endif()

# -----------------------------------------------------------------------------
# 5. Installation & Packaging (Submodule / System Install)
# -----------------------------------------------------------------------------
include(GNUInstallDirs)
install(TARGETS engine
    EXPORT engineTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
