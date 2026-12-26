#include "engine/ecs/animation_system.h"

#include "engine/ecs/components.h"

namespace engine::ecs {

bool AnimationSystem::PlayClip(Registry& registry, EntityId entity, const std::string& clip_name,
                               bool force_restart) {
  auto* sprite = registry.TryGetComponent<SpriteComponent>(entity);
  if (sprite == nullptr) {
    return false;
  }
  auto it = sprite->clips.find(clip_name);
  if (it == sprite->clips.end()) {
    return false;
  }
  if (sprite->current_clip == clip_name && !force_restart) {
    return true;
  }
  sprite->current_clip = clip_name;
  sprite->animation = it->second;
  sprite->animation.Reset();
  return true;
}

std::string AnimationSystem::GetCurrentClip(const Registry& registry, EntityId entity) {
  const auto* sprite = registry.TryGetComponent<SpriteComponent>(entity);
  if (sprite == nullptr) {
    return "";
  }
  return sprite->current_clip;
}

void AnimationSystem::Update(Registry& registry, float dt) {
  struct FrameEvent {
    EntityId entity;
    std::string payload;
  };
  struct CompletedClip {
    EntityId entity;
    std::string clip_name;
    std::string next_clip;
  };
  static std::vector<FrameEvent> s_frame_events;
  static std::vector<CompletedClip> s_completed;
  s_frame_events.clear();
  s_completed.clear();

  registry.GetView<SpriteComponent>().Each([&](EntityId entity, SpriteComponent& sprite) {
    sprite.animation.Update(dt);
    for (const auto& ev : sprite.animation.triggered_events) {
      s_frame_events.push_back({entity, ev});
    }
    if (sprite.animation.just_finished) {
      s_completed.push_back({entity, sprite.current_clip, sprite.animation.next_clip});
    }
  });

  for (const auto& fe : s_frame_events) {
    if (!registry.IsAlive(fe.entity)) {
      continue;
    }
    registry.Events().EmitTo(fe.entity, "anim_frame", fe.payload);
  }

  for (const auto& item : s_completed) {
    if (!registry.IsAlive(item.entity)) {
      continue;
    }
    if (!item.next_clip.empty()) {
      PlayClip(registry, item.entity, item.next_clip, true);
    }
    registry.Events().EmitTo(item.entity, "anim_finished", item.clip_name);
  }

  s_frame_events.clear();
  s_completed.clear();
}

}  // namespace engine::ecs
