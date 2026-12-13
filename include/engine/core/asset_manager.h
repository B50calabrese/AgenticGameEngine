#ifndef ENGINE_CORE_ASSET_MANAGER_H_
#define ENGINE_CORE_ASSET_MANAGER_H_

#include "engine/renderer/font.h"
#include "engine/renderer/texture.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine::core {

/**
 * @brief Centralized ref-counted asset cache for Texture2D and Font resources.
 * Prevents duplicate disk reads and redundant GPU uploads across entities and
 * systems.
 */
class AssetManager {
 public:
  /**
   * @brief Sets the base asset root directory used by ResolvePath().
   */
  static void SetAssetRoot(const std::string& root_path);

  /**
   * @brief Resolves `relative_path` by checking as-is, `asset_root /
   * relative_path`, `../../relative_path`, and finally returning
   * `relative_path`.
   */
  static std::string ResolvePath(const std::string& relative_path);

  /**
   * @brief Returns a cached Texture2D for `path`, loading from disk on first
   * request.
   */
  static std::shared_ptr<engine::renderer::Texture2D> GetTexture(const std::string& path);

  /**
   * @brief Returns a cached Texture2D for `path` with explicit sampling/wrap
   * options, keying non-default options separately in the cache.
   */
  static std::shared_ptr<engine::renderer::Texture2D> GetTexture(
      const std::string& path, const engine::renderer::TextureSpecification& options);

  /**
   * @brief Registers an already-created Texture2D under `key` (useful for
   * procedural textures and tests).
   */
  static void RegisterTexture(const std::string& key,
                              std::shared_ptr<engine::renderer::Texture2D> texture);

  /**
   * @brief Returns a cached Font for `(path, pixel_height)`, loading on first
   * request.
   */
  static std::shared_ptr<engine::renderer::Font> GetFont(const std::string& path, int pixel_height);

  static bool HasTexture(const std::string& key);
  static bool HasFont(const std::string& path, int pixel_height);

  static std::size_t GetCachedTextureCount();
  static std::size_t GetCachedFontCount();
  static std::uint64_t GetCacheHits();
  static std::uint64_t GetCacheMisses();

  /**
   * @brief Clears all cached assets and resets cache statistics.
   */
  static void Clear();
};

}  // namespace engine::core

#endif  // ENGINE_CORE_ASSET_MANAGER_H_
