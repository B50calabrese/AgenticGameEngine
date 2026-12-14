#ifndef ENGINE_CORE_SCENE_H_
#define ENGINE_CORE_SCENE_H_

#include "engine/core/timestep.h"

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::core {

/**
 * @brief Base interface for game scenes / states (Menu, Combat, Pause, etc.).
 */
class Scene {
 public:
  virtual ~Scene() = default;

  virtual void OnEnter() {}
  virtual void OnExit() {}
  virtual void OnPause() {}
  virtual void OnResume() {}
  virtual void OnFixedUpdate(Timestep fixed_dt) {
    (void)fixed_dt;
  }
  virtual void OnUpdate(Timestep dt) {
    (void)dt;
  }
  virtual void OnRender() {}
};

/**
 * @brief Options controlling how overlay scenes interact with underlying scenes
 * pushed earlier onto SceneManager's stack.
 */
struct ScenePushOptions {
  bool render_below = false;
  bool update_below = false;
};

/**
 * @brief Manages registered scenes with both single-scene transitions
 * (`SwitchTo`) and overlay scene stacks (`PushScene` / `PopScene`).
 */
class SceneManager {
 public:
  void RegisterScene(const std::string& name, std::unique_ptr<Scene> scene);
  bool SwitchTo(const std::string& name);

  bool PushScene(const std::string& name, ScenePushOptions options = {});
  bool PopScene();
  std::size_t GetStackDepth() const {
    return stack_.size();
  }

  void FixedUpdate(Timestep fixed_dt);
  void Update(Timestep dt);
  void Render();
  void Shutdown();

  bool HasScene(const std::string& name) const;

  const std::string& GetCurrentSceneName() const {
    return current_name_;
  }
  Scene* GetCurrentScene() const {
    return stack_.empty() ? nullptr : stack_.back().scene;
  }

 private:
  struct StackEntry {
    std::string name;
    Scene* scene = nullptr;
    ScenePushOptions options;
  };

  std::unordered_map<std::string, std::unique_ptr<Scene>> scenes_;
  std::vector<StackEntry> stack_;
  std::string current_name_;
};

}  // namespace engine::core

#endif  // ENGINE_CORE_SCENE_H_
