#pragma once
#include "event.hpp"

class EventListener {
public:
  virtual ~EventListener() = default;
  virtual void OnEvent(const Event &event) = 0;
};
