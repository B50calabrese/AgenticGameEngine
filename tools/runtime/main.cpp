#include "engine/engine.h"

#include <cstdlib>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
  std::string project_path;
  std::string scene_override;
  int max_frames = -1;
  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--frames" && i + 1 < argc) {
      max_frames = std::atoi(argv[++i]);
    } else if (arg == "--scene" && i + 1 < argc) {
      scene_override = argv[++i];
    } else if (arg[0] != '-') {
      project_path = arg;
    }
  }

  if (project_path.empty() && scene_override.empty()) {
    scene_override = "demos/editor_samples/level1.scene";
  }

  engine::serialization::ProjectManifest manifest;
  if (scene_override.empty() && !manifest.LoadFromFile(project_path)) {
    std::cerr << "Failed to load project: " << project_path << std::endl;
    return 1;
  }
  const std::string initial_scene = scene_override.empty() ? manifest.start_scene : scene_override;

  engine::platform::WindowProps props;
  props.title = scene_override.empty() ? manifest.name : "Age Runtime (Scene)";
  props.width = 960;
  props.height = 540;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    return 1;
  }

  engine::audio::AudioEngine::Initialize();
  engine::renderer::draw2d::PrimitiveRenderer::Initialize();
  engine::renderer::hal::RenderCommand::SetViewport(0, 0, window->GetWidth(), window->GetHeight());

  engine::ecs::Registry registry;
  engine::scripting::LuaState lua_vm;
  lua_vm.RegisterEngineBindings();
  lua_vm.BindRegistry(&registry);

  engine::ecs::SceneSerializer::Load(initial_scene, registry);

  engine::core::Clock clock;
  int frame = 0;
  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = std::min(clock.Tick().GetSeconds(), 0.033f);
    const float w = static_cast<float>(window->GetWidth());
    const float h = static_cast<float>(window->GetHeight());

    engine::renderer::hal::RenderCommand::SetClearColor(
        engine::renderer::draw2d::Color(0.08f, 0.10f, 0.14f, 1.0f));
    engine::renderer::hal::RenderCommand::Clear();

    const auto view_proj =
        engine::math::Matrix4::Orthographic(-w * 0.5f, w * 0.5f, -h * 0.5f, h * 0.5f, -1.0f, 1.0f);
    engine::renderer::draw2d::PrimitiveRenderer::BeginBatch(view_proj);
    registry.GetView<engine::ecs::Transform2DComponent, engine::ecs::SpriteComponent>().Each(
        [&](engine::ecs::EntityId, const engine::ecs::Transform2DComponent& tf,
            engine::ecs::SpriteComponent& sp) {
          const float sw = sp.size.x * tf.scale.x;
          const float sh = sp.size.y * tf.scale.y;
          if (sp.texture && sp.texture->IsLoaded()) {
            sp.animation.Update(dt);
            engine::math::Vector2 uv0, uv1;
            sp.animation.GetFrameUVs(&uv0, &uv1);
            engine::renderer::draw2d::PrimitiveRenderer::DrawTexturedQuad(
                tf.position, {sw, sh}, sp.texture, uv0, uv1, tf.rotation_radians, sp.color);
          } else {
            engine::renderer::draw2d::PrimitiveRenderer::DrawRotatedQuad(
                tf.position, {sw, sh}, tf.rotation_radians, sp.color);
          }
        });

    engine::physics::StepPhysics2D(registry, dt);

    engine::scripting::ScriptSystem::Update(registry, lua_vm, dt);
    registry.FlushDestroyed();

    const std::string next_lvl = lua_vm.GetGlobalString("load_next_level", "");
    if (!next_lvl.empty()) {
      engine::ecs::SceneSerializer::Load(next_lvl, registry);
      lua_vm.ExecuteString("load_next_level = ''");
    }

    engine::renderer::draw2d::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  engine::renderer::draw2d::PrimitiveRenderer::Shutdown();
  engine::audio::AudioEngine::Shutdown();
  return 0;
}
