#ifndef ENGINE_ECS_ENTITY_EVENTS_H_
#define ENGINE_ECS_ENTITY_EVENTS_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/ecs/entity.h"

namespace engine::ecs {

class Registry;

/**
 * @brief Event packet routed to a specific entity or propagated along an
 * ECS hierarchy tree.
 */
struct EntityEvent {
  std::string name;
  std::string payload;
  EntityId target = kNullEntity;   // Entity where emission originated
  EntityId current = kNullEntity;  // Entity currently handling the event
  bool consumed = false;           // Set true to halt bubbling / prune branch
};

/**
 * @brief Per-Registry entity-scoped event dispatcher supporting direct target
 * delivery (`EmitTo`), ancestor bubbling (`EmitUp`), and subtree broadcast
 * (`EmitDown`).
 */
class EntityEvents {
 public:
  using Handler = std::function<void(EntityEvent&)>;
  using ListenerId = std::uint64_t;

  explicit EntityEvents(Registry* registry = nullptr) : registry_(registry) {}

  void SetRegistry(Registry* registry) { registry_ = registry; }

  /**
   * @brief Subscribes a handler to `name` events targeting or passing through
   * `entity`. Automatically removed when `entity` is destroyed.
   */
  ListenerId Subscribe(EntityId entity, const std::string& name,
                       Handler handler);

  /**
   * @brief Unsubscribes a previously registered listener by handle.
   */
  void Unsubscribe(ListenerId id);

  /**
   * @brief Removes all listeners attached to `entity`. Called automatically by
   * Registry::DestroyEntity().
   */
  void RemoveEntity(EntityId entity);

  /**
   * @brief Removes all entity event listeners in this registry.
   */
  void Clear();

  /**
   * @brief Delivers an event strictly to `target` (no hierarchy traversal).
   * @return True if a handler marked the event as consumed.
   */
  bool EmitTo(EntityId target, const std::string& name,
              const std::string& payload = "");

  /**
   * @brief Bubbles an event up the hierarchy (`target -> parent -> ... -> root`),
   * stopping immediately if a handler sets `event.consumed = true`.
   * @return True if any handler along the ancestor chain consumed the event.
   */
  bool EmitUp(EntityId target, const std::string& name,
              const std::string& payload = "");

  /**
   * @brief Broadcasts an event pre-order down `root`'s hierarchy subtree.
   * If a node's handler sets `event.consumed = true`, that node's descendants
   * are pruned while sibling branches still execute.
   * @return True if at least one handler consumed the event.
   */
  bool EmitDown(EntityId root, const std::string& name,
                const std::string& payload = "");

  /**
   * @brief Returns the number of listeners on `entity` for event `name`.
   */
  std::size_t ListenerCount(EntityId entity, const std::string& name) const;

  /**
   * @brief Returns the total number of active listeners across all entities.
   */
  std::size_t TotalListenerCount() const;

 private:
  struct Entry {
    ListenerId id = 0;
    Handler handler;
  };

  struct ReverseIndex {
    EntityId entity = kNullEntity;
    std::string name;
  };

  bool DispatchOnEntity(EntityId entity, EntityEvent* event);

  Registry* registry_ = nullptr;
  std::unordered_map<EntityId,
                     std::unordered_map<std::string, std::vector<Entry>>>
      listeners_;
  std::unordered_map<ListenerId, ReverseIndex> listener_lookup_;
  ListenerId next_id_ = 1;
};

}  // namespace engine::ecs

#endif  // ENGINE_ECS_ENTITY_EVENTS_H_
