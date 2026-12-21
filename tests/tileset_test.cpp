#include "engine/renderer/tilemap/tileset.h"

#include "engine/assets/asset_manager.h"
#include "engine/renderer/tilemap/tilemap.h"
#include "engine/renderer/tilemap/tileset_loader.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>

#include <gtest/gtest.h>

namespace {

class MockTexture2D final : public engine::renderer::hal::Texture2D {
 public:
  MockTexture2D(std::uint32_t width, std::uint32_t height, std::string path = "")
      : spec_{width, height, engine::renderer::hal::TextureFormat::RGBA8, false},
        path_(std::move(path)) {}

  const engine::renderer::hal::TextureSpecification& GetSpecification() const override {
    return spec_;
  }
  std::uint32_t GetWidth() const override {
    return spec_.width;
  }
  std::uint32_t GetHeight() const override {
    return spec_.height;
  }
  std::uint32_t GetRendererId() const override {
    return 1u;
  }
  const std::string& GetPath() const override {
    return path_;
  }
  void SetData(const void* /*data*/, std::uint32_t /*size*/) override {}
  void Bind(std::uint32_t /*slot*/) const override {}
  bool IsLoaded() const override {
    return true;
  }
  bool operator==(const Texture2D& other) const override {
    return this == &other;
  }

 private:
  engine::renderer::hal::TextureSpecification spec_;
  std::string path_;
};

struct TempAssetScope {
  std::filesystem::path dir;

  explicit TempAssetScope(const std::string& suffix) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    dir = std::filesystem::temp_directory_path() /
          ("age_tileset_test_" + suffix + "_" + std::to_string(stamp));
    std::filesystem::create_directories(dir / "tilesets");
    std::filesystem::create_directories(dir / "textures");
    engine::assets::AssetManager::Clear();
    engine::assets::AssetManager::SetAssetRoot(dir.string());
  }

  ~TempAssetScope() {
    engine::assets::AssetManager::Clear();
    engine::assets::AssetManager::SetAssetRoot("");
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
  }
};

}  // namespace

TEST(TilesetTest, GeometryBoundsAndUvHelpersWithMarginSpacingAndInset) {
  engine::renderer::tilemap::Tileset tileset;
  tileset.columns = 4;
  tileset.rows = 3;
  tileset.tile_width = 16.0f;
  tileset.tile_height = 16.0f;

  EXPECT_EQ(tileset.GetTileCount(), 12);
  EXPECT_TRUE(tileset.IsValidCell(0, 0));
  EXPECT_TRUE(tileset.IsValidCell(3, 2));
  EXPECT_FALSE(tileset.IsValidCell(-1, 0));
  EXPECT_FALSE(tileset.IsValidCell(4, 0));
  EXPECT_FALSE(tileset.IsValidCell(0, 3));

  EXPECT_TRUE(tileset.IsValidTile(0));
  EXPECT_TRUE(tileset.IsValidTile(11));
  EXPECT_FALSE(tileset.IsValidTile(-1));
  EXPECT_FALSE(tileset.IsValidTile(12));

  int col = -1;
  int row = -1;
  EXPECT_TRUE(tileset.TileIdToGrid(9, &col, &row));
  EXPECT_EQ(col, 1);
  EXPECT_EQ(row, 2);
  EXPECT_EQ(tileset.GridToTileId(1, 2), 9);
  EXPECT_EQ(tileset.GridToTileId(9, 2), -1);

  // Uniform grid UVs
  engine::math::Vector2 uv_min;
  engine::math::Vector2 uv_max;
  ASSERT_TRUE(tileset.ComputeTileUV(9, &uv_min, &uv_max));
  EXPECT_FLOAT_EQ(uv_min.x, 1.0f / 4.0f);
  EXPECT_FLOAT_EQ(uv_min.y, 2.0f / 3.0f);
  EXPECT_FLOAT_EQ(uv_max.x, 2.0f / 4.0f);
  EXPECT_FLOAT_EQ(uv_max.y, 3.0f / 3.0f);

  // Pixel margin, spacing, explicit atlas size, and half-texel inset
  tileset.margin = 2;
  tileset.spacing = 1;
  tileset.texture_width = 128;
  tileset.texture_height = 128;
  tileset.half_texel_inset = true;

  ASSERT_TRUE(tileset.ComputeTileUV(1, 2, &uv_min, &uv_max));
  EXPECT_FLOAT_EQ(uv_min.x, 19.5f / 128.0f);
  EXPECT_FLOAT_EQ(uv_min.y, 36.5f / 128.0f);
  EXPECT_FLOAT_EQ(uv_max.x, 34.5f / 128.0f);
  EXPECT_FLOAT_EQ(uv_max.y, 51.5f / 128.0f);

  // Out-of-bounds query leaves outputs untouched
  const engine::math::Vector2 sentinel_min(7.0f, 8.0f);
  const engine::math::Vector2 sentinel_max(9.0f, 10.0f);
  uv_min = sentinel_min;
  uv_max = sentinel_max;
  EXPECT_FALSE(tileset.ComputeTileUV(99, &uv_min, &uv_max));
  EXPECT_FLOAT_EQ(uv_min.x, sentinel_min.x);
  EXPECT_FLOAT_EQ(uv_min.y, sentinel_min.y);
  EXPECT_FLOAT_EQ(uv_max.x, sentinel_max.x);
  EXPECT_FLOAT_EQ(uv_max.y, sentinel_max.y);
}

TEST(TilesetTest, MetadataApplyTilesetAndSnapshotAutotiling) {
  engine::renderer::tilemap::Tileset tileset;
  tileset.tile_size = 16.0f;
  tileset.tile_width = 16.0f;
  tileset.tile_height = 16.0f;
  tileset.columns = 8;
  tileset.rows = 4;

  engine::renderer::tilemap::TileMetadata stone;
  stone.name = "stone";
  stone.solid = true;
  stone.collision_layer = 0x2u;
  stone.collision_mask = 0x7u;
  stone.collision_shape = engine::renderer::tilemap::TileCollisionShape::kFullBox;
  stone.tint = engine::renderer::draw2d::Color(0.4f, 0.5f, 0.6f, 1.0f);
  stone.has_color = true;
  tileset.SetMetadata(1, stone);

  EXPECT_TRUE(tileset.IsSolid(1));
  EXPECT_FALSE(tileset.IsSolid(0));
  const auto* meta = tileset.TryGetMetadata(1);
  ASSERT_NE(meta, nullptr);
  EXPECT_EQ(meta->name, "stone");
  EXPECT_EQ(meta->collision_layer, 0x2u);

  engine::renderer::draw2d::Color queried;
  EXPECT_TRUE(tileset.GetTileColor(1, &queried));
  EXPECT_FLOAT_EQ(queried.r, 0.4f);

  // Cardinal autotile rule for base tile 10
  engine::renderer::tilemap::AutotileRule rule;
  rule.base_tile = 10;
  rule.default_tile = 20;
  rule.mask_to_tile[engine::renderer::tilemap::AutotileMask::kNone] = 20;
  rule.mask_to_tile[engine::renderer::tilemap::AutotileMask::kEast |
                    engine::renderer::tilemap::AutotileMask::kNorth] = 21;
  rule.mask_to_tile[engine::renderer::tilemap::AutotileMask::kWest |
                    engine::renderer::tilemap::AutotileMask::kNorth] = 22;
  rule.mask_to_tile[engine::renderer::tilemap::AutotileMask::kAll] = 25;
  tileset.SetAutotileRule(10, rule);

  engine::renderer::tilemap::Tilemap map;
  map.Resize(3, 3, -1);
  map.ApplyTileset(tileset);
  EXPECT_FLOAT_EQ(map.tile_size, 16.0f);
  EXPECT_EQ(map.tileset_columns, 8);
  EXPECT_EQ(map.tileset_rows, 4);
  EXPECT_EQ(map.solid_tiles.count(1), 1u);
  EXPECT_EQ(map.tile_colors.count(1), 1u);

  // 2x2 block of base tile 10 at [0..1, 0..1], plus center cross check
  map.SetTile(0, 0, 10);
  map.SetTile(1, 0, 10);
  map.SetTile(0, 1, 10);
  map.SetTile(2, 2, 10);  // Isolated corner -> kNone (20)

  EXPECT_EQ(engine::renderer::tilemap::ComputeCardinalMask(map, 0, 0, 10),
            engine::renderer::tilemap::AutotileMask::kNorth |
                engine::renderer::tilemap::AutotileMask::kEast);
  EXPECT_EQ(engine::renderer::tilemap::ComputeCardinalMask(map, 2, 2, 10),
            engine::renderer::tilemap::AutotileMask::kNone);

  // Snapshot evaluation prevents (0,0) -> 21 from breaking (1,0)'s West neighbor check!
  const std::size_t updated = engine::renderer::tilemap::ApplyAutotiling(&map, tileset);
  EXPECT_EQ(updated, 4u);
  EXPECT_EQ(map.GetTile(0, 0), 21);  // North + East
  EXPECT_EQ(map.GetTile(1, 0), 20);  // West only -> falls back to default_tile 20
  EXPECT_EQ(map.GetTile(0, 1), 20);  // South only -> falls back to default_tile 20
  EXPECT_EQ(map.GetTile(2, 2), 20);  // kNone -> 20
}

TEST(TilesetTest, LoaderParsesLuaStringAndFileWithAssetManagerResolution) {
  TempAssetScope scope("valid");
  const auto atlas_path = scope.dir / "textures/atlas.png";
  {
    std::ofstream tex_stub(atlas_path);
    tex_stub << "stub";
  }
  const auto mock_tex = std::make_shared<MockTexture2D>(128, 64, atlas_path.string());
  engine::assets::AssetManager::RegisterTexture(atlas_path.string(), mock_tex);

  const auto script_path = scope.dir / "tilesets/dungeon.lua";
  {
    std::ofstream lua_file(script_path);
    lua_file << R"lua(
return {
  name = "dungeon",
  texture = "textures/atlas.png",
  tile_size = 16,
  columns = 8,
  rows = 4,
  margin = 1,
  spacing = 2,
  half_texel_inset = true,
  solid_tiles = { 1, 2 },
  tile_colors = {
    [1] = { 0.25, 0.5, 0.75, 1.0 },
    [2] = { r = 0.8, g = 0.2, b = 0.1 },
  },
  tiles = {
    [2] = {
      name = "lava_brick",
      layer = 4,
      mask = 15,
      shape = "custom_box",
      collider = { x = 2, y = 4, w = 12, h = 8 },
    },
    [3] = {
      name = "platform",
      solid = true,
      shape = "one_way_top",
    },
  },
  autotiles = {
    [10] = {
      default_tile = 11,
      masks = {
        [0] = 11,
        [15] = 12,
      },
    },
  },
}
)lua";
  }

  engine::renderer::tilemap::Tileset loaded;
  engine::renderer::tilemap::TilesetLoadOptions opts;
  opts.load_texture = true;
  opts.require_texture = true;
  std::string err;

  ASSERT_TRUE(engine::renderer::tilemap::TilesetLoader::LoadFromFile("tilesets/dungeon.lua",
                                                                     &loaded, &err, opts))
      << err;
  EXPECT_TRUE(err.empty());
  EXPECT_EQ(loaded.name, "dungeon");
  EXPECT_EQ(loaded.texture_path, atlas_path.string());
  EXPECT_EQ(loaded.texture.get(), mock_tex.get());
  EXPECT_EQ(loaded.texture_width, 128u);
  EXPECT_EQ(loaded.texture_height, 64u);
  EXPECT_FLOAT_EQ(loaded.tile_size, 16.0f);
  EXPECT_EQ(loaded.columns, 8);
  EXPECT_EQ(loaded.rows, 4);
  EXPECT_EQ(loaded.margin, 1);
  EXPECT_EQ(loaded.spacing, 2);
  EXPECT_TRUE(loaded.half_texel_inset);
  EXPECT_TRUE(loaded.IsSolid(1));
  EXPECT_TRUE(loaded.IsSolid(2));
  EXPECT_TRUE(loaded.IsSolid(3));

  const auto* meta2 = loaded.TryGetMetadata(2);
  ASSERT_NE(meta2, nullptr);
  EXPECT_EQ(meta2->name, "lava_brick");
  EXPECT_EQ(meta2->collision_layer, 4u);
  EXPECT_EQ(meta2->collision_mask, 15u);
  EXPECT_EQ(meta2->collision_shape, engine::renderer::tilemap::TileCollisionShape::kCustomBox);
  EXPECT_FLOAT_EQ(meta2->collider_offset.x, 2.0f);
  EXPECT_FLOAT_EQ(meta2->collider_offset.y, 4.0f);
  EXPECT_FLOAT_EQ(meta2->collider_size.x, 12.0f);
  EXPECT_FLOAT_EQ(meta2->collider_size.y, 8.0f);

  EXPECT_EQ(loaded.ResolveAutotile(10, engine::renderer::tilemap::AutotileMask::kAll), 12);
  EXPECT_EQ(loaded.ResolveAutotile(10, engine::renderer::tilemap::AutotileMask::kNorth), 11);

  // Also test global `tileset = { ... }` form via LoadFromString
  engine::renderer::tilemap::Tileset global_form;
  opts.load_texture = false;
  opts.require_texture = false;
  ASSERT_TRUE(engine::renderer::tilemap::TilesetLoader::LoadFromString(R"lua(
    tileset = {
      name = "overworld",
      tile_width = 32,
      tile_height = 24,
      columns = 4,
      rows = 2,
    }
  )lua",
                                                                       &global_form, &err, opts))
      << err;
  EXPECT_EQ(global_form.name, "overworld");
  EXPECT_FLOAT_EQ(global_form.tile_width, 32.0f);
  EXPECT_FLOAT_EQ(global_form.tile_height, 24.0f);
  EXPECT_EQ(global_form.GetTileCount(), 8);
}

TEST(TilesetTest, LoaderFailureSafetyPreservesDestinationWithoutPartialMutation) {
  engine::renderer::tilemap::Tileset sentinel;
  sentinel.name = "keep_me";
  sentinel.tile_size = 24.0f;
  sentinel.columns = 5;
  sentinel.rows = 6;

  std::string err;

  // 1. Missing file
  EXPECT_FALSE(engine::renderer::tilemap::TilesetLoader::LoadFromFile("does_not_exist_12345.lua",
                                                                      &sentinel, &err));
  EXPECT_FALSE(err.empty());
  EXPECT_EQ(sentinel.name, "keep_me");
  EXPECT_EQ(sentinel.columns, 5);

  // 2. Syntax error
  err.clear();
  EXPECT_FALSE(engine::renderer::tilemap::TilesetLoader::LoadFromString("return { columns = }",
                                                                        &sentinel, &err));
  EXPECT_FALSE(err.empty());
  EXPECT_EQ(sentinel.name, "keep_me");

  // 3. Runtime error
  err.clear();
  EXPECT_FALSE(
      engine::renderer::tilemap::TilesetLoader::LoadFromString("error('boom')", &sentinel, &err));
  EXPECT_FALSE(err.empty());
  EXPECT_EQ(sentinel.name, "keep_me");

  // 4. Sandbox blocks io/os
  err.clear();
  EXPECT_FALSE(engine::renderer::tilemap::TilesetLoader::LoadFromString("return os.getenv('HOME')",
                                                                        &sentinel, &err));
  EXPECT_FALSE(err.empty());
  EXPECT_EQ(sentinel.name, "keep_me");

  // 5. Invalid dimension / malformed autotile mask
  err.clear();
  EXPECT_FALSE(engine::renderer::tilemap::TilesetLoader::LoadFromString(
      "return { columns = 0, rows = 2 }", &sentinel, &err));
  EXPECT_FALSE(err.empty());
  EXPECT_EQ(sentinel.name, "keep_me");

  err.clear();
  EXPECT_FALSE(engine::renderer::tilemap::TilesetLoader::LoadFromString(
      "return { autotiles = { [1] = { masks = { [99] = 2 } } } }", &sentinel, &err));
  EXPECT_FALSE(err.empty());
  EXPECT_EQ(sentinel.name, "keep_me");

  // 6. require_texture=true fails cleanly without mutating destination
  err.clear();
  engine::renderer::tilemap::TilesetLoadOptions strict_opts;
  strict_opts.load_texture = true;
  strict_opts.require_texture = true;
  EXPECT_FALSE(engine::renderer::tilemap::TilesetLoader::LoadFromString(
      "return { name = 'partial', texture = 'missing_tex_987.png', columns = 2, rows = 2 }",
      &sentinel, &err, strict_opts));
  EXPECT_FALSE(err.empty());
  EXPECT_EQ(sentinel.name, "keep_me");
  EXPECT_FLOAT_EQ(sentinel.tile_size, 24.0f);
  EXPECT_EQ(sentinel.columns, 5);
}

TEST(TilesetTest, TileFlagsLuaParsingMultiLayerAndFlagAwareColliderBaking) {
  engine::renderer::tilemap::Tileset tileset;
  engine::renderer::tilemap::TilesetLoadOptions opts;
  opts.load_texture = false;
  std::string err;

  ASSERT_TRUE(engine::renderer::tilemap::TilesetLoader::LoadFromString(R"lua(
return {
  name = "flagged",
  tile_size = 16,
  columns = 4,
  rows = 2,
  tiles = {
    [1] = { name = "wall", flags = { "solid" }, shape = "full_box" },
    [2] = { name = "ledge", flags = { "one_way" }, shape = "one_way_top", layer = 8, mask = 3 },
    [3] = {
      name = "spikes",
      flags = { "hazard", "trigger" },
      shape = "custom_box",
      collider = { x = 2, y = 0, w = 12, h = 6 },
    },
    [4] = { name = "shrub", flags = { "climbable" }, shape = "none" },
  },
}
)lua",
                                                                       &tileset, &err, opts))
      << err;

  EXPECT_TRUE(tileset.IsSolid(1));
  EXPECT_FALSE(tileset.IsSolid(2));
  ASSERT_NE(tileset.TryGetMetadata(3), nullptr);
  EXPECT_EQ(tileset.TryGetMetadata(3)->flags,
            engine::renderer::tilemap::TileFlagBits::kHazard |
                engine::renderer::tilemap::TileFlagBits::kTrigger);

  engine::renderer::tilemap::Tilemap map;
  map.tile_size = 16.0f;
  map.Resize(4, 2, -1);
  map.ApplyTileset(tileset);
  EXPECT_EQ(map.GetTileFlags(2), engine::renderer::tilemap::TileFlagBits::kOneWay);

  const std::size_t ground = map.AddLayer("ground", 0.0f, true);
  const std::size_t decor = map.AddLayer("canopy", 5.0f, false);
  const std::size_t triggers = map.AddLayer("hazards", 2.0f, true);

  // Adjacent cells with differing flags (1=solid, 2=one_way) must NOT merge into one box
  map.SetLayerTile(ground, 0, 0, 1);
  map.SetLayerTile(ground, 1, 0, 1);
  map.SetLayerTile(ground, 2, 0, 2);
  map.SetLayerTile(ground, 3, 0, 2);

  // Non-collidable decor layer with solid tile ID must be skipped by collider baking
  map.SetLayerTile(decor, 0, 1, 1);

  // Custom-box trigger spikes emit individual custom-sized trigger boxes
  map.SetLayerTile(triggers, 1, 1, 3);
  map.SetLayerTile(triggers, 2, 1, 3);

  // Resize preserves layer count and updates layer grid sizes
  EXPECT_EQ(map.GetLayerTile(ground, 0, 0), 1);

  const auto rects = engine::renderer::tilemap::BakeTilemapColliders(map);
  ASSERT_EQ(rects.size(), 4u);

  // Rect 0: ground tiles (0,0)-(1,0) solid merged (32x16)
  EXPECT_FLOAT_EQ(rects[0].x, 0.0f);
  EXPECT_FLOAT_EQ(rects[0].width, 32.0f);
  EXPECT_EQ(rects[0].flags, engine::renderer::tilemap::TileFlagBits::kSolid);
  EXPECT_FALSE(rects[0].is_trigger);

  // Rect 1: ground tiles (2,0)-(3,0) one-way merged (32x16) on custom layer/mask
  EXPECT_FLOAT_EQ(rects[1].x, 32.0f);
  EXPECT_FLOAT_EQ(rects[1].width, 32.0f);
  EXPECT_EQ(rects[1].collision_layer, 8u);
  EXPECT_EQ(rects[1].collision_mask, 3u);
  EXPECT_EQ(rects[1].collision_shape, engine::renderer::tilemap::TileCollisionShape::kOneWayTop);
  EXPECT_FALSE(rects[1].is_trigger);

  // Rects 2 & 3: trigger custom boxes (not merged, custom offset/size)
  EXPECT_FLOAT_EQ(rects[2].x, 18.0f);
  EXPECT_FLOAT_EQ(rects[2].y, 16.0f);
  EXPECT_FLOAT_EQ(rects[2].width, 12.0f);
  EXPECT_FLOAT_EQ(rects[2].height, 6.0f);
  EXPECT_TRUE(rects[2].is_trigger);
  EXPECT_FLOAT_EQ(rects[3].x, 34.0f);
  EXPECT_TRUE(rects[3].is_trigger);

  map.Resize(6, 3, -1);
  ASSERT_NE(map.GetLayer(ground), nullptr);
  EXPECT_EQ(map.GetLayer(ground)->tiles.size(), 18u);
}

TEST(TilesetTest, TopToBottomRowsFlipsUvVerticallyAndLoadsFromLua) {
  engine::renderer::tilemap::Tileset tileset;
  tileset.columns = 4;
  tileset.rows = 3;
  tileset.tile_width = 16.0f;
  tileset.tile_height = 16.0f;
  tileset.top_to_bottom_rows = true;

  engine::math::Vector2 uv_min;
  engine::math::Vector2 uv_max;
  ASSERT_TRUE(tileset.ComputeTileUV(1, 0, &uv_min, &uv_max));
  EXPECT_FLOAT_EQ(uv_min.x, 1.0f / 4.0f);
  EXPECT_FLOAT_EQ(uv_max.x, 2.0f / 4.0f);
  EXPECT_FLOAT_EQ(uv_min.y, 2.0f / 3.0f);
  EXPECT_FLOAT_EQ(uv_max.y, 1.0f);

  ASSERT_TRUE(tileset.ComputeTileUV(1, 2, &uv_min, &uv_max));
  EXPECT_FLOAT_EQ(uv_min.y, 0.0f);
  EXPECT_FLOAT_EQ(uv_max.y, 1.0f / 3.0f);

  engine::renderer::tilemap::Tileset loaded;
  std::string err;
  engine::renderer::tilemap::TilesetLoadOptions opts;
  opts.load_texture = false;
  ASSERT_TRUE(engine::renderer::tilemap::TilesetLoader::LoadFromString(
      "return { columns = 4, rows = 3, tile_size = 16, top_to_bottom_rows = true }", &loaded, &err,
      opts))
      << err;
  EXPECT_TRUE(loaded.top_to_bottom_rows);
}
