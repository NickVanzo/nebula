#pragma once
#include "cameraComponent.hpp"
#include "entity.hpp"
#include "frustum.hpp"
#include "transformComponent.hpp"
#include <glm/trigonometric.hpp>

class Camera : Entity {
public:
  Camera(float farDistance, float nearDistance)
      : zFar(farDistance), zNear(nearDistance) {
    AddComponent<TransformComponent>();
    AddComponent<CameraComponent>();
  }

  Frustum GetFrustum() {
    Frustum frustum;
    const auto *cameraC = GetComponent<CameraComponent>();

    const float fovRadians = glm::radians(cameraC->GetFOV());
    const float halfVSide = zFar * tanf(fovRadians * .5f);
    const float halfHSide = halfVSide * cameraC->GetAspectRatio();

    const auto *transform = GetComponent<TransformComponent>();
    const glm::vec3 frontMultFar = zFar * transform->GetFront();


    frustum.nearFace = {transform->GetPosition() + zNear * transform->GetFront(),
                        transform->GetFront()};
    frustum.farFace = {transform->GetPosition() + frontMultFar, -transform->GetFront()};
    frustum.rightFace = {
        transform->GetPosition(),
        glm::cross(frontMultFar - transform->GetRight() * halfHSide, transform->GetUp())};
    frustum.leftFace = {
        transform->GetPosition(),
        glm::cross(transform->GetUp(), frontMultFar + transform->GetRight() * halfHSide)};
    frustum.topFace = {
        transform->GetPosition(),
        glm::cross(transform->GetRight(), frontMultFar - transform->GetUp() * halfVSide)};
    frustum.bottomFace = {
        transform->GetPosition(),
        glm::cross(frontMultFar + transform->GetUp() * halfVSide, transform->GetRight())};

    return frustum;
  }

private:
  float zFar;
  float zNear;
};