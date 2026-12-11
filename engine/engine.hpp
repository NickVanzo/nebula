#pragma once
#include "entities/camera.hpp"
#include "chrono"
#include "engineContext.hpp"
#include "renderer/renderer.hpp"
#include "systems/inputSystem.hpp"
#include "window.hpp"
#include <chrono>

class Engine {
public:
  Engine()
      : camera(), window(), engineContext(window),
        renderer(engineContext.GetPhyisicalDevice(),
                 engineContext.GetLogicalDevice(), engineContext.GetSurface(),
                 window, engineContext.GetComputeQueue(),
                 engineContext.GetGraphicsQueue(),
                 engineContext.GetMaxUsableSampleCount(), camera,
                 engineContext.GetGraphicsAndComputeIndex()),
        inputSystem(*window.GetHandle()) {}

  void Initialize() { camera.Initialize(); }

  void Run() {
    auto previous = std::chrono::steady_clock::now();
    while (!window.WindowShouldClose()) {
      // variable timestep from: https: //
      // mightyprofessionalgaming.com/tutorials/game-loop-from-scratch
      auto now = std::chrono::steady_clock::now();
      double dt = std::chrono::duration<double>(now - previous).count();
      previous = now;

      window.PollOSEvents();
      inputSystem.Update();
      camera.Update(dt); 
      renderer.Render();
    }
  }

private:
  Camera camera;
  Window window;
  InputSystem inputSystem;
  EngineContext engineContext;
  vk::SampleCountFlagBits msaaSamples = vk::SampleCountFlagBits::e1;
  Renderer renderer;
};