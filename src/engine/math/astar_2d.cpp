#include "engine/math/astar_2d.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <unordered_set>

namespace engine::math {

namespace {

constexpr float kSqrt2 = 1.41421356237f;

float GridHeuristic(int x0, int y0, int x1, int y1, bool allow_diagonal, float min_weight) {
  const float dx = static_cast<float>(std::abs(x1 - x0));
  const float dy = static_cast<float>(std::abs(y1 - y0));
  if (!allow_diagonal) {
    return (dx + dy) * min_weight;
  }
  const float diag = std::min(dx, dy);
  const float straight = std::max(dx, dy) - diag;
  return (diag * kSqrt2 + straight) * min_weight;
}

}  // namespace

void AStarGrid2D::Resize(int width, int height) {
  width_ = width > 0 ? width : 0;
  height_ = height > 0 ? height : 0;
  const std::size_t cells = static_cast<std::size_t>(width_ * height_);
  solid_.assign(cells, 0u);
  weights_.assign(cells, 1.0f);
  min_weight_ = 1.0f;
}

void AStarGrid2D::SetSolid(int x, int y, bool solid) {
  if (!InBounds(x, y)) {
    return;
  }
  solid_[static_cast<std::size_t>(y * width_ + x)] = solid ? 1u : 0u;
}

bool AStarGrid2D::IsSolid(int x, int y) const {
  if (!InBounds(x, y)) {
    return true;
  }
  return solid_[static_cast<std::size_t>(y * width_ + x)] != 0u;
}

void AStarGrid2D::SetWeight(int x, int y, float weight) {
  if (!InBounds(x, y)) {
    return;
  }
  const float safe_weight = std::max(0.01f, weight);
  weights_[static_cast<std::size_t>(y * width_ + x)] = safe_weight;
  min_weight_ = *std::min_element(weights_.begin(), weights_.end());
}

float AStarGrid2D::GetWeight(int x, int y) const {
  if (!InBounds(x, y)) {
    return 1.0f;
  }
  return weights_[static_cast<std::size_t>(y * width_ + x)];
}

void AStarGrid2D::Clear() {
  std::fill(solid_.begin(), solid_.end(), 0u);
  std::fill(weights_.begin(), weights_.end(), 1.0f);
  min_weight_ = 1.0f;
}

std::vector<GridCoord> AStarGrid2D::FindPath(GridCoord start, GridCoord goal, bool allow_diagonal,
                                             bool allow_diagonal_corner_cutting) const {
  if (!InBounds(start.x, start.y) || !InBounds(goal.x, goal.y) || IsSolid(start.x, start.y) ||
      IsSolid(goal.x, goal.y)) {
    return {};
  }
  if (start == goal) {
    return {start};
  }

  const int total = width_ * height_;
  const float kInf = std::numeric_limits<float>::infinity();
  std::vector<float> g_score(static_cast<std::size_t>(total), kInf);
  std::vector<int> came_from(static_cast<std::size_t>(total), -1);
  std::vector<std::uint8_t> closed(static_cast<std::size_t>(total), 0u);

  struct QueueNode {
    float f = 0.0f;
    float g = 0.0f;
    int idx = 0;
    bool operator>(const QueueNode& other) const {
      return f > other.f;
    }
  };
  std::priority_queue<QueueNode, std::vector<QueueNode>, std::greater<QueueNode>> open;

  auto to_idx = [&](int x, int y) { return y * width_ + x; };
  const int start_idx = to_idx(start.x, start.y);
  const int goal_idx = to_idx(goal.x, goal.y);

  g_score[static_cast<std::size_t>(start_idx)] = 0.0f;
  open.push({GridHeuristic(start.x, start.y, goal.x, goal.y, allow_diagonal, min_weight_), 0.0f,
             start_idx});

  static constexpr int kDirs4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  static constexpr int kDirs8[8][2] = {{1, 0}, {-1, 0}, {0, 1},  {0, -1},
                                       {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
  const int dir_count = allow_diagonal ? 8 : 4;

  while (!open.empty()) {
    const QueueNode cur = open.top();
    open.pop();
    if (closed[static_cast<std::size_t>(cur.idx)] != 0u) {
      continue;
    }
    closed[static_cast<std::size_t>(cur.idx)] = 1u;

    if (cur.idx == goal_idx) {
      std::vector<GridCoord> path;
      int trace = goal_idx;
      while (trace != -1) {
        path.push_back({trace % width_, trace / width_});
        trace = came_from[static_cast<std::size_t>(trace)];
      }
      std::reverse(path.begin(), path.end());
      return path;
    }

    const int cx = cur.idx % width_;
    const int cy = cur.idx / width_;
    for (int d = 0; d < dir_count; ++d) {
      const int dx = allow_diagonal ? kDirs8[d][0] : kDirs4[d][0];
      const int dy = allow_diagonal ? kDirs8[d][1] : kDirs4[d][1];
      const int nx = cx + dx;
      const int ny = cy + dy;
      if (!InBounds(nx, ny) || IsSolid(nx, ny)) {
        continue;
      }
      if (dx != 0 && dy != 0 && !allow_diagonal_corner_cutting) {
        if (IsSolid(cx + dx, cy) || IsSolid(cx, cy + dy)) {
          continue;
        }
      }

      const int next_idx = to_idx(nx, ny);
      if (closed[static_cast<std::size_t>(next_idx)] != 0u) {
        continue;
      }
      const float step_base = (dx != 0 && dy != 0) ? kSqrt2 : 1.0f;
      const float tentative_g = g_score[static_cast<std::size_t>(cur.idx)] +
                                step_base * weights_[static_cast<std::size_t>(next_idx)];
      if (tentative_g < g_score[static_cast<std::size_t>(next_idx)]) {
        g_score[static_cast<std::size_t>(next_idx)] = tentative_g;
        came_from[static_cast<std::size_t>(next_idx)] = cur.idx;
        const float h = GridHeuristic(nx, ny, goal.x, goal.y, allow_diagonal, min_weight_);
        open.push({tentative_g + h, tentative_g, next_idx});
      }
    }
  }

  return {};
}

void AStar2D::AddNode(int id, const Vector2& position) {
  nodes_[id] = position;
}

void AStar2D::AddEdge(int from_id, int to_id, float cost, bool bidirectional) {
  const float safe_cost = std::max(0.0f, cost);
  edges_[from_id].push_back({to_id, safe_cost});
  if (bidirectional) {
    edges_[to_id].push_back({from_id, safe_cost});
  }
}

void AStar2D::Clear() {
  nodes_.clear();
  edges_.clear();
}

std::vector<int> AStar2D::FindPath(int start_id, int goal_id) const {
  auto start_it = nodes_.find(start_id);
  auto goal_it = nodes_.find(goal_id);
  if (start_it == nodes_.end() || goal_it == nodes_.end()) {
    return {};
  }
  if (start_id == goal_id) {
    return {start_id};
  }

  auto heuristic = [&](int id) {
    auto it = nodes_.find(id);
    if (it == nodes_.end()) {
      return 0.0f;
    }
    const float dx = goal_it->second.x - it->second.x;
    const float dy = goal_it->second.y - it->second.y;
    return std::sqrt(dx * dx + dy * dy);
  };

  struct QueueNode {
    float f = 0.0f;
    int id = 0;
    bool operator>(const QueueNode& other) const {
      return f > other.f;
    }
  };
  std::priority_queue<QueueNode, std::vector<QueueNode>, std::greater<QueueNode>> open;
  std::unordered_map<int, float> g_score;
  std::unordered_map<int, int> came_from;
  std::unordered_set<int> closed;

  g_score[start_id] = 0.0f;
  open.push({heuristic(start_id), start_id});

  while (!open.empty()) {
    const int cur = open.top().id;
    open.pop();
    if (!closed.insert(cur).second) {
      continue;
    }

    if (cur == goal_id) {
      std::vector<int> path;
      int trace = goal_id;
      while (true) {
        path.push_back(trace);
        auto pit = came_from.find(trace);
        if (pit == came_from.end()) {
          break;
        }
        trace = pit->second;
      }
      std::reverse(path.begin(), path.end());
      return path;
    }

    auto eit = edges_.find(cur);
    if (eit == edges_.end()) {
      continue;
    }
    const float cur_g = g_score[cur];
    for (const Edge& edge : eit->second) {
      if (nodes_.find(edge.to_id) == nodes_.end() || closed.find(edge.to_id) != closed.end()) {
        continue;
      }
      const float tentative_g = cur_g + edge.cost;
      auto git = g_score.find(edge.to_id);
      if (git == g_score.end() || tentative_g < git->second) {
        g_score[edge.to_id] = tentative_g;
        came_from[edge.to_id] = cur;
        open.push({tentative_g + heuristic(edge.to_id), edge.to_id});
      }
    }
  }

  return {};
}

}  // namespace engine::math
