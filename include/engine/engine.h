#ifndef ENGINE_ENGINE_H_
#define ENGINE_ENGINE_H_

// Layer 0: Foundation
#include "engine/core.h"
#include "engine/math.h"
#include "engine/platform.h"

// Layer 1: Standalone Subsystems
#include "engine/assets.h"
#include "engine/audio.h"
#include "engine/input.h"
#include "engine/renderer.h"
#include "engine/serialization.h"
#include "engine/ui.h"

// Layer 2: ECS & World Systems
#include "engine/debug.h"
#include "engine/ecs.h"
#include "engine/physics.h"
#include "engine/scripting.h"

// Layer 3: App Runner
#include "engine/app.h"

namespace engine {

// Global engine initialization and lifecycle hooks can be placed here.

}  // namespace engine

#endif  // ENGINE_ENGINE_H_
