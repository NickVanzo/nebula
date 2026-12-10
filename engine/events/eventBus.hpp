#pragma once
#include "eventListener.hpp"
#include <queue>
#include <vector>

// Event bus
class EventBus {
private:
  std::vector<EventListener *> listeners;
  std::queue<std::unique_ptr<Event>> eventQueue;
  std::mutex queueMutex;
  bool immediateMode = true;
  EventBus() = default;

protected:
  inline static EventBus *singleton_ = nullptr;
  std::string value_;

public:
  EventBus(EventBus &other) = delete;
  void operator=(const EventBus &) = delete;

  static EventBus *GetInstance() {
    /**
     * This is a safer way to create an instance. instance = new Singleton is
     * dangeruous in case two instance threads wants to access at the same time
     */
    if (singleton_ == nullptr) {
      singleton_ = new EventBus();
    }
    return singleton_;
  }

  void SetImmediateMode(bool immediate) { immediateMode = immediate; }

  void AddListener(EventListener *listener) { listeners.push_back(listener); }

  void RemoveListener(EventListener *listener) {
    auto it = std::find(listeners.begin(), listeners.end(), listener);
    if (it != listeners.end()) {
      listeners.erase(it);
    }
  }

  void PublishEvent(const Event &event) {
    if (immediateMode) {
      // Dispatch event immediately
      for (auto listener : listeners) {
        listener->OnEvent(event);
      }
    } else {
      // Queue event for later processing
      std::lock_guard<std::mutex> lock(queueMutex);
      eventQueue.push(std::unique_ptr<Event>(event.Clone()));
    }
  }

  void ProcessEvents() {
    if (immediateMode)
      return;

    std::queue<std::unique_ptr<Event>> currentEvents;

    {
      std::lock_guard<std::mutex> lock(queueMutex);
      std::swap(currentEvents, eventQueue);
    }

    while (!currentEvents.empty()) {
      auto &event = *currentEvents.front();

      for (auto listener : listeners) {
        listener->OnEvent(event);
      }

      currentEvents.pop();
    }
  }
};
