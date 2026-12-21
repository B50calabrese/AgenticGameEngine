#include "engine/assets/asset_manager.h"
#include "engine/core/log.h"
#include "engine/ecs/camera_2d_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/scene_serializer.h"
#include "engine/ecs/scene_serializer_internal.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/renderer/hal/texture.h"
#include "engine/serialization/save_state.h"

#include <algorithm>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::ecs {

using internal::kMaxSerializedEntities;
using internal::kMaxSerializedItemsPerEntity;
using internal::LoadSpriteAnimation;
using internal::ParseSolidTiles;
using internal::ParseTileColors;
using internal::ParseTileFlags;
using internal::SplitIntVector;

bool SceneSerializer::Load(const std::string& path, engine::ecs::Registry& registry,
                           engine::ecs::EntityId* out_first_entity) {
  engine::serialization::SaveState save;
  if (!save.LoadFromFile(path)) {
    ENGINE_LOG_ERROR(std::string("Failed to load scene: ") + path);
    return false;
  }

  registry = engine::ecs::Registry();
  if (out_first_entity != nullptr) {
    *out_first_entity = engine::ecs::kNullEntity;
  }

  const int count = std::clamp(save.GetInt("count", 0), 0, kMaxSerializedEntities);
  std::vector<engine::ecs::EntityId> index_to_entity;
  std::vector<int> parent_indices;
  std::vector<int> camera_target_indices;
  if (count > 0) {
    index_to_entity.reserve(static_cast<std::size_t>(count));
    parent_indices.reserve(static_cast<std::size_t>(count));
    camera_target_indices.reserve(static_cast<std::size_t>(count));
  }

  for (int i = 0; i < count; ++i) {
    const std::string p = "e" + std::to_string(i) + ".";
    auto eid = registry.CreateEntity();
    index_to_entity.push_back(eid);
    parent_indices.push_back(save.GetInt(p + "parent", -1));
    camera_target_indices.push_back(save.GetInt(p + "cam.target", -1));

    if (out_first_entity != nullptr && *out_first_entity == engine::ecs::kNullEntity) {
      *out_first_entity = eid;
    }
    if (save.HasKey(p + "tag")) {
      registry.AddComponent<engine::ecs::TagComponent>(eid, save.GetString(p + "tag", "Entity"));
    }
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
        sp.texture = engine::assets::AssetManager::GetTexture(tex);
      }
      sp.flip_x = save.GetBool(p + "fx", false);
      sp.flip_y = save.GetBool(p + "fy", false);
      sp.pivot.x = save.GetFloat(p + "pivx", 0.5f);
      sp.pivot.y = save.GetFloat(p + "pivy", 0.5f);
      sp.current_clip = save.GetString(p + "cur_clip", "idle");

      // Legacy fallback keys followed by extended animation keys if present
      sp.animation.frame_count = save.GetInt(p + "af", 1);
      sp.animation.fps = save.GetFloat(p + "afps", 8.0f);
      if (save.HasKey(p + "anim.fc")) {
        LoadSpriteAnimation(save, p + "anim.", &sp.animation);
      }

      const int clip_count =
          std::clamp(save.GetInt(p + "clip_count", 0), 0, kMaxSerializedItemsPerEntity);
      for (int ci = 0; ci < clip_count; ++ci) {
        const std::string cp = p + "c" + std::to_string(ci) + ".";
        const std::string clip_name = save.GetString(cp + "name", "");
        if (!clip_name.empty()) {
          engine::renderer::sprites::SpriteAnimation clip;
          LoadSpriteAnimation(save, cp, &clip);
          sp.clips[clip_name] = std::move(clip);
        }
      }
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
      bc.is_one_way = save.GetBool(p + "oneway", false);
      bc.layer = save.GetUint32(p + "clayer", 0x00000001u);
      bc.mask = save.GetUint32(p + "cmask", 0xFFFFFFFFu);
    }
    if (save.GetBool(p + "has_cc", false)) {
      auto& cc = registry.AddComponent<engine::ecs::CircleCollider2DComponent>(eid);
      cc.radius = save.GetFloat(p + "crad", 16.0f);
      cc.offset.x = save.GetFloat(p + "ccox", 0.0f);
      cc.offset.y = save.GetFloat(p + "ccoy", 0.0f);
      cc.is_trigger = save.GetBool(p + "ctrig", false);
      cc.layer = save.GetUint32(p + "cclayer", 0x00000001u);
      cc.mask = save.GetUint32(p + "ccmask", 0xFFFFFFFFu);
    }
    if (save.GetBool(p + "has_hp", false)) {
      auto& hp = registry.AddComponent<engine::ecs::HealthComponent>(eid);
      hp.hp = save.GetFloat(p + "hp", 100.0f);
      hp.max_hp = save.GetFloat(p + "mhp", 100.0f);
    }
    if (save.GetBool(p + "has_cam", false)) {
      auto& cam = registry.AddComponent<Camera2DComponent>(eid);
      cam.position.x = save.GetFloat(p + "cam.px", 0.0f);
      cam.position.y = save.GetFloat(p + "cam.py", 0.0f);
      cam.zoom = save.GetFloat(p + "cam.zoom", 1.0f);
      cam.viewport_width = save.GetFloat(p + "cam.vw", 960.0f);
      cam.viewport_height = save.GetFloat(p + "cam.vh", 540.0f);
      cam.target = engine::ecs::kNullEntity;
      cam.follow_smoothing = save.GetFloat(p + "cam.smooth", 8.0f);
      cam.deadzone.x = save.GetFloat(p + "cam.dzx", 40.0f);
      cam.deadzone.y = save.GetFloat(p + "cam.dzy", 30.0f);
      cam.clamp_to_bounds = save.GetBool(p + "cam.clamp", false);
      cam.bounds_min.x = save.GetFloat(p + "cam.bminx", 0.0f);
      cam.bounds_min.y = save.GetFloat(p + "cam.bminy", 0.0f);
      cam.bounds_max.x = save.GetFloat(p + "cam.bmaxx", 2000.0f);
      cam.bounds_max.y = save.GetFloat(p + "cam.bmaxy", 2000.0f);
      cam.trauma_decay = save.GetFloat(p + "cam.tdecay", 1.8f);
      cam.max_shake_offset = save.GetFloat(p + "cam.mshake", 14.0f);
    }
    if (save.GetBool(p + "has_tm", false)) {
      auto& tm = registry.AddComponent<engine::ecs::TilemapComponent>(eid);
      tm.offset.x = save.GetFloat(p + "tm.ox", 0.0f);
      tm.offset.y = save.GetFloat(p + "tm.oy", 0.0f);
      tm.visible = save.GetBool(p + "tm.vis", true);
      tm.collider_layer = save.GetUint32(p + "tm.clayer", 0x00000001u);
      tm.collider_mask = save.GetUint32(p + "tm.cmask", 0xFFFFFFFFu);

      const int w = std::max(0, save.GetInt(p + "tm.w", 0));
      const int h = std::max(0, save.GetInt(p + "tm.h", 0));
      tm.map.tile_size = save.GetFloat(p + "tm.ts", 32.0f);
      tm.map.tileset_columns = save.GetInt(p + "tm.cols", 1);
      tm.map.tileset_rows = save.GetInt(p + "tm.rows", 1);
      tm.map.Resize(w, h, -1);

      const std::string tm_tex = save.GetString(p + "tm.tex", "");
      if (!tm_tex.empty()) {
        tm.map.tileset = engine::assets::AssetManager::GetTexture(tm_tex);
      }

      ParseSolidTiles(save.GetString(p + "tm.solid", ""), &tm.map.solid_tiles);
      ParseTileFlags(save.GetString(p + "tm.flags", ""), &tm.map.tile_flags);
      ParseTileColors(save.GetString(p + "tm.colors", ""), &tm.map.tile_colors);

      const std::vector<int> base_tiles = SplitIntVector(save.GetString(p + "tm.tiles", ""));
      if (base_tiles.size() == tm.map.tiles.size()) {
        tm.map.tiles = base_tiles;
      }

      const int lcount =
          std::clamp(save.GetInt(p + "tm.lcount", 0), 0, kMaxSerializedItemsPerEntity);
      for (int li = 0; li < lcount; ++li) {
        const std::string lp = p + "tm.l" + std::to_string(li) + ".";
        const std::string lname = save.GetString(lp + "name", "");
        const float l_z = save.GetFloat(lp + "z", 0.0f);
        const bool l_col = save.GetBool(lp + "col", true);
        const std::size_t new_li = tm.map.AddLayer(lname, l_z, l_col, -1);
        if (auto* layer = tm.map.GetLayer(new_li)) {
          layer->offset.x = save.GetFloat(lp + "ox", 0.0f);
          layer->offset.y = save.GetFloat(lp + "oy", 0.0f);
          layer->visible = save.GetBool(lp + "vis", true);
          layer->collision_layer = save.GetUint32(lp + "clayer", 0x00000001u);
          layer->collision_mask = save.GetUint32(lp + "cmask", 0xFFFFFFFFu);
          const std::vector<int> ltiles = SplitIntVector(save.GetString(lp + "tiles", ""));
          if (ltiles.size() == layer->tiles.size()) {
            layer->tiles = ltiles;
          }
        }
      }
      tm.baked_collider_entities.clear();
      tm.colliders_dirty = true;
    }
  }

  for (int i = 0; i < count; ++i) {
    const engine::ecs::EntityId eid = index_to_entity[static_cast<std::size_t>(i)];
    const int parent_idx = parent_indices[static_cast<std::size_t>(i)];
    if (parent_idx >= 0 && parent_idx < count && parent_idx != i) {
      engine::ecs::Hierarchy::SetParent(
          registry, eid, index_to_entity[static_cast<std::size_t>(parent_idx)], false);
    }
    if (auto* cam = registry.TryGetComponent<Camera2DComponent>(eid)) {
      const int target_idx = camera_target_indices[static_cast<std::size_t>(i)];
      cam->target = (target_idx >= 0 && target_idx < count)
                        ? index_to_entity[static_cast<std::size_t>(target_idx)]
                        : engine::ecs::kNullEntity;
    }
  }
  engine::ecs::TransformHierarchySystem::Update(registry);

  ENGINE_LOG_INFO(std::string("Scene loaded from ") + path);
  return true;
}

}  // namespace engine::ecs
