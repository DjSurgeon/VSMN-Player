#pragma once

#include <SDL2/SDL.h>

#include <mutex>
#include <stdexcept>
#include <string>

namespace iptv::renderer::internal {

inline std::mutex& sdlAudioInitMutex() noexcept {
  static std::mutex m;
  return m;
}

inline int& sdlAudioRefCount() noexcept {
  static int count{0};
  return count;
}

/** @brief Thread-safely acquires the ref-counted SDL_INIT_AUDIO subsystem. */
inline void acquireSdlAudioSubsystem() {
  std::lock_guard<std::mutex> lock{sdlAudioInitMutex()};
  int& count = sdlAudioRefCount();
  if (count == 0) {
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
      throw std::runtime_error(std::string("Failed to initialize SDL audio: ") + SDL_GetError());
    }
  }
  ++count;
}

/** @brief Thread-safely releases the ref-counted SDL_INIT_AUDIO subsystem. */
inline void releaseSdlAudioSubsystem() noexcept {
  std::lock_guard<std::mutex> lock{sdlAudioInitMutex()};
  int& count = sdlAudioRefCount();
  if (count > 0) {
    --count;
    if (count == 0) {
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
      if (SDL_WasInit(0) == 0) {
        SDL_Quit();
      }
    }
  }
}

}  // namespace iptv::renderer::internal
