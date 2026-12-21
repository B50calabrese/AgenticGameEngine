#ifndef ENGINE_RENDERER_SPRITES_TEXTURE_ATLAS_H_
#define ENGINE_RENDERER_SPRITES_TEXTURE_ATLAS_H_

#include "engine/math/vector2.h"
#include "engine/renderer/hal/texture.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>

namespace engine::renderer::sprites {

/**
 * @brief Named sub-rectangle within a TextureAtlas (bottom-left OpenGL UVs).
 */
struct SpriteRegion {
  engine::math::Vector2 uv_min{0.0f, 0.0f};
  engine::math::Vector2 uv_max{1.0f, 1.0f};
  engine::math::Vector2 pixel_size{0.0f, 0.0f};
  engine::math::Vector2 default_pivot{0.5f, 0.5f};
};

/**
 * @brief Pure-C++ named sprite-region lookup backing a shared Texture2D.
 *
 * Converts top-left image pixel rectangles into bottom-left OpenGL UV space
 * (matching stbi_set_flip_vertically_on_load(1)) with optional half-texel inset.
 */
class TextureAtlas {
 public:
  TextureAtlas() = default;
  explicit TextureAtlas(std::shared_ptr<engine::renderer::hal::Texture2D> texture);
  TextureAtlas(std::shared_ptr<engine::renderer::hal::Texture2D> texture,
               std::uint32_t texture_width, std::uint32_t texture_height);

  void SetTexture(std::shared_ptr<engine::renderer::hal::Texture2D> texture);
  const std::shared_ptr<engine::renderer::hal::Texture2D>& GetTexture() const {
    return texture_;
  }

  void SetDimensions(std::uint32_t width, std::uint32_t height);
  std::uint32_t GetWidth() const {
    return texture_width_;
  }
  std::uint32_t GetHeight() const {
    return texture_height_;
  }

  void AddRegion(const std::string& name, const engine::math::Vector2& uv_min,
                 const engine::math::Vector2& uv_max, const engine::math::Vector2& pixel_size,
                 const engine::math::Vector2& default_pivot = {0.5f, 0.5f});

  bool AddPixelRect(const std::string& name, float x, float y, float w, float h,
                    const engine::math::Vector2& default_pivot = {0.5f, 0.5f},
                    bool half_texel_inset = true);

  const SpriteRegion* GetRegion(const std::string& name) const;
  bool HasRegion(const std::string& name) const;
  std::size_t GetRegionCount() const {
    return regions_.size();
  }
  void Clear();

 private:
  std::shared_ptr<engine::renderer::hal::Texture2D> texture_;
  std::uint32_t texture_width_ = 0;
  std::uint32_t texture_height_ = 0;
  std::unordered_map<std::string, SpriteRegion> regions_;
};

}  // namespace engine::renderer::sprites

#endif  // ENGINE_RENDERER_SPRITES_TEXTURE_ATLAS_H_
