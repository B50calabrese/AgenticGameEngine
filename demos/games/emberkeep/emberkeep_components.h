#ifndef DEMOS_GAMES_EMBERKEEP_EMBERKEEP_COMPONENTS_H_
#define DEMOS_GAMES_EMBERKEEP_EMBERKEEP_COMPONENTS_H_

#include "engine/ecs/entity.h"
#include "engine/math/vector2.h"

#include <cstdint>
#include <string>
#include <vector>

namespace emberkeep {

inline constexpr std::uint32_t kLayerWorld = 1u << 0;     // 1
inline constexpr std::uint32_t kLayerPlayer = 1u << 1;    // 2
inline constexpr std::uint32_t kLayerEnemy = 1u << 2;     // 4
inline constexpr std::uint32_t kLayerTrigger = 1u << 3;   // 8
inline constexpr std::uint32_t kLayerInteract = 1u << 4;  // 16

namespace RelicBits {
inline constexpr std::uint32_t kNone = 0u;
inline constexpr std::uint32_t kSunstoneLens = 1u << 0;   // +Sunbeam range & damage
inline constexpr std::uint32_t kMothWingCloak = 1u << 1;  // Faster Ember Step recharge
inline constexpr std::uint32_t kBrimstoneWick = 1u << 2;  // Slower lantern oil burn
inline constexpr std::uint32_t kMirrorBuckler = 1u << 3;  // Reflected shield shockwave
}  // namespace RelicBits

enum class EnemyKind { kSlime = 0, kStalker, kSentinel, kWarden };

struct HeroStateComponent {
  engine::math::Vector2 facing{1.0f, 0.0f};
  bool is_blocking = false;
  bool is_dashing = false;
  bool god_mode = false;
  float dash_timer = 0.0f;
  float dash_cooldown = 0.0f;
  float attack_cooldown = 0.0f;
  float nova_cooldown = 0.0f;
  float sunbeam_cooldown = 0.0f;
  float orb_cooldown = 0.0f;
  float invuln_timer = 0.0f;
  float flash_timer = 0.0f;
  float dying_timer = 0.0f;
  bool dying = false;
};

struct LanternComponent {
  float oil = 100.0f;
  float max_oil = 100.0f;
  bool bright_mode = true;
};

struct EnemyComponent {
  EnemyKind kind = EnemyKind::kSlime;
  float stun_timer = 0.0f;
  float flash_timer = 0.0f;
  float death_timer = 0.0f;
  bool dying = false;
  float attack_cooldown = 0.0f;
  float contact_damage = 14.0f;
  int boss_phase = 1;
};

struct BrazierComponent {
  bool lit = false;
  engine::ecs::EntityId light_child = engine::ecs::kNullEntity;
};

struct OilBarrelComponent {
  bool exploded = false;
  float trigger_delay = 0.0f;
  bool pending_chain = false;
};

struct GateLink {
  int tile_x = 0;
  int tile_y = 0;
};

struct PressurePlateComponent {
  bool activated = false;
  engine::ecs::EntityId gate_group_root = engine::ecs::kNullEntity;
  int plate_tile_x = 0;
  int plate_tile_y = 0;
};

struct GateTileComponent {
  int tile_x = 0;
  int tile_y = 0;
  bool opened = false;
};

struct ProjectileComponent {
  engine::math::Vector2 velocity{0.0f, 0.0f};
  float lifetime = 1.5f;
  float damage = 24.0f;
  bool from_player = true;
};

struct BeamSegmentComponent {
  float lifetime = 0.16f;
};

struct RelicPickupComponent {
  std::uint32_t relic_bit = RelicBits::kNone;
  std::string display_name;
  int vfx_col = 3;
};

struct ExitPortalComponent {
  int next_room_index = 1;
  bool unlocked = true;
};

struct PlayerPrefs {
  std::string hero_name = "Emberkeeper";
  float master_volume = 0.8f;
  float sfx_volume = 0.9f;
  float music_volume = 0.6f;
  bool enable_bloom = true;
  bool enable_vignette = true;
  bool show_stats = true;
};

struct RunState {
  int current_room = 0;
  float hero_hp = 100.0f;
  float hero_max_hp = 100.0f;
  float lantern_oil = 100.0f;
  std::uint32_t relics = RelicBits::kNone;
  int enemies_slain = 0;
  int braziers_lit = 0;
  bool victory = false;
  bool defeated = false;
  bool headless_smoke = false;
};

}  // namespace emberkeep

#endif  // DEMOS_GAMES_EMBERKEEP_EMBERKEEP_COMPONENTS_H_
