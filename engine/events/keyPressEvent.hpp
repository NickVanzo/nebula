#pragma once
#include "event.hpp"

class KeyPressEvent : public Event {
private:
    Key keyCode;
    bool repeat;

public:
    KeyPressEvent(Key key, bool isRepeat) : keyCode(key), repeat(isRepeat) {}

    Key GetKeyCode() const { return keyCode; }
    bool IsRepeat() const { return repeat; }

    DEFINE_EVENT_TYPE(KeyPressEvent)
};