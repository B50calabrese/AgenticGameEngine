#include "engine/scripting/script_system.h"

#include <filesystem>

#include "engine/core/log.h"
#include "engine/ecs/components.h"

namespace engine::scripting {

void ScriptSystem::Update(engine::ecs::Registry& registry, LuaState& lua,
                          float dt) {
  registry.GetView<engine::ecs::ScriptComponent>().Each(
      [&](engine::ecs::EntityId entity, engine::ecs::ScriptComponent& script) {
        if (script.script_path.empty() ||
            !std::filesystem::exists(script.script_path)) {
          return;
        }

        const auto ftime =
            std::filesystem::last_write_time(script.script_path);
        const std::int64_t mod_time = ftime.time_since_epoch().count();

        if (!script.initialized || mod_time != script.last_write_time) {
          std::string err;
          lua.SetCurrentEntity(entity);
          const bool loaded =
              lua.LoadEntityScript(entity, script.script_path, &err);
          if (loaded) {
            script.initialized = true;
            script.last_write_time = mod_time;
            lua.SetEntityNumber(entity, "entity_id",
                                static_cast<double>(entity));
            lua.SetEntityNumber(entity, "dt", static_cast<double>(dt));
            lua.CallEntityFunction(entity, "on_create");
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
        lua.CallEntityFunction(entity, "on_update");
        lua.ClearCurrentEntity();
      });
}

}  // namespace engine::scripting
