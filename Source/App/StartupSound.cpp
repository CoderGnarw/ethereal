#include "StartupSound.h"
#include <juce_core/juce_core.h>
#include "EtherealAppAssets.h"

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <mmsystem.h>
 #pragma comment (lib, "winmm.lib")
#endif

namespace ethereal::startup_sound
{

void play()
{
   #if JUCE_WINDOWS
    // The WAV lives in static binary data, so the memory stays valid for the whole playback.
    PlaySoundW (reinterpret_cast<LPCWSTR> (EtherealAppAssets::ethereal_startup_wav), nullptr,
                SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
   #endif
}

void stop()
{
   #if JUCE_WINDOWS
    PlaySoundW (nullptr, nullptr, 0);
   #endif
}

} // namespace ethereal::startup_sound
