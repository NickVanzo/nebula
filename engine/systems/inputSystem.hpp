#pragma once
#include "../events/eventBus.hpp"
#include "../events/eventDispatcher.hpp"
#include "../events/keyPressEvent.hpp"
#include "../events/keyReleaseEvent.hpp"
#include "../events/mouseMovedEvent.hpp"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

// Input system that generates events
class InputSystem {
private:
  GLFWwindow &window;

  // Key states
  std::unordered_map<Key, bool> keyStates;

  void UpdateKeboard() {
    int keyPressed = glfwGetKey(&window, GLFW_KEY_W);
    Key keyPressedRemapped = Key::Unknown;

    switch (keyPressed) {
    case GLFW_KEY_W:
      keyPressedRemapped = Key::W;
      break;
    case GLFW_KEY_S:
      keyPressedRemapped = Key::S;
      break;
    case GLFW_KEY_D:
      keyPressedRemapped = Key::D;
      break;
    case GLFW_KEY_A:
      keyPressedRemapped = Key::A;
      break;
    }
    ProcessKeyPress(keyPressedRemapped, false);
  }

  void UpdateMouse() {
    double xposTmp, yposTmp;
    glfwGetCursorPos(&window, &xposTmp, &yposTmp);
    MousedMovedEvent event(xposTmp, yposTmp);
    EventBus::GetInstance()->PublishEvent(event);
  }

public:
  explicit InputSystem(EventBus &bus, GLFWwindow &window) : window(window) {}

  void Update() {
    UpdateKeboard();
    UpdateMouse();
  }

  void ProcessKeyPress(Key keyCode, bool repeat) {
    bool &keyState = keyStates[keyCode];

    if (!keyState || repeat) {
      // Key was not pressed before or this is a repeat
      KeyPressEvent event(keyCode, repeat);
      EventBus::GetInstance()->PublishEvent(event);
    }

    keyState = true;
  }

  void ProcessKeyRelease(Key keyCode) {
    bool &keyState = keyStates[keyCode];

    if (keyState) {
      // Key was pressed before
      KeyReleaseEvent event(keyCode);
      EventBus::GetInstance()->PublishEvent(event);
    }

    keyState = false;
  }
};