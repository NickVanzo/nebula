#pragma once
#include "../enums/keyMapping.hpp"

// Event base class
class Event {
public:
  virtual ~Event() = default;

  // Get the type of the event
  virtual const char *GetType() const = 0;

  // Clone the event (for queued events)
  virtual Event *Clone() const = 0;
};

// Macro to help define event types
#define DEFINE_EVENT_TYPE(type)                                                \
  static const char *GetStaticType() { return #type; }                         \
  virtual const char *GetType() const override { return GetStaticType(); }     \
  virtual Event *Clone() const override { return new type(*this); }