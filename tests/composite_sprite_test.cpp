#include "engine/renderer/sprites/composite_sprite.h"

#include "engine/ecs/composite_sprite_component.h"
#include "engine/renderer/sprites/composite_sprite_renderer.h"
#include "engine/renderer/sprites/socket_rig.h"
#include "engine/renderer/sprites/visual_catalog.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

namespace {

const char* kValidSocketsJson = R"({
  "schema_version": 1,
  "rig_id": "unit_rig",
  "frame_size_px": [48, 48],
  "foot_pivot_px": [24, 42],
  "sheet_cols": 8,
  "sheet_rows": 4,
  "directions": ["SE", "SW", "NW", "NE"],
  "layers": ["back_cloak", "body", "armor", "weapon", "shield"],
  "sockets": ["main_hand", "off_hand"],
  "draw_order": {
    "SE": ["back_cloak", "body", "armor", "off_hand_dummy"],
    "SW": ["back_cloak", "body", "armor", "shield", "weapon"],
    "NW": ["weapon", "shield", "body", "armor", "back_cloak"],
    "NE": ["shield", "weapon", "body", "armor", "back_cloak"]
  },
  "clips": [
    {
      "name": "idle",
      "start_col": 0,
      "frame_count": 4,
      "fps": 8.0,
      "loop": true,
      "events": [{"frame": 2, "event": "blink"}]
    },
    {
      "name": "swing",
      "start_col": 4,
      "frame_count": 4,
      "fps": 12.0,
      "loop": false,
      "events": [{"frame": 1, "event": "hit_window"}]
    }
  ],
  "poses": {
    "swing": {
      "SW": {
        "1": {
          "main_hand": {"pos": [30, 26], "rot": -25.0, "z_bias": 42, "visible": true},
          "off_hand": {"pos": [16, 30], "rot": 15.0, "z_bias": -42, "visible": true}
        }
      },
      "NW": {
        "1": {
          "main_hand": {"pos": [18, 28], "rot": 30.0, "z_bias": 0, "visible": true}
        }
      }
    }
  }
})";

std::string FixedSocketsJson() {
  std::string s = kValidSocketsJson;
  const std::string bad = R"("off_hand_dummy")";
  const std::size_t pos = s.find(bad);
  if (pos != std::string::npos) {
    s.replace(pos, bad.size(), R"("shield", "weapon")");
  }
  return s;
}

const char* kValidAtlasJson = R"({
  "schema_version": 1,
  "texture_path": "packed/unit_atlas.png",
  "texture_width": 512,
  "texture_height": 256,
  "flip_uv_y": true,
  "regions": {
    "unit_body_sheet": {
      "px": [0, 0, 384, 192],
      "uv_min": [0.0, 0.25],
      "uv_max": [0.75, 1.0],
      "pivot": [0.5, 0.125],
      "is_sheet": true,
      "cols": 8,
      "rows": 4,
      "cell_size_px": [48, 48]
    },
    "iron_blade": {
      "px": [385, 0, 16, 32],
      "uv_min": [0.751953, 0.875],
      "uv_max": [0.783203, 1.0],
      "pivot": [0.25, 0.25],
      "is_sheet": false
    }
  }
})";

const char* kValidCatalogJson = R"({
  "schema_version": 1,
  "visuals": [
    {
      "visual_id": "base_body",
      "rig_id": "unit_rig",
      "mode": "synced_sheet",
      "layer": "body",
      "region_id": "unit_body_sheet",
      "palette_id": 2
    },
    {
      "visual_id": "iron_blade_item",
      "rig_id": "unit_rig",
      "mode": "socket_sprite",
      "layer": "weapon",
      "socket": "main_hand",
      "region_id": "iron_blade",
      "palette_id": 3,
      "z_bias": 2
    }
  ]
})";

}  // namespace

TEST(CompositeSpriteTest, RigLoaderConvertsCoordinatesClampsZBiasAndRejectsBadManifests) {
  engine::renderer::sprites::RigRegistry rigs;
  std::string err;

  // Reject unknown layer in draw_order
  EXPECT_FALSE(rigs.LoadSocketsJson(kValidSocketsJson, nullptr, &err));
  EXPECT_NE(err.find("off_hand_dummy"), std::string::npos);

  // Load valid manifest
  std::uint16_t rig_id = engine::renderer::sprites::kInvalidRigId;
  err.clear();
  ASSERT_TRUE(rigs.LoadSocketsJson(FixedSocketsJson(), &rig_id, &err)) << err;
  EXPECT_NE(rig_id, engine::renderer::sprites::kInvalidRigId);

  const auto* rig = rigs.GetRig(rig_id);
  ASSERT_NE(rig, nullptr);
  EXPECT_EQ(rig->name, "unit_rig");
  EXPECT_FLOAT_EQ(rig->foot_pivot_norm_gl.x, 0.5f);
  EXPECT_NEAR(rig->foot_pivot_norm_gl.y, 1.0f - (42.0f / 48.0f), 1e-5f);

  std::uint16_t swing_id = 0;
  std::uint16_t sw_idx = 0;
  ASSERT_TRUE(rig->TryFindClipId("swing", &swing_id));
  ASSERT_TRUE(rig->TryFindDirectionIndex("SW", &sw_idx));
  const std::uint16_t mh_id = rig->TryFindSocketId("main_hand");
  const std::uint16_t oh_id = rig->TryFindSocketId("off_hand");
  ASSERT_NE(mh_id, engine::renderer::sprites::kInvalidSocketId);
  ASSERT_NE(oh_id, engine::renderer::sprites::kInvalidSocketId);

  // Top-left (30, 26) relative to foot (24, 42) -> OpenGL Y-up offset (+6, +16)
  const auto& mh_pose = rig->GetPose(swing_id, sw_idx, 1, mh_id);
  EXPECT_TRUE(mh_pose.visible);
  EXPECT_FLOAT_EQ(mh_pose.offset_px.x, 6.0f);
  EXPECT_FLOAT_EQ(mh_pose.offset_px.y, 16.0f);
  EXPECT_FLOAT_EQ(mh_pose.rotation_deg, -25.0f);
  EXPECT_EQ(mh_pose.z_bias, engine::renderer::sprites::kMaxZBias);

  const auto& oh_pose = rig->GetPose(swing_id, sw_idx, 1, oh_id);
  EXPECT_EQ(oh_pose.z_bias, engine::renderer::sprites::kMinZBias);

  // Reject out-of-bounds clip columns
  std::string bad_clip = FixedSocketsJson();
  bad_clip.replace(bad_clip.find("\"start_col\": 4"), std::string("\"start_col\": 4").size(),
                   "\"start_col\": 6");
  EXPECT_FALSE(rigs.LoadSocketsJson(bad_clip, nullptr, &err));

  // Reject mismatched sheet_rows vs directions
  std::string bad_rows = FixedSocketsJson();
  bad_rows.replace(bad_rows.find("\"sheet_rows\": 4"), std::string("\"sheet_rows\": 4").size(),
                   "\"sheet_rows\": 3");
  EXPECT_FALSE(rigs.LoadSocketsJson(bad_rows, nullptr, &err));
}

TEST(CompositeSpriteTest, VisualCatalogEquipUnequipAndMalformedRejection) {
  engine::renderer::sprites::RigRegistry rigs;
  std::uint16_t rig_id = 0;
  std::string err;
  ASSERT_TRUE(rigs.LoadSocketsJson(FixedSocketsJson(), &rig_id, &err)) << err;

  engine::renderer::sprites::VisualCatalog catalog;
  ASSERT_TRUE(catalog.LoadAtlasJson(kValidAtlasJson, "", &err)) << err;
  ASSERT_TRUE(catalog.LoadCatalogJson(kValidCatalogJson, &err, &rigs)) << err;

  engine::renderer::sprites::CompositeSprite sprite;
  sprite.rig_id = rig_id;

  ASSERT_TRUE(engine::renderer::sprites::EquipVisualByName(&sprite, rigs, catalog, "base_body"));
  ASSERT_TRUE(engine::renderer::sprites::EquipVisualByName(&sprite, rigs, catalog,
                                                           "iron_blade_item", 7, -3));

  const auto* rig = rigs.GetRig(rig_id);
  const std::uint8_t body_idx = rig->TryFindLayerIndex("body");
  const std::uint8_t weapon_idx = rig->TryFindLayerIndex("weapon");
  EXPECT_EQ(sprite.layers[body_idx].mode, engine::renderer::sprites::SlotBindingMode::kSyncedSheet);
  EXPECT_EQ(sprite.layers[body_idx].palette_id, 2u);
  EXPECT_EQ(sprite.layers[weapon_idx].mode,
            engine::renderer::sprites::SlotBindingMode::kSocketSprite);
  EXPECT_EQ(sprite.layers[weapon_idx].palette_id, 7u);
  EXPECT_EQ(sprite.layers[weapon_idx].z_bias, -3);

  ASSERT_TRUE(engine::renderer::sprites::UnequipLayerByName(&sprite, rigs, "weapon"));
  EXPECT_EQ(sprite.layers[weapon_idx].mode, engine::renderer::sprites::SlotBindingMode::kEmpty);

  // Unknown region_id / missing rig_id rejected cleanly
  engine::renderer::sprites::VisualCatalog bad_catalog;
  ASSERT_TRUE(bad_catalog.LoadAtlasJson(kValidAtlasJson, "", &err)) << err;
  const char* unknown_rig_cat = R"({
    "visuals": [{
      "visual_id": "v1", "rig_id": "missing_rig", "mode": "synced_sheet",
      "layer": "body", "region_id": "unit_body_sheet"
    }]
  })";
  EXPECT_FALSE(bad_catalog.LoadCatalogJson(unknown_rig_cat, &err, &rigs));
}

TEST(CompositeSpriteTest, AdvanceAnimationLoopingOneShotAndEvents) {
  engine::renderer::sprites::RigRegistry rigs;
  std::uint16_t rig_id = 0;
  std::string err;
  ASSERT_TRUE(rigs.LoadSocketsJson(FixedSocketsJson(), &rig_id, &err)) << err;

  engine::renderer::sprites::CompositeSprite sprite;
  sprite.rig_id = rig_id;

  std::vector<engine::renderer::sprites::CompositeAnimEvent> events;
  events.reserve(8);
  const std::size_t initial_cap = events.capacity();

  // Idle: 4 frames @ 8 fps -> 0.125s/frame, event "blink" at frame 2
  ASSERT_TRUE(engine::renderer::sprites::SetAnimationByName(&sprite, rigs, "idle"));
  engine::renderer::sprites::AdvanceCompositeAnimation(&sprite, rigs, 0.26f, &events);
  EXPECT_EQ(sprite.frame_index, 2u);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_STREQ(events[0].event_name, "blink");

  // Wrap around end of loop
  engine::renderer::sprites::AdvanceCompositeAnimation(&sprite, rigs, 0.25f, &events);
  EXPECT_EQ(sprite.frame_index, 0u);
  EXPECT_FALSE(sprite.finished);

  // One-shot swing: 4 frames @ 12 fps -> frame_dur = 1/12s, event "hit_window" at frame 1
  ASSERT_TRUE(engine::renderer::sprites::SetAnimationByName(&sprite, rigs, "swing"));
  engine::renderer::sprites::AdvanceCompositeAnimation(&sprite, rigs, 0.10f, &events);
  EXPECT_EQ(sprite.frame_index, 1u);
  ASSERT_EQ(events.size(), 1u);
  EXPECT_STREQ(events[0].event_name, "hit_window");

  engine::renderer::sprites::AdvanceCompositeAnimation(&sprite, rigs, 1.0f, &events);
  EXPECT_EQ(sprite.frame_index, 3u);
  EXPECT_TRUE(sprite.finished);
  EXPECT_EQ(events.capacity(), initial_cap);
}

TEST(CompositeSpriteTest, DrawOrderZBiasMirrorXDepthSeparationAndZeroAllocReuse) {
  engine::renderer::sprites::RigRegistry rigs;
  std::uint16_t rig_id = 0;
  std::string err;
  ASSERT_TRUE(rigs.LoadSocketsJson(FixedSocketsJson(), &rig_id, &err)) << err;

  engine::renderer::sprites::VisualCatalog catalog;
  ASSERT_TRUE(catalog.LoadAtlasJson(kValidAtlasJson, "", &err)) << err;
  ASSERT_TRUE(catalog.LoadCatalogJson(kValidCatalogJson, &err, &rigs)) << err;

  const auto* rig = rigs.GetRig(rig_id);
  std::uint16_t sw_idx = 0;
  std::uint16_t nw_idx = 0;
  ASSERT_TRUE(rig->TryFindDirectionIndex("SW", &sw_idx));
  ASSERT_TRUE(rig->TryFindDirectionIndex("NW", &nw_idx));
  const std::uint8_t body_idx = rig->TryFindLayerIndex("body");
  const std::uint8_t weapon_idx = rig->TryFindLayerIndex("weapon");

  engine::renderer::sprites::CompositeSprite sprite;
  sprite.rig_id = rig_id;
  ASSERT_TRUE(engine::renderer::sprites::EquipVisualByName(&sprite, rigs, catalog, "base_body"));
  ASSERT_TRUE(
      engine::renderer::sprites::EquipVisualByName(&sprite, rigs, catalog, "iron_blade_item"));
  ASSERT_TRUE(engine::renderer::sprites::SetAnimationByName(&sprite, rigs, "swing"));
  sprite.frame_index = 1;
  sprite.facing_idx = sw_idx;

  std::vector<engine::renderer::sprites::CompositeQuad> quads;
  quads.reserve(32);
  const std::size_t reserved_cap = quads.capacity();

  // SW draws body (order_slot=1) before weapon (order_slot=4, +z_bias=2)
  const std::size_t count_sw = engine::renderer::sprites::BuildCompositeDrawList(
      sprite, rigs, catalog, {100.0f, 200.0f}, -200.0f, 1.0f, &quads);
  ASSERT_EQ(count_sw, 2u);
  EXPECT_EQ(quads[0].layer_index, body_idx);
  EXPECT_EQ(quads[1].layer_index, weapon_idx);
  EXPECT_EQ(quads[1].palette_id, 3u);
  EXPECT_FLOAT_EQ(quads[1].position.x, 106.0f);
  EXPECT_FLOAT_EQ(quads[1].position.y, 216.0f);
  EXPECT_FLOAT_EQ(quads[1].pivot.x, 0.25f);
  EXPECT_NEAR(quads[1].rotation_radians, -25.0f * (3.14159265f / 180.0f), 1e-4f);

  // NW draws weapon (order_slot=0) behind body (order_slot=2)
  sprite.facing_idx = nw_idx;
  sprite.layers[weapon_idx].z_bias = 0;
  quads.clear();
  ASSERT_EQ(engine::renderer::sprites::BuildCompositeDrawList(
                sprite, rigs, catalog, {100.0f, 200.0f}, -200.0f, 1.0f, &quads),
            2u);
  EXPECT_EQ(quads[0].layer_index, weapon_idx);
  EXPECT_EQ(quads[1].layer_index, body_idx);

  // Positive z_bias override (+4 -> +12 sub-layer shift) lifts weapon in front of body even in NW
  sprite.layers[weapon_idx].z_bias = 4;
  quads.clear();
  ASSERT_EQ(engine::renderer::sprites::BuildCompositeDrawList(
                sprite, rigs, catalog, {100.0f, 200.0f}, -200.0f, 1.0f, &quads),
            2u);
  EXPECT_EQ(quads[0].layer_index, body_idx);
  EXPECT_EQ(quads[1].layer_index, weapon_idx);

  // Switch back to SW for mirror_x and atomic depth checks
  sprite.facing_idx = sw_idx;
  sprite.layers[weapon_idx].z_bias = 2;
  sprite.mirror_x = true;
  quads.clear();
  ASSERT_EQ(engine::renderer::sprites::BuildCompositeDrawList(
                sprite, rigs, catalog, {100.0f, 200.0f}, -200.0f, 2.0f, &quads),
            2u);
  EXPECT_FLOAT_EQ(quads[1].position.x, 100.0f - 12.0f);
  EXPECT_FLOAT_EQ(quads[1].position.y, 200.0f + 32.0f);
  EXPECT_FLOAT_EQ(quads[1].pivot.x, 0.75f);
  EXPECT_TRUE(quads[1].flip_x);
  EXPECT_NEAR(quads[1].rotation_radians, 25.0f * (3.14159265f / 180.0f), 1e-4f);

  // Gameplay socket query mirrors cleanly
  const auto sock_mirrored = engine::renderer::sprites::QuerySocketTransformByName(
      sprite, rigs, "main_hand", {100.0f, 200.0f}, 2.0f);
  EXPECT_TRUE(sock_mirrored.visible);
  EXPECT_FLOAT_EQ(sock_mirrored.position.x, 88.0f);
  EXPECT_FLOAT_EQ(sock_mirrored.position.y, 232.0f);
  EXPECT_FLOAT_EQ(sock_mirrored.rotation_deg, 205.0f);

  // Atomic 64-bit depth separation between two overlapping sprites (depth -205 vs -200)
  quads.clear();
  sprite.mirror_x = false;
  engine::renderer::sprites::BuildCompositeDrawList(sprite, rigs, catalog, {100.0f, 205.0f},
                                                    -205.0f, 1.0f, &quads);
  engine::renderer::sprites::BuildCompositeDrawList(sprite, rigs, catalog, {100.0f, 200.0f},
                                                    -200.0f, 1.0f, &quads);
  std::stable_sort(quads.begin(), quads.end(),
                   [](const auto& a, const auto& b) { return a.sort_key < b.sort_key; });
  ASSERT_EQ(quads.size(), 4u);
  EXPECT_LT(quads[0].sort_key, quads[1].sort_key);
  EXPECT_LT(quads[1].sort_key, quads[2].sort_key);
  EXPECT_LT(quads[2].sort_key, quads[3].sort_key);
  // Both quads of further sprite (-205) draw strictly before both quads of closer sprite (-200)
  EXPECT_FLOAT_EQ(quads[1].position.y, 221.0f);
  EXPECT_FLOAT_EQ(quads[2].position.y, 200.0f);

  // Zero heap allocation after warm-up
  EXPECT_EQ(quads.capacity(), reserved_cap);
}

TEST(CompositeSpriteTest, OptionalEcsAdapterForwardsCleanly) {
  engine::renderer::sprites::RigRegistry rigs;
  std::uint16_t rig_id = 0;
  std::string err;
  ASSERT_TRUE(rigs.LoadSocketsJson(FixedSocketsJson(), &rig_id, &err)) << err;

  engine::renderer::sprites::VisualCatalog catalog;
  ASSERT_TRUE(catalog.LoadAtlasJson(kValidAtlasJson, "", &err)) << err;
  ASSERT_TRUE(catalog.LoadCatalogJson(kValidCatalogJson, &err, &rigs)) << err;

  engine::ecs::Registry reg;
  const auto e = reg.CreateEntity();
  reg.AddComponent<engine::ecs::Transform2DComponent>(e, engine::math::Vector2(50.0f, 80.0f));
  auto& comp = reg.AddComponent<engine::ecs::CompositeSpriteComponent>(e);
  comp.sprite.rig_id = rig_id;
  ASSERT_TRUE(
      engine::renderer::sprites::EquipVisualByName(&comp.sprite, rigs, catalog, "base_body"));

  engine::ecs::CompositeSpriteSystem::Update(reg, rigs, 0.25f);
  EXPECT_EQ(comp.sprite.frame_index, 2u);

  std::vector<engine::renderer::sprites::CompositeQuad> quads;
  engine::ecs::CompositeSpriteSystem::BuildDrawList(reg, rigs, catalog, &quads);
  ASSERT_EQ(quads.size(), 1u);
  EXPECT_FLOAT_EQ(quads[0].position.x, 50.0f);
  EXPECT_FLOAT_EQ(quads[0].position.y, 80.0f);
}

TEST(CompositeSpriteTest, EndToEndPipelineCliToCppRuntime) {
  std::filesystem::path cli_script;
  for (const char* candidate :
       {"tools/sprite_pipeline/sprite_pack.py", "../tools/sprite_pipeline/sprite_pack.py",
        "../../tools/sprite_pipeline/sprite_pack.py"}) {
    if (std::filesystem::exists(candidate)) {
      cli_script = std::filesystem::canonical(candidate);
      break;
    }
  }
  ASSERT_FALSE(cli_script.empty()) << "Unable to locate tools/sprite_pipeline/sprite_pack.py";

  if (std::system("python3 -c \"import PIL\" >/dev/null 2>&1") != 0) {
    GTEST_SKIP() << "Python3 Pillow unavailable in environment.";
  }

  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const std::filesystem::path tmp_root =
      std::filesystem::temp_directory_path() / ("age_e2e_sprite_" + std::to_string(stamp));
  const std::filesystem::path proj_dir = tmp_root / "hero_proj";
  std::filesystem::create_directories(tmp_root);

  auto run_cmd = [](const std::string& cmd) -> int { return std::system(cmd.c_str()); };

  // 1. init-rig
  ASSERT_EQ(
      run_cmd("python3 \"" + cli_script.string() +
              "\" init-rig --preset iso-4way --cell 48x48 --cols 4 --rig-id iso_hero --out \"" +
              proj_dir.string() + "\" >/dev/null"),
      0);

  // 2. Synthesize messy scattered body sheet, uncropped sword PNG, and painted socket markers
  const std::filesystem::path gen_script = tmp_root / "gen_assets.py";
  {
    std::ofstream out(gen_script);
    out << "from PIL import Image, ImageDraw\n"
           "from pathlib import Path\n"
           "root = Path(r'"
        << tmp_root.string() << "')\n"
        << "proj = Path(r'" << proj_dir.string() << "')\n"
        << "# Messy scattered 4x4 sheet with #FF00FF chroma background\n"
           "body = Image.new('RGBA', (260, 260), (255, 0, 255, 255))\n"
           "bd = ImageDraw.Draw(body)\n"
           "for r in range(4):\n"
           "  for c in range(4):\n"
           "    x0 = 10 + c * 58 + (r * 5)\n"
           "    y0 = 12 + r * 58\n"
           "    bd.rectangle([x0, y0, x0 + 18, y0 + 28], fill=(80 + c * 20, 120, 190, 255))\n"
           "body.save(root / 'messy_body.png')\n"
           "# Uncropped weapon 24x32 with transparent margin; blade 10x20 at [6..16, 4..24]\n"
           "sword = Image.new('RGBA', (24, 32), (0, 0, 0, 0))\n"
           "ImageDraw.Draw(sword).rectangle([6, 4, 15, 23], fill=(210, 220, 240, 255))\n"
           "sword.save(root / 'sword.png')\n"
           "# Paint main_hand (#FF00FF anchor, #00FFFF tip) on iso_hero_sockets_template.png\n"
           "# dir SW = row 1, idle frame 1 = col 1 -> cell origin (48, 48)\n"
           "# Local (30, 26) anchor, (30, 14) tip -> +90 deg CCW\n"
           "sock = Image.open(proj / 'iso_hero_sockets_template.png').convert('RGBA')\n"
           "sock.putpixel((48 + 30, 48 + 26), (255, 0, 255, 255))\n"
           "sock.putpixel((48 + 30, 48 + 14), (0, 255, 255, 255))\n"
           "sock.save(proj / 'iso_hero_sockets_template.png')\n";
  }
  ASSERT_EQ(run_cmd("python3 \"" + gen_script.string() + "\""), 0);

  // 3. preview -> equip body -> equip sword -> build
  ASSERT_EQ(run_cmd("python3 \"" + cli_script.string() + "\" preview \"" +
                    (tmp_root / "messy_body.png").string() + "\" --rig-config \"" +
                    (proj_dir / "rig_config.json").string() + "\" --remove-bg auto --out \"" +
                    (tmp_root / "preview.png").string() + "\" >/dev/null"),
            0);
  ASSERT_TRUE(std::filesystem::exists(tmp_root / "preview.png"));

  ASSERT_EQ(run_cmd("python3 \"" + cli_script.string() + "\" equip \"" +
                    (tmp_root / "messy_body.png").string() + "\" --recipe \"" +
                    (proj_dir / "sprite_pack.json").string() +
                    "\" --visual-id hero_body --layer body --kind synced_sheet --mode islands "
                    "--remove-bg auto --palette 4 >/dev/null"),
            0);
  ASSERT_EQ(run_cmd("python3 \"" + cli_script.string() + "\" equip \"" +
                    (tmp_root / "sword.png").string() + "\" --recipe \"" +
                    (proj_dir / "sprite_pack.json").string() +
                    "\" --visual-id hero_sword --layer main_hand --kind socket_sprite --socket "
                    "main_hand --mode single --grip-px 8,20 --z-bias 2 >/dev/null"),
            0);
  ASSERT_EQ(run_cmd("python3 \"" + cli_script.string() + "\" build \"" +
                    (proj_dir / "sprite_pack.json").string() + "\" >/dev/null"),
            0);

  // 4. Load emitted files into standalone non-ECS C++ runtime
  engine::renderer::sprites::RigRegistry rigs;
  std::uint16_t rig_id = 0;
  std::string err;
  ASSERT_TRUE(
      rigs.LoadSocketsFile((proj_dir / "packed/iso_hero.sockets.json").string(), &rig_id, &err))
      << err;

  engine::renderer::sprites::VisualCatalog catalog;
  ASSERT_TRUE(catalog.LoadAtlasFile((proj_dir / "packed/iso_hero_atlas.atlas.json").string(), &err))
      << err;
  ASSERT_TRUE(
      catalog.LoadCatalogFile((proj_dir / "packed/visual_catalog.json").string(), &err, &rigs))
      << err;

  engine::renderer::sprites::CompositeSprite hero;
  hero.rig_id = rig_id;
  ASSERT_TRUE(engine::renderer::sprites::EquipVisualByName(&hero, rigs, catalog, "hero_body"));
  ASSERT_TRUE(engine::renderer::sprites::EquipVisualByName(&hero, rigs, catalog, "hero_sword"));
  ASSERT_TRUE(engine::renderer::sprites::SetAnimationByName(&hero, rigs, "idle"));

  const auto* rig = rigs.GetRig(rig_id);
  ASSERT_NE(rig, nullptr);
  ASSERT_TRUE(rig->TryFindDirectionIndex("SW", &hero.facing_idx));

  // Advance 1 frame @ 6 fps
  engine::renderer::sprites::AdvanceCompositeAnimation(&hero, rigs, (1.0f / 6.0f) + 0.01f);
  EXPECT_EQ(hero.frame_index, 1u);

  std::vector<engine::renderer::sprites::CompositeQuad> quads;
  ASSERT_EQ(engine::renderer::sprites::BuildCompositeDrawList(hero, rigs, catalog, {200.0f, 150.0f},
                                                              -150.0f, 1.0f, &quads),
            2u);
  EXPECT_EQ(quads[0].palette_id, 4u);
  EXPECT_EQ(quads[1].palette_id, 0u);
  EXPECT_LT(quads[0].sort_key, quads[1].sort_key);

  // Body UV falls cleanly inside hero_body atlas region for (col=1, row=1)
  const auto* body_reg = catalog.FindRegionByName("hero_body");
  ASSERT_NE(body_reg, nullptr);
  EXPECT_GE(quads[0].uv_min.x, body_reg->uv_min.x);
  EXPECT_LE(quads[0].uv_max.x, body_reg->uv_max.x);
  EXPECT_FLOAT_EQ(quads[0].size.x, 48.0f);
  EXPECT_FLOAT_EQ(quads[0].size.y, 48.0f);

  // Sword centroid of pixel (30,26) is (30.5, 26.5); relative to foot (24,42) -> (+6.5, +15.5)
  EXPECT_NEAR(quads[1].position.x, 206.5f, 0.01f);
  EXPECT_NEAR(quads[1].position.y, 165.5f, 0.01f);
  EXPECT_NEAR(quads[1].rotation_radians, 3.14159265f * 0.5f, 0.02f);
  EXPECT_FLOAT_EQ(quads[1].size.x, 10.0f);
  EXPECT_FLOAT_EQ(quads[1].size.y, 20.0f);

  std::error_code ec;
  std::filesystem::remove_all(tmp_root, ec);
}
