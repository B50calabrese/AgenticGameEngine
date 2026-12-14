#include "engine/scripting/lua_state.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include "engine/audio/audio_engine.h"
#include "engine/core/event_bus.h"
#include "engine/core/log.h"
#include "engine/core/timer.h"
#include "engine/ecs/animation_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/entity_events.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"
#include "engine/input/input.h"
#include "engine/physics/physics_2d.h"
#include "engine/renderer/color.h"
#include "engine/renderer/primitive_renderer.h"
#include "engine/serialization/save_state.h"

#include <algorithm>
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

namespace {

int LuaLog(lua_State* L) {
  const char* msg = luaL_checkstring(L, 1);
  ENGINE_LOG_INFO(std::string("[Lua] ") + msg);
  return 0;
}

int LuaDrawQuad(lua_State* L) {
  const float x = static_cast<float>(luaL_checknumber(L, 1));
  const float y = static_cast<float>(luaL_checknumber(L, 2));
  const float w = static_cast<float>(luaL_checknumber(L, 3));
  const float h = static_cast<float>(luaL_checknumber(L, 4));
  const float r = static_cast<float>(luaL_optnumber(L, 5, 1.0));
  const float g = static_cast<float>(luaL_optnumber(L, 6, 1.0));
  const float b = static_cast<float>(luaL_optnumber(L, 7, 1.0));
  const float a = static_cast<float>(luaL_optnumber(L, 8, 1.0));
  engine::renderer::PrimitiveRenderer::DrawQuad(x, y, w, h, engine::renderer::Color(r, g, b, a));
  return 0;
}

int LuaDrawCircle(lua_State* L) {
  const float x = static_cast<float>(luaL_checknumber(L, 1));
  const float y = static_cast<float>(luaL_checknumber(L, 2));
  const float radius = static_cast<float>(luaL_checknumber(L, 3));
  const float r = static_cast<float>(luaL_optnumber(L, 4, 1.0));
  const float g = static_cast<float>(luaL_optnumber(L, 5, 1.0));
  const float b = static_cast<float>(luaL_optnumber(L, 6, 1.0));
  const float a = static_cast<float>(luaL_optnumber(L, 7, 1.0));
  engine::renderer::PrimitiveRenderer::DrawCircle(x, y, radius,
                                                  engine::renderer::Color(r, g, b, a));
  return 0;
}

int LuaIsKeyPressed(lua_State* L) {
  const int key = static_cast<int>(luaL_checkinteger(L, 1));
  const bool pressed = engine::input::Input::IsKeyPressed(static_cast<engine::input::KeyCode>(key));
  lua_pushboolean(L, pressed ? 1 : 0);
  return 1;
}

int LuaIsActionPressed(lua_State* L) {
  const char* action = luaL_checkstring(L, 1);
  lua_pushboolean(L, engine::input::Input::IsActionPressed(action) ? 1 : 0);
  return 1;
}

int LuaIsActionJustPressed(lua_State* L) {
  const char* action = luaL_checkstring(L, 1);
  lua_pushboolean(L, engine::input::Input::IsActionJustPressed(action) ? 1 : 0);
  return 1;
}

int LuaIsActionJustReleased(lua_State* L) {
  const char* action = luaL_checkstring(L, 1);
  lua_pushboolean(L, engine::input::Input::IsActionJustReleased(action) ? 1 : 0);
  return 1;
}

int LuaEmitEvent(lua_State* L) {
  const char* event_name = luaL_checkstring(L, 1);
  const char* payload = luaL_optstring(L, 2, "");
  engine::core::EventBus::Global().Emit(event_name, payload);
  return 0;
}

int LuaSetPosition(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    return 0;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const float x = static_cast<float>(luaL_checknumber(L, 2));
  const float y = static_cast<float>(luaL_checknumber(L, 3));
  if (auto* tf = reg->TryGetComponent<engine::ecs::Transform2DComponent>(eid)) {
    tf->position.x = x;
    tf->position.y = y;
  }
  return 0;
}

int LuaGetPosition(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    return 2;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  if (auto* tf = reg->TryGetComponent<engine::ecs::Transform2DComponent>(eid)) {
    lua_pushnumber(L, tf->position.x);
    lua_pushnumber(L, tf->position.y);
    return 2;
  }
  lua_pushnumber(L, 0.0);
  lua_pushnumber(L, 0.0);
  return 2;
}

int LuaMoveEntity(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    return 0;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const float dx = static_cast<float>(luaL_checknumber(L, 2));
  const float dy = static_cast<float>(luaL_checknumber(L, 3));
  if (auto* tf = reg->TryGetComponent<engine::ecs::Transform2DComponent>(eid)) {
    tf->position.x += dx;
    tf->position.y += dy;
  }
  return 0;
}

int LuaSetVelocity(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    return 0;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const float vx = static_cast<float>(luaL_checknumber(L, 2));
  const float vy = static_cast<float>(luaL_checknumber(L, 3));
  if (auto* rb = reg->TryGetComponent<engine::ecs::RigidBody2DComponent>(eid)) {
    rb->velocity.x = vx;
    rb->velocity.y = vy;
  }
  return 0;
}

int LuaGetVelocity(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    return 2;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  if (auto* rb = reg->TryGetComponent<engine::ecs::RigidBody2DComponent>(eid)) {
    lua_pushnumber(L, rb->velocity.x);
    lua_pushnumber(L, rb->velocity.y);
    return 2;
  }
  lua_pushnumber(L, 0.0);
  lua_pushnumber(L, 0.0);
  return 2;
}

int LuaFindEntity(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    lua_pushnil(L);
    return 1;
  }
  const char* target = luaL_checkstring(L, 1);
  engine::ecs::EntityId found = engine::ecs::kNullEntity;
  reg->GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
        if (tag.tag == target) {
          found = eid;
        }
      });
  if (found == engine::ecs::kNullEntity) {
    lua_pushnil(L);
  } else {
    lua_pushinteger(L, static_cast<lua_Integer>(found));
  }
  return 1;
}

int LuaDestroyEntity(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg != nullptr) {
    const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
    reg->QueueDestroy(eid);
  }
  return 0;
}

int LuaIsColliding(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto a = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const auto b = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 2));
  auto* tfa = reg->TryGetComponent<engine::ecs::Transform2DComponent>(a);
  auto* tfb = reg->TryGetComponent<engine::ecs::Transform2DComponent>(b);
  auto* ca = reg->TryGetComponent<engine::ecs::BoxCollider2DComponent>(a);
  auto* cb = reg->TryGetComponent<engine::ecs::BoxCollider2DComponent>(b);
  if (!tfa || !tfb || !ca || !cb) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const float ax = tfa->position.x + ca->offset.x;
  const float ay = tfa->position.y + ca->offset.y;
  const float bx = tfb->position.x + cb->offset.x;
  const float by = tfb->position.y + cb->offset.y;
  const bool hit =
      ax < bx + cb->size.x && ax + ca->size.x > bx && ay < by + cb->size.y && ay + ca->size.y > by;
  lua_pushboolean(L, hit ? 1 : 0);
  return 1;
}

int LuaPlaySfx(lua_State* L) {
  const char* path = luaL_checkstring(L, 1);
  const float vol = static_cast<float>(luaL_optnumber(L, 2, 1.0));
  const float pitch = static_cast<float>(luaL_optnumber(L, 3, 1.0));
  auto h = engine::audio::AudioEngine::LoadSound(path);
  engine::audio::AudioEngine::PlaySfx(h, vol, pitch);
  return 0;
}

int LuaPlaySfxAt(lua_State* L) {
  const char* path = luaL_checkstring(L, 1);
  const float x = static_cast<float>(luaL_checknumber(L, 2));
  const float y = static_cast<float>(luaL_checknumber(L, 3));
  const float max_dist = static_cast<float>(luaL_optnumber(L, 4, 600.0));
  const float vol = static_cast<float>(luaL_optnumber(L, 5, 1.0));
  const float pitch = static_cast<float>(luaL_optnumber(L, 6, 1.0));
  auto h = engine::audio::AudioEngine::LoadSound(path);
  engine::audio::AudioEngine::PlaySfxAt(h, x, y, max_dist, vol, pitch);
  return 0;
}

int LuaPlayMusic(lua_State* L) {
  const char* path = luaL_checkstring(L, 1);
  const bool loop = lua_toboolean(L, 2) != 0;
  const float vol = static_cast<float>(luaL_optnumber(L, 3, 1.0));
  engine::audio::AudioEngine::PlayMusic(path, loop, vol);
  return 0;
}

int LuaStopMusic(lua_State*) {
  engine::audio::AudioEngine::StopMusic();
  return 0;
}

int LuaPauseMusic(lua_State*) {
  engine::audio::AudioEngine::PauseMusic();
  return 0;
}

int LuaResumeMusic(lua_State*) {
  engine::audio::AudioEngine::ResumeMusic();
  return 0;
}

int LuaSetSfxVolume(lua_State* L) {
  const float vol = static_cast<float>(luaL_checknumber(L, 1));
  engine::audio::AudioEngine::SetSfxVolume(vol);
  return 0;
}

int LuaSetMusicVolume(lua_State* L) {
  const float vol = static_cast<float>(luaL_checknumber(L, 1));
  engine::audio::AudioEngine::SetMusicVolume(vol);
  return 0;
}

int LuaSetListenerPosition(lua_State* L) {
  const float x = static_cast<float>(luaL_checknumber(L, 1));
  const float y = static_cast<float>(luaL_checknumber(L, 2));
  engine::audio::AudioEngine::SetListenerPosition(x, y);
  return 0;
}

engine::serialization::SaveState& GetLuaSaveState() {
  static engine::serialization::SaveState s;
  return s;
}

int LuaSaveInt(lua_State* L) {
  const char* key = luaL_checkstring(L, 1);
  const int val = static_cast<int>(luaL_checkinteger(L, 2));
  GetLuaSaveState().SetInt(key, val);
  return 0;
}

int LuaLoadInt(lua_State* L) {
  const char* key = luaL_checkstring(L, 1);
  const int def = static_cast<int>(luaL_optinteger(L, 2, 0));
  lua_pushinteger(L, GetLuaSaveState().GetInt(key, def));
  return 1;
}

int LuaPlayAnim(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const char* clip = luaL_checkstring(L, 2);
  const bool force_restart = lua_toboolean(L, 3) != 0;
  const bool ok = engine::ecs::AnimationSystem::PlayClip(*reg, eid, clip, force_restart);
  lua_pushboolean(L, ok ? 1 : 0);
  return 1;
}

int LuaGetAnim(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    lua_pushstring(L, "");
    return 1;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const std::string clip = engine::ecs::AnimationSystem::GetCurrentClip(*reg, eid);
  lua_pushlstring(L, clip.data(), clip.size());
  return 1;
}

int LuaRaycast(lua_State* L) {
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const float ox = static_cast<float>(luaL_checknumber(L, 1));
  const float oy = static_cast<float>(luaL_checknumber(L, 2));
  const float dx = static_cast<float>(luaL_checknumber(L, 3));
  const float dy = static_cast<float>(luaL_checknumber(L, 4));
  const float max_dist = static_cast<float>(luaL_checknumber(L, 5));
  const std::uint32_t mask = static_cast<std::uint32_t>(luaL_optinteger(L, 6, 0xFFFFFFFF));
  const auto hit = engine::physics::Raycast2D(*reg, {ox, oy}, {dx, dy}, max_dist, mask);
  lua_pushboolean(L, hit.hit ? 1 : 0);
  if (!hit.hit) {
    return 1;
  }
  lua_pushinteger(L, static_cast<lua_Integer>(hit.entity));
  lua_pushnumber(L, hit.point.x);
  lua_pushnumber(L, hit.point.y);
  lua_pushnumber(L, hit.distance);
  return 5;
}

int LuaOverlapCircle(lua_State* L) {
  lua_newtable(L);
  auto* reg = LuaState::GetBridgeRegistry(L);
  if (reg == nullptr) {
    return 1;
  }
  const float cx = static_cast<float>(luaL_checknumber(L, 1));
  const float cy = static_cast<float>(luaL_checknumber(L, 2));
  const float radius = static_cast<float>(luaL_checknumber(L, 3));
  const std::uint32_t mask = static_cast<std::uint32_t>(luaL_optinteger(L, 4, 0xFFFFFFFF));
  const auto hits = engine::physics::OverlapCircle(*reg, {cx, cy}, radius, mask);
  for (std::size_t i = 0; i < hits.size(); ++i) {
    lua_pushinteger(L, static_cast<lua_Integer>(hits[i]));
    lua_rawseti(L, -2, static_cast<lua_Integer>(i + 1));
  }
  return 1;
}

}  // namespace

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

LuaState::LuaState() : event_bridge_(std::make_shared<EventBridge>()) {
  state_ = luaL_newstate();
  if (state_ != nullptr) {
    luaL_openlibs(state_);
    event_bridge_->state = state_;
  }
}

LuaState::~LuaState() {
  ReleaseResources();
}

LuaState::LuaState(LuaState&& other) noexcept
    : state_(other.state_), event_bridge_(std::move(other.event_bridge_)) {
  other.state_ = nullptr;
}

LuaState& LuaState::operator=(LuaState&& other) noexcept {
  if (this != &other) {
    ReleaseResources();
    state_ = other.state_;
    event_bridge_ = std::move(other.event_bridge_);
    other.state_ = nullptr;
  }
  return *this;
}

void LuaState::ReleaseResources() {
  if (event_bridge_) {
    event_bridge_->ClearAll();
    event_bridge_->state = nullptr;
    event_bridge_->registry_life.reset();
  }
  if (state_ != nullptr) {
    lua_close(state_);
    state_ = nullptr;
  }
}

void LuaState::SetCurrentEntity(std::uint32_t entity_id) {
  if (event_bridge_) {
    event_bridge_->current_entity = entity_id;
  }
}

void LuaState::ClearCurrentEntity() {
  if (event_bridge_) {
    event_bridge_->current_entity = engine::ecs::kNullEntity;
  }
}

void LuaState::ClearEventListeners() {
  if (event_bridge_) {
    event_bridge_->ClearListeners();
  }
}

void LuaState::UpdateTimers(float dt) {
  if (event_bridge_) {
    event_bridge_->timers.Update(dt);
  }
}

bool LuaState::ExecuteString(const std::string& code, std::string* out_error) {
  if (state_ == nullptr) {
    if (out_error != nullptr) {
      *out_error = "LuaState is null";
    }
    return false;
  }
  if (luaL_dostring(state_, code.c_str()) != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }
  return true;
}

bool LuaState::ExecuteFile(const std::string& path, std::string* out_error) {
  if (state_ == nullptr) {
    if (out_error != nullptr) {
      *out_error = "LuaState is null";
    }
    return false;
  }
  if (luaL_dofile(state_, path.c_str()) != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }
  return true;
}

bool LuaState::CallFunction(const std::string& name, std::string* out_error) {
  if (state_ == nullptr) {
    if (out_error != nullptr) {
      *out_error = "LuaState is null";
    }
    return false;
  }
  lua_getglobal(state_, name.c_str());
  if (!lua_isfunction(state_, -1)) {
    lua_pop(state_, 1);
    if (out_error != nullptr) {
      *out_error = "Function not found: " + name;
    }
    return false;
  }
  if (lua_pcall(state_, 0, 0, 0) != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }
  return true;
}

int LuaState::CreateOrResetEntityEnv(std::uint32_t entity_id) {
  DestroyEntityEnv(entity_id);
  lua_newtable(state_);  // env
  lua_newtable(state_);  // metatable
  lua_pushglobaltable(state_);
  lua_setfield(state_, -2, "__index");
  lua_setmetatable(state_, -2);

  const int ref = luaL_ref(state_, LUA_REGISTRYINDEX);
  event_bridge_->entity_envs[entity_id] = ref;
  return ref;
}

bool LuaState::LoadEntityScript(std::uint32_t entity_id, const std::string& path,
                                std::string* out_error) {
  if (state_ == nullptr || !event_bridge_) {
    if (out_error != nullptr) {
      *out_error = "LuaState is null";
    }
    return false;
  }
  if (luaL_loadfile(state_, path.c_str()) != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }

  const int env_ref = CreateOrResetEntityEnv(entity_id);
  lua_rawgeti(state_, LUA_REGISTRYINDEX, env_ref);
  lua_setupvalue(state_, -2, 1);

  const auto prev_entity = event_bridge_->current_entity;
  event_bridge_->current_entity = entity_id;
  const int rc = lua_pcall(state_, 0, 0, 0);
  event_bridge_->current_entity = prev_entity;

  if (rc != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }
  return true;
}

bool LuaState::LoadEntityScriptString(std::uint32_t entity_id, const std::string& code,
                                      std::string* out_error) {
  if (state_ == nullptr || !event_bridge_) {
    if (out_error != nullptr) {
      *out_error = "LuaState is null";
    }
    return false;
  }
  if (luaL_loadbuffer(state_, code.data(), code.size(), "entity_script") != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }

  const int env_ref = CreateOrResetEntityEnv(entity_id);
  lua_rawgeti(state_, LUA_REGISTRYINDEX, env_ref);
  lua_setupvalue(state_, -2, 1);

  const auto prev_entity = event_bridge_->current_entity;
  event_bridge_->current_entity = entity_id;
  const int rc = lua_pcall(state_, 0, 0, 0);
  event_bridge_->current_entity = prev_entity;

  if (rc != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }
  return true;
}

bool LuaState::CallEntityFunction(std::uint32_t entity_id, const std::string& name,
                                  std::string* out_error) {
  if (state_ == nullptr || !event_bridge_) {
    if (out_error != nullptr) {
      *out_error = "LuaState is null";
    }
    return false;
  }
  auto it = event_bridge_->entity_envs.find(entity_id);
  if (it == event_bridge_->entity_envs.end()) {
    if (out_error != nullptr) {
      *out_error = "Entity has no script environment";
    }
    return false;
  }
  lua_rawgeti(state_, LUA_REGISTRYINDEX, it->second);
  lua_pushstring(state_, name.c_str());
  lua_rawget(state_, -2);
  lua_remove(state_, -2);

  if (!lua_isfunction(state_, -1)) {
    lua_pop(state_, 1);
    if (out_error != nullptr) {
      *out_error = "Entity function not found: " + name;
    }
    return false;
  }

  const auto prev_entity = event_bridge_->current_entity;
  event_bridge_->current_entity = entity_id;
  const int rc = lua_pcall(state_, 0, 0, 0);
  event_bridge_->current_entity = prev_entity;

  if (rc != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }
  return true;
}

bool LuaState::CallEntityFunction(std::uint32_t entity_id, const std::string& name, double arg1,
                                  std::string* out_error) {
  if (state_ == nullptr || !event_bridge_) {
    if (out_error != nullptr) {
      *out_error = "LuaState is null";
    }
    return false;
  }
  auto it = event_bridge_->entity_envs.find(entity_id);
  if (it == event_bridge_->entity_envs.end()) {
    if (out_error != nullptr) {
      *out_error = "Entity has no script environment";
    }
    return false;
  }
  lua_rawgeti(state_, LUA_REGISTRYINDEX, it->second);
  lua_pushstring(state_, name.c_str());
  lua_rawget(state_, -2);
  lua_remove(state_, -2);

  if (!lua_isfunction(state_, -1)) {
    lua_pop(state_, 1);
    if (out_error != nullptr) {
      *out_error = "Entity function not found: " + name;
    }
    return false;
  }

  lua_pushnumber(state_, arg1);
  const auto prev_entity = event_bridge_->current_entity;
  event_bridge_->current_entity = entity_id;
  const int rc = lua_pcall(state_, 1, 0, 0);
  event_bridge_->current_entity = prev_entity;

  if (rc != LUA_OK) {
    if (out_error != nullptr) {
      *out_error = lua_tostring(state_, -1);
    }
    lua_pop(state_, 1);
    return false;
  }
  return true;
}

void LuaState::SetEntityNumber(std::uint32_t entity_id, const std::string& name, double value) {
  if (state_ == nullptr || !event_bridge_) {
    return;
  }
  auto it = event_bridge_->entity_envs.find(entity_id);
  if (it == event_bridge_->entity_envs.end()) {
    return;
  }
  lua_rawgeti(state_, LUA_REGISTRYINDEX, it->second);
  lua_pushnumber(state_, value);
  lua_setfield(state_, -2, name.c_str());
  lua_pop(state_, 1);
}

double LuaState::GetEntityNumber(std::uint32_t entity_id, const std::string& name,
                                 double default_val) const {
  if (state_ == nullptr || !event_bridge_) {
    return default_val;
  }
  auto it = event_bridge_->entity_envs.find(entity_id);
  if (it == event_bridge_->entity_envs.end()) {
    return default_val;
  }
  lua_rawgeti(state_, LUA_REGISTRYINDEX, it->second);
  lua_pushstring(state_, name.c_str());
  lua_rawget(state_, -2);
  double result = default_val;
  if (lua_isnumber(state_, -1)) {
    result = lua_tonumber(state_, -1);
  }
  lua_pop(state_, 2);
  return result;
}

void LuaState::DestroyEntityEnv(std::uint32_t entity_id) {
  if (event_bridge_) {
    event_bridge_->DestroyEntityEnv(entity_id);
  }
}

void LuaState::RegisterEngineBindings() {
  if (state_ == nullptr) {
    return;
  }
  lua_newtable(state_);

  lua_pushcfunction(state_, LuaLog);
  lua_setfield(state_, -2, "log");

  lua_pushcfunction(state_, LuaDrawQuad);
  lua_setfield(state_, -2, "draw_quad");

  lua_pushcfunction(state_, LuaDrawCircle);
  lua_setfield(state_, -2, "draw_circle");

  lua_pushcfunction(state_, LuaIsKeyPressed);
  lua_setfield(state_, -2, "is_key_pressed");

  lua_pushcfunction(state_, LuaIsActionPressed);
  lua_setfield(state_, -2, "is_action_pressed");

  lua_pushcfunction(state_, LuaIsActionJustPressed);
  lua_setfield(state_, -2, "is_action_just_pressed");

  lua_pushcfunction(state_, LuaIsActionJustReleased);
  lua_setfield(state_, -2, "is_action_just_released");

  lua_pushcfunction(state_, LuaEmitEvent);
  lua_setfield(state_, -2, "emit");

  auto bind_bridge_fn = [&](const char* name, lua_CFunction fn) {
    lua_pushlightuserdata(state_, event_bridge_.get());
    lua_pushcclosure(state_, fn, 1);
    lua_setfield(state_, -2, name);
  };

  bind_bridge_fn("on", LuaOnEvent);
  bind_bridge_fn("after", LuaAfterTimer);
  bind_bridge_fn("every", LuaEveryTimer);
  bind_bridge_fn("cancel_timer", LuaCancelTimer);
  bind_bridge_fn("on_self", LuaOnSelfEvent);
  bind_bridge_fn("on_entity", LuaOnEntityEvent);
  bind_bridge_fn("emit_to", LuaEmitTo);
  bind_bridge_fn("emit_up", LuaEmitUp);
  bind_bridge_fn("emit_down", LuaEmitDown);
  bind_bridge_fn("set_parent", LuaSetParent);
  bind_bridge_fn("clear_parent", LuaClearParent);
  bind_bridge_fn("get_parent", LuaGetParent);
  bind_bridge_fn("get_children", LuaGetChildren);
  bind_bridge_fn("get_world_position", LuaGetWorldPosition);

  bind_bridge_fn("set_position", LuaSetPosition);
  bind_bridge_fn("get_position", LuaGetPosition);
  bind_bridge_fn("move", LuaMoveEntity);
  bind_bridge_fn("set_velocity", LuaSetVelocity);
  bind_bridge_fn("get_velocity", LuaGetVelocity);
  bind_bridge_fn("find_entity", LuaFindEntity);
  bind_bridge_fn("destroy_entity", LuaDestroyEntity);
  bind_bridge_fn("is_colliding", LuaIsColliding);

  lua_pushcfunction(state_, LuaPlaySfx);
  lua_setfield(state_, -2, "play_sfx");

  lua_pushcfunction(state_, LuaPlaySfxAt);
  lua_setfield(state_, -2, "play_sfx_at");

  lua_pushcfunction(state_, LuaPlayMusic);
  lua_setfield(state_, -2, "play_music");

  lua_pushcfunction(state_, LuaStopMusic);
  lua_setfield(state_, -2, "stop_music");

  lua_pushcfunction(state_, LuaPauseMusic);
  lua_setfield(state_, -2, "pause_music");

  lua_pushcfunction(state_, LuaResumeMusic);
  lua_setfield(state_, -2, "resume_music");

  lua_pushcfunction(state_, LuaSetSfxVolume);
  lua_setfield(state_, -2, "set_sfx_volume");

  lua_pushcfunction(state_, LuaSetMusicVolume);
  lua_setfield(state_, -2, "set_music_volume");

  lua_pushcfunction(state_, LuaSetListenerPosition);
  lua_setfield(state_, -2, "set_listener_position");

  lua_pushcfunction(state_, LuaSaveInt);
  lua_setfield(state_, -2, "save_int");

  lua_pushcfunction(state_, LuaLoadInt);
  lua_setfield(state_, -2, "load_int");

  bind_bridge_fn("play_anim", LuaPlayAnim);
  bind_bridge_fn("get_anim", LuaGetAnim);
  bind_bridge_fn("raycast", LuaRaycast);
  bind_bridge_fn("overlap_circle", LuaOverlapCircle);

  auto push_key = [&](const char* name, engine::input::KeyCode k) {
    lua_pushinteger(state_, static_cast<lua_Integer>(k));
    lua_setfield(state_, -2, name);
  };
  push_key("KEY_W", engine::input::KeyCode::W);
  push_key("KEY_A", engine::input::KeyCode::A);
  push_key("KEY_S", engine::input::KeyCode::S);
  push_key("KEY_D", engine::input::KeyCode::D);
  push_key("KEY_SPACE", engine::input::KeyCode::Space);
  push_key("KEY_UP", engine::input::KeyCode::Up);
  push_key("KEY_DOWN", engine::input::KeyCode::Down);
  push_key("KEY_LEFT", engine::input::KeyCode::Left);
  push_key("KEY_RIGHT", engine::input::KeyCode::Right);

  lua_setglobal(state_, "engine");
}

engine::ecs::Registry* LuaState::GetBridgeRegistry(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  return (bridge != nullptr) ? bridge->ActiveRegistry() : nullptr;
}

void LuaState::BindRegistry(engine::ecs::Registry* registry) {
  if (!event_bridge_) {
    return;
  }
  if (registry != nullptr) {
    event_bridge_->registry_life = registry->LifetimeHandle();
    std::weak_ptr<EventBridge> weak_bridge = event_bridge_;
    registry->OnEntityDestroyed(
        [weak_bridge](engine::ecs::Registry&, engine::ecs::EntityId entity) {
          if (auto locked = weak_bridge.lock()) {
            if (locked->state != nullptr) {
              locked->CleanupEntity(entity);
            }
          }
        });
  } else {
    event_bridge_->registry_life.reset();
  }
}

double LuaState::GetGlobalNumber(const std::string& name, double default_val) const {
  if (state_ == nullptr) {
    return default_val;
  }
  lua_getglobal(state_, name.c_str());
  double result = default_val;
  if (lua_isnumber(state_, -1)) {
    result = lua_tonumber(state_, -1);
  }
  lua_pop(state_, 1);
  return result;
}

std::string LuaState::GetGlobalString(const std::string& name,
                                      const std::string& default_val) const {
  if (state_ == nullptr) {
    return default_val;
  }
  lua_getglobal(state_, name.c_str());
  std::string result = default_val;
  if (lua_isstring(state_, -1)) {
    result = lua_tostring(state_, -1);
  }
  lua_pop(state_, 1);
  return result;
}

}  // namespace engine::scripting
