#pragma once
#include "camera.hpp"
#include "engineContext.hpp"
#include "renderer/renderer.hpp"
#include "window.hpp"

class Engine {
public:
  Engine()
      : camera(), window(), engineContext(window),
        renderer(engineContext.GetPhyisicalDevice(),
                 engineContext.GetLogicalDevice(), engineContext.GetSurface(),
                 window, engineContext.GetComputeQueue(),
                 engineContext.GetGraphicsQueue(),
                 engineContext.GetMaxUsableSampleCount(), camera,
                 engineContext.GetGraphicsAndComputeIndex()) {}

    void Update() {
      
    }
private:
  Camera camera;
  Window window;
  EngineContext engineContext;
  vk::SampleCountFlagBits msaaSamples = vk::SampleCountFlagBits::e1;
  Renderer renderer;
};