#include "engine/core/log.h"
#include "engine/ecs/hierarchy.h"
#include "engine/scripting/lua_state_internal.h"

namespace engine::scripting {

int LuaState::LuaOnEvent(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  if (bridge == nullptr) {
    return 0;
  }
  const char* event_name = luaL_checkstring(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);

  lua_pushvalue(L, 2);
  const int fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);

  const auto listener_id = engine::core::EventBus::Global().Subscribe(
      event_name, [L, fn_ref](const std::string& payload) {
        lua_rawgeti(L, LUA_REGISTRYINDEX, fn_ref);
        lua_pushlstring(L, payload.data(), payload.size());
        if (lua_pcall(L, 1, 0, 0) != LUA_OK) {
          const char* err = lua_tostring(L, -1);
          ENGINE_LOG_ERROR(std::string("[Lua EventBus] ") + (err ? err : "unknown error"));
          lua_pop(L, 1);
        }
      });

  bridge->global_listeners.push_back({event_name, listener_id, fn_ref});
  return 0;
}

int LuaState::LuaAfterTimer(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  if (bridge == nullptr) {
    lua_pushinteger(L, 0);
    return 1;
  }
  const float delay = static_cast<float>(luaL_checknumber(L, 1));
  luaL_checktype(L, 2, LUA_TFUNCTION);

  lua_pushvalue(L, 2);
  const int fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  const engine::ecs::EntityId owner = bridge->current_entity;
  auto handle_slot = std::make_shared<engine::core::TimerHandle>(engine::core::kInvalidTimer);

  const auto handle = bridge->timers.After(delay, [bridge, L, fn_ref, owner, handle_slot]() {
    if (bridge->state == nullptr) {
      return;
    }
    bridge->timer_entries.erase(*handle_slot);
    lua_rawgeti(L, LUA_REGISTRYINDEX, fn_ref);
    luaL_unref(L, LUA_REGISTRYINDEX, fn_ref);

    const auto prev_entity = bridge->current_entity;
    bridge->current_entity = owner;
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
      const char* err = lua_tostring(L, -1);
      ENGINE_LOG_ERROR(std::string("[Lua Timer] ") + (err ? err : "unknown error"));
      lua_pop(L, 1);
    }
    bridge->current_entity = prev_entity;
  });

  if (handle == engine::core::kInvalidTimer) {
    luaL_unref(L, LUA_REGISTRYINDEX, fn_ref);
    lua_pushinteger(L, 0);
    return 1;
  }

  *handle_slot = handle;
  bridge->timer_entries[handle] = {fn_ref, owner, false};
  lua_pushinteger(L, static_cast<lua_Integer>(handle));
  return 1;
}

int LuaState::LuaEveryTimer(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(
      lua_upvalueindex(1) ? lua_touserdata(L, lua_upvalueindex(1)) : nullptr);
  if (bridge == nullptr) {
    lua_pushinteger(L, 0);
    return 1;
  }
  const float interval = static_cast<float>(luaL_checknumber(L, 1));
  luaL_checktype(L, 2, LUA_TFUNCTION);

  lua_pushvalue(L, 2);
  const int fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);
  const engine::ecs::EntityId owner = bridge->current_entity;

  const auto handle = bridge->timers.Every(interval, [bridge, L, fn_ref, owner]() {
    if (bridge->state == nullptr) {
      return;
    }
    const auto prev_entity = bridge->current_entity;
    bridge->current_entity = owner;
    lua_rawgeti(L, LUA_REGISTRYINDEX, fn_ref);
    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
      const char* err = lua_tostring(L, -1);
      ENGINE_LOG_ERROR(std::string("[Lua Timer] ") + (err ? err : "unknown error"));
      lua_pop(L, 1);
    }
    bridge->current_entity = prev_entity;
  });

  if (handle == engine::core::kInvalidTimer) {
    luaL_unref(L, LUA_REGISTRYINDEX, fn_ref);
    lua_pushinteger(L, 0);
    return 1;
  }

  bridge->timer_entries[handle] = {fn_ref, owner, true};
  lua_pushinteger(L, static_cast<lua_Integer>(handle));
  return 1;
}

int LuaState::LuaCancelTimer(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  if (bridge == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto handle = static_cast<engine::core::TimerHandle>(luaL_checkinteger(L, 1));
  const bool cancelled = bridge->timers.Cancel(handle);
  auto it = bridge->timer_entries.find(handle);
  if (it != bridge->timer_entries.end()) {
    if (bridge->state != nullptr && it->second.lua_ref != LUA_NOREF) {
      luaL_unref(L, LUA_REGISTRYINDEX, it->second.lua_ref);
    }
    bridge->timer_entries.erase(it);
  }
  lua_pushboolean(L, cancelled ? 1 : 0);
  return 1;
}

int LuaState::LuaOnSelfEvent(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  if (bridge == nullptr || bridge->current_entity == engine::ecs::kNullEntity) {
    return luaL_error(L, "engine.on_self() must be called from an entity script context");
  }
  engine::ecs::Registry* reg = bridge->ActiveRegistry();
  if (reg == nullptr) {
    return 0;
  }

  const engine::ecs::EntityId entity = bridge->current_entity;
  const char* event_name = luaL_checkstring(L, 1);
  luaL_checktype(L, 2, LUA_TFUNCTION);

  lua_pushvalue(L, 2);
  const int fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);

  const auto listener_id = reg->Events().Subscribe(
      entity, event_name, [bridge, L, fn_ref](engine::ecs::EntityEvent& ev) {
        if (bridge->state == nullptr) {
          return;
        }
        const auto prev_entity = bridge->current_entity;
        bridge->current_entity = ev.current;

        lua_rawgeti(L, LUA_REGISTRYINDEX, fn_ref);
        lua_pushlstring(L, ev.payload.data(), ev.payload.size());
        lua_pushinteger(L, static_cast<lua_Integer>(ev.target));
        if (lua_pcall(L, 2, 1, 0) != LUA_OK) {
          const char* err = lua_tostring(L, -1);
          ENGINE_LOG_ERROR(std::string("[Lua EntityEvents] ") + (err ? err : "unknown error"));
          lua_pop(L, 1);
        } else {
          if (lua_toboolean(L, -1) != 0) {
            ev.consumed = true;
          }
          lua_pop(L, 1);
        }

        bridge->current_entity = prev_entity;
      });

  if (listener_id != 0) {
    bridge->entity_listeners.push_back({entity, listener_id, fn_ref});
  } else {
    luaL_unref(L, LUA_REGISTRYINDEX, fn_ref);
  }
  return 0;
}

int LuaState::LuaOnEntityEvent(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  if (bridge == nullptr) {
    return 0;
  }
  engine::ecs::Registry* reg = bridge->ActiveRegistry();
  if (reg == nullptr) {
    return 0;
  }

  const auto entity = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const char* event_name = luaL_checkstring(L, 2);
  luaL_checktype(L, 3, LUA_TFUNCTION);

  lua_pushvalue(L, 3);
  const int fn_ref = luaL_ref(L, LUA_REGISTRYINDEX);

  const auto listener_id = reg->Events().Subscribe(
      entity, event_name, [bridge, L, fn_ref](engine::ecs::EntityEvent& ev) {
        if (bridge->state == nullptr) {
          return;
        }
        const auto prev_entity = bridge->current_entity;
        bridge->current_entity = ev.current;

        lua_rawgeti(L, LUA_REGISTRYINDEX, fn_ref);
        lua_pushlstring(L, ev.payload.data(), ev.payload.size());
        lua_pushinteger(L, static_cast<lua_Integer>(ev.target));
        if (lua_pcall(L, 2, 1, 0) != LUA_OK) {
          const char* err = lua_tostring(L, -1);
          ENGINE_LOG_ERROR(std::string("[Lua EntityEvents] ") + (err ? err : "unknown error"));
          lua_pop(L, 1);
        } else {
          if (lua_toboolean(L, -1) != 0) {
            ev.consumed = true;
          }
          lua_pop(L, 1);
        }

        bridge->current_entity = prev_entity;
      });

  if (listener_id != 0) {
    bridge->entity_listeners.push_back({entity, listener_id, fn_ref});
  } else {
    luaL_unref(L, LUA_REGISTRYINDEX, fn_ref);
  }
  return 0;
}

int LuaState::LuaEmitTo(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto target = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const char* name = luaL_checkstring(L, 2);
  const char* payload = luaL_optstring(L, 3, "");
  lua_pushboolean(L, reg->Events().EmitTo(target, name, payload) ? 1 : 0);
  return 1;
}

int LuaState::LuaEmitUp(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto target = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const char* name = luaL_checkstring(L, 2);
  const char* payload = luaL_optstring(L, 3, "");
  lua_pushboolean(L, reg->Events().EmitUp(target, name, payload) ? 1 : 0);
  return 1;
}

int LuaState::LuaEmitDown(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto root = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const char* name = luaL_checkstring(L, 2);
  const char* payload = luaL_optstring(L, 3, "");
  lua_pushboolean(L, reg->Events().EmitDown(root, name, payload) ? 1 : 0);
  return 1;
}

int LuaState::LuaSetParent(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto child = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const auto parent = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 2));
  const bool keep_world = lua_toboolean(L, 3) != 0;
  lua_pushboolean(L, engine::ecs::Hierarchy::SetParent(*reg, child, parent, keep_world) ? 1 : 0);
  return 1;
}

int LuaState::LuaClearParent(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    return 0;
  }
  const auto child = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const bool keep_world = lua_toboolean(L, 2) != 0;
  engine::ecs::Hierarchy::ClearParent(*reg, child, keep_world);
  return 0;
}

int LuaState::LuaGetParent(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    lua_pushnil(L);
    return 1;
  }
  const auto entity = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const auto parent = engine::ecs::Hierarchy::GetParent(*reg, entity);
  if (parent == engine::ecs::kNullEntity) {
    lua_pushnil(L);
  } else {
    lua_pushinteger(L, static_cast<lua_Integer>(parent));
  }
  return 1;
}

int LuaState::LuaGetChildren(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  lua_newtable(L);
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    return 1;
  }
  const auto entity = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const auto children = engine::ecs::Hierarchy::GetChildren(*reg, entity);
  for (std::size_t i = 0; i < children.size(); ++i) {
    lua_pushinteger(L, static_cast<lua_Integer>(children[i]));
    lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
  }
  return 1;
}

int LuaState::LuaGetWorldPosition(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  engine::ecs::Registry* reg = (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
  if (reg == nullptr) {
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    return 2;
  }
  const auto entity = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const auto world = engine::ecs::Hierarchy::ComputeWorldTransform(*reg, entity);
  lua_pushnumber(L, world.position.x);
  lua_pushnumber(L, world.position.y);
  return 2;
}

}  // namespace engine::scripting
