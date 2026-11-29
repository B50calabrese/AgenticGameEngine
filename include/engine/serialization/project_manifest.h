#ifndef ENGINE_SERIALIZATION_PROJECT_MANIFEST_H_
#define ENGINE_SERIALIZATION_PROJECT_MANIFEST_H_

#include <string>
#include <vector>

namespace engine::serialization {

/**
 * @brief Project manifest (project.age) describing a game's name, start scene,
 *        and ordered scene list.
 */
struct ProjectManifest {
  std::string name = "Untitled Game";
  std::string start_scene;
  std::vector<std::string> scenes;

  bool SaveToFile(const std::string& path) const;
  bool LoadFromFile(const std::string& path);
};

}  // namespace engine::serialization

#endif  // ENGINE_SERIALIZATION_PROJECT_MANIFEST_H_
