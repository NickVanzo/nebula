#pragma once

#include <memory>
#include <stdexcept>
#include <string>
#include <vulkan/vulkan_raii.hpp>

#ifndef GLFW_INCLUDE_VULKAN
#define GLFW_INCLUDE_VULKAN
#endif
#include <GLFW/glfw3.h>

// Owns GLFW initialization and the application's single window.
class Window {
public:
  Window() { initWindow(); }

  ~Window() {
    glfwDestroyWindow(window);
    glfwTerminate();
  }

  Window(const Window &) = delete;
  Window &operator=(const Window &) = delete;
  Window(Window &&) = delete;
  Window &operator=(Window &&) = delete;

  vk::raii::SurfaceKHR createSurface(const vk::raii::Instance &instance) const {
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    const VkResult result =
        glfwCreateWindowSurface(*instance, window, nullptr, &surface);
    if (result != VK_SUCCESS) {
      throw std::runtime_error(
          "Failed to create the window's Vulkan surface (VkResult " +
          std::to_string(result) +
          "). Check the instance's required GLFW extensions.");
    }
    return vk::raii::SurfaceKHR(instance, surface);
  }

  GLFWwindow *GetHandle() const { return window; }

  bool WindowShouldClose() {
    return glfwWindowShouldClose(window);
  }

  void PollOSEvents() {
    glfwPollEvents();
  }

private:
  void initWindow() {
    if (glfwInit() != GLFW_TRUE) {
      throw std::runtime_error(
          "Failed to initialize GLFW. Check window-system availability.");
    }

    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    window =
        glfwCreateWindow(WIDTH, HEIGHT, "Vulkan Particles", nullptr, nullptr);
    if (!window) {
      glfwTerminate();
      throw std::runtime_error("Failed to create the GLFW window. Check "
                               "window-system availability.");
    }

    glfwSetWindowUserPointer(window, this);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
  }

  static constexpr int WIDTH = 1600;
  static constexpr int HEIGHT = 1200;
  GLFWwindow *window = nullptr;
};
