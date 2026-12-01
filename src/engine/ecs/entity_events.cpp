#include "engine/ecs/entity_events.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "engine/ecs/hierarchy.h"
#include "engine/ecs/registry.h"

namespace engine::ecs {

EntityEvents::ListenerId EntityEvents::Subscribe(EntityId entity,
                                                 const std::string& name,
                                                 Handler handler) {
  if (registry_ != nullptr && !registry_->IsAlive(entity)) {
    return 0;
  }
  const ListenerId id = next_id_++;
  listeners_[entity][name].push_back({id, std::move(handler)});
  listener_lookup_[id] = {entity, name};
  return id;
}

void EntityEvents::Unsubscribe(ListenerId id) {
  auto lookup_it = listener_lookup_.find(id);
  if (lookup_it == listener_lookup_.end()) {
    return;
  }
  const EntityId entity = lookup_it->second.entity;
  const std::string name = lookup_it->second.name;
  listener_lookup_.erase(lookup_it);

  auto entity_it = listeners_.find(entity);
  if (entity_it == listeners_.end()) {
    return;
  }
  auto name_it = entity_it->second.find(name);
  if (name_it == entity_it->second.end()) {
    return;
  }
  auto& vec = name_it->second;
  vec.erase(
      std::remove_if(vec.begin(), vec.end(),
                     [id](const Entry& entry) { return entry.id == id; }),
      vec.end());
  if (vec.empty()) {
    entity_it->second.erase(name_it);
  }
  if (entity_it->second.empty()) {
    listeners_.erase(entity_it);
  }
}

void EntityEvents::RemoveEntity(EntityId entity) {
  auto entity_it = listeners_.find(entity);
  if (entity_it == listeners_.end()) {
    return;
  }
  for (const auto& [event_name, vec] : entity_it->second) {
    for (const auto& entry : vec) {
      listener_lookup_.erase(entry.id);
    }
  }
  listeners_.erase(entity_it);
}

void EntityEvents::Clear() {
  listeners_.clear();
  listener_lookup_.clear();
}

bool EntityEvents::DispatchOnEntity(EntityId entity, EntityEvent* event) {
  auto entity_it = listeners_.find(entity);
  if (entity_it == listeners_.end()) {
    return false;
  }
  auto name_it = entity_it->second.find(event->name);
  if (name_it == entity_it->second.end()) {
    return false;
  }

  event->current = entity;
  const auto snapshot = name_it->second;
  for (const auto& entry : snapshot) {
    if (registry_ != nullptr && !registry_->IsAlive(entity)) {
      break;
    }
    if (entry.handler) {
      entry.handler(*event);
      if (event->consumed) {
        return true;
      }
    }
  }
  return event->consumed;
}

bool EntityEvents::EmitTo(EntityId target, const std::string& name,
                          const std::string& payload) {
  if (registry_ == nullptr || !registry_->IsAlive(target)) {
    return false;
  }
  EntityEvent event{name, payload, target, target, false};
  return DispatchOnEntity(target, &event);
}

bool EntityEvents::EmitUp(EntityId target, const std::string& name,
                          const std::string& payload) {
  if (registry_ == nullptr || !registry_->IsAlive(target)) {
    return false;
  }
  EntityEvent event{name, payload, target, target, false};
  EntityId curr = target;
  while (curr != kNullEntity && registry_->IsAlive(curr)) {
    const EntityId next_parent = Hierarchy::GetParent(*registry_, curr);
    if (DispatchOnEntity(curr, &event)) {
      return true;
    }
    curr = next_parent;
  }
  return event.consumed;
}

bool EntityEvents::EmitDown(EntityId root, const std::string& name,
                            const std::string& payload) {
  if (registry_ == nullptr || !registry_->IsAlive(root)) {
    return false;
  }

  bool any_consumed = false;
  Hierarchy::VisitSubtree(*registry_, root, [&](EntityId current) {
    EntityEvent branch_event{name, payload, root, current, false};
    if (DispatchOnEntity(current, &branch_event)) {
      any_consumed = true;
      return false;  // Prune descendants of this node; continue sibling branches
    }
    return true;
  });
  return any_consumed;
}

std::size_t EntityEvents::ListenerCount(EntityId entity,
                                        const std::string& name) const {
  auto entity_it = listeners_.find(entity);
  if (entity_it == listeners_.end()) {
    return 0;
  }
  auto name_it = entity_it->second.find(name);
  if (name_it == entity_it->second.end()) {
    return 0;
  }
  return name_it->second.size();
}

std::size_t EntityEvents::TotalListenerCount() const {
  return listener_lookup_.size();
}

}  // namespace engine::ecs
