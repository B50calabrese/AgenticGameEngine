#include "engine/renderer/sprites/texture_atlas.h"

#include <algorithm>
#include <utility>

namespace engine::renderer::sprites {

TextureAtlas::TextureAtlas(std::shared_ptr<engine::renderer::hal::Texture2D> texture)
    : texture_(std::move(texture)) {
  if (texture_) {
    texture_width_ = texture_->GetWidth();
    texture_height_ = texture_->GetHeight();
  }
}

TextureAtlas::TextureAtlas(std::shared_ptr<engine::renderer::hal::Texture2D> texture,
                           std::uint32_t texture_width, std::uint32_t texture_height)
    : texture_(std::move(texture)), texture_width_(texture_width), texture_height_(texture_height) {
  if (texture_width_ == 0 && texture_) {
    texture_width_ = texture_->GetWidth();
  }
  if (texture_height_ == 0 && texture_) {
    texture_height_ = texture_->GetHeight();
  }
}

void TextureAtlas::SetTexture(std::shared_ptr<engine::renderer::hal::Texture2D> texture) {
  texture_ = std::move(texture);
  if (texture_) {
    if (texture_width_ == 0) {
      texture_width_ = texture_->GetWidth();
    }
    if (texture_height_ == 0) {
      texture_height_ = texture_->GetHeight();
    }
  }
}

void TextureAtlas::SetDimensions(std::uint32_t width, std::uint32_t height) {
  texture_width_ = width;
  texture_height_ = height;
}

void TextureAtlas::AddRegion(const std::string& name, const engine::math::Vector2& uv_min,
                             const engine::math::Vector2& uv_max,
                             const engine::math::Vector2& pixel_size,
                             const engine::math::Vector2& default_pivot) {
  if (name.empty()) {
    return;
  }
  SpriteRegion region;
  region.uv_min = uv_min;
  region.uv_max = uv_max;
  region.pixel_size = pixel_size;
  region.default_pivot = default_pivot;
  regions_[name] = region;
}

bool TextureAtlas::AddPixelRect(const std::string& name, float x, float y, float w, float h,
                                const engine::math::Vector2& default_pivot, bool half_texel_inset) {
  if (name.empty() || w <= 0.0f || h <= 0.0f) {
    return false;
  }

  std::uint32_t sheet_w = texture_width_;
  std::uint32_t sheet_h = texture_height_;
  if ((sheet_w == 0 || sheet_h == 0) && texture_) {
    if (sheet_w == 0) {
      sheet_w = texture_->GetWidth();
    }
    if (sheet_h == 0) {
      sheet_h = texture_->GetHeight();
    }
  }
  if (sheet_w == 0 || sheet_h == 0) {
    return false;
  }

  const float inv_w = 1.0f / static_cast<float>(sheet_w);
  const float inv_h = 1.0f / static_cast<float>(sheet_h);

  // Convert top-left image pixel coordinates into bottom-left OpenGL UV space
  // matching stbi_set_flip_vertically_on_load(1).
  float u0 = x * inv_w;
  float u1 = (x + w) * inv_w;
  float v0 = 1.0f - (y + h) * inv_h;
  float v1 = 1.0f - y * inv_h;

  if (half_texel_inset) {
    const float du = 0.5f * inv_w;
    const float dv = 0.5f * inv_h;
    if (u1 - u0 > 2.0f * du) {
      u0 += du;
      u1 -= du;
    }
    if (v1 - v0 > 2.0f * dv) {
      v0 += dv;
      v1 -= dv;
    }
  }

  u0 = std::clamp(u0, 0.0f, 1.0f);
  u1 = std::clamp(u1, u0, 1.0f);
  v0 = std::clamp(v0, 0.0f, 1.0f);
  v1 = std::clamp(v1, v0, 1.0f);

  AddRegion(name, {u0, v0}, {u1, v1}, {w, h}, default_pivot);
  return true;
}

const SpriteRegion* TextureAtlas::GetRegion(const std::string& name) const {
  auto it = regions_.find(name);
  return it != regions_.end() ? &it->second : nullptr;
}

bool TextureAtlas::HasRegion(const std::string& name) const {
  return regions_.find(name) != regions_.end();
}

void TextureAtlas::Clear() {
  regions_.clear();
}

}  // namespace engine::renderer::sprites
