#ifndef ENGINE_AUDIO_AUDIO_ENGINE_H_
#define ENGINE_AUDIO_AUDIO_ENGINE_H_

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::audio {

struct SoundHandle {
  std::uint32_t id = 0;
  bool IsValid() const {
    return id != 0;
  }
};

struct SpatialAudioParams {
  float volume_scale = 1.0f;
  float pan = 0.0f;
};

/**
 * @brief Cross-platform real-time audio mixer abstraction (backed by miniaudio)
 * for polyphonic SFX playback, looping music streaming, audio buses, and 2D
 * spatial audio panning.
 */
class AudioEngine {
 public:
  static bool Initialize();
  static void Shutdown();
  static bool IsInitialized();

  static SoundHandle LoadSound(const std::string& path);
  static void PlaySfx(SoundHandle handle, float volume = 1.0f, float pitch = 1.0f);
  static void PlaySfxAt(SoundHandle handle, float x, float y, float max_distance = 600.0f,
                        float volume = 1.0f, float pitch = 1.0f);

  static bool PlayMusic(const std::string& path, bool loop = true, float volume = 1.0f);
  static void StopMusic();
  static void PauseMusic();
  static void ResumeMusic();
  static bool IsMusicPlaying();
  static bool IsMusicPaused();
  static void SetMusicVolume(float volume);
  static float GetMusicVolume();

  static void SetSfxVolume(float volume);
  static float GetSfxVolume();

  static void PauseAll();
  static void ResumeAll();

  static void SetListenerPosition(float x, float y);
  static void GetListenerPosition(float* out_x, float* out_y);
  static SpatialAudioParams ComputeSpatialAudioParams(float sound_x, float sound_y,
                                                      float listener_x, float listener_y,
                                                      float max_distance = 600.0f);

  static void SetMasterVolume(float volume);
  static float GetMasterVolume();

  static std::size_t GetActiveVoiceCount();
  static bool IsUsingNullBackend();
};

}  // namespace engine::audio

#endif  // ENGINE_AUDIO_AUDIO_ENGINE_H_
