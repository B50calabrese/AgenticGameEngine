#include "engine/ecs/scene_serializer.h"

#include "engine/assets/asset_manager.h"
#include "engine/core/log.h"
#include "engine/ecs/camera_2d_system.h"
#include "engine/ecs/components.h"
#include "engine/ecs/hierarchy.h"
#include "engine/ecs/scene_serializer_internal.h"
#include "engine/ecs/tilemap_component.h"
#include "engine/renderer/hal/texture.h"
#include "engine/serialization/save_state.h"

#include <algorithm>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::ecs {

namespace internal {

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

std::string JoinTileColors(
    const std::unordered_map<int, engine::renderer::draw2d::Color>& tile_colors) {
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
                     std::unordered_map<int, engine::renderer::draw2d::Color>* out_colors) {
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
        (*out_colors)[id] = engine::renderer::draw2d::Color(rgba[0], rgba[1], rgba[2], rgba[3]);
      }
    } catch (...) {
      continue;
    }
  }
}

void SaveSpriteAnimation(engine::serialization::SaveState* save, const std::string& prefix,
                         const engine::renderer::sprites::SpriteAnimation& anim) {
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

void LoadSpriteAnimation(const engine::serialization::SaveState& save, const std::string& prefix,
                         engine::renderer::sprites::SpriteAnimation* out_anim) {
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
      engine::renderer::sprites::SpriteFrame frame;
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

}  // namespace internal

using internal::JoinIntVector;
using internal::JoinSolidTiles;
using internal::JoinTileColors;
using internal::JoinTileFlags;
using internal::kMaxSerializedEntities;
using internal::kMaxSerializedItemsPerEntity;
using internal::SaveSpriteAnimation;

bool SceneSerializer::Save(const std::string& path, engine::ecs::Registry& registry) {
  engine::serialization::SaveState save;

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
  registry.GetView<Camera2DComponent>().Each(
      [&](EntityId eid, const Camera2DComponent& /*cam*/) { add_candidate(eid); });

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
    if (const auto* cam = registry.TryGetComponent<Camera2DComponent>(eid)) {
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

}  // namespace engine::ecs
