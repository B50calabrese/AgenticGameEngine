#ifndef DEMOS_GAMES_EMBERKEEP_EMBERKEEP_ASSETS_H_
#define DEMOS_GAMES_EMBERKEEP_EMBERKEEP_ASSETS_H_

#include "engine/audio/audio_engine.h"
#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/font.h"
#include "engine/renderer/draw2d/material.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/sprite_animation.h"
#include "engine/renderer/tilemap/tileset.h"

#include <memory>
#include <string>
#include <unordered_map>

namespace emberkeep {

struct EmberkeepAssets {
  std::shared_ptr<engine::renderer::hal::Texture2D> hero_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> tiles_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> enemies_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> vfx_ui_tex;
  std::shared_ptr<engine::renderer::hal::Texture2D> fallback_tex;

  engine::renderer::tilemap::Tileset tileset;
  std::shared_ptr<engine::renderer::draw2d::Font> ui_font;
  std::shared_ptr<engine::renderer::draw2d::Font> title_font;

  std::shared_ptr<engine::renderer::draw2d::Material2D> hit_flash_mat;
  std::shared_ptr<engine::renderer::draw2d::Material2D> dissolve_mat;

  std::unordered_map<std::string, engine::renderer::sprites::SpriteAnimation> hero_clips;
  std::unordered_map<std::string, engine::renderer::sprites::SpriteAnimation> enemy_clips;
  std::unordered_map<std::string, engine::renderer::sprites::SpriteAnimation> vfx_clips;

  engine::audio::SoundHandle sfx_slash{};
  engine::audio::SoundHandle sfx_cast{};
  engine::audio::SoundHandle sfx_ignite{};
  engine::audio::SoundHandle sfx_clang{};
  engine::audio::SoundHandle sfx_explosion{};
  engine::audio::SoundHandle sfx_hit{};
  engine::audio::SoundHandle sfx_pickup{};

  void Load();
  void Release();

  static void CellUv(int col, int row, int total_cols, int total_rows,
                     engine::math::Vector2* out_min, engine::math::Vector2* out_max);
  static engine::renderer::sprites::SpriteAnimation MakeRowClip(
      int start_col, int row, int frame_count, int total_cols, int total_rows, float fps, bool loop,
      const std::string& next_clip = "", const std::unordered_map<int, std::string>& events = {});
};

}  // namespace emberkeep

#endif  // DEMOS_GAMES_EMBERKEEP_EMBERKEEP_ASSETS_H_
