#include "engine/serialization/project_manifest.h"

#include "engine/serialization/save_state.h"

namespace engine::serialization {

bool ProjectManifest::SaveToFile(const std::string& path) const {
  SaveState save;
  save.SetString("name", name);
  save.SetString("start_scene", start_scene);
  save.SetInt("scene_count", static_cast<int>(scenes.size()));
  for (std::size_t i = 0; i < scenes.size(); ++i) {
    save.SetString("scene_" + std::to_string(i), scenes[i]);
  }
  return save.SaveToFile(path);
}

bool ProjectManifest::LoadFromFile(const std::string& path) {
  SaveState save;
  if (!save.LoadFromFile(path)) {
    return false;
  }
  name = save.GetString("name", "Untitled Game");
  start_scene = save.GetString("start_scene", "");
  scenes.clear();
  const int count = save.GetInt("scene_count", 0);
  for (int i = 0; i < count; ++i) {
    const std::string s = save.GetString("scene_" + std::to_string(i), "");
    if (!s.empty()) {
      scenes.push_back(s);
    }
  }
  return true;
}

}  // namespace engine::serialization
