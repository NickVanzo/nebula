#pragma once
#include <cstddef>

class Entity;

// Component base class with type ID
// Component type ID system
class ComponentTypeIDSystem {
private:
  inline static std::size_t nextTypeID = 0;

public:
  template <typename T> static std::size_t GetTypeID() {
    static std::size_t typeID = nextTypeID++;
    return typeID;
  }
};

// Base component class
class Component {
protected:
    Entity* owner = nullptr;

public:
    virtual ~Component() = default;

    virtual void Initialize() {}
    virtual void Update(float deltaTime) {}
    virtual void Render() {}

    void SetOwner(Entity* entity) { owner = entity; }
    Entity* GetOwner() const { return owner; }
};
