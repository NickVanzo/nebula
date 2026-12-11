#pragma once
#include "../components/component.hpp"
#include <cstddef>
#include <memory>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

// Entity with optimized component access
class Entity {
private:
  std::vector<std::unique_ptr<Component>> components;
  std::unordered_map<std::size_t, Component *> componentMap;
  bool active = true;

public:
  void Initialize() {
    for (const auto &c : components) {
      c->Initialize();
    }
  }

  void Update(float deltaTime) {
    if (!active) {
      return;
    }

    for (const auto &c : components) {
      c->Update(deltaTime);
    }
  }

  template <typename T, typename... Args> T *AddComponent(Args &&...args) {
    static_assert(std::is_base_of<Component, T>::value,
                  "T must derive from Component");

    auto typeID = ComponentTypeIDSystem::GetTypeID<T>();

    // Check if component of this type already exists
    auto it = componentMap.find(typeID);
    if (it != componentMap.end()) {
      return static_cast<T *>(it->second);
    }

    // Create new component
    auto component = std::make_unique<T>(std::forward<Args>(args)...);
    component->SetOwner(this);
    T *componentPtr = component.get();
    componentMap[typeID] = componentPtr;
    components.push_back(std::move(component));
    return componentPtr;
  }

  template <typename T> T *GetComponent() {
    auto typeID = ComponentTypeIDSystem::GetTypeID<T>();
    auto it = componentMap.find(typeID);
    if (it != componentMap.end()) {
      return static_cast<T *>(it->second);
    }
    return nullptr;
  }

  template <typename T> const T *GetComponent() const {
    auto typeID = ComponentTypeIDSystem::GetTypeID<T>();
    auto it = componentMap.find(typeID);
    if (it != componentMap.end()) {
      return static_cast<T *>(it->second);
    }
    return nullptr;
  }

  template <typename T> bool RemoveComponent() {
    auto typeID = ComponentTypeIDSystem::GetTypeID<T>();
    auto it = componentMap.find(typeID);
    if (it != componentMap.end()) {
      Component *componentPtr = it->second;
      componentMap.erase(it);

      for (auto compIt = components.begin(); compIt != components.end();
           ++compIt) {
        if (compIt->get() == componentPtr) {
          components.erase(compIt);
          return true;
        }
      }
    }
    return false;
  }

  void SetIsActive(bool isActive) { active = isActive; }

  bool IsActive() { return active; }
};
