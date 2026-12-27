#pragma once

class RefreshPolicy {
public:
    bool full_required() const { return !valid_ || partials_ >= 48; }
    bool has_frame() const { return valid_; }

    void completed(bool full)
    {
        valid_ = true;
        if (full) partials_ = 0;
        else ++partials_;
    }

    void failed()
    {
        valid_ = false;
        partials_ = 0;
    }

private:
    unsigned partials_ = 0;
    bool valid_ = false;
};
