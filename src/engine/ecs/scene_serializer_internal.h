#ifndef ENGINE_ECS_SCENE_SERIALIZER_INTERNAL_H_
#define ENGINE_ECS_SCENE_SERIALIZER_INTERNAL_H_

#include "engine/renderer/draw2d/color.h"
#include "engine/renderer/sprites/sprite_animation.h"
#include "engine/serialization/save_state.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace engine::ecs::internal {

inline constexpr int kMaxSerializedEntities = 100000;
inline constexpr int kMaxSerializedItemsPerEntity = 10000;

std::string JoinIntVector(const std::vector<int>& values);
std::vector<int> SplitIntVector(const std::string& csv);
std::string JoinSolidTiles(const std::unordered_set<int>& solid_tiles);
void ParseSolidTiles(const std::string& csv, std::unordered_set<int>* out_solid);
std::string JoinTileFlags(const std::unordered_map<int, std::uint32_t>& tile_flags);
void ParseTileFlags(const std::string& csv, std::unordered_map<int, std::uint32_t>* out_flags);
std::string JoinTileColors(
    const std::unordered_map<int, engine::renderer::draw2d::Color>& tile_colors);
void ParseTileColors(const std::string& serialized,
                     std::unordered_map<int, engine::renderer::draw2d::Color>* out_colors);
void SaveSpriteAnimation(engine::serialization::SaveState* save, const std::string& prefix,
                         const engine::renderer::sprites::SpriteAnimation& anim);
void LoadSpriteAnimation(const engine::serialization::SaveState& save, const std::string& prefix,
                         engine::renderer::sprites::SpriteAnimation* out_anim);

}  // namespace engine::ecs::internal

#endif  // ENGINE_ECS_SCENE_SERIALIZER_INTERNAL_H_
