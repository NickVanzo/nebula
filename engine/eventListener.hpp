#pragma once
#include "events/event.hpp"

// Event listener interface
class EventListener {
public:
  virtual ~EventListener() = default;
  virtual void OnEvent(const Event &event) = 0;
};
