#pragma once

namespace keybinder {
// A confirmation can only follow a release observed after the request began.
class VoiceConfirmationLatch {
public:
    void Reset() { armed_ = false; }
    void Observe(bool allowed, bool keyDown) {
        if (!allowed) armed_ = false;
        else if (!keyDown) armed_ = true;
    }
    bool Press(bool allowed) {
        if (!allowed || !armed_) return false;
        armed_ = false;
        return true;
    }
private:
    bool armed_ = false;
};
}
