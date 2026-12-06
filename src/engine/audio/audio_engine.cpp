#include "engine/audio/audio_engine.h"

#define MINIAUDIO_IMPLEMENTATION
#include "engine/core/log.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <memory>
#include <unordered_map>
#include <vector>

#include <miniaudio.h>

namespace engine::audio {

namespace {

constexpr float kTwoPi = 6.28318530718f;

struct AudioState {
  bool initialized = false;
  bool using_null_backend = false;
  bool has_null_context = false;
  float master_volume = 1.0f;
  float music_volume = 1.0f;
  bool music_playing = false;
  bool music_loaded = false;
  std::string current_music_path;
  std::uint32_t next_handle_id = 1;
  std::unordered_map<std::uint32_t, std::string> loaded_sounds;

  ma_context null_context{};
  ma_engine engine{};
  ma_sound music_sound{};
  std::vector<std::unique_ptr<ma_sound>> active_voices;
};

AudioState& GetState() {
  static AudioState state;
  return state;
}

void WriteWavFile(const std::string& path, const std::vector<std::int16_t>& samples,
                  int sample_rate) {
  const std::uint32_t data_size = static_cast<std::uint32_t>(samples.size() * sizeof(std::int16_t));
  const std::uint32_t chunk_size = 36 + data_size;

  std::ofstream out(path, std::ios::binary);
  if (!out) {
    return;
  }
  auto write_u32 = [&](std::uint32_t v) { out.write(reinterpret_cast<const char*>(&v), 4); };
  auto write_u16 = [&](std::uint16_t v) { out.write(reinterpret_cast<const char*>(&v), 2); };

  out.write("RIFF", 4);
  write_u32(chunk_size);
  out.write("WAVE", 4);
  out.write("fmt ", 4);
  write_u32(16);
  write_u16(1);  // PCM
  write_u16(1);  // Mono
  write_u32(static_cast<std::uint32_t>(sample_rate));
  write_u32(static_cast<std::uint32_t>(sample_rate * 2));
  write_u16(2);
  write_u16(16);
  out.write("data", 4);
  write_u32(data_size);
  out.write(reinterpret_cast<const char*>(samples.data()), data_size);
}

void GenerateSynthSfxWav(const std::string& path, float base_freq_hz, float duration_sec) {
  constexpr int kSampleRate = 44100;
  const int count = static_cast<int>(kSampleRate * duration_sec);
  std::vector<std::int16_t> samples(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    const float progress = static_cast<float>(i) / static_cast<float>(count);
    const float env = (1.0f - progress) * (1.0f - progress);
    const float freq = base_freq_hz * (1.0f + 0.35f * (1.0f - progress));
    const float val =
        std::sin(kTwoPi * freq * t) * 0.75f + std::sin(kTwoPi * freq * 2.0f * t) * 0.25f;
    samples[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(val * env * 18000.0f);
  }
  WriteWavFile(path, samples, kSampleRate);
}

void GenerateSynthMusicWav(const std::string& path) {
  constexpr int kSampleRate = 44100;
  constexpr float kDuration = 4.0f;
  const int count = static_cast<int>(kSampleRate * kDuration);
  std::vector<std::int16_t> samples(static_cast<std::size_t>(count));
  const float notes[4] = {261.63f, 329.63f, 392.00f, 523.25f};  // C4 E4 G4 C5
  for (int i = 0; i < count; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    const int step = static_cast<int>(t * 2.0f) % 4;
    const float local_t = std::fmod(t * 2.0f, 1.0f);
    const float env = std::sin(3.14159265f * local_t);
    const float pad =
        0.25f * std::sin(kTwoPi * 130.81f * t) + 0.18f * std::sin(kTwoPi * 196.00f * t);
    const float arp = 0.32f * std::sin(kTwoPi * notes[step] * t) * env;
    samples[static_cast<std::size_t>(i)] = static_cast<std::int16_t>((pad + arp) * 14000.0f);
  }
  WriteWavFile(path, samples, kSampleRate);
}

void ReapFinishedVoices(AudioState& s) {
  s.active_voices.erase(std::remove_if(s.active_voices.begin(), s.active_voices.end(),
                                       [](const std::unique_ptr<ma_sound>& voice) {
                                         if (!voice) {
                                           return true;
                                         }
                                         if (ma_sound_at_end(voice.get()) == MA_TRUE ||
                                             ma_sound_is_playing(voice.get()) == MA_FALSE) {
                                           ma_sound_uninit(voice.get());
                                           return true;
                                         }
                                         return false;
                                       }),
                        s.active_voices.end());
}

}  // namespace

bool AudioEngine::Initialize() {
  auto& s = GetState();
  if (s.initialized) {
    return true;
  }

  s.using_null_backend = false;
  s.has_null_context = false;

  if (ma_engine_init(nullptr, &s.engine) != MA_SUCCESS) {
    // Graceful fallback to null backend for headless CI / no audio device
    ma_backend backends[] = {ma_backend_null};
    if (ma_context_init(backends, 1, nullptr, &s.null_context) != MA_SUCCESS) {
      ENGINE_LOG_ERROR("[AudioEngine] Failed to initialize miniaudio context.");
      return false;
    }
    s.has_null_context = true;
    ma_engine_config cfg = ma_engine_config_init();
    cfg.pContext = &s.null_context;
    if (ma_engine_init(&cfg, &s.engine) != MA_SUCCESS) {
      ma_context_uninit(&s.null_context);
      s.has_null_context = false;
      ENGINE_LOG_ERROR("[AudioEngine] Failed to initialize miniaudio null engine.");
      return false;
    }
    s.using_null_backend = true;
  }

  ma_engine_set_volume(&s.engine, s.master_volume);
  s.initialized = true;
  ENGINE_LOG_INFO(std::string("[AudioEngine] Initialized (miniaudio, ") +
                  (s.using_null_backend ? "null backend" : "hardware mixer") + ").");
  return true;
}

void AudioEngine::Shutdown() {
  auto& s = GetState();
  if (!s.initialized) {
    return;
  }

  StopMusic();
  for (auto& voice : s.active_voices) {
    if (voice) {
      ma_sound_uninit(voice.get());
    }
  }
  s.active_voices.clear();
  s.loaded_sounds.clear();
  s.current_music_path.clear();

  ma_engine_uninit(&s.engine);
  if (s.has_null_context) {
    ma_context_uninit(&s.null_context);
    s.has_null_context = false;
  }

  s.initialized = false;
  s.using_null_backend = false;
  ENGINE_LOG_INFO("[AudioEngine] Shut down.");
}

bool AudioEngine::IsInitialized() {
  return GetState().initialized;
}

SoundHandle AudioEngine::LoadSound(const std::string& path) {
  auto& s = GetState();
  if (!s.initialized || path.empty()) {
    return SoundHandle{0};
  }
  const std::uint32_t id = s.next_handle_id++;
  s.loaded_sounds[id] = path;
  return SoundHandle{id};
}

void AudioEngine::PlaySfx(SoundHandle handle, float volume, float pitch) {
  auto& s = GetState();
  if (!s.initialized || !handle.IsValid()) {
    return;
  }
  auto it = s.loaded_sounds.find(handle.id);
  if (it == s.loaded_sounds.end()) {
    return;
  }

  ReapFinishedVoices(s);

  std::string play_path = it->second;
  if (!std::filesystem::exists(play_path)) {
    play_path =
        (std::filesystem::temp_directory_path() / ("age_sfx_" + std::to_string(handle.id) + ".wav"))
            .string();
    if (!std::filesystem::exists(play_path)) {
      const float freq = 440.0f + static_cast<float>((handle.id % 5) * 110);
      GenerateSynthSfxWav(play_path, freq, 0.14f);
    }
  }

  auto voice = std::make_unique<ma_sound>();
  const ma_result res = ma_sound_init_from_file(&s.engine, play_path.c_str(), MA_SOUND_FLAG_DECODE,
                                                nullptr, nullptr, voice.get());
  if (res != MA_SUCCESS) {
    ENGINE_LOG_WARN("[AudioEngine] Failed to decode SFX: " + play_path);
    return;
  }

  ma_sound_set_volume(voice.get(), std::clamp(volume, 0.0f, 2.0f));
  ma_sound_set_pitch(voice.get(), std::clamp(pitch, 0.25f, 4.0f));
  ma_sound_start(voice.get());
  s.active_voices.push_back(std::move(voice));
}

bool AudioEngine::PlayMusic(const std::string& path, bool loop, float volume) {
  auto& s = GetState();
  if (!s.initialized || path.empty()) {
    return false;
  }

  StopMusic();

  std::string play_path = path;
  if (!std::filesystem::exists(play_path)) {
    play_path = (std::filesystem::temp_directory_path() / "age_music_synth.wav").string();
    if (!std::filesystem::exists(play_path)) {
      GenerateSynthMusicWav(play_path);
    }
  }

  const ma_result res = ma_sound_init_from_file(&s.engine, play_path.c_str(), MA_SOUND_FLAG_STREAM,
                                                nullptr, nullptr, &s.music_sound);
  if (res != MA_SUCCESS) {
    ENGINE_LOG_WARN("[AudioEngine] Failed to stream music: " + play_path);
    return false;
  }

  s.music_loaded = true;
  s.music_volume = std::clamp(volume, 0.0f, 2.0f);
  ma_sound_set_looping(&s.music_sound, loop ? MA_TRUE : MA_FALSE);
  ma_sound_set_volume(&s.music_sound, s.music_volume);
  ma_sound_start(&s.music_sound);
  s.current_music_path = path;
  s.music_playing = true;
  return true;
}

void AudioEngine::StopMusic() {
  auto& s = GetState();
  if (s.music_loaded) {
    ma_sound_stop(&s.music_sound);
    ma_sound_uninit(&s.music_sound);
    s.music_loaded = false;
  }
  s.music_playing = false;
  s.current_music_path.clear();
}

bool AudioEngine::IsMusicPlaying() {
  return GetState().music_playing;
}

void AudioEngine::SetMusicVolume(float volume) {
  auto& s = GetState();
  s.music_volume = std::clamp(volume, 0.0f, 2.0f);
  if (s.music_loaded) {
    ma_sound_set_volume(&s.music_sound, s.music_volume);
  }
}

void AudioEngine::SetMasterVolume(float volume) {
  auto& s = GetState();
  s.master_volume = std::clamp(volume, 0.0f, 1.0f);
  if (s.initialized) {
    ma_engine_set_volume(&s.engine, s.master_volume);
  }
}

float AudioEngine::GetMasterVolume() {
  return GetState().master_volume;
}

std::size_t AudioEngine::GetActiveVoiceCount() {
  auto& s = GetState();
  if (s.initialized) {
    ReapFinishedVoices(s);
  }
  return s.active_voices.size();
}

bool AudioEngine::IsUsingNullBackend() {
  return GetState().using_null_backend;
}

}  // namespace engine::audio
