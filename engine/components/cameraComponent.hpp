#pragma once
#include "component.hpp"
#include "../entities/entity.hpp"
#include <glm/detail/qualifier.hpp>
#include <glm/glm.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include "transformComponent.hpp"
#include <glm/gtx/quaternion.hpp>
#include <glm/gtx/transform.hpp>

// Camera component
// Defines a viewpoint for rendering the scene by managing view and projection
// matrices
class CameraComponent : public Component {
private:
  float fieldOfView = 45.0f;
  float aspectRatio = 16.0f / 9.0f;
  float nearPlane = 0.1f;
  float farPlane = 1000.0f;

  glm::mat4 viewMatrix = glm::mat4(1.0f);
  // mutable: GetProjectionMatrix() is logically const (it just returns a
  // matrix) even though it lazily recomputes and caches that matrix on
  // first access after the projection parameters change.
  mutable glm::mat4 projectionMatrix = glm::mat4(1.0f);
  mutable bool projectionDirty = true;

public:
  void SetPerspective(float fov, float aspect, float near, float far) {
    fieldOfView = fov;
    aspectRatio = aspect;
    nearPlane = near;
    farPlane = far;
    projectionDirty = true;
  }

  glm::mat4 GetViewMatrix() const {
    // Get transform component
    auto transform = GetOwner()->GetComponent<TransformComponent>();
    if (transform) {
      // Calculate view matrix from transform
      glm::vec3 position = transform->GetPosition();
      glm::quat rotation = transform->GetRotation();

      // Forward vector (local -Z)
      glm::vec3 forward = rotation * glm::vec3(0.0f, 0.0f, -1.0f);
      // Up vector (local +Y)
      glm::vec3 up = rotation * glm::vec3(0.0f, 1.0f, 0.0f);

      return glm::lookAt(position, position + forward, up);
    }
    return glm::mat4(1.0f);
  }

  glm::mat4 GetProjectionMatrix() const {
    if (projectionDirty) {
      projectionMatrix = glm::perspective(glm::radians(fieldOfView),
                                          aspectRatio, nearPlane, farPlane);
      projectionDirty = false;
    }
    return projectionMatrix;
  }

  const float GetFOV() const { return fieldOfView; }

  const float GetAspectRatio() const { return aspectRatio; }

  const float GetFarPlane() const { return farPlane; }

  const float GetNearPlane() const { return nearPlane; }
};
