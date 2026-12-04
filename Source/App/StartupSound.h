#pragma once

namespace ethereal::startup_sound
{
    /** Plays the embedded startup sound asynchronously through the system's default
        output (shared mode, independent of Ethereal's own audio device). No-op on
        platforms without a native one-shot player. */
    void play();

    /** Stops the startup sound if it is still playing. */
    void stop();
}
