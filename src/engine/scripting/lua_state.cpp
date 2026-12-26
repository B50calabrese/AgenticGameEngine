#include "engine/core/log.h"
#include "engine/input/input.h"
#include "engine/scripting/lua_state_internal.h"

namespace engine::scripting {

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
  if (event_bridge_) {
    event_bridge_->ClearEntityListenersAndTimers(entity_id);
  }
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

  RegisterWorldBindings(state_, event_bridge_.get());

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

engine::serialization::SaveState* LuaState::GetBridgeSaveState(lua_State* L) {
  auto* bridge = static_cast<LuaState::EventBridge*>(lua_touserdata(L, lua_upvalueindex(1)));
  return (bridge != nullptr) ? &bridge->ActiveSaveState() : nullptr;
}

void LuaState::BindSaveState(engine::serialization::SaveState* save_state) {
  if (event_bridge_) {
    event_bridge_->bound_save_state = save_state;
  }
}

engine::serialization::SaveState& LuaState::GetSaveState() {
  return event_bridge_->ActiveSaveState();
}

const engine::serialization::SaveState& LuaState::GetSaveState() const {
  return event_bridge_->ActiveSaveState();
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
