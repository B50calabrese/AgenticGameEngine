#include "engine/core/scene.h"

#include <array>
#include <vector>

namespace engine::core {

void SceneManager::RegisterScene(const std::string& name, std::unique_ptr<Scene> scene) {
  scenes_[name] = std::move(scene);
}

bool SceneManager::SwitchTo(const std::string& name) {
  auto it = scenes_.find(name);
  if (it == scenes_.end() || it->second == nullptr) {
    return false;
  }

  while (!stack_.empty()) {
    Scene* top = stack_.back().scene;
    stack_.pop_back();
    if (top != nullptr) {
      top->OnExit();
    }
  }

  current_name_ = name;
  stack_.push_back({name, it->second.get(), {}});
  stack_.back().scene->OnEnter();
  return true;
}

bool SceneManager::PushScene(const std::string& name, ScenePushOptions options) {
  auto it = scenes_.find(name);
  if (it == scenes_.end() || it->second == nullptr) {
    return false;
  }
  Scene* target = it->second.get();
  for (const auto& entry : stack_) {
    if (entry.scene == target) {
      return false;
    }
  }

  if (!stack_.empty() && stack_.back().scene != nullptr) {
    stack_.back().scene->OnPause();
  }

  current_name_ = name;
  stack_.push_back({name, target, options});
  target->OnEnter();
  return true;
}

bool SceneManager::PopScene() {
  if (stack_.empty()) {
    return false;
  }
  Scene* popped = stack_.back().scene;
  stack_.pop_back();
  current_name_ = stack_.empty() ? std::string{} : stack_.back().name;

  if (popped != nullptr) {
    popped->OnExit();
  }
  if (!stack_.empty() && stack_.back().scene != nullptr) {
    stack_.back().scene->OnResume();
  }
  return true;
}

void SceneManager::FixedUpdate(Timestep fixed_dt) {
  if (stack_.empty()) {
    return;
  }
  std::size_t start_idx = stack_.size() - 1;
  while (start_idx > 0 && stack_[start_idx].options.update_below) {
    --start_idx;
  }

  constexpr std::size_t kStackCap = 16;
  const std::size_t count = stack_.size() - start_idx;
  if (count <= kStackCap) {
    std::array<Scene*, kStackCap> targets{};
    for (std::size_t i = 0; i < count; ++i) {
      targets[i] = stack_[start_idx + i].scene;
    }
    for (std::size_t i = 0; i < count; ++i) {
      if (targets[i] != nullptr) {
        targets[i]->OnFixedUpdate(fixed_dt);
      }
    }
    return;
  }

  std::vector<Scene*> targets;
  targets.reserve(count);
  for (std::size_t i = start_idx; i < stack_.size(); ++i) {
    targets.push_back(stack_[i].scene);
  }
  for (Scene* scene : targets) {
    if (scene != nullptr) {
      scene->OnFixedUpdate(fixed_dt);
    }
  }
}

void SceneManager::Update(Timestep dt) {
  if (stack_.empty()) {
    return;
  }
  std::size_t start_idx = stack_.size() - 1;
  while (start_idx > 0 && stack_[start_idx].options.update_below) {
    --start_idx;
  }

  constexpr std::size_t kStackCap = 16;
  const std::size_t count = stack_.size() - start_idx;
  if (count <= kStackCap) {
    std::array<Scene*, kStackCap> targets{};
    for (std::size_t i = 0; i < count; ++i) {
      targets[i] = stack_[start_idx + i].scene;
    }
    for (std::size_t i = 0; i < count; ++i) {
      if (targets[i] != nullptr) {
        targets[i]->OnUpdate(dt);
      }
    }
    return;
  }

  std::vector<Scene*> targets;
  targets.reserve(count);
  for (std::size_t i = start_idx; i < stack_.size(); ++i) {
    targets.push_back(stack_[i].scene);
  }
  for (Scene* scene : targets) {
    if (scene != nullptr) {
      scene->OnUpdate(dt);
    }
  }
}

void SceneManager::Render() {
  if (stack_.empty()) {
    return;
  }
  std::size_t start_idx = stack_.size() - 1;
  while (start_idx > 0 && stack_[start_idx].options.render_below) {
    --start_idx;
  }

  constexpr std::size_t kStackCap = 16;
  const std::size_t count = stack_.size() - start_idx;
  if (count <= kStackCap) {
    std::array<Scene*, kStackCap> targets{};
    for (std::size_t i = 0; i < count; ++i) {
      targets[i] = stack_[start_idx + i].scene;
    }
    for (std::size_t i = 0; i < count; ++i) {
      if (targets[i] != nullptr) {
        targets[i]->OnRender();
      }
    }
    return;
  }

  std::vector<Scene*> targets;
  targets.reserve(count);
  for (std::size_t i = start_idx; i < stack_.size(); ++i) {
    targets.push_back(stack_[i].scene);
  }
  for (Scene* scene : targets) {
    if (scene != nullptr) {
      scene->OnRender();
    }
  }
}

void SceneManager::Shutdown() {
  while (!stack_.empty()) {
    Scene* top = stack_.back().scene;
    stack_.pop_back();
    if (top != nullptr) {
      top->OnExit();
    }
  }
  current_name_.clear();
  scenes_.clear();
}

bool SceneManager::HasScene(const std::string& name) const {
  return scenes_.find(name) != scenes_.end();
}

}  // namespace engine::core
