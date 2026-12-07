#include "engine/core/application.h"

#include "editor_app.h"

int main(int argc, char** argv) {
  const int max_frames = engine::core::Application::ParseMaxFrames(argc, argv);
  editor::EditorApp app;
  if (!app.Initialize()) {
    return 1;
  }
  return app.Run(max_frames);
}
