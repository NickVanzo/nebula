#pragma once
#include "component.hpp"
#include "../resourceHandle.hpp"
#include "../mesh.hpp"

class MeshComponent : public Component {
    ResourceHandle<Mesh> mesh;

public:
    const BoundingBox& GetBoundingBox() const {
        return mesh->GetBoundingBox();
    }
};