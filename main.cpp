#include "engine/engine.hpp"
#include <cstdlib>
#include <exception>
#include <iostream>

int main() {
  try {
    Engine engine;
    engine.Initialize();
    engine.Run();
  } catch (const std::exception &error) {
    std::cerr << "Engine failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
