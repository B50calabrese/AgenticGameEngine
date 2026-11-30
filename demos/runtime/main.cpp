#include <cstdlib>
#include <iostream>
#include <string>

#include "engine/engine.h"

namespace {

void LoadScene(const std::string& path, engine::ecs::Registry& registry) {
  engine::serialization::SaveState save;
  if (!save.LoadFromFile(path)) {
    ENGINE_LOG_ERROR(std::string("Failed to load scene: ") + path);
    return;
  }
  registry = engine::ecs::Registry();
  const int count = save.GetInt("count", 0);
  for (int i = 0; i < count; ++i) {
    const std::string p = "e" + std::to_string(i) + ".";
    auto eid = registry.CreateEntity();
    registry.AddComponent<engine::ecs::TagComponent>(
        eid, save.GetString(p + "tag", "Entity"));
    if (save.GetBool(p + "has_tf", false)) {
      auto& tf = registry.AddComponent<engine::ecs::Transform2DComponent>(eid);
      tf.position.x = save.GetFloat(p + "px", 0.0f);
      tf.position.y = save.GetFloat(p + "py", 0.0f);
      tf.scale.x = save.GetFloat(p + "sx", 1.0f);
      tf.scale.y = save.GetFloat(p + "sy", 1.0f);
      tf.rotation_radians = save.GetFloat(p + "rot", 0.0f);
    }
    if (save.GetBool(p + "has_sp", false)) {
      auto& sp = registry.AddComponent<engine::ecs::SpriteComponent>(eid);
      sp.size.x = save.GetFloat(p + "sw", 32.0f);
      sp.size.y = save.GetFloat(p + "sh", 32.0f);
      sp.color.r = save.GetFloat(p + "cr", 1.0f);
      sp.color.g = save.GetFloat(p + "cg", 1.0f);
      sp.color.b = save.GetFloat(p + "cb", 1.0f);
      sp.color.a = save.GetFloat(p + "ca", 1.0f);
      const std::string tex = save.GetString(p + "tex", "");
      if (!tex.empty()) {
        sp.texture = engine::renderer::Texture2D::Create(tex);
      }
      sp.animation.frame_count = save.GetInt(p + "af", 1);
      sp.animation.fps = save.GetFloat(p + "afps", 8.0f);
    }
    if (save.GetBool(p + "has_sc", false)) {
      auto& sc = registry.AddComponent<engine::ecs::ScriptComponent>(eid);
      sc.script_path = save.GetString(p + "script", "");
    }
    if (save.GetBool(p + "has_au", false)) {
      auto& au = registry.AddComponent<engine::ecs::AudioSourceComponent>(eid);
      au.sound_path = save.GetString(p + "sound", "sfx/click.wav");
      au.volume = save.GetFloat(p + "vol", 1.0f);
      au.loop = save.GetBool(p + "loop", false);
      au.play_on_start = save.GetBool(p + "pos", false);
    }
    if (save.GetBool(p + "has_rb", false)) {
      auto& rb = registry.AddComponent<engine::ecs::RigidBody2DComponent>(eid);
      rb.velocity.x = save.GetFloat(p + "vx", 0.0f);
      rb.velocity.y = save.GetFloat(p + "vy", 0.0f);
      rb.gravity_scale = save.GetFloat(p + "grav", 0.0f);
      rb.drag = save.GetFloat(p + "drag", 0.0f);
      rb.is_kinematic = save.GetBool(p + "kin", false);
    }
    if (save.GetBool(p + "has_bc", false)) {
      auto& bc = registry.AddComponent<engine::ecs::BoxCollider2DComponent>(eid);
      bc.size.x = save.GetFloat(p + "cw", 32.0f);
      bc.size.y = save.GetFloat(p + "ch", 32.0f);
      bc.offset.x = save.GetFloat(p + "cox", 0.0f);
      bc.offset.y = save.GetFloat(p + "coy", 0.0f);
      bc.is_trigger = save.GetBool(p + "trig", false);
    }
    if (save.GetBool(p + "has_hp", false)) {
      auto& hp = registry.AddComponent<engine::ecs::HealthComponent>(eid);
      hp.hp = save.GetFloat(p + "hp", 100.0f);
      hp.max_hp = save.GetFloat(p + "mhp", 100.0f);
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  std::string project_path = "demos/showcase_game/project.age";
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

  engine::serialization::ProjectManifest manifest;
  if (scene_override.empty() && !manifest.LoadFromFile(project_path)) {
    std::cerr << "Failed to load project: " << project_path << std::endl;
    return 1;
  }
  const std::string initial_scene =
      scene_override.empty() ? manifest.start_scene : scene_override;

  engine::platform::WindowProps props;
  props.title = scene_override.empty() ? manifest.name : "Age Runtime (Scene)";
  props.width = 960;
  props.height = 540;
  auto window = engine::platform::Window::Create(props);
  if (!window) {
    return 1;
  }

  engine::audio::AudioEngine::Initialize();
  engine::renderer::PrimitiveRenderer::Initialize();
  engine::renderer::RenderCommand::SetViewport(0, 0, window->GetWidth(),
                                               window->GetHeight());

  engine::ecs::Registry registry;
  engine::scripting::LuaState lua_vm;
  lua_vm.RegisterEngineBindings();
  lua_vm.BindRegistry(&registry);

  LoadScene(initial_scene, registry);

  engine::core::Clock clock;
  int frame = 0;
  while (!window->ShouldClose()) {
    if (max_frames >= 0 && frame >= max_frames) {
      break;
    }

    const float dt = std::min(clock.Tick().GetSeconds(), 0.033f);
    const float w = static_cast<float>(window->GetWidth());
    const float h = static_cast<float>(window->GetHeight());

    engine::renderer::RenderCommand::SetClearColor(
        engine::renderer::Color(0.08f, 0.10f, 0.14f, 1.0f));
    engine::renderer::RenderCommand::Clear();

    const auto view_proj = engine::math::Matrix4::Orthographic(
        -w * 0.5f, w * 0.5f, -h * 0.5f, h * 0.5f, -1.0f, 1.0f);
    engine::renderer::PrimitiveRenderer::BeginBatch(view_proj);
    registry
        .GetView<engine::ecs::Transform2DComponent,
                 engine::ecs::SpriteComponent>()
        .Each([&](engine::ecs::EntityId,
                  const engine::ecs::Transform2DComponent& tf,
                  engine::ecs::SpriteComponent& sp) {
          const float sw = sp.size.x * tf.scale.x;
          const float sh = sp.size.y * tf.scale.y;
          if (sp.texture && sp.texture->IsLoaded()) {
            sp.animation.Update(dt);
            engine::math::Vector2 uv0, uv1;
            sp.animation.GetFrameUVs(&uv0, &uv1);
            engine::renderer::PrimitiveRenderer::DrawTexturedQuad(
                tf.position, {sw, sh}, sp.texture, uv0, uv1,
                tf.rotation_radians, sp.color);
          } else {
            engine::renderer::PrimitiveRenderer::DrawRotatedQuad(
                tf.position, {sw, sh}, tf.rotation_radians, sp.color);
          }
        });

    engine::physics::StepPhysics2D(registry, dt);

    engine::scripting::ScriptSystem::Update(registry, lua_vm, dt);
    registry.FlushDestroyed();

    const std::string next_lvl = lua_vm.GetGlobalString("load_next_level", "");
    if (!next_lvl.empty()) {
      LoadScene(next_lvl, registry);
      lua_vm.ExecuteString("load_next_level = ''");
    }

    engine::renderer::PrimitiveRenderer::EndBatch();
    window->OnUpdate();
    ++frame;
  }

  engine::renderer::PrimitiveRenderer::Shutdown();
  engine::audio::AudioEngine::Shutdown();
  return 0;
}
