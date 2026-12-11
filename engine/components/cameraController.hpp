#pragma once
#include "../events/eventBus.hpp"
#include "../events/eventDispatcher.hpp"
#include "../events/eventListener.hpp"
#include "../events/keyPressEvent.hpp"
#include "../events/keyReleaseEvent.hpp"
#include "../events/mouseMovedEvent.hpp"
#include "./cameraComponent.hpp"
#include "component.hpp"
#include "transformComponent.hpp"

// Component that listens for events
class CameraController : public Component, public EventListener {
private:
  CameraComponent *camera;
  float moveSpeed = 50.0f;
  float rotateSpeed = 0.1f;

  bool moveForward = false;
  bool moveBackward = false;
  bool moveLeft = false;
  bool moveRight = false;

  // rotation vars
  double rotationXpos = 0.0, rotationYpos = 0.0;
  double rotationDeltaX = 0.0, rotationDeltaY = 0.0;
  float pitch{0.f};
  float yaw{0.f};

public:
  void Initialize() override {
    camera = GetOwner()->GetComponent<CameraComponent>();

    // Register as event listener
    EventBus::GetInstance()->AddListener(this);
  }

  void Update(float deltaTime) override {
    if (!camera)
      return;

    UpdateMovement(deltaTime);
    UpdateRotation();
  }

  void UpdateMovement(float deltaTime) {
    glm::vec3 movement(0.0f);
    auto const rotation = GetRotationMatrix();

    if (moveForward)
      movement.z -= 1.0f;
    if (moveBackward)
      movement.z += 1.0f;
    if (moveLeft)
      movement.x -= 1.0f;
    if (moveRight)
      movement.x += 1.0f;

    if (glm::length(movement) > 0.0f) {
      movement =
          rotation *
          glm::vec4(glm::normalize(movement) * moveSpeed * deltaTime, 0.0f);

      auto transform = GetOwner()->GetComponent<TransformComponent>();
      if (transform) {
        glm::vec3 position = transform->GetPosition();
        position += movement;
        transform->SetPosition(position);
      }
    }
  }

  void UpdateRotation() {
    yaw -= (float)(rotationDeltaX) / 200.f;
    pitch -= (float)(rotationDeltaY) / 200.f;

    rotationXpos += rotationDeltaX;
    rotationYpos += rotationDeltaY;

    rotationDeltaX = 0.0f;
    rotationDeltaY = 0.0f;

    auto transformComponent = GetOwner()->GetComponent<TransformComponent>();
    transformComponent->SetRotation(GetRotationMatrix());
  }

  glm::mat4 GetRotationMatrix() {
    // fairly typical FPS style camera. we join the pitch and yaw rotations into
    // the final rotation matrix

    glm::quat pitchRotation = glm::angleAxis(pitch, glm::vec3{1.f, 0.f, 0.f});
    glm::quat yawRotation = glm::angleAxis(yaw, glm::vec3{0.f, -1.f, 0.f});

    return glm::toMat4(yawRotation) * glm::toMat4(pitchRotation);
  }

  void OnEvent(const Event &event) override {
    EventDispatcher dispatcher(event);

    // Handle key press events
    dispatcher.Dispatch<KeyPressEvent>([this](const KeyPressEvent &e) {
      switch (e.GetKeyCode()) {
      case Key::Unknown:
        break;
      case Key::W:
        moveForward = true;
        break;
      case Key::S:
        moveBackward = true;
        break;
      case Key::A:
        moveLeft = true;
        break;
      case Key::D:
        moveRight = true;
        break;
      }
      return false;
    });

    // Handle key release events
    dispatcher.Dispatch<KeyReleaseEvent>([this](const KeyReleaseEvent &e) {
      switch (e.GetKeyCode()) {
      case Key::Unknown:
        break;
      case Key::W:
        moveForward = false;
        break;
      case Key::S:
        moveBackward = false;
        break;
      case Key::A:
        moveLeft = false;
        break;
      case Key::D:
        moveRight = false;
        break;
      }
      return false;
    });

    dispatcher.Dispatch<MousedMovedEvent>([this](const MousedMovedEvent &e) {
      if (rotationXpos != e.GetDisplacementX() ||
          rotationYpos != e.GetDisplacementY()) {
        rotationDeltaX = e.GetDisplacementX() - rotationXpos;
        rotationDeltaY = e.GetDisplacementY() - rotationYpos;
      }
    });
  }

  ~CameraController() override {
    // Unregister as event listener
    EventBus::GetInstance()->RemoveListener(this);
  }
};
