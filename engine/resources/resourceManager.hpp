#pragma once
#include "memory.h"
#include "resource.hpp"
#include "resourceHandle.hpp"
#include "string"
#include "typeindex"
#include "unordered_map"

// Resource manager
class ResourceManager {
private:
  // Two-level storage system: organize by type first, then by unique identifier
  // This approach enables type-safe resource access while maintaining efficient
  // lookup
  std::unordered_map<std::type_index,
                     std::unordered_map<std::string, std::shared_ptr<Resource>>>
      resources;

  // Two-level reference counting system for automatic resource lifecycle
  // management First level maps resource type, second level maps resource IDs
  // to their data
  struct ResourceData {
    std::shared_ptr<Resource> resource; // The actual resource
    int refCount;                       // Reference count for this resource
  };
  std::unordered_map<std::type_index,
                     std::unordered_map<std::string, ResourceData>>
      refCounts;

public:
  template <typename T> ResourceHandle<T> Load(const std::string &resourceId) {
    static_assert(std::is_base_of<Resource, T>::value,
                  "T must derive from Resource");

    // Step 3a: Check existing resource cache to avoid redundant loading
    auto &typeResources = resources[std::type_index(typeid(T))];
    auto it = typeResources.find(resourceId);

    if (it != typeResources.end()) {
      // Resource exists in cache - increment reference count and return handle
      refCounts[std::type_index(typeid(T))][resourceId].refCount++;
      return ResourceHandle<T>(resourceId, this);
    }

    // Step 3b: Create new resource instance and attempt loading
    auto resource = std::make_shared<T>(resourceId);
    if (!resource->Load()) {
      // Loading failed - return invalid handle rather than corrupting cache
      return ResourceHandle<T>();
    }

    // Step 3c: Cache successful resource and initialize reference tracking
    typeResources[resourceId] = resource;
    refCounts[std::type_index(typeid(T))][resourceId].refCount++;

    return ResourceHandle<T>(resourceId, this);
  }

  template <typename T> T *GetResource(const std::string &resourceId) {
    // Access type-specific resource container using compile-time type
    // information
    auto &typeResources = resources[std::type_index(typeid(T))];
    auto it = typeResources.find(resourceId);

    if (it != typeResources.end()) {
      // Resource found - perform safe downcast and return typed pointer
      return static_cast<T *>(it->second.get());
    }

    // Resource not found - return null for safe handling by caller
    return nullptr;
  }

  template <typename T> bool HasResource(const std::string &resourceId) const {
    // Efficient existence check without resource access overhead
    auto typeIt = resources.find(std::type_index(typeid(T)));
    if (typeIt == resources.end()) {
      return false;
    }
    return typeIt->second.contains(resourceId);
  }

  template <typename T> void Release(const std::string &resourceId) {
    // Locate reference count entry for this resource without inserting one
    auto countsIt = refCounts.find(std::type_index(typeid(T)));
    if (countsIt == refCounts.end()) {
      return;
    }
    auto dataIt = countsIt->second.find(resourceId);
    if (dataIt == countsIt->second.end()) {
      return;
    }

    // Other references remain - keep the resource loaded
    if (--dataIt->second.refCount > 0) {
      return;
    }

    // Step 5a: Locate and unload the unreferenced resource in T's container
    auto typeIt = resources.find(std::type_index(typeid(T)));
    if (typeIt != resources.end()) {
      auto resourceIt = typeIt->second.find(resourceId);
      if (resourceIt != typeIt->second.end()) {
        resourceIt->second->Unload(); // Allow resource to clean up its data
        typeIt->second.erase(resourceIt); // Remove from cache
      }
    }

    // Step 5b: Clean up only this resource's reference counting entry
    countsIt->second.erase(dataIt);
  }

  void UnloadAll() {
    // Emergency cleanup method for system shutdown or major state changes
    for (auto &[type, typeResources] : resources) {
      for (auto &[id, resource] : typeResources) {
        resource->Unload(); // Ensure all resources clean up properly
      }
      typeResources.clear(); // Clear type-specific containers
    }
    refCounts.clear(); // Reset all reference counts
  }
};

template <typename T> T *ResourceHandle<T>::Get() const {
  if (!resourceManager)
    return nullptr;
  return resourceManager->GetResource<T>(resourceId);
}

template <typename T> bool ResourceHandle<T>::IsValid() const {
  return resourceManager && resourceManager->HasResource<T>(resourceId);
}