#include "engine/serialization/scene_serializer.h"

#include "engine/core/asset_manager.h"
#include "engine/core/log.h"
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/renderer/camera_2d.h"
#include "engine/renderer/texture.h"
#include "engine/serialization/save_state.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::serialization {

namespace {

constexpr int kMaxSerializedEntities = 100000;
constexpr int kMaxSerializedItemsPerEntity = 10000;

std::string JoinIntVector(const std::vector<int>& values) {
  std::ostringstream out;
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (i > 0) {
      out << ',';
    }
    out << values[i];
  }
  return out.str();
}

std::vector<int> SplitIntVector(const std::string& csv) {
  std::vector<int> result;
  if (csv.empty()) {
    return result;
  }
  std::istringstream in(csv);
  std::string token;
  while (std::getline(in, token, ',')) {
    if (token.empty()) {
      continue;
    }
    try {
      result.push_back(std::stoi(token));
    } catch (...) {
      result.push_back(-1);
    }
  }
  return result;
}

std::string JoinSolidTiles(const std::unordered_set<int>& solid_tiles) {
  std::ostringstream out;
  bool first = true;
  for (const int id : solid_tiles) {
    if (!first) {
      out << ',';
    }
    first = false;
    out << id;
  }
  return out.str();
}

void ParseSolidTiles(const std::string& csv, std::unordered_set<int>* out_solid) {
  out_solid->clear();
  for (const int id : SplitIntVector(csv)) {
    if (id >= 0) {
      out_solid->insert(id);
    }
  }
}

std::string JoinTileFlags(const std::unordered_map<int, std::uint32_t>& tile_flags) {
  std::ostringstream out;
  bool first = true;
  for (const auto& [id, flags] : tile_flags) {
    if (!first) {
      out << ',';
    }
    first = false;
    out << id << ':' << flags;
  }
  return out.str();
}

void ParseTileFlags(const std::string& serialized,
                    std::unordered_map<int, std::uint32_t>* out_flags) {
  out_flags->clear();
  if (serialized.empty()) {
    return;
  }
  std::istringstream in(serialized);
  std::string entry;
  while (std::getline(in, entry, ',')) {
    const auto sep = entry.find(':');
    if (sep == std::string::npos) {
      continue;
    }
    try {
      const int id = std::stoi(entry.substr(0, sep));
      const auto flags = static_cast<std::uint32_t>(std::stoul(entry.substr(sep + 1)));
      (*out_flags)[id] = flags;
    } catch (...) {
      continue;
    }
  }
}

std::string JoinTileColors(const std::unordered_map<int, engine::renderer::Color>& tile_colors) {
  std::ostringstream out;
  bool first = true;
  for (const auto& [id, col] : tile_colors) {
    if (!first) {
      out << ';';
    }
    first = false;
    out << id << ':' << col.r << ',' << col.g << ',' << col.b << ',' << col.a;
  }
  return out.str();
}

void ParseTileColors(const std::string& serialized,
                     std::unordered_map<int, engine::renderer::Color>* out_colors) {
  out_colors->clear();
  if (serialized.empty()) {
    return;
  }
  std::istringstream in(serialized);
  std::string entry;
  while (std::getline(in, entry, ';')) {
    const auto colon = entry.find(':');
    if (colon == std::string::npos) {
      continue;
    }
    try {
      const int id = std::stoi(entry.substr(0, colon));
      std::istringstream chan_in(entry.substr(colon + 1));
      std::string part;
      float rgba[4] = {1.0f, 1.0f, 1.0f, 1.0f};
      int idx = 0;
      while (idx < 4 && std::getline(chan_in, part, ',')) {
        rgba[idx++] = std::stof(part);
      }
      if (idx >= 3) {
        (*out_colors)[id] = engine::renderer::Color(rgba[0], rgba[1], rgba[2], rgba[3]);
      }
    } catch (...) {
      continue;
    }
  }
}

void SaveSpriteAnimation(SaveState* save, const std::string& prefix,
                         const engine::renderer::SpriteAnimation& anim) {
  save->SetInt(prefix + "fc", anim.frame_count);
  save->SetFloat(prefix + "fps", anim.fps);
  save->SetBool(prefix + "loop", anim.loop);
  save->SetInt(prefix + "row", anim.row);
  save->SetInt(prefix + "rows", anim.total_rows);
  if (!anim.next_clip.empty()) {
    save->SetString(prefix + "next", anim.next_clip);
  }
  save->SetBool(prefix + "fx", anim.flip_x);
  save->SetBool(prefix + "fy", anim.flip_y);
  save->SetBool(prefix + "emit", anim.emit_unnamed_frame_events);
  save->SetInt(prefix + "fcount", static_cast<int>(anim.frames.size()));
  for (std::size_t i = 0; i < anim.frames.size(); ++i) {
    const std::string fp = prefix + "f" + std::to_string(i) + ".";
    const auto& frame = anim.frames[i];
    save->SetFloat(fp + "u0", frame.uv_min.x);
    save->SetFloat(fp + "v0", frame.uv_min.y);
    save->SetFloat(fp + "u1", frame.uv_max.x);
    save->SetFloat(fp + "v1", frame.uv_max.y);
    save->SetFloat(fp + "dur", frame.duration);
    if (!frame.event_name.empty()) {
      save->SetString(fp + "ev", frame.event_name);
    }
  }
}

void LoadSpriteAnimation(const SaveState& save, const std::string& prefix,
                         engine::renderer::SpriteAnimation* out_anim) {
  out_anim->frame_count = save.GetInt(prefix + "fc", out_anim->frame_count);
  out_anim->fps = save.GetFloat(prefix + "fps", out_anim->fps);
  out_anim->loop = save.GetBool(prefix + "loop", true);
  out_anim->row = save.GetInt(prefix + "row", 0);
  out_anim->total_rows = save.GetInt(prefix + "rows", 1);
  out_anim->next_clip = save.GetString(prefix + "next", "");
  out_anim->flip_x = save.GetBool(prefix + "fx", false);
  out_anim->flip_y = save.GetBool(prefix + "fy", false);
  out_anim->emit_unnamed_frame_events = save.GetBool(prefix + "emit", false);

  const int raw_frame_count = save.GetInt(prefix + "fcount", 0);
  const int frame_count = std::clamp(raw_frame_count, 0, kMaxSerializedItemsPerEntity);
  out_anim->frames.clear();
  if (frame_count > 0) {
    out_anim->frames.reserve(static_cast<std::size_t>(frame_count));
    for (int i = 0; i < frame_count; ++i) {
      const std::string fp = prefix + "f" + std::to_string(i) + ".";
      engine::renderer::SpriteFrame frame;
      frame.uv_min.x = save.GetFloat(fp + "u0", 0.0f);
      frame.uv_min.y = save.GetFloat(fp + "v0", 0.0f);
      frame.uv_max.x = save.GetFloat(fp + "u1", 1.0f);
      frame.uv_max.y = save.GetFloat(fp + "v1", 1.0f);
      frame.duration = save.GetFloat(fp + "dur", 0.0f);
      frame.event_name = save.GetString(fp + "ev", "");
      out_anim->frames.push_back(std::move(frame));
    }
  }
  out_anim->Reset();
}

}  // namespace

bool SceneSerializer::Save(const std::string& path, engine::ecs::Registry& registry) {
  SaveState save;

  // Exclude generated static tilemap collider entities so Load() regenerates them cleanly.
  std::unordered_set<engine::ecs::EntityId> excluded;
  registry.GetView<engine::ecs::TilemapComponent>().Each(
      [&](engine::ecs::EntityId /*eid*/, const engine::ecs::TilemapComponent& tm) {
        for (const auto col_ent : tm.baked_collider_entities) {
          excluded.insert(col_ent);
        }
      });

  std::unordered_set<engine::ecs::EntityId> candidate_set;
  std::vector<engine::ecs::EntityId> candidates;
  auto add_candidate = [&](engine::ecs::EntityId eid) {
    if (!registry.IsAlive(eid) || excluded.find(eid) != excluded.end() ||
        !candidate_set.insert(eid).second) {
      return;
    }
    candidates.push_back(eid);
  };

  registry.GetView<engine::ecs::TagComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TagComponent& /*tag*/) {
        add_candidate(eid);
      });
  registry.GetView<engine::ecs::TilemapComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::TilemapComponent& /*tm*/) {
        add_candidate(eid);
      });
  registry.GetView<engine::ecs::HierarchyComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::ecs::HierarchyComponent& /*hc*/) {
        add_candidate(eid);
      });
  registry.GetView<engine::renderer::Camera2DComponent>().Each(
      [&](engine::ecs::EntityId eid, const engine::renderer::Camera2DComponent& /*cam*/) {
        add_candidate(eid);
      });

  // Emit hierarchy trees root-to-child in sibling order so child ordering round-trips.
  std::vector<engine::ecs::EntityId> entities;
  std::unordered_map<engine::ecs::EntityId, int> entity_to_index;
  auto append_entity = [&](engine::ecs::EntityId eid) {
    if (!registry.IsAlive(eid) || excluded.find(eid) != excluded.end() ||
        entity_to_index.find(eid) != entity_to_index.end()) {
      return;
    }
    entity_to_index[eid] = static_cast<int>(entities.size());
    entities.push_back(eid);
  };

  for (const auto eid : candidates) {
    const auto parent = engine::ecs::Hierarchy::GetParent(registry, eid);
    if (parent == engine::ecs::kNullEntity || candidate_set.find(parent) == candidate_set.end()) {
      engine::ecs::Hierarchy::VisitSubtree(registry, eid, [&](engine::ecs::EntityId node) {
        if (candidate_set.find(node) != candidate_set.end()) {
          append_entity(node);
        }
        return true;
      });
    }
  }
  for (const auto eid : candidates) {
    append_entity(eid);
  }

  for (std::size_t idx = 0; idx < entities.size(); ++idx) {
    const engine::ecs::EntityId eid = entities[idx];
    const std::string p = "e" + std::to_string(idx) + ".";

    if (const auto* tag = registry.TryGetComponent<engine::ecs::TagComponent>(eid)) {
      save.SetString(p + "tag", tag->tag);
    }

    int parent_index = -1;
    if (const auto* hc = registry.TryGetComponent<engine::ecs::HierarchyComponent>(eid)) {
      auto pit = entity_to_index.find(hc->parent);
      if (pit != entity_to_index.end()) {
        parent_index = pit->second;
      }
    }
    save.SetInt(p + "parent", parent_index);

    if (const auto* tf = registry.TryGetComponent<engine::ecs::Transform2DComponent>(eid)) {
      save.SetBool(p + "has_tf", true);
      save.SetFloat(p + "px", tf->position.x);
      save.SetFloat(p + "py", tf->position.y);
      save.SetFloat(p + "sx", tf->scale.x);
      save.SetFloat(p + "sy", tf->scale.y);
      save.SetFloat(p + "rot", tf->rotation_radians);
    }
    if (const auto* sp = registry.TryGetComponent<engine::ecs::SpriteComponent>(eid)) {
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
      save.SetBool(p + "fx", sp->flip_x);
      save.SetBool(p + "fy", sp->flip_y);
      save.SetFloat(p + "pivx", sp->pivot.x);
      save.SetFloat(p + "pivy", sp->pivot.y);
      save.SetString(p + "cur_clip", sp->current_clip);
      SaveSpriteAnimation(&save, p + "anim.", sp->animation);

      save.SetInt(p + "clip_count", static_cast<int>(sp->clips.size()));
      int clip_idx = 0;
      for (const auto& [clip_name, clip_anim] : sp->clips) {
        const std::string cp = p + "c" + std::to_string(clip_idx) + ".";
        save.SetString(cp + "name", clip_name);
        SaveSpriteAnimation(&save, cp, clip_anim);
        ++clip_idx;
      }
    }
    if (const auto* sc = registry.TryGetComponent<engine::ecs::ScriptComponent>(eid)) {
      save.SetBool(p + "has_sc", true);
      save.SetString(p + "script", sc->script_path);
    }
    if (const auto* au = registry.TryGetComponent<engine::ecs::AudioSourceComponent>(eid)) {
      save.SetBool(p + "has_au", true);
      save.SetString(p + "sound", au->sound_path);
      save.SetFloat(p + "vol", au->volume);
      save.SetBool(p + "loop", au->loop);
      save.SetBool(p + "pos", au->play_on_start);
    }
    if (const auto* rb = registry.TryGetComponent<engine::ecs::RigidBody2DComponent>(eid)) {
      save.SetBool(p + "has_rb", true);
      save.SetFloat(p + "vx", rb->velocity.x);
      save.SetFloat(p + "vy", rb->velocity.y);
      save.SetFloat(p + "grav", rb->gravity_scale);
      save.SetFloat(p + "drag", rb->drag);
      save.SetBool(p + "kin", rb->is_kinematic);
    }
    if (const auto* bc = registry.TryGetComponent<engine::ecs::BoxCollider2DComponent>(eid)) {
      save.SetBool(p + "has_bc", true);
      save.SetFloat(p + "cw", bc->size.x);
      save.SetFloat(p + "ch", bc->size.y);
      save.SetFloat(p + "cox", bc->offset.x);
      save.SetFloat(p + "coy", bc->offset.y);
      save.SetBool(p + "trig", bc->is_trigger);
      save.SetBool(p + "oneway", bc->is_one_way);
      save.SetUint32(p + "clayer", bc->layer);
      save.SetUint32(p + "cmask", bc->mask);
    }
    if (const auto* cc = registry.TryGetComponent<engine::ecs::CircleCollider2DComponent>(eid)) {
      save.SetBool(p + "has_cc", true);
      save.SetFloat(p + "crad", cc->radius);
      save.SetFloat(p + "ccox", cc->offset.x);
      save.SetFloat(p + "ccoy", cc->offset.y);
      save.SetBool(p + "ctrig", cc->is_trigger);
      save.SetUint32(p + "cclayer", cc->layer);
      save.SetUint32(p + "ccmask", cc->mask);
    }
    if (const auto* hp = registry.TryGetComponent<engine::ecs::HealthComponent>(eid)) {
      save.SetBool(p + "has_hp", true);
      save.SetFloat(p + "hp", hp->hp);
      save.SetFloat(p + "mhp", hp->max_hp);
    }
    if (const auto* cam = registry.TryGetComponent<engine::renderer::Camera2DComponent>(eid)) {
      save.SetBool(p + "has_cam", true);
      save.SetFloat(p + "cam.px", cam->position.x);
      save.SetFloat(p + "cam.py", cam->position.y);
      save.SetFloat(p + "cam.zoom", cam->zoom);
      save.SetFloat(p + "cam.vw", cam->viewport_width);
      save.SetFloat(p + "cam.vh", cam->viewport_height);
      int target_idx = -1;
      auto tit = entity_to_index.find(cam->target);
      if (tit != entity_to_index.end()) {
        target_idx = tit->second;
      }
      save.SetInt(p + "cam.target", target_idx);
      save.SetFloat(p + "cam.smooth", cam->follow_smoothing);
      save.SetFloat(p + "cam.dzx", cam->deadzone.x);
      save.SetFloat(p + "cam.dzy", cam->deadzone.y);
      save.SetBool(p + "cam.clamp", cam->clamp_to_bounds);
      save.SetFloat(p + "cam.bminx", cam->bounds_min.x);
      save.SetFloat(p + "cam.bminy", cam->bounds_min.y);
      save.SetFloat(p + "cam.bmaxx", cam->bounds_max.x);
      save.SetFloat(p + "cam.bmaxy", cam->bounds_max.y);
      save.SetFloat(p + "cam.tdecay", cam->trauma_decay);
      save.SetFloat(p + "cam.mshake", cam->max_shake_offset);
    }
    if (const auto* tm = registry.TryGetComponent<engine::ecs::TilemapComponent>(eid)) {
      save.SetBool(p + "has_tm", true);
      save.SetFloat(p + "tm.ox", tm->offset.x);
      save.SetFloat(p + "tm.oy", tm->offset.y);
      save.SetBool(p + "tm.vis", tm->visible);
      save.SetUint32(p + "tm.clayer", tm->collider_layer);
      save.SetUint32(p + "tm.cmask", tm->collider_mask);
      save.SetInt(p + "tm.w", tm->map.width);
      save.SetInt(p + "tm.h", tm->map.height);
      save.SetFloat(p + "tm.ts", tm->map.tile_size);
      save.SetInt(p + "tm.cols", tm->map.tileset_columns);
      save.SetInt(p + "tm.rows", tm->map.tileset_rows);
      if (tm->map.tileset && !tm->map.tileset->GetPath().empty()) {
        save.SetString(p + "tm.tex", tm->map.tileset->GetPath());
      }
      save.SetString(p + "tm.solid", JoinSolidTiles(tm->map.solid_tiles));
      save.SetString(p + "tm.flags", JoinTileFlags(tm->map.tile_flags));
      save.SetString(p + "tm.colors", JoinTileColors(tm->map.tile_colors));
      save.SetString(p + "tm.tiles", JoinIntVector(tm->map.tiles));
      save.SetInt(p + "tm.lcount", static_cast<int>(tm->map.layers.size()));
      for (std::size_t li = 0; li < tm->map.layers.size(); ++li) {
        const std::string lp = p + "tm.l" + std::to_string(li) + ".";
        const auto& layer = tm->map.layers[li];
        save.SetString(lp + "name", layer.name);
        save.SetFloat(lp + "ox", layer.offset.x);
        save.SetFloat(lp + "oy", layer.offset.y);
        save.SetFloat(lp + "z", layer.z_order);
        save.SetBool(lp + "vis", layer.visible);
        save.SetBool(lp + "col", layer.collidable);
        save.SetUint32(lp + "clayer", layer.collision_layer);
        save.SetUint32(lp + "cmask", layer.collision_mask);
        save.SetString(lp + "tiles", JoinIntVector(layer.tiles));
      }
    }
  }

  save.SetInt("count", static_cast<int>(entities.size()));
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
        sp.texture = engine::core::AssetManager::GetTexture(tex);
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
          engine::renderer::SpriteAnimation clip;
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
      auto& cam = registry.AddComponent<engine::renderer::Camera2DComponent>(eid);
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
        tm.map.tileset = engine::core::AssetManager::GetTexture(tm_tex);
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
    if (auto* cam = registry.TryGetComponent<engine::renderer::Camera2DComponent>(eid)) {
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

}  // namespace engine::serialization
