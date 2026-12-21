#ifndef ENGINE_SCRIPTING_LUA_STATE_INTERNAL_H_
#define ENGINE_SCRIPTING_LUA_STATE_INTERNAL_H_

#include "engine/scripting/lua_state.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include "engine/core/event_bus.h"
#include "engine/core/timer.h"
#include "engine/ecs/entity_events.h"
#include "engine/ecs/registry.h"

#include <algorithm>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::scripting {

struct LuaState::EventBridge {
  struct GlobalListenerEntry {
    std::string event_name;
    engine::core::EventBus::ListenerId listener_id = 0;
    int lua_ref = LUA_NOREF;
  };

  struct EntityListenerEntry {
    engine::ecs::EntityId entity = engine::ecs::kNullEntity;
    engine::ecs::EntityEvents::ListenerId listener_id = 0;
    int lua_ref = LUA_NOREF;
  };

  struct LuaTimerEntry {
    int lua_ref = LUA_NOREF;
    engine::ecs::EntityId owner = engine::ecs::kNullEntity;
    bool repeating = false;
  };

  lua_State* state = nullptr;
  std::shared_ptr<engine::ecs::Registry*> registry_life;
  engine::ecs::EntityId current_entity = engine::ecs::kNullEntity;
  std::unordered_map<std::uint32_t, int> entity_envs;
  std::vector<GlobalListenerEntry> global_listeners;
  std::vector<EntityListenerEntry> entity_listeners;
  engine::core::TimerManager timers;
  std::unordered_map<engine::core::TimerHandle, LuaTimerEntry> timer_entries;

  engine::ecs::Registry* ActiveRegistry() const {
    return (registry_life != nullptr) ? *registry_life : nullptr;
  }

  void DestroyEntityEnv(std::uint32_t entity_id) {
    auto it = entity_envs.find(entity_id);
    if (it == entity_envs.end()) {
      return;
    }
    if (state != nullptr && it->second != LUA_NOREF) {
      luaL_unref(state, LUA_REGISTRYINDEX, it->second);
    }
    entity_envs.erase(it);
  }

  void CleanupEntity(engine::ecs::EntityId entity) {
    DestroyEntityEnv(entity);
    entity_listeners.erase(std::remove_if(entity_listeners.begin(), entity_listeners.end(),
                                          [&](const EntityListenerEntry& entry) {
                                            if (entry.entity != entity) {
                                              return false;
                                            }
                                            if (state != nullptr && entry.lua_ref != LUA_NOREF) {
                                              luaL_unref(state, LUA_REGISTRYINDEX, entry.lua_ref);
                                            }
                                            return true;
                                          }),
                           entity_listeners.end());

    for (auto it = timer_entries.begin(); it != timer_entries.end();) {
      if (it->second.owner == entity) {
        timers.Cancel(it->first);
        if (state != nullptr && it->second.lua_ref != LUA_NOREF) {
          luaL_unref(state, LUA_REGISTRYINDEX, it->second.lua_ref);
        }
        it = timer_entries.erase(it);
      } else {
        ++it;
      }
    }
  }

  void ClearListeners() {
    for (const auto& entry : global_listeners) {
      engine::core::EventBus::Global().Unsubscribe(entry.event_name, entry.listener_id);
      if (state != nullptr && entry.lua_ref != LUA_NOREF) {
        luaL_unref(state, LUA_REGISTRYINDEX, entry.lua_ref);
      }
    }
    global_listeners.clear();

    engine::ecs::Registry* reg = ActiveRegistry();
    for (const auto& entry : entity_listeners) {
      if (reg != nullptr) {
        reg->Events().Unsubscribe(entry.listener_id);
      }
      if (state != nullptr && entry.lua_ref != LUA_NOREF) {
        luaL_unref(state, LUA_REGISTRYINDEX, entry.lua_ref);
      }
    }
    entity_listeners.clear();

    timers.Clear();
    for (const auto& [handle, entry] : timer_entries) {
      (void)handle;
      if (state != nullptr && entry.lua_ref != LUA_NOREF) {
        luaL_unref(state, LUA_REGISTRYINDEX, entry.lua_ref);
      }
    }
    timer_entries.clear();
  }

  void ClearAll() {
    ClearListeners();
    if (state != nullptr) {
      for (const auto& [eid, ref] : entity_envs) {
        if (ref != LUA_NOREF) {
          luaL_unref(state, LUA_REGISTRYINDEX, ref);
        }
      }
    }
    entity_envs.clear();
  }
};

void RegisterWorldBindings(lua_State* state, void* bridge);

}  // namespace engine::scripting

#endif  // ENGINE_SCRIPTING_LUA_STATE_INTERNAL_H_
