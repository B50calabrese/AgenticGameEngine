#ifndef DEMOS_GAMES_EMBERKEEP_EMBERKEEP_ASSETS_H_
#define DEMOS_GAMES_EMBERKEEP_EMBERKEEP_ASSETS_H_

#include "engine/audio/audio_engine.h"
#include "engine/math/vector2.h"
#include "engine/renderer/font.h"
#include "engine/renderer/material.h"
#include "engine/renderer/sprite_animation.h"
#include "engine/renderer/texture.h"
#include "engine/renderer/tileset.h"

#include <memory>
#include <string>
#include <unordered_map>

namespace emberkeep {

struct EmberkeepAssets {
  std::shared_ptr<engine::renderer::Texture2D> hero_tex;
  std::shared_ptr<engine::renderer::Texture2D> tiles_tex;
  std::shared_ptr<engine::renderer::Texture2D> enemies_tex;
  std::shared_ptr<engine::renderer::Texture2D> vfx_ui_tex;
  std::shared_ptr<engine::renderer::Texture2D> fallback_tex;

  engine::renderer::Tileset tileset;
  std::shared_ptr<engine::renderer::Font> ui_font;
  std::shared_ptr<engine::renderer::Font> title_font;

  std::shared_ptr<engine::renderer::Material2D> hit_flash_mat;
  std::shared_ptr<engine::renderer::Material2D> dissolve_mat;

  std::unordered_map<std::string, engine::renderer::SpriteAnimation> hero_clips;
  std::unordered_map<std::string, engine::renderer::SpriteAnimation> enemy_clips;
  std::unordered_map<std::string, engine::renderer::SpriteAnimation> vfx_clips;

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
  static engine::renderer::SpriteAnimation MakeRowClip(
      int start_col, int row, int frame_count, int total_cols, int total_rows, float fps, bool loop,
      const std::string& next_clip = "", const std::unordered_map<int, std::string>& events = {});
};

}  // namespace emberkeep

#endif  // DEMOS_GAMES_EMBERKEEP_EMBERKEEP_ASSETS_H_
