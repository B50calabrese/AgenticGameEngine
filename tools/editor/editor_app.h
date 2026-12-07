#ifndef TOOLS_EDITOR_EDITOR_APP_H_
#define TOOLS_EDITOR_EDITOR_APP_H_

#include <memory>

#include "editor_state.h"

namespace editor {

class EditorApp {
 public:
  EditorApp() = default;
  ~EditorApp();

  EditorApp(const EditorApp&) = delete;
  EditorApp& operator=(const EditorApp&) = delete;

  bool Initialize();
  int Run(int max_frames);
  void Shutdown();

 private:
  void SetupDefaultScene();
  void StepSimulation(float dt);
  void SetupDefaultLayout(unsigned int dockspace_id);

  EditorState state_;
  std::unique_ptr<engine::platform::Window> window_;
  bool layout_initialized_ = false;
  bool imgui_initialized_ = false;
  bool initialized_ = false;
};

}  // namespace editor

#endif  // TOOLS_EDITOR_EDITOR_APP_H_
