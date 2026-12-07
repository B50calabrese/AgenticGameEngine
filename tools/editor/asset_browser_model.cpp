#include "asset_browser_model.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace editor {

namespace {

std::string ToLowerAscii(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

bool ContainsCaseInsensitive(const std::string& haystack, const std::string& needle) {
  if (needle.empty()) {
    return true;
  }
  const std::string h = ToLowerAscii(haystack);
  const std::string n = ToLowerAscii(needle);
  return h.find(n) != std::string::npos;
}

}  // namespace

AssetKind ClassifyAssetExtension(const std::filesystem::path& path) {
  const std::string ext = ToLowerAscii(path.extension().string());
  if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga") {
    return AssetKind::kTexture;
  }
  if (ext == ".lua") {
    return AssetKind::kScript;
  }
  if (ext == ".scene") {
    return AssetKind::kScene;
  }
  if (ext == ".wav" || ext == ".ogg" || ext == ".mp3" || ext == ".flac") {
    return AssetKind::kAudio;
  }
  if (ext == ".ttf" || ext == ".otf") {
    return AssetKind::kFont;
  }
  return AssetKind::kOther;
}

std::vector<AssetEntry> ScanAssetDirectory(const std::filesystem::path& dir,
                                           const std::string& filter_substr) {
  std::vector<AssetEntry> entries;
  std::error_code ec;
  if (!std::filesystem::exists(dir, ec) || !std::filesystem::is_directory(dir, ec)) {
    return entries;
  }

  for (const auto& item : std::filesystem::directory_iterator(dir, ec)) {
    if (ec) {
      break;
    }
    const std::string name = item.path().filename().string();
    if (name.empty() || name[0] == '.') {
      continue;
    }
    if (!ContainsCaseInsensitive(name, filter_substr)) {
      continue;
    }

    AssetEntry entry;
    entry.name = name;
    entry.path = item.path().generic_string();
    if (item.is_directory(ec)) {
      entry.kind = AssetKind::kDirectory;
    } else {
      entry.kind = ClassifyAssetExtension(item.path());
    }
    entries.push_back(std::move(entry));
  }

  std::sort(entries.begin(), entries.end(), [](const AssetEntry& a, const AssetEntry& b) {
    const bool a_dir = (a.kind == AssetKind::kDirectory);
    const bool b_dir = (b.kind == AssetKind::kDirectory);
    if (a_dir != b_dir) {
      return a_dir;
    }
    return ToLowerAscii(a.name) < ToLowerAscii(b.name);
  });

  return entries;
}

std::filesystem::path ResolveParentDirectory(const std::filesystem::path& root,
                                             const std::filesystem::path& current) {
  const std::filesystem::path norm_root = root.lexically_normal();
  const std::filesystem::path norm_current = current.lexically_normal();

  if (norm_current == norm_root) {
    return norm_root;
  }

  const std::filesystem::path rel_current = norm_current.lexically_relative(norm_root);
  const std::string rel_str = rel_current.generic_string();
  if (rel_current.empty() || rel_str == "." || rel_str.rfind("..", 0) == 0) {
    return norm_root;
  }

  const std::filesystem::path parent = norm_current.parent_path().lexically_normal();
  if (parent == norm_root) {
    return norm_root;
  }

  const std::filesystem::path rel_parent = parent.lexically_relative(norm_root);
  const std::string rel_parent_str = rel_parent.generic_string();
  if (rel_parent.empty() || rel_parent_str == "." || rel_parent_str.rfind("..", 0) == 0) {
    return norm_root;
  }
  return parent;
}

}  // namespace editor
