#include "engine/scripting/script_system.h"

#include "engine/assets/asset_manager.h"
#include "engine/core/log.h"
#include "engine/ecs/components.h"

#include <filesystem>

namespace engine::scripting {

void ScriptSystem::Update(engine::ecs::Registry& registry, LuaState& lua, float dt) {
  registry.GetView<engine::ecs::ScriptComponent>().Each([&](engine::ecs::EntityId entity,
                                                            engine::ecs::ScriptComponent& script) {
    if (script.script_path.empty()) {
      return;
    }
    const std::string resolved_path = engine::assets::AssetManager::ResolvePath(script.script_path);
    if (!std::filesystem::exists(resolved_path)) {
      return;
    }

    const auto ftime = std::filesystem::last_write_time(resolved_path);
    const std::int64_t mod_time = ftime.time_since_epoch().count();

    if (!script.initialized || mod_time != script.last_write_time) {
      std::string err;
      lua.SetCurrentEntity(entity);
      const bool loaded = lua.LoadEntityScript(entity, resolved_path, &err);
      if (loaded) {
        script.initialized = true;
        script.last_write_time = mod_time;
        lua.SetEntityNumber(entity, "entity_id", static_cast<double>(entity));
        lua.SetEntityNumber(entity, "dt", static_cast<double>(dt));
        std::string create_err;
        if (!lua.CallEntityFunction(entity, "on_create", &create_err) &&
            create_err.rfind("Entity function not found:", 0) != 0) {
          ENGINE_LOG_ERROR(std::string("[ScriptSystem] ") + create_err);
        }
        lua.ClearCurrentEntity();
      } else {
        lua.ClearCurrentEntity();
        ENGINE_LOG_ERROR(std::string("[ScriptSystem] ") + err);
        return;
      }
    }

    lua.SetCurrentEntity(entity);
    lua.SetEntityNumber(entity, "entity_id", static_cast<double>(entity));
    lua.SetEntityNumber(entity, "dt", static_cast<double>(dt));
    std::string update_err;
    if (!lua.CallEntityFunction(entity, "on_update", static_cast<double>(dt), &update_err) &&
        update_err.rfind("Entity function not found:", 0) != 0) {
      ENGINE_LOG_ERROR(std::string("[ScriptSystem] ") + update_err);
    }
    lua.ClearCurrentEntity();
  });

  lua.UpdateTimers(dt);
}

}  // namespace engine::scripting
