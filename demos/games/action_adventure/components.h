#ifndef DEMOS_GAMES_ACTION_ADVENTURE_COMPONENTS_H_
#define DEMOS_GAMES_ACTION_ADVENTURE_COMPONENTS_H_

namespace action_adventure {

inline constexpr float kScreenW = 960.0f;
inline constexpr float kScreenH = 540.0f;
inline constexpr int kGridCols = 3;
inline constexpr int kGridRows = 3;
inline constexpr float kWorldW = kScreenW * kGridCols;
inline constexpr float kWorldH = kScreenH * kGridRows;

struct VelocityComp {
  float vx = 0.0f;
  float vy = 0.0f;
};

struct HealthComp {
  float hp = 100.0f;
  float max_hp = 100.0f;
  float hit_flash = 0.0f;
};

struct FireSourceComp {
  float radius = 36.0f;
};

struct FlammableComp {
  bool ignitable = true;
};

struct OnFireComp {
  float duration = 4.0f;
  float dps = 12.0f;
};

struct ProjectileComp {
  float life = 2.0f;
  float damage = 20.0f;
};

struct EnemyComp {
  float speed = 75.0f;
  int room_index = 0;
};

struct PickupComp {
  bool is_key = false;
  int value = 10;
};

struct CrateComp {};

inline bool CirclesOverlap(float x1, float y1, float r1, float x2, float y2, float r2) {
  const float dx = x1 - x2;
  const float dy = y1 - y2;
  const float r = r1 + r2;
  return (dx * dx + dy * dy) <= (r * r);
}

}  // namespace action_adventure

#endif  // DEMOS_GAMES_ACTION_ADVENTURE_COMPONENTS_H_
