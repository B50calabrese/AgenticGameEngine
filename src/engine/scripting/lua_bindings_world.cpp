#include "engine/audio/audio_engine.h"
#include "engine/core/event_bus.h"
#include "engine/core/log.h"
#include "engine/ecs/animation_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/input/input.h"
#include "engine/physics/physics_2d.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/draw2d/primitive_renderer.h"
#include "engine/scripting/lua_state_internal.h"
#include "engine/serialization/save_state.h"

#include <string>

namespace engine::scripting {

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
  engine::renderer::draw2d::PrimitiveRenderer::DrawQuad(
      x, y, w, h, engine::renderer::draw2d::Color(r, g, b, a));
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
  engine::renderer::draw2d::PrimitiveRenderer::DrawCircle(
      x, y, radius, engine::renderer::draw2d::Color(r, g, b, a));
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

void RegisterWorldBindings(lua_State* state, void* bridge) {
  lua_pushcfunction(state, LuaLog);
  lua_setfield(state, -2, "log");

  lua_pushcfunction(state, LuaDrawQuad);
  lua_setfield(state, -2, "draw_quad");

  lua_pushcfunction(state, LuaDrawCircle);
  lua_setfield(state, -2, "draw_circle");

  lua_pushcfunction(state, LuaIsKeyPressed);
  lua_setfield(state, -2, "is_key_pressed");

  lua_pushcfunction(state, LuaIsActionPressed);
  lua_setfield(state, -2, "is_action_pressed");

  lua_pushcfunction(state, LuaIsActionJustPressed);
  lua_setfield(state, -2, "is_action_just_pressed");

  lua_pushcfunction(state, LuaIsActionJustReleased);
  lua_setfield(state, -2, "is_action_just_released");

  lua_pushcfunction(state, LuaEmitEvent);
  lua_setfield(state, -2, "emit");

  auto bind_bridge_fn = [&](const char* name, lua_CFunction fn) {
    lua_pushlightuserdata(state, bridge);
    lua_pushcclosure(state, fn, 1);
    lua_setfield(state, -2, name);
  };

  bind_bridge_fn("set_position", LuaSetPosition);
  bind_bridge_fn("get_position", LuaGetPosition);
  bind_bridge_fn("move", LuaMoveEntity);
  bind_bridge_fn("set_velocity", LuaSetVelocity);
  bind_bridge_fn("get_velocity", LuaGetVelocity);
  bind_bridge_fn("find_entity", LuaFindEntity);
  bind_bridge_fn("destroy_entity", LuaDestroyEntity);
  bind_bridge_fn("is_colliding", LuaIsColliding);

  lua_pushcfunction(state, LuaPlaySfx);
  lua_setfield(state, -2, "play_sfx");

  lua_pushcfunction(state, LuaPlaySfxAt);
  lua_setfield(state, -2, "play_sfx_at");

  lua_pushcfunction(state, LuaPlayMusic);
  lua_setfield(state, -2, "play_music");

  lua_pushcfunction(state, LuaStopMusic);
  lua_setfield(state, -2, "stop_music");

  lua_pushcfunction(state, LuaPauseMusic);
  lua_setfield(state, -2, "pause_music");

  lua_pushcfunction(state, LuaResumeMusic);
  lua_setfield(state, -2, "resume_music");

  lua_pushcfunction(state, LuaSetSfxVolume);
  lua_setfield(state, -2, "set_sfx_volume");

  lua_pushcfunction(state, LuaSetMusicVolume);
  lua_setfield(state, -2, "set_music_volume");

  lua_pushcfunction(state, LuaSetListenerPosition);
  lua_setfield(state, -2, "set_listener_position");

  lua_pushcfunction(state, LuaSaveInt);
  lua_setfield(state, -2, "save_int");

  lua_pushcfunction(state, LuaLoadInt);
  lua_setfield(state, -2, "load_int");

  bind_bridge_fn("play_anim", LuaPlayAnim);
  bind_bridge_fn("get_anim", LuaGetAnim);
  bind_bridge_fn("raycast", LuaRaycast);
  bind_bridge_fn("overlap_circle", LuaOverlapCircle);
}

}  // namespace engine::scripting
