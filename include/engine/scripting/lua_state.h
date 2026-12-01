#ifndef ENGINE_SCRIPTING_LUA_STATE_H_
#define ENGINE_SCRIPTING_LUA_STATE_H_

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct lua_State;

namespace engine::ecs {
class Registry;
}

namespace engine::scripting {

/**
 * @brief RAII wrapper around a Lua 5.4 VM with engine C++ bindings,
 * per-entity isolated `_ENV` script sandboxes, and EventBus hooks.
 */
class LuaState {
 public:
  LuaState();
  ~LuaState();

  LuaState(const LuaState&) = delete;
  LuaState& operator=(const LuaState&) = delete;
  LuaState(LuaState&& other) noexcept;
  LuaState& operator=(LuaState&& other) noexcept;

  bool ExecuteString(const std::string& code,
                     std::string* out_error = nullptr);
  bool ExecuteFile(const std::string& path, std::string* out_error = nullptr);
  bool CallFunction(const std::string& name,
                    std::string* out_error = nullptr);

  /**
   * @brief Loads and executes a Lua script file inside an isolated `_ENV`
   * table bound to `entity_id`. Globals defined by the script (such as
   * `on_create`, `on_update`, and state variables) will not collide with other
   * entities.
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
   * isolated `_ENV` table of `entity_id`.
   */
  bool CallEntityFunction(std::uint32_t entity_id, const std::string& name,
                          std::string* out_error = nullptr);

  /**
   * @brief Sets a numeric variable inside `entity_id`'s isolated `_ENV`.
   */
  void SetEntityNumber(std::uint32_t entity_id, const std::string& name,
                       double value);

  /**
   * @brief Reads a numeric variable from `entity_id`'s isolated `_ENV`.
   */
  double GetEntityNumber(std::uint32_t entity_id, const std::string& name,
                         double default_val = 0.0) const;

  /**
   * @brief Releases the isolated `_ENV` table for `entity_id`.
   */
  void DestroyEntityEnv(std::uint32_t entity_id);

  /**
   * @brief Unsubscribes all Lua `engine.on(...)` callbacks from EventBus.
   */
  void ClearEventListeners();

  void RegisterEngineBindings();
  void BindRegistry(engine::ecs::Registry* registry);

  double GetGlobalNumber(const std::string& name,
                         double default_val = 0.0) const;
  std::string GetGlobalString(const std::string& name,
                              const std::string& default_val = "") const;

  bool IsValid() const { return state_ != nullptr; }

 private:
  struct EventBridge;
  static int LuaOnEvent(lua_State* L);

  int CreateOrResetEntityEnv(std::uint32_t entity_id);
  void ReleaseResources();

  lua_State* state_ = nullptr;
  std::unordered_map<std::uint32_t, int> entity_envs_;
  std::unique_ptr<EventBridge> event_bridge_;
};

}  // namespace engine::scripting

#endif  // ENGINE_SCRIPTING_LUA_STATE_H_
