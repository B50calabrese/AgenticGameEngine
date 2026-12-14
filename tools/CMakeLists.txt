# Tools CMakeLists (Standalone Runtime)

add_executable(age_runtime
    runtime/main.cpp
)
target_link_libraries(age_runtime PRIVATE engine::engine)
