include_guard(GLOBAL)

find_package(Python3 COMPONENTS Interpreter QUIET)
set(_AGE_SPRITE_PIPELINE_SCRIPT
    "${CMAKE_CURRENT_LIST_DIR}/../tools/sprite_pipeline/sprite_pack.py")

# Optional helper for downstream CMake projects to attach a reproducible
# `sprite_pack.py build <recipe>` custom target without requiring Python
# during core C++ builds.
function(age_add_sprite_pack_target)
  set(options INCREMENTAL)
  set(oneValueArgs TARGET RECIPE WORKING_DIRECTORY)
  cmake_parse_arguments(ARG "${options}" "${oneValueArgs}" "" ${ARGN})

  if(NOT ARG_TARGET)
    message(FATAL_ERROR "age_add_sprite_pack_target requires TARGET <name>")
  endif()
  if(NOT ARG_RECIPE)
    message(FATAL_ERROR "age_add_sprite_pack_target requires RECIPE <path>")
  endif()

  if(NOT Python3_Interpreter_FOUND)
    message(STATUS "[AgenticSpritePipeline] Python3 not found; skipping target '${ARG_TARGET}'.")
    add_custom_target(${ARG_TARGET}
      COMMAND ${CMAKE_COMMAND} -E echo "Python3 unavailable; sprite pack skipped."
    )
    return()
  endif()

  set(_cmd ${Python3_EXECUTABLE} "${_AGE_SPRITE_PIPELINE_SCRIPT}" build "${ARG_RECIPE}")
  if(ARG_INCREMENTAL)
    list(APPEND _cmd "--incremental")
  endif()

  if(ARG_WORKING_DIRECTORY)
    add_custom_target(${ARG_TARGET}
      COMMAND ${_cmd}
      WORKING_DIRECTORY "${ARG_WORKING_DIRECTORY}"
      COMMENT "Packing composite sprites from ${ARG_RECIPE}"
    )
  else()
    add_custom_target(${ARG_TARGET}
      COMMAND ${_cmd}
      COMMENT "Packing composite sprites from ${ARG_RECIPE}"
    )
  endif()
endfunction()
