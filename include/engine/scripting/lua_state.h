#ifndef ENGINE_SCRIPTING_LUA_STATE_H_
#define ENGINE_SCRIPTING_LUA_STATE_H_

#include <cstdint>
#include <memory>
#include <string>

struct lua_State;

namespace engine::ecs {
class Registry;
}

namespace engine::serialization {
class SaveState;
}

namespace engine::scripting {

/**
 * @brief RAII wrapper around a Lua 5.4 VM with engine C++ bindings,
 * per-entity isolated `_ENV` script sandboxes, global EventBus hooks, and
 * hierarchical ECS EntityEvents bindings.
 */
class LuaState {
 public:
  LuaState();
  ~LuaState();

  LuaState(const LuaState&) = delete;
  LuaState& operator=(const LuaState&) = delete;
  LuaState(LuaState&& other) noexcept;
  LuaState& operator=(LuaState&& other) noexcept;

  bool ExecuteString(const std::string& code, std::string* out_error = nullptr);
  bool ExecuteFile(const std::string& path, std::string* out_error = nullptr);
  bool CallFunction(const std::string& name, std::string* out_error = nullptr);

  /**
   * @brief Loads and executes a Lua script file inside an isolated `_ENV`
   * table bound to `entity_id`.
   */
  bool LoadEntityScript(std::uint32_t entity_id, const std::string& path,
                        std::string* out_error = nullptr);

  /**
   * @brief Loads and executes a Lua source string inside an isolated `_ENV`
   * table bound to `entity_id`.
   */
  bool LoadEntityScriptString(std::uint32_t entity_id, const std::string& code,
                              std::string* out_error = nullptr);

  /**
   * @brief Calls a function (e.g. `on_create`, `on_update`) inside the
   * isolated `_ENV` table of `entity_id`, scoping `current_entity` for
   * `engine.on_self(...)`.
   */
  bool CallEntityFunction(std::uint32_t entity_id, const std::string& name,
                          std::string* out_error = nullptr);
  bool CallEntityFunction(std::uint32_t entity_id, const std::string& name, double arg1,
                          std::string* out_error = nullptr);

  void SetEntityNumber(std::uint32_t entity_id, const std::string& name, double value);
  double GetEntityNumber(std::uint32_t entity_id, const std::string& name,
                         double default_val = 0.0) const;

  void DestroyEntityEnv(std::uint32_t entity_id);

  /**
   * @brief Sets or clears the active entity context used by `engine.on_self`.
   */
  void SetCurrentEntity(std::uint32_t entity_id);
  void ClearCurrentEntity();

  /**
   * @brief Unsubscribes all Lua global and entity-scoped event listeners and timers.
   */
  void ClearEventListeners();

  /**
   * @brief Advances active `engine.after` / `engine.every` Lua timers by `dt` seconds.
   */
  void UpdateTimers(float dt);

  void RegisterEngineBindings();
  void BindRegistry(engine::ecs::Registry* registry);

  /**
   * @brief Binds an external SaveState for `engine.save_int` / `engine.load_int`.
   * Passing nullptr reverts to this LuaState's owned default SaveState.
   */
  void BindSaveState(engine::serialization::SaveState* save_state);

  /**
   * @brief Returns the active SaveState (bound external instance or owned default).
   */
  engine::serialization::SaveState& GetSaveState();
  const engine::serialization::SaveState& GetSaveState() const;

  double GetGlobalNumber(const std::string& name, double default_val = 0.0) const;
  std::string GetGlobalString(const std::string& name, const std::string& default_val = "") const;

  bool IsValid() const {
    return state_ != nullptr;
  }

  static engine::ecs::Registry* GetBridgeRegistry(lua_State* L);
  static engine::serialization::SaveState* GetBridgeSaveState(lua_State* L);

 private:
  struct EventBridge;
  static int LuaOnEvent(lua_State* L);
  static int LuaAfterTimer(lua_State* L);
  static int LuaEveryTimer(lua_State* L);
  static int LuaCancelTimer(lua_State* L);
  static int LuaOnSelfEvent(lua_State* L);
  static int LuaOnEntityEvent(lua_State* L);
  static int LuaEmitTo(lua_State* L);
  static int LuaEmitUp(lua_State* L);
  static int LuaEmitDown(lua_State* L);
  static int LuaSetParent(lua_State* L);
  static int LuaClearParent(lua_State* L);
  static int LuaGetParent(lua_State* L);
  static int LuaGetChildren(lua_State* L);
  static int LuaGetWorldPosition(lua_State* L);

  int CreateOrResetEntityEnv(std::uint32_t entity_id);
  void ReleaseResources();

  lua_State* state_ = nullptr;
  std::shared_ptr<EventBridge> event_bridge_;
};

}  // namespace engine::scripting

#endif  // ENGINE_SCRIPTING_LUA_STATE_H_
