#ifndef ENGINE_ENGINE_H_
#define ENGINE_ENGINE_H_

#include "engine/audio/audio_engine.h"
#include "engine/core/assert.h"
#include "engine/core/asset_manager.h"
#include "engine/core/base.h"
#include "engine/core/clock.h"
#include "engine/core/easing.h"
#include "engine/core/event_bus.h"
#include "engine/core/log.h"
#include "engine/core/scene.h"
#include "engine/core/timestep.h"
#include "engine/core/version.h"
#include "engine/debug/dev_console.h"
#include "engine/debug/stats_overlay.h"
#include "engine/ecs/components.h"
#include "engine/ecs/entity.h"
#include "engine/ecs/entity_events.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"
#include "engine/ecs/sparse_set.h"
#include "engine/input/input.h"
#include "engine/input/key_codes.h"
#include "engine/input/mouse_button_codes.h"
#include "engine/math/math_utils.h"
#include "engine/math/matrix4.h"
#include "engine/math/transform.h"
#include "engine/math/vector2.h"
#include "engine/math/vector3.h"
#include "engine/math/vector4.h"
#include "engine/physics/physics_2d.h"
#include "engine/platform/window.h"
#include "engine/renderer/buffer.h"
#include "engine/renderer/color.h"
#include "engine/renderer/framebuffer.h"
#include "engine/renderer/primitive_renderer.h"
#include "engine/renderer/render_command.h"
#include "engine/renderer/render_queue.h"
#include "engine/renderer/shader.h"
#include "engine/renderer/sprite_animation.h"
#include "engine/renderer/texture.h"
#include "engine/renderer/vertex_array.h"
#include "engine/scripting/lua_state.h"
#include "engine/scripting/script_system.h"
#include "engine/serialization/project_manifest.h"
#include "engine/serialization/save_state.h"
#include "engine/ui/rect.h"
#include "engine/ui/ui_context.h"

namespace engine {

// Global engine initialization and lifecycle hooks can be placed here.

}  // namespace engine

#endif  // ENGINE_ENGINE_H_
