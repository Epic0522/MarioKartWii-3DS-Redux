#pragma once
#include <cstdint>

namespace mkw {
class ItemButton {
public:
    void reset() { *this = {}; }

    // One short missing HID report must not release a trailed item or arm
    // another press of the same button.
    void sample(std::uint64_t nowMs, bool pressed) {
        if (pressed) {
            held_ = true;
            releasing_ = false;
        } else if (held_) {
            if (!releasing_) {
                releaseAt_ = nowMs;
                releasing_ = true;
            } else if (nowMs - releaseAt_ >= ReleaseDebounceMs) {
                held_ = releasing_ = false;
            }
        }
    }
    bool held() const { return held_; }

private:
    static constexpr unsigned ReleaseDebounceMs = 24;
    std::uint64_t releaseAt_ = 0;
    bool held_ = false;
    bool releasing_ = false;
};
}
