#pragma once
#include "component.hpp"
#include "../resources/resourceHandle.hpp"
#include "../resources/mesh.hpp"

class MeshComponent : public Component {
    ResourceHandle<Mesh> mesh;

public:
    const BoundingBox& GetBoundingBox() const {
        return mesh->GetBoundingBox();
    }
};