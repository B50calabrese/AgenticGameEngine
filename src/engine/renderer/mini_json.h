#ifndef ENGINE_RENDERER_MINI_JSON_H_
#define ENGINE_RENDERER_MINI_JSON_H_

#include <string>
#include <unordered_map>
#include <vector>

namespace engine::renderer::detail {

enum class JsonType {
  kNull = 0,
  kBool,
  kNumber,
  kString,
  kArray,
  kObject,
};

struct JsonValue {
  using Array = std::vector<JsonValue>;
  using Object = std::unordered_map<std::string, JsonValue>;

  JsonType type = JsonType::kNull;
  bool bool_val = false;
  double number_val = 0.0;
  std::string string_val;
  Array array_val;
  Object object_val;

  bool IsNull() const {
    return type == JsonType::kNull;
  }
  bool IsBool() const {
    return type == JsonType::kBool;
  }
  bool IsNumber() const {
    return type == JsonType::kNumber;
  }
  bool IsString() const {
    return type == JsonType::kString;
  }
  bool IsArray() const {
    return type == JsonType::kArray;
  }
  bool IsObject() const {
    return type == JsonType::kObject;
  }

  const JsonValue* Find(const std::string& key) const;
};

bool ParseJson(const std::string& text, JsonValue* out_root, std::string* out_error);

}  // namespace engine::renderer::detail

#endif  // ENGINE_RENDERER_MINI_JSON_H_
