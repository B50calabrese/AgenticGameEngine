#include "engine/serialization/scene_serializer.h"

#include "engine/core/log.h"
#include "engine/ecs/components.h"
#include "engine/renderer/texture.h"
#include "engine/serialization/save_state.h"

namespace engine::serialization {

bool SceneSerializer::Save(const std::string& path, engine::ecs::Registry& registry) {
  SaveState save;
  int idx = 0;
  registry.GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& tag) {
        const std::string p = "e" + std::to_string(idx) + ".";
        save.SetString(p + "tag", tag.tag);
        if (auto* tf = registry.TryGetComponent<engine::ecs::Transform2DComponent>(eid)) {
          save.SetBool(p + "has_tf", true);
          save.SetFloat(p + "px", tf->position.x);
          save.SetFloat(p + "py", tf->position.y);
          save.SetFloat(p + "sx", tf->scale.x);
          save.SetFloat(p + "sy", tf->scale.y);
          save.SetFloat(p + "rot", tf->rotation_radians);
        }
        if (auto* sp = registry.TryGetComponent<engine::ecs::SpriteComponent>(eid)) {
          save.SetBool(p + "has_sp", true);
          save.SetFloat(p + "sw", sp->size.x);
          save.SetFloat(p + "sh", sp->size.y);
          save.SetFloat(p + "cr", sp->color.r);
          save.SetFloat(p + "cg", sp->color.g);
          save.SetFloat(p + "cb", sp->color.b);
          save.SetFloat(p + "ca", sp->color.a);
          if (sp->texture && !sp->texture->GetPath().empty()) {
            save.SetString(p + "tex", sp->texture->GetPath());
          }
          save.SetInt(p + "af", sp->animation.frame_count);
          save.SetFloat(p + "afps", sp->animation.fps);
        }
        if (auto* sc = registry.TryGetComponent<engine::ecs::ScriptComponent>(eid)) {
          save.SetBool(p + "has_sc", true);
          save.SetString(p + "script", sc->script_path);
        }
        if (auto* au = registry.TryGetComponent<engine::ecs::AudioSourceComponent>(eid)) {
          save.SetBool(p + "has_au", true);
          save.SetString(p + "sound", au->sound_path);
          save.SetFloat(p + "vol", au->volume);
          save.SetBool(p + "loop", au->loop);
          save.SetBool(p + "pos", au->play_on_start);
        }
        if (auto* rb = registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(eid)) {
          save.SetBool(p + "has_rb", true);
          save.SetFloat(p + "vx", rb->velocity.x);
          save.SetFloat(p + "vy", rb->velocity.y);
          save.SetFloat(p + "grav", rb->gravity_scale);
          save.SetFloat(p + "drag", rb->drag);
          save.SetBool(p + "kin", rb->is_kinematic);
        }
        if (auto* bc = registry.TryGetComponent<engine::ecs::BoxCollider2DComponent>(eid)) {
          save.SetBool(p + "has_bc", true);
          save.SetFloat(p + "cw", bc->size.x);
          save.SetFloat(p + "ch", bc->size.y);
          save.SetFloat(p + "cox", bc->offset.x);
          save.SetFloat(p + "coy", bc->offset.y);
          save.SetBool(p + "trig", bc->is_trigger);
        }
        if (auto* hp = registry.TryGetComponent<engine::ecs::HealthComponent>(eid)) {
          save.SetBool(p + "has_hp", true);
          save.SetFloat(p + "hp", hp->hp);
          save.SetFloat(p + "mhp", hp->max_hp);
        }
        ++idx;
      });
  save.SetInt("count", idx);
  if (save.SaveToFile(path)) {
    ENGINE_LOG_INFO(std::string("Scene saved to ") + path);
    return true;
  }
  return false;
}

bool SceneSerializer::Load(const std::string& path, engine::ecs::Registry& registry,
                           engine::ecs::EntityId* out_first_entity) {
  SaveState save;
  if (!save.LoadFromFile(path)) {
    ENGINE_LOG_ERROR(std::string("Failed to load scene: ") + path);
    return false;
  }
  registry = engine::ecs::Registry();
  if (out_first_entity != nullptr) {
    *out_first_entity = engine::ecs::kNullEntity;
  }
  const int count = save.GetInt("count", 0);
  for (int i = 0; i < count; ++i) {
    const std::string p = "e" + std::to_string(i) + ".";
    auto eid = registry.CreateEntity();
    if (out_first_entity != nullptr && *out_first_entity == engine::ecs::kNullEntity) {
      *out_first_entity = eid;
    }
    registry.AddComponent<engine::ecs::TagComponent>(eid, save.GetString(p + "tag", "Entity"));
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
  ENGINE_LOG_INFO(std::string("Scene loaded from ") + path);
  return true;
}

}  // namespace engine::serialization
