#pragma once
#include "../events/eventBus.hpp"
#include "../events/keyPressEvent.hpp"
#include "../events/keyReleaseEvent.hpp"
#include "../events/mouseMovedEvent.hpp"

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

// Input system that generates events
class InputSystem {
private:
  GLFWwindow &window;
  const std::pair<int, Key> bindings[4] = {
      {GLFW_KEY_W, Key::W},
      {GLFW_KEY_S, Key::S},
      {GLFW_KEY_A, Key::A},
      {GLFW_KEY_D, Key::D},
  };

  // Key states
  std::unordered_map<Key, bool> keyStates;

  void UpdateKeboard() {
    for (const auto &[glfwKey, key] : bindings) {
      if (glfwGetKey(&window, glfwKey) == GLFW_PRESS) {
        ProcessKeyPress(key, false);
      } else {
        ProcessKeyRelease(key);
      }
    }
  }

  void UpdateMouse() {
    double xposTmp, yposTmp;
    glfwGetCursorPos(&window, &xposTmp, &yposTmp);
    MousedMovedEvent event(xposTmp, yposTmp);
    EventBus::GetInstance()->PublishEvent(event);
  }

public:
  explicit InputSystem(GLFWwindow &window) : window(window) {}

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