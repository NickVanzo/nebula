#pragma once
#include "event.hpp"

class EventDispatcher {
private:
  const Event &event;

public:
  explicit EventDispatcher(const Event &e) : event(e) {}

  // Dispatch event to handler if types match
  template <typename T, typename F> bool Dispatch(const F &handler) {
    if (event.GetType() == T::GetStaticType()) {
      handler(static_cast<const T &>(event));
      return true;
    }
    return false;
  }
};