#include "engine/core/asset_manager.h"

#include <unordered_map>
#include <utility>

namespace engine::core {

namespace {

std::unordered_map<std::string, std::shared_ptr<engine::renderer::Texture2D>> g_textures;
std::unordered_map<std::string, std::shared_ptr<engine::renderer::Font>> g_fonts;
std::uint64_t g_cache_hits = 0;
std::uint64_t g_cache_misses = 0;

std::string MakeFontKey(const std::string& path, int pixel_height) {
  return path + "#" + std::to_string(pixel_height);
}

}  // namespace

std::shared_ptr<engine::renderer::Texture2D> AssetManager::GetTexture(const std::string& path) {
  auto it = g_textures.find(path);
  if (it != g_textures.end()) {
    ++g_cache_hits;
    return it->second;
  }
  ++g_cache_misses;
  auto tex = engine::renderer::Texture2D::Create(path);
  if (tex) {
    g_textures[path] = tex;
  }
  return tex;
}

void AssetManager::RegisterTexture(const std::string& key,
                                   std::shared_ptr<engine::renderer::Texture2D> texture) {
  if (texture) {
    g_textures[key] = std::move(texture);
  }
}

std::shared_ptr<engine::renderer::Font> AssetManager::GetFont(const std::string& path,
                                                              int pixel_height) {
  const std::string key = MakeFontKey(path, pixel_height);
  auto it = g_fonts.find(key);
  if (it != g_fonts.end()) {
    ++g_cache_hits;
    return it->second;
  }
  ++g_cache_misses;
  auto font = engine::renderer::Font::Load(path, pixel_height);
  if (font) {
    g_fonts[key] = font;
  }
  return font;
}

bool AssetManager::HasTexture(const std::string& key) {
  return g_textures.find(key) != g_textures.end();
}

bool AssetManager::HasFont(const std::string& path, int pixel_height) {
  return g_fonts.find(MakeFontKey(path, pixel_height)) != g_fonts.end();
}

std::size_t AssetManager::GetCachedTextureCount() {
  return g_textures.size();
}

std::size_t AssetManager::GetCachedFontCount() {
  return g_fonts.size();
}

std::uint64_t AssetManager::GetCacheHits() {
  return g_cache_hits;
}

std::uint64_t AssetManager::GetCacheMisses() {
  return g_cache_misses;
}

void AssetManager::Clear() {
  g_textures.clear();
  g_fonts.clear();
  g_cache_hits = 0;
  g_cache_misses = 0;
}

}  // namespace engine::core
