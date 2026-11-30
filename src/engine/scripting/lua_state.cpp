#include "engine/scripting/lua_state.h"

extern "C" {
#include <lauxlib.h>
#include <lua.h>
#include <lualib.h>
}

#include "engine/audio/audio_engine.h"
#include "engine/core/log.h"
#include "engine/ecs/components.h"
#include "engine/ecs/registry.h"
#include "engine/input/input.h"
#include "engine/renderer/color.h"
#include "engine/renderer/primitive_renderer.h"
#include "engine/serialization/save_state.h"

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
  engine::renderer::PrimitiveRenderer::DrawQuad(
      x, y, w, h, engine::renderer::Color(r, g, b, a));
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
  engine::renderer::PrimitiveRenderer::DrawCircle(
      x, y, radius, engine::renderer::Color(r, g, b, a));
  return 0;
}

int LuaIsKeyPressed(lua_State* L) {
  const int key = static_cast<int>(luaL_checkinteger(L, 1));
  const bool pressed = engine::input::Input::IsKeyPressed(
      static_cast<engine::input::KeyCode>(key));
  lua_pushboolean(L, pressed ? 1 : 0);
  return 1;
}

engine::ecs::Registry* g_bound_registry = nullptr;

int LuaSetPosition(lua_State* L) {
  if (g_bound_registry == nullptr) {
    return 0;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const float x = static_cast<float>(luaL_checknumber(L, 2));
  const float y = static_cast<float>(luaL_checknumber(L, 3));
  if (auto* tf =
          g_bound_registry->TryGetComponent<engine::ecs::Transform2DComponent>(
              eid)) {
    tf->position.x = x;
    tf->position.y = y;
  }
  return 0;
}

int LuaGetPosition(lua_State* L) {
  if (g_bound_registry == nullptr) {
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    return 2;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  if (auto* tf =
          g_bound_registry->TryGetComponent<engine::ecs::Transform2DComponent>(
              eid)) {
    lua_pushnumber(L, tf->position.x);
    lua_pushnumber(L, tf->position.y);
    return 2;
  }
  lua_pushnumber(L, 0.0);
  lua_pushnumber(L, 0.0);
  return 2;
}

int LuaMoveEntity(lua_State* L) {
  if (g_bound_registry == nullptr) {
    return 0;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const float dx = static_cast<float>(luaL_checknumber(L, 2));
  const float dy = static_cast<float>(luaL_checknumber(L, 3));
  if (auto* tf =
          g_bound_registry->TryGetComponent<engine::ecs::Transform2DComponent>(
              eid)) {
    tf->position.x += dx;
    tf->position.y += dy;
  }
  return 0;
}

int LuaSetVelocity(lua_State* L) {
  if (g_bound_registry == nullptr) {
    return 0;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const float vx = static_cast<float>(luaL_checknumber(L, 2));
  const float vy = static_cast<float>(luaL_checknumber(L, 3));
  if (auto* rb =
          g_bound_registry->TryGetComponent<engine::ecs::RigidBody2DComponent>(
              eid)) {
    rb->velocity.x = vx;
    rb->velocity.y = vy;
  }
  return 0;
}

int LuaGetVelocity(lua_State* L) {
  if (g_bound_registry == nullptr) {
    lua_pushnumber(L, 0.0);
    lua_pushnumber(L, 0.0);
    return 2;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  if (auto* rb =
          g_bound_registry->TryGetComponent<engine::ecs::RigidBody2DComponent>(
              eid)) {
    lua_pushnumber(L, rb->velocity.x);
    lua_pushnumber(L, rb->velocity.y);
    return 2;
  }
  lua_pushnumber(L, 0.0);
  lua_pushnumber(L, 0.0);
  return 2;
}

int LuaFindEntity(lua_State* L) {
  if (g_bound_registry == nullptr) {
    lua_pushinteger(L, 0);
    return 1;
  }
  const char* target = luaL_checkstring(L, 1);
  engine::ecs::EntityId found = 0;
  g_bound_registry->GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
        if (tag.tag == target) {
          found = eid;
        }
      });
  lua_pushinteger(L, static_cast<lua_Integer>(found));
  return 1;
}

int LuaDestroyEntity(lua_State* L) {
  if (g_bound_registry != nullptr) {
    const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
    g_bound_registry->QueueDestroy(eid);
  }
  return 0;
}

int LuaIsColliding(lua_State* L) {
  if (g_bound_registry == nullptr) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const auto a = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const auto b = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 2));
  auto* tfa = g_bound_registry->TryGetComponent<engine::ecs::Transform2DComponent>(a);
  auto* tfb = g_bound_registry->TryGetComponent<engine::ecs::Transform2DComponent>(b);
  auto* ca = g_bound_registry->TryGetComponent<engine::ecs::BoxCollider2DComponent>(a);
  auto* cb = g_bound_registry->TryGetComponent<engine::ecs::BoxCollider2DComponent>(b);
  if (!tfa || !tfb || !ca || !cb) {
    lua_pushboolean(L, 0);
    return 1;
  }
  const float ax = tfa->position.x + ca->offset.x;
  const float ay = tfa->position.y + ca->offset.y;
  const float bx = tfb->position.x + cb->offset.x;
  const float by = tfb->position.y + cb->offset.y;
  const bool hit = ax < bx + cb->size.x && ax + ca->size.x > bx &&
                   ay < by + cb->size.y && ay + ca->size.y > by;
  lua_pushboolean(L, hit ? 1 : 0);
  return 1;
}

int LuaPlaySfx(lua_State* L) {
  const char* path = luaL_checkstring(L, 1);
  const float vol = static_cast<float>(luaL_optnumber(L, 2, 1.0));
  auto h = engine::audio::AudioEngine::LoadSound(path);
  engine::audio::AudioEngine::PlaySfx(h, vol);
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
  if (g_bound_registry == nullptr) {
    return 0;
  }
  const auto eid = static_cast<engine::ecs::EntityId>(luaL_checkinteger(L, 1));
  const char* clip = luaL_checkstring(L, 2);
  if (auto* sp = g_bound_registry->TryGetComponent<engine::ecs::SpriteComponent>(
          eid)) {
    auto it = sp->clips.find(clip);
    if (it != sp->clips.end() && sp->current_clip != clip) {
      sp->current_clip = clip;
      sp->animation = it->second;
      sp->animation.Reset();
    }
  }
  return 0;
}

}  // namespace

LuaState::LuaState() {
  state_ = luaL_newstate();
  if (state_ != nullptr) {
    luaL_openlibs(state_);
  }
}

LuaState::~LuaState() {
  if (state_ != nullptr) {
    lua_close(state_);
    state_ = nullptr;
  }
}

LuaState::LuaState(LuaState&& other) noexcept : state_(other.state_) {
  other.state_ = nullptr;
}

LuaState& LuaState::operator=(LuaState&& other) noexcept {
  if (this != &other) {
    if (state_ != nullptr) {
      lua_close(state_);
    }
    state_ = other.state_;
    other.state_ = nullptr;
  }
  return *this;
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

  lua_pushcfunction(state_, LuaSetPosition);
  lua_setfield(state_, -2, "set_position");

  lua_pushcfunction(state_, LuaGetPosition);
  lua_setfield(state_, -2, "get_position");

  lua_pushcfunction(state_, LuaMoveEntity);
  lua_setfield(state_, -2, "move");

  lua_pushcfunction(state_, LuaSetVelocity);
  lua_setfield(state_, -2, "set_velocity");

  lua_pushcfunction(state_, LuaGetVelocity);
  lua_setfield(state_, -2, "get_velocity");

  lua_pushcfunction(state_, LuaFindEntity);
  lua_setfield(state_, -2, "find_entity");

  lua_pushcfunction(state_, LuaDestroyEntity);
  lua_setfield(state_, -2, "destroy_entity");

  lua_pushcfunction(state_, LuaIsColliding);
  lua_setfield(state_, -2, "is_colliding");

  lua_pushcfunction(state_, LuaPlaySfx);
  lua_setfield(state_, -2, "play_sfx");

  lua_pushcfunction(state_, LuaPlayMusic);
  lua_setfield(state_, -2, "play_music");

  lua_pushcfunction(state_, LuaStopMusic);
  lua_setfield(state_, -2, "stop_music");

  lua_pushcfunction(state_, LuaSaveInt);
  lua_setfield(state_, -2, "save_int");

  lua_pushcfunction(state_, LuaLoadInt);
  lua_setfield(state_, -2, "load_int");

  lua_pushcfunction(state_, LuaPlayAnim);
  lua_setfield(state_, -2, "play_anim");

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

void LuaState::BindRegistry(engine::ecs::Registry* registry) {
  g_bound_registry = registry;
}

double LuaState::GetGlobalNumber(const std::string& name,
                                 double default_val) const {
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
