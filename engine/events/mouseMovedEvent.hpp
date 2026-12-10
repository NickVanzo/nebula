#pragma once
#include "event.hpp"

class MousedMovedEvent : public Event {
private:
  float xDisplacement, yDisplacement;

public:
  MousedMovedEvent(float xDisplacement, float yDisplacement)
      : xDisplacement(xDisplacement), yDisplacement(yDisplacement) {}
  const float GetDisplacementX() const { return xDisplacement; };
  const float GetDisplacementY() const { return yDisplacement; };

  DEFINE_EVENT_TYPE(MousedMovedEvent);
};