#ifndef ENGINE_MATH_ASTAR_2D_H_
#define ENGINE_MATH_ASTAR_2D_H_

#include "engine/math/vector2.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace engine::math {

struct GridCoord {
  int x = 0;
  int y = 0;

  bool operator==(const GridCoord& other) const {
    return x == other.x && y == other.y;
  }
  bool operator!=(const GridCoord& other) const {
    return !(*this == other);
  }
};

/**
 * @brief Standalone 2D grid A* pathfinder supporting 4-way/8-way movement,
 * corner-cutting prevention, and per-cell traversal weights.
 */
class AStarGrid2D {
 public:
  void Resize(int width, int height);
  int GetWidth() const {
    return width_;
  }
  int GetHeight() const {
    return height_;
  }
  bool InBounds(int x, int y) const {
    return x >= 0 && y >= 0 && x < width_ && y < height_;
  }

  void SetSolid(int x, int y, bool solid);
  bool IsSolid(int x, int y) const;

  void SetWeight(int x, int y, float weight);
  float GetWeight(int x, int y) const;

  void Clear();

  std::vector<GridCoord> FindPath(GridCoord start, GridCoord goal, bool allow_diagonal = false,
                                  bool allow_diagonal_corner_cutting = false) const;

 private:
  int width_ = 0;
  int height_ = 0;
  float min_weight_ = 1.0f;
  std::vector<std::uint8_t> solid_;
  std::vector<float> weights_;
};

/**
 * @brief Standalone weighted graph A* pathfinder in 2D Euclidean space.
 */
class AStar2D {
 public:
  void AddNode(int id, const Vector2& position);
  void AddEdge(int from_id, int to_id, float cost, bool bidirectional = false);
  void Clear();

  std::vector<int> FindPath(int start_id, int goal_id) const;

 private:
  struct Edge {
    int to_id = 0;
    float cost = 1.0f;
  };

  std::unordered_map<int, Vector2> nodes_;
  std::unordered_map<int, std::vector<Edge>> edges_;
};

}  // namespace engine::math

#endif  // ENGINE_MATH_ASTAR_2D_H_
