#include "engine/assets/asset_manager.h"

#include <filesystem>
#include <unordered_map>
#include <utility>

namespace engine::assets {

namespace {

std::string g_asset_root;
std::unordered_map<std::string, std::shared_ptr<engine::renderer::hal::Texture2D>> g_textures;
std::unordered_map<std::string, std::shared_ptr<engine::renderer::draw2d::Font>> g_fonts;
std::uint64_t g_cache_hits = 0;
std::uint64_t g_cache_misses = 0;

std::string MakeFontKey(const std::string& path, int pixel_height) {
  return path + "#" + std::to_string(pixel_height);
}

std::string MakeTextureKey(const std::string& resolved_path,
                           const engine::renderer::hal::TextureSpecification& options) {
  if (options.filter == engine::renderer::hal::TextureFilter::kLinear &&
      options.wrap == engine::renderer::hal::TextureWrap::kRepeat && options.generate_mips) {
    return resolved_path;
  }
  return resolved_path + "#f" + std::to_string(static_cast<int>(options.filter)) + "#w" +
         std::to_string(static_cast<int>(options.wrap)) + "#m" +
         (options.generate_mips ? "1" : "0");
}

}  // namespace

void AssetManager::SetAssetRoot(const std::string& root_path) {
  g_asset_root = root_path;
}

std::string AssetManager::ResolvePath(const std::string& relative_path) {
  if (relative_path.empty() || std::filesystem::exists(relative_path)) {
    return relative_path;
  }
  if (!g_asset_root.empty()) {
    const auto rooted = std::filesystem::path(g_asset_root) / relative_path;
    if (std::filesystem::exists(rooted)) {
      return rooted.string();
    }
  }
  const auto parent = std::filesystem::path("../..") / relative_path;
  if (std::filesystem::exists(parent)) {
    return parent.string();
  }
  return relative_path;
}

std::shared_ptr<engine::renderer::hal::Texture2D> AssetManager::GetTexture(
    const std::string& path) {
  return GetTexture(path, engine::renderer::hal::TextureSpecification{});
}

std::shared_ptr<engine::renderer::hal::Texture2D> AssetManager::GetTexture(
    const std::string& path, const engine::renderer::hal::TextureSpecification& options) {
  const std::string resolved = ResolvePath(path);
  const std::string key = MakeTextureKey(resolved, options);
  auto it = g_textures.find(key);
  if (it != g_textures.end()) {
    ++g_cache_hits;
    return it->second;
  }
  ++g_cache_misses;
  auto tex = engine::renderer::hal::Texture2D::Create(resolved, options);
  if (tex) {
    g_textures[key] = tex;
  }
  return tex;
}

void AssetManager::RegisterTexture(const std::string& key,
                                   std::shared_ptr<engine::renderer::hal::Texture2D> texture) {
  if (texture) {
    g_textures[key] = std::move(texture);
  }
}

std::shared_ptr<engine::renderer::draw2d::Font> AssetManager::GetFont(const std::string& path,
                                                                      int pixel_height) {
  const std::string resolved = ResolvePath(path);
  const std::string key = MakeFontKey(resolved, pixel_height);
  auto it = g_fonts.find(key);
  if (it != g_fonts.end()) {
    ++g_cache_hits;
    return it->second;
  }
  ++g_cache_misses;
  auto font = engine::renderer::draw2d::Font::Load(resolved, pixel_height);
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

void AssetManager::Shutdown() {
  Clear();
  g_asset_root.clear();
}

}  // namespace engine::assets
