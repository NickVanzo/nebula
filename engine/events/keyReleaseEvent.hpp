#pragma once
#include "event.hpp"

class KeyReleaseEvent : public Event {
private:
  Key keyCode;

public:
  KeyReleaseEvent(Key key) : keyCode(key) {}

  Key GetKeyCode() const { return keyCode; }

  DEFINE_EVENT_TYPE(KeyReleaseEvent)
};