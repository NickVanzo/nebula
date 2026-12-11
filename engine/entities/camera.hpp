#pragma once
#include "../components/cameraComponent.hpp"
#include "../components/cameraController.hpp"
#include "entity.hpp"
#include "../math/frustum.hpp"
#include "../components/transformComponent.hpp"
#include <glm/trigonometric.hpp>

class Camera : public Entity {
public:
  Camera() {
    AddComponent<TransformComponent>()->SetPosition(glm::vec3(0.0f, 0.0f, 5.0f));
    AddComponent<CameraComponent>();
    AddComponent<CameraController>();
  }

  Frustum GetFrustum() {
    Frustum frustum;
    const auto *cameraC = GetComponent<CameraComponent>();

    const float fovRadians = glm::radians(cameraC->GetFOV());
    const float halfVSide = cameraC->GetFarPlane() * tanf(fovRadians * .5f);
    const float halfHSide = halfVSide * cameraC->GetAspectRatio();

    const auto *transform = GetComponent<TransformComponent>();
    const glm::vec3 frontMultFar =
        cameraC->GetFarPlane() * transform->GetFront();

    frustum.nearFace = {transform->GetPosition() +
                            cameraC->GetFarPlane() * transform->GetFront(),
                        transform->GetFront()};
    frustum.farFace = {transform->GetPosition() + frontMultFar,
                       -transform->GetFront()};
    frustum.rightFace = {
        transform->GetPosition(),
        glm::cross(frontMultFar - transform->GetRight() * halfHSide,
                   transform->GetUp())};
    frustum.leftFace = {
        transform->GetPosition(),
        glm::cross(transform->GetUp(),
                   frontMultFar + transform->GetRight() * halfHSide)};
    frustum.topFace = {
        transform->GetPosition(),
        glm::cross(transform->GetRight(),
                   frontMultFar - transform->GetUp() * halfVSide)};
    frustum.bottomFace = {
        transform->GetPosition(),
        glm::cross(frontMultFar + transform->GetUp() * halfVSide,
                   transform->GetRight())};

    return frustum;
  }

  glm::mat4 GetViewMatrix() const {
    const auto *cameraC = GetComponent<CameraComponent>();
    return cameraC->GetViewMatrix();
  }
};
