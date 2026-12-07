#ifndef DEMOS_EDITOR_ASSET_BROWSER_MODEL_H_
#define DEMOS_EDITOR_ASSET_BROWSER_MODEL_H_

#include <filesystem>
#include <string>
#include <vector>

namespace editor {

inline constexpr const char* kAssetDragDropPayload = "AGE_ASSET_PATH";

enum class AssetKind { kDirectory, kTexture, kScript, kScene, kAudio, kFont, kOther };

struct AssetEntry {
  std::string name;
  std::string path;
  AssetKind kind = AssetKind::kOther;
};

AssetKind ClassifyAssetExtension(const std::filesystem::path& path);

std::vector<AssetEntry> ScanAssetDirectory(const std::filesystem::path& dir,
                                           const std::string& filter_substr = "");

std::filesystem::path ResolveParentDirectory(const std::filesystem::path& root,
                                             const std::filesystem::path& current);

}  // namespace editor

#endif  // DEMOS_EDITOR_ASSET_BROWSER_MODEL_H_
