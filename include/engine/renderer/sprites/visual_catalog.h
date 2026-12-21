#ifndef ENGINE_RENDERER_SPRITES_VISUAL_CATALOG_H_
#define ENGINE_RENDERER_SPRITES_VISUAL_CATALOG_H_

#include "engine/math/vector2.h"
#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/hal/texture.h"
#include "engine/renderer/sprites/composite_sprite.h"
#include "engine/renderer/sprites/socket_rig.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace engine::renderer::sprites {

/**
 * @brief Named sprite region or grid sheet inside a packed texture atlas.
 */
struct AtlasRegion {
  std::uint32_t id = kInvalidAtlasRegionId;
  std::string name;
  std::uint32_t texture_id = 0;
  engine::math::Vector2 uv_min{0.0f, 0.0f};
  engine::math::Vector2 uv_max{1.0f, 1.0f};
  engine::math::Vector2 size_px{0.0f, 0.0f};
  engine::math::Vector2 pivot_norm{0.5f, 0.5f};
  bool is_sheet = false;
  std::uint16_t cols = 1;
  std::uint16_t rows = 1;
  engine::math::Vector2 cell_size_px{0.0f, 0.0f};
};

/**
 * @brief Equippable visual asset entry loaded from `visual_catalog.json`.
 */
struct VisualEntry {
  std::uint32_t id = kInvalidVisualId;
  std::string name;
  std::uint16_t rig_id = kInvalidRigId;
  std::string rig_name;
  SlotBindingMode mode = SlotBindingMode::kEmpty;
  std::uint8_t layer_index = kInvalidLayerIndex;
  std::string layer_name;
  std::uint16_t socket_id = kInvalidSocketId;
  std::string socket_name;
  std::uint32_t region_id = kInvalidAtlasRegionId;
  std::string region_name;
  std::uint32_t texture_id = 0;
  std::uint16_t default_palette_id = 0;
  std::int8_t default_z_bias = 0;
  engine::renderer::draw2d::Color default_tint = engine::renderer::draw2d::Color::White();
};

/**
 * @brief Catalog of packed atlas regions, textures, and equippable VisualEntry items.
 */
class VisualCatalog {
 public:
  bool LoadAtlasFile(const std::string& path, std::string* out_error = nullptr);
  bool LoadAtlasJson(const std::string& json_text, const std::string& base_dir = "",
                     std::string* out_error = nullptr);

  bool LoadCatalogFile(const std::string& path, std::string* out_error = nullptr,
                       const RigRegistry* rigs = nullptr);
  bool LoadCatalogJson(const std::string& json_text, std::string* out_error = nullptr,
                       const RigRegistry* rigs = nullptr);

  std::uint32_t RegisterTexture(const std::string& texture_path,
                                std::shared_ptr<engine::renderer::hal::Texture2D> tex);
  void SetTexture(std::uint32_t texture_id, std::shared_ptr<engine::renderer::hal::Texture2D> tex);

  const VisualEntry* GetVisual(std::uint32_t visual_id) const;
  const VisualEntry* FindVisualByName(const std::string& visual_name) const;
  const AtlasRegion* GetRegion(std::uint32_t region_id) const;
  const AtlasRegion* FindRegionByName(const std::string& region_name) const;
  std::shared_ptr<engine::renderer::hal::Texture2D> GetTexture(std::uint32_t texture_id) const;
  const std::string& GetTexturePath(std::uint32_t texture_id) const;

  void Clear();

 private:
  std::vector<AtlasRegion> regions_;
  std::unordered_map<std::string, std::uint32_t> region_name_to_id_;

  std::vector<VisualEntry> visuals_;
  std::unordered_map<std::string, std::uint32_t> visual_name_to_id_;

  std::vector<std::shared_ptr<engine::renderer::hal::Texture2D>> textures_;
  std::vector<std::string> texture_paths_;
  std::unordered_map<std::string, std::uint32_t> path_to_texture_id_;
};

/**
 * @brief Equips a visual asset onto the layer defined by its VisualEntry.
 */
bool EquipVisual(CompositeSprite* sprite, const RigRegistry& rigs, const VisualCatalog& catalog,
                 std::uint32_t visual_id, std::uint16_t palette_override = 0,
                 std::int8_t z_bias_override = 0);

/**
 * @brief Equips a named visual asset onto its target layer on `sprite`.
 */
bool EquipVisualByName(CompositeSprite* sprite, const RigRegistry& rigs,
                       const VisualCatalog& catalog, const std::string& visual_name,
                       std::uint16_t palette_override = 0, std::int8_t z_bias_override = 0);

/**
 * @brief Clears an equipped layer slot back to SlotBindingMode::kEmpty.
 */
bool UnequipLayer(CompositeSprite* sprite, std::uint8_t layer_index);

/**
 * @brief Clears a named equipped layer slot back to SlotBindingMode::kEmpty.
 */
bool UnequipLayerByName(CompositeSprite* sprite, const RigRegistry& rigs,
                        const std::string& layer_name);

/**
 * @brief Switches the active animation clip by numeric clip ID.
 */
bool SetAnimation(CompositeSprite* sprite, const RigRegistry& rigs, std::uint16_t clip_id,
                  bool restart = true);

/**
 * @brief Switches the active animation clip by clip name.
 */
bool SetAnimationByName(CompositeSprite* sprite, const RigRegistry& rigs,
                        const std::string& clip_name, bool restart = true);

}  // namespace engine::renderer::sprites

#endif  // ENGINE_RENDERER_SPRITES_VISUAL_CATALOG_H_
