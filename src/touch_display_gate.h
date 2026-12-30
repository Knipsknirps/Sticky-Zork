#pragma once

class TouchDisplayGate {
public:
    bool update(bool touching, bool display_current)
    {
        if (!touching) {
            active_ = false;
            ignored_ = false;
        } else if (!active_ && !ignored_) {
            active_ = display_current;
            ignored_ = !display_current;
        }
        return active_;
    }

private:
    bool active_ = false;
    bool ignored_ = false;
};
