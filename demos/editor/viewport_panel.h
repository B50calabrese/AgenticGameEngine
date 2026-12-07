#ifndef DEMOS_EDITOR_VIEWPORT_PANEL_H_
#define DEMOS_EDITOR_VIEWPORT_PANEL_H_

#include "editor_state.h"

namespace editor {

void RenderSceneToFramebuffer(EditorState& state, float dt);
void RenderGameToFramebuffer(EditorState& state, float dt);
void DrawSceneViewportPanel(EditorState& state);
void DrawGameViewportPanel(EditorState& state);

}  // namespace editor

#endif  // DEMOS_EDITOR_VIEWPORT_PANEL_H_
