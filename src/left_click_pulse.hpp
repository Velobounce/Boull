#pragma once

// With a physical hold, release first and restore the press only if still valid.
// Without a physical hold, always finish our synthetic press with a release.
template<class Send, class Wait, class CanRestore>
bool SendLeftClickPulse(bool physicallyHeld, Send send, Wait wait, CanRestore canRestore) {
    if (!send(!physicallyHeld)) return false;
    wait();
    if (physicallyHeld && !canRestore()) return false;
    return send(physicallyHeld);
}
