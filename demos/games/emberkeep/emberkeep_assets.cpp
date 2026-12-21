#include "emberkeep_assets.h"

#include "engine/assets/asset_manager.h"
#include "engine/core/log.h"
#include "engine/renderer/tilemap/tileset_loader.h"

#include <cstdint>
#include <filesystem>
#include <utility>

namespace emberkeep {

namespace {

std::shared_ptr<engine::renderer::hal::Texture2D> LoadNearestTextureOrFallback(
    const std::string& rel_path,
    const std::shared_ptr<engine::renderer::hal::Texture2D>& fallback) {
  const std::string resolved = engine::assets::AssetManager::ResolvePath(rel_path);
  if (!std::filesystem::exists(resolved)) {
    ENGINE_LOG_WARN("[Emberkeep] Asset missing, using procedural fallback for: " + rel_path);
    return fallback;
  }
  engine::renderer::hal::TextureSpecification spec;
  spec.filter = engine::renderer::hal::TextureFilter::kNearest;
  spec.wrap = engine::renderer::hal::TextureWrap::kClampToEdge;
  spec.generate_mips = false;
  auto tex = engine::assets::AssetManager::GetTexture(rel_path, spec);
  return (tex && tex->IsLoaded()) ? tex : fallback;
}

}  // namespace

void EmberkeepAssets::CellUv(int col, int row, int total_cols, int total_rows,
                             engine::math::Vector2* out_min, engine::math::Vector2* out_max) {
  const float inv_c = 1.0f / static_cast<float>(total_cols);
  const float inv_r = 1.0f / static_cast<float>(total_rows);
  const float u0 = static_cast<float>(col) * inv_c;
  const float u1 = static_cast<float>(col + 1) * inv_c;
  // Bottom-left OpenGL UV matching stbi_set_flip_vertically_on_load(1)
  const float v0 = 1.0f - static_cast<float>(row + 1) * inv_r;
  const float v1 = 1.0f - static_cast<float>(row) * inv_r;
  if (out_min != nullptr) {
    *out_min = {u0, v0};
  }
  if (out_max != nullptr) {
    *out_max = {u1, v1};
  }
}

engine::renderer::sprites::SpriteAnimation EmberkeepAssets::MakeRowClip(
    int start_col, int row, int frame_count, int total_cols, int total_rows, float fps, bool loop,
    const std::string& next_clip, const std::unordered_map<int, std::string>& events) {
  engine::renderer::sprites::SpriteAnimation anim;
  anim.frame_count = frame_count;
  anim.fps = fps;
  anim.loop = loop;
  anim.row = row;
  anim.total_rows = total_rows;
  anim.next_clip = next_clip;
  anim.frames.reserve(static_cast<std::size_t>(frame_count));

  for (int i = 0; i < frame_count; ++i) {
    engine::renderer::sprites::SpriteFrame f;
    CellUv(start_col + i, row, total_cols, total_rows, &f.uv_min, &f.uv_max);
    f.duration = fps > 0.0f ? (1.0f / fps) : 0.125f;
    auto ev_it = events.find(i);
    if (ev_it != events.end()) {
      f.event_name = ev_it->second;
    }
    anim.frames.push_back(std::move(f));
  }
  return anim;
}

void EmberkeepAssets::Load() {
  // Set asset root so Emberkeep relative asset paths resolve cleanly from repo root or build dir
  const std::string root_dir = engine::assets::AssetManager::ResolvePath("demos/games/emberkeep");
  engine::assets::AssetManager::SetAssetRoot(root_dir);

  engine::renderer::hal::TextureSpecification fallback_spec;
  fallback_spec.width = 1;
  fallback_spec.height = 1;
  fallback_spec.filter = engine::renderer::hal::TextureFilter::kNearest;
  fallback_spec.generate_mips = false;
  fallback_tex = engine::renderer::hal::Texture2D::Create(fallback_spec);
  if (fallback_tex) {
    const std::uint32_t white = 0xFFFFFFFFu;
    fallback_tex->SetData(&white, sizeof(white));
  }

  hero_tex = LoadNearestTextureOrFallback("assets/packed/hero_sheet.png", fallback_tex);
  tiles_tex = LoadNearestTextureOrFallback("assets/packed/dungeon_tiles.png", fallback_tex);
  enemies_tex = LoadNearestTextureOrFallback("assets/packed/enemies_sheet.png", fallback_tex);
  vfx_ui_tex = LoadNearestTextureOrFallback("assets/packed/vfx_ui_sheet.png", fallback_tex);

  // Pre-register nearest-neighbor dungeon tileset before TilesetLoader resolves it
  if (tiles_tex && tiles_tex != fallback_tex) {
    engine::assets::AssetManager::RegisterTexture("assets/packed/dungeon_tiles.png", tiles_tex);
  }

  std::string ts_err;
  if (!engine::renderer::tilemap::TilesetLoader::LoadFromFile("assets/emberkeep_tileset.lua",
                                                              &tileset, &ts_err)) {
    ENGINE_LOG_WARN("[Emberkeep] TilesetLoader warning: " + ts_err);
    tileset.tile_size = 32.0f;
    tileset.columns = 8;
    tileset.rows = 6;
  }
  if (tiles_tex && tiles_tex != fallback_tex) {
    tileset.texture = tiles_tex;
  } else {
    tileset.texture.reset();
  }

  ui_font = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 16);
  if (!ui_font) {
    ui_font =
        engine::assets::AssetManager::GetFont("../../thirdparty/fonts/Quicksand-Regular.ttf", 16);
  }
  title_font = engine::assets::AssetManager::GetFont("thirdparty/fonts/Quicksand-Regular.ttf", 28);
  if (!title_font) {
    title_font =
        engine::assets::AssetManager::GetFont("../../thirdparty/fonts/Quicksand-Regular.ttf", 28);
  }

  hit_flash_mat = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::HitFlash);
  if (hit_flash_mat) {
    hit_flash_mat->SetColor("u_FlashColor", engine::renderer::draw2d::Color::White());
    hit_flash_mat->SetFloat("u_FlashAmount", 0.85f);
  }
  dissolve_mat = engine::renderer::draw2d::Material2D::CreatePreset(
      engine::renderer::draw2d::MaterialPreset::Dissolve);
  if (dissolve_mat) {
    dissolve_mat->SetColor("u_EdgeColor",
                           engine::renderer::draw2d::Color(1.0f, 0.45f, 0.12f, 1.0f));
    dissolve_mat->SetFloat("u_Threshold", 0.5f);
  }

  // Hero 6x7 sheet clips
  hero_clips["idle"] = MakeRowClip(0, 0, 6, 6, 7, 7.0f, true);
  hero_clips["run"] =
      MakeRowClip(0, 1, 6, 6, 7, 10.0f, true, "", {{1, "footstep"}, {4, "footstep"}});
  hero_clips["attack"] = MakeRowClip(0, 2, 6, 6, 7, 14.0f, false, "idle", {{3, "hit_window"}});
  hero_clips["cast"] = MakeRowClip(0, 3, 6, 6, 7, 12.0f, false, "idle", {{3, "cast_release"}});
  hero_clips["dash"] = MakeRowClip(0, 4, 4, 6, 7, 14.0f, false, "idle");
  hero_clips["block"] = MakeRowClip(0, 5, 4, 6, 7, 8.0f, true);
  hero_clips["death"] = MakeRowClip(0, 6, 6, 6, 7, 8.0f, false);

  // Enemies 6x8 sheet clips
  enemy_clips["slime_hop"] = MakeRowClip(0, 0, 6, 6, 8, 8.0f, true);
  enemy_clips["slime_attack"] = MakeRowClip(0, 1, 3, 6, 8, 10.0f, false, "slime_hop");
  enemy_clips["slime_death"] = MakeRowClip(3, 1, 3, 6, 8, 8.0f, false);
  enemy_clips["stalker_walk"] = MakeRowClip(0, 2, 6, 6, 8, 10.0f, true);
  enemy_clips["stalker_attack"] = MakeRowClip(0, 3, 4, 6, 8, 12.0f, false, "stalker_walk");
  enemy_clips["stalker_death"] = MakeRowClip(4, 3, 2, 6, 8, 6.0f, false);
  enemy_clips["sentinel_walk"] = MakeRowClip(0, 4, 6, 6, 8, 7.0f, true);
  enemy_clips["sentinel_slam"] =
      MakeRowClip(0, 5, 3, 6, 8, 9.0f, false, "sentinel_walk", {{2, "slam_hit"}});
  enemy_clips["sentinel_death"] = MakeRowClip(3, 5, 3, 6, 8, 7.0f, false);
  enemy_clips["warden_walk"] = MakeRowClip(0, 6, 6, 6, 8, 7.0f, true);
  enemy_clips["warden_sweep"] =
      MakeRowClip(0, 7, 3, 6, 8, 9.0f, false, "warden_walk", {{2, "warden_sweep_hit"}});
  enemy_clips["warden_slam"] =
      MakeRowClip(3, 7, 3, 6, 8, 9.0f, false, "warden_walk", {{2, "warden_slam_hit"}});

  // VFX & UI 6x6 sheet clips
  vfx_clips["brazier_unlit"] =
      MakeRowClip(0, 4, 1, 8, 6, 1.0f, false);  // Note: uses tiles_tex if needed
  vfx_clips["brazier_lit"] = MakeRowClip(0, 0, 3, 6, 6, 9.0f, true);
  vfx_clips["explosion"] = MakeRowClip(3, 0, 3, 6, 6, 12.0f, false);
  vfx_clips["sword_slash"] = MakeRowClip(0, 1, 3, 6, 6, 16.0f, false);
  vfx_clips["solar_nova"] = MakeRowClip(3, 1, 3, 6, 6, 12.0f, false);
  vfx_clips["cinder_orb"] = MakeRowClip(0, 2, 3, 6, 6, 10.0f, true);
  vfx_clips["sunbeam"] = MakeRowClip(3, 2, 3, 6, 6, 12.0f, true);
  vfx_clips["shadow_bolt"] = MakeRowClip(0, 3, 2, 6, 6, 10.0f, true);
  vfx_clips["dust"] = MakeRowClip(4, 3, 2, 6, 6, 8.0f, false);

  if (engine::audio::AudioEngine::IsInitialized()) {
    sfx_slash = engine::audio::AudioEngine::LoadSound("sfx/ember_slash.wav");
    sfx_cast = engine::audio::AudioEngine::LoadSound("sfx/ember_cast.wav");
    sfx_ignite = engine::audio::AudioEngine::LoadSound("sfx/ember_ignite.wav");
    sfx_clang = engine::audio::AudioEngine::LoadSound("sfx/ember_clang.wav");
    sfx_explosion = engine::audio::AudioEngine::LoadSound("sfx/ember_explode.wav");
    sfx_hit = engine::audio::AudioEngine::LoadSound("sfx/ember_hit.wav");
    sfx_pickup = engine::audio::AudioEngine::LoadSound("sfx/ember_pickup.wav");
  }
}

void EmberkeepAssets::Release() {
  hit_flash_mat.reset();
  dissolve_mat.reset();
  ui_font.reset();
  title_font.reset();
  tileset.texture.reset();
  hero_tex.reset();
  tiles_tex.reset();
  enemies_tex.reset();
  vfx_ui_tex.reset();
  fallback_tex.reset();
  hero_clips.clear();
  enemy_clips.clear();
  vfx_clips.clear();
}

}  // namespace emberkeep
