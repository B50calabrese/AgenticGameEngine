#include "engine/audio/audio_engine.h"

#define MINIAUDIO_IMPLEMENTATION
#include "engine/core/log.h"

#include <algorithm>
#include <array>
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
constexpr std::size_t kVoicesPerSound = 8;

struct LoadedSound {
  std::string source_path;
  std::string resolved_path;
  ma_sound prototype{};
  bool prototype_loaded = false;
  std::array<std::unique_ptr<ma_sound>, kVoicesPerSound> voices;
  std::array<float, kVoicesPerSound> voice_base_volumes{};
  std::array<bool, kVoicesPerSound> voice_paused{};
  std::size_t voice_count = 0;
  std::size_t next_steal_index = 0;
};

struct AudioState {
  bool initialized = false;
  bool using_null_backend = false;
  bool has_null_context = false;
  float master_volume = 1.0f;
  float sfx_volume = 1.0f;
  float music_volume = 1.0f;
  bool music_playing = false;
  bool music_paused = false;
  bool all_paused = false;
  bool music_loaded = false;
  float listener_x = 0.0f;
  float listener_y = 0.0f;
  std::string current_music_path;
  std::uint32_t next_handle_id = 1;
  std::unordered_map<std::uint32_t, std::unique_ptr<LoadedSound>> loaded_sounds;
  std::unordered_map<std::string, std::uint32_t> path_to_handle;

  ma_context null_context{};
  ma_engine engine{};
  ma_sound music_sound{};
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

void UninitLoadedSound(LoadedSound* sound) {
  if (sound == nullptr) {
    return;
  }
  for (std::size_t i = 0; i < sound->voice_count; ++i) {
    if (sound->voices[i]) {
      ma_sound_stop(sound->voices[i].get());
      ma_sound_uninit(sound->voices[i].get());
      sound->voices[i].reset();
    }
  }
  sound->voice_count = 0;
  if (sound->prototype_loaded) {
    ma_sound_uninit(&sound->prototype);
    sound->prototype_loaded = false;
  }
}

bool IsVoiceActive(const ma_sound* voice) {
  if (voice == nullptr) {
    return false;
  }
  return ma_sound_is_playing(voice) == MA_TRUE && ma_sound_at_end(voice) == MA_FALSE;
}

void PlaySfxInternal(AudioState& s, SoundHandle handle, float volume, float pitch, float pan) {
  if (!s.initialized || !handle.IsValid()) {
    return;
  }
  auto it = s.loaded_sounds.find(handle.id);
  if (it == s.loaded_sounds.end() || !it->second || it->second->voice_count == 0) {
    return;
  }

  LoadedSound& sound = *it->second;
  ma_sound* chosen_voice = nullptr;
  std::size_t chosen_index = 0;
  for (std::size_t i = 0; i < sound.voice_count; ++i) {
    ma_sound* candidate = sound.voices[i].get();
    if (!IsVoiceActive(candidate) && !sound.voice_paused[i]) {
      chosen_voice = candidate;
      chosen_index = i;
      break;
    }
  }

  if (chosen_voice == nullptr) {
    chosen_index = sound.next_steal_index;
    chosen_voice = sound.voices[chosen_index].get();
    sound.next_steal_index = (sound.next_steal_index + 1) % sound.voice_count;
  }

  const float clamped_vol = std::clamp(volume, 0.0f, 2.0f);
  sound.voice_base_volumes[chosen_index] = clamped_vol;
  sound.voice_paused[chosen_index] = false;

  ma_sound_stop(chosen_voice);
  ma_sound_seek_to_pcm_frame(chosen_voice, 0);
  ma_sound_set_volume(chosen_voice, clamped_vol * s.sfx_volume);
  ma_sound_set_pitch(chosen_voice, std::clamp(pitch, 0.25f, 4.0f));
  ma_sound_set_pan(chosen_voice, std::clamp(pan, -1.0f, 1.0f));
  ma_sound_start(chosen_voice);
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
  for (auto& [id, sound] : s.loaded_sounds) {
    (void)id;
    UninitLoadedSound(sound.get());
  }
  s.loaded_sounds.clear();
  s.path_to_handle.clear();
  s.current_music_path.clear();
  s.next_handle_id = 1;

  ma_engine_uninit(&s.engine);
  if (s.has_null_context) {
    ma_context_uninit(&s.null_context);
    s.has_null_context = false;
  }

  s.initialized = false;
  s.using_null_backend = false;
  s.music_paused = false;
  s.all_paused = false;
  s.sfx_volume = 1.0f;
  s.music_volume = 1.0f;
  s.listener_x = 0.0f;
  s.listener_y = 0.0f;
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

  const auto existing = s.path_to_handle.find(path);
  if (existing != s.path_to_handle.end()) {
    return SoundHandle{existing->second};
  }

  const std::uint32_t id = s.next_handle_id++;
  std::string play_path = path;
  if (!std::filesystem::exists(play_path)) {
    play_path =
        (std::filesystem::temp_directory_path() / ("age_sfx_" + std::to_string(id) + ".wav"))
            .string();
    if (!std::filesystem::exists(play_path)) {
      const float freq = 440.0f + static_cast<float>((id % 5) * 110);
      GenerateSynthSfxWav(play_path, freq, 0.14f);
    }
  }

  auto entry = std::make_unique<LoadedSound>();
  entry->source_path = path;
  entry->resolved_path = play_path;

  // Pre-decode the entire SFX buffer once on load so PlaySfx performs zero file I/O.
  const ma_result proto_res = ma_sound_init_from_file(
      &s.engine, play_path.c_str(), MA_SOUND_FLAG_DECODE, nullptr, nullptr, &entry->prototype);
  if (proto_res != MA_SUCCESS) {
    ENGINE_LOG_WARN("[AudioEngine] Failed to decode SFX: " + play_path);
    return SoundHandle{0};
  }
  entry->prototype_loaded = true;

  for (std::size_t i = 0; i < kVoicesPerSound; ++i) {
    auto voice = std::make_unique<ma_sound>();
    const ma_result copy_res =
        ma_sound_init_copy(&s.engine, &entry->prototype, 0, nullptr, voice.get());
    if (copy_res != MA_SUCCESS) {
      ENGINE_LOG_WARN("[AudioEngine] Failed to create pooled voice for SFX: " + play_path);
      UninitLoadedSound(entry.get());
      return SoundHandle{0};
    }
    entry->voices[i] = std::move(voice);
    entry->voice_count = i + 1;
  }

  s.path_to_handle[path] = id;
  s.loaded_sounds[id] = std::move(entry);
  return SoundHandle{id};
}

void AudioEngine::PlaySfx(SoundHandle handle, float volume, float pitch) {
  PlaySfxInternal(GetState(), handle, volume, pitch, 0.0f);
}

void AudioEngine::PlaySfxAt(SoundHandle handle, float x, float y, float max_distance, float volume,
                            float pitch) {
  auto& s = GetState();
  if (!s.initialized || !handle.IsValid()) {
    return;
  }
  const SpatialAudioParams params =
      ComputeSpatialAudioParams(x, y, s.listener_x, s.listener_y, max_distance);
  if (params.volume_scale <= 0.0f) {
    return;
  }
  PlaySfxInternal(s, handle, std::clamp(volume, 0.0f, 2.0f) * params.volume_scale, pitch,
                  params.pan);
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
  s.music_paused = false;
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
  s.music_paused = false;
  s.current_music_path.clear();
}

void AudioEngine::PauseMusic() {
  auto& s = GetState();
  if (!s.initialized || !s.music_loaded || !s.music_playing || s.music_paused) {
    return;
  }
  ma_sound_stop(&s.music_sound);
  s.music_paused = true;
  s.music_playing = false;
}

void AudioEngine::ResumeMusic() {
  auto& s = GetState();
  if (!s.initialized || !s.music_loaded || !s.music_paused) {
    return;
  }
  ma_sound_set_volume(&s.music_sound, s.music_volume);
  ma_sound_start(&s.music_sound);
  s.music_paused = false;
  s.music_playing = true;
}

bool AudioEngine::IsMusicPlaying() {
  return GetState().music_playing;
}

bool AudioEngine::IsMusicPaused() {
  return GetState().music_paused;
}

void AudioEngine::SetMusicVolume(float volume) {
  auto& s = GetState();
  s.music_volume = std::clamp(volume, 0.0f, 2.0f);
  if (s.music_loaded) {
    ma_sound_set_volume(&s.music_sound, s.music_volume);
  }
}

float AudioEngine::GetMusicVolume() {
  return GetState().music_volume;
}

void AudioEngine::SetSfxVolume(float volume) {
  auto& s = GetState();
  s.sfx_volume = std::clamp(volume, 0.0f, 2.0f);
  if (!s.initialized) {
    return;
  }
  for (auto& [id, sound] : s.loaded_sounds) {
    (void)id;
    if (!sound) {
      continue;
    }
    for (std::size_t i = 0; i < sound->voice_count; ++i) {
      ma_sound* voice = sound->voices[i].get();
      if (voice != nullptr && (IsVoiceActive(voice) || sound->voice_paused[i])) {
        ma_sound_set_volume(voice, sound->voice_base_volumes[i] * s.sfx_volume);
      }
    }
  }
}

float AudioEngine::GetSfxVolume() {
  return GetState().sfx_volume;
}

void AudioEngine::PauseAll() {
  auto& s = GetState();
  if (!s.initialized || s.all_paused) {
    return;
  }
  s.all_paused = true;
  PauseMusic();
  for (auto& [id, sound] : s.loaded_sounds) {
    (void)id;
    if (!sound) {
      continue;
    }
    for (std::size_t i = 0; i < sound->voice_count; ++i) {
      ma_sound* voice = sound->voices[i].get();
      if (IsVoiceActive(voice)) {
        ma_sound_stop(voice);
        sound->voice_paused[i] = true;
      }
    }
  }
}

void AudioEngine::ResumeAll() {
  auto& s = GetState();
  if (!s.initialized || !s.all_paused) {
    return;
  }
  s.all_paused = false;
  ResumeMusic();
  for (auto& [id, sound] : s.loaded_sounds) {
    (void)id;
    if (!sound) {
      continue;
    }
    for (std::size_t i = 0; i < sound->voice_count; ++i) {
      if (sound->voice_paused[i] && sound->voices[i] != nullptr) {
        sound->voice_paused[i] = false;
        ma_sound_set_volume(sound->voices[i].get(), sound->voice_base_volumes[i] * s.sfx_volume);
        ma_sound_start(sound->voices[i].get());
      }
    }
  }
}

void AudioEngine::SetListenerPosition(float x, float y) {
  auto& s = GetState();
  s.listener_x = x;
  s.listener_y = y;
}

void AudioEngine::GetListenerPosition(float* out_x, float* out_y) {
  const auto& s = GetState();
  if (out_x != nullptr) {
    *out_x = s.listener_x;
  }
  if (out_y != nullptr) {
    *out_y = s.listener_y;
  }
}

SpatialAudioParams AudioEngine::ComputeSpatialAudioParams(float sound_x, float sound_y,
                                                          float listener_x, float listener_y,
                                                          float max_distance) {
  SpatialAudioParams params;
  if (max_distance <= 0.0f) {
    const bool exact = (sound_x == listener_x && sound_y == listener_y);
    params.volume_scale = exact ? 1.0f : 0.0f;
    params.pan = 0.0f;
    return params;
  }
  const float dx = sound_x - listener_x;
  const float dy = sound_y - listener_y;
  const float dist = std::sqrt(dx * dx + dy * dy);
  params.volume_scale = std::clamp(1.0f - (dist / max_distance), 0.0f, 1.0f);
  params.pan = std::clamp(dx / max_distance, -1.0f, 1.0f);
  return params;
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
  const auto& s = GetState();
  if (!s.initialized) {
    return 0;
  }
  std::size_t active = 0;
  for (const auto& [id, sound] : s.loaded_sounds) {
    (void)id;
    if (!sound) {
      continue;
    }
    for (std::size_t i = 0; i < sound->voice_count; ++i) {
      if (IsVoiceActive(sound->voices[i].get())) {
        ++active;
      }
    }
  }
  return active;
}

bool AudioEngine::IsUsingNullBackend() {
  return GetState().using_null_backend;
}

}  // namespace engine::audio
