#pragma once

#include <cmath>
#include <cstdint>
#include <vector>
#include <cstdlib>

#ifdef HAS_OPENAL
#include <AL/al.h>
#include <AL/alc.h>
#include "FsbDecoder.h"
extern "C" {
    extern const unsigned char PCM_click[];
    extern const unsigned char PCM_grass1[];
    extern const unsigned char PCM_stone1[];
    extern const unsigned char PCM_wood1[];
    extern const unsigned char PCM_hurt[];
    extern const unsigned char PCM_explode[];
    extern const unsigned char PCM_bow[];
    extern const unsigned char PCM_eat1[];
    extern const unsigned char PCM_door_open[];
    extern const unsigned char PCM_pop[];
    extern const unsigned char PCM_ignite[];
}
#endif

namespace SoundEngine {

enum SoundId {
    SND_CLICK = 0,
    SND_STEP,
    SND_DIG,
    SND_PLACE,
    SND_HURT,
    SND_EXPLODE,
    SND_BOW,
    SND_EAT,
    SND_DOOR,
    SND_ORB,
    SND_LEVELUP,
    SND_FIZZ,
    SND_STEP_GRASS,
    SND_STEP_STONE,
    SND_STEP_WOOD,
    SND_STEP_SAND,
    SND_STEP_GRAVEL,
    SND_STEP_CLOTH,
    SND_DIG_GRASS,
    SND_DIG_STONE,
    SND_DIG_WOOD,
    SND_DIG_SAND,
    SND_DIG_GRAVEL,
    SND_DIG_CLOTH,
    SND_DIG_GLASS,
    SND_COUNT
};

#ifdef HAS_OPENAL
struct State {
    ALCdevice* device = nullptr;
    ALCcontext* context = nullptr;
    ALuint buffers[SND_COUNT] = {};
    static constexpr int MAX_SOURCES = 32;
    ALuint sources[MAX_SOURCES] = {};
    int nextSource = 0;
    float masterVolume = 1.0f;
    float listenerX = 0.0f;
    float listenerY = 0.0f;
    float listenerZ = 0.0f;
    float listenerYaw = 0.0f;
    bool initialized = false;
};

inline State& getState() {
    static State s;
    return s;
}

inline void fillBuffer(ALuint buf, std::vector<int16_t>& samples, int sampleRate = 22050) {
    // Apply short 2ms fade-in/fade-out to prevent start/end clicks
    int fade = std::min(static_cast<int>(samples.size()) / 4, sampleRate * 2 / 1000);
    for (int i = 0; i < fade; ++i) {
        float w = static_cast<float>(i) / static_cast<float>(fade);
        samples[i] = static_cast<int16_t>(samples[i] * w);
        samples[samples.size() - 1 - i] = static_cast<int16_t>(samples[samples.size() - 1 - i] * w);
    }
    alBufferData(buf, AL_FORMAT_MONO16, samples.data(),
                 static_cast<ALsizei>(samples.size() * sizeof(int16_t)), sampleRate);
}

inline float randf() {
    return (static_cast<float>(std::rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f;
}

inline void fillFromPcm(ALuint buf, const unsigned char* pcmPtr) {
    int32_t channels = *reinterpret_cast<const int32_t*>(pcmPtr);
    int32_t bytesPerSample = *reinterpret_cast<const int32_t*>(pcmPtr + 4);
    int32_t sampleRate = *reinterpret_cast<const int32_t*>(pcmPtr + 8);
    int32_t length = *reinterpret_cast<const int32_t*>(pcmPtr + 12);
    ALenum fmt = (channels > 1)
        ? (bytesPerSample == 1 ? AL_FORMAT_STEREO8 : AL_FORMAT_STEREO16)
        : (bytesPerSample == 1 ? AL_FORMAT_MONO8 : AL_FORMAT_MONO16);
    alBufferData(buf, fmt, pcmPtr + 16, static_cast<ALsizei>(length * channels * bytesPerSample), sampleRate);
}

inline void loadFsbOrFallback(ALuint buf, const char* fsbPath, const unsigned char* fallbackPcm) {
    std::vector<int16_t> pcm;
    int sr = 22050, ch = 1;
    if (FsbDecoder::decodeFadpcmFile(fsbPath, pcm, sr, ch)) {
        ALenum fmt = (ch > 1) ? AL_FORMAT_STEREO16 : AL_FORMAT_MONO16;
        alBufferData(buf, fmt, pcm.data(), static_cast<ALsizei>(pcm.size() * sizeof(int16_t)), sr);
        return;
    }
    fillFromPcm(buf, fallbackPcm);
}

inline void generateSounds(State& s) {
    const int SR = 22050;

    loadFsbOrFallback(s.buffers[SND_CLICK], "assets/sounds/random/click.fsb", PCM_click);
    loadFsbOrFallback(s.buffers[SND_STEP], "assets/sounds/step/grass1.fsb", PCM_grass1);
    loadFsbOrFallback(s.buffers[SND_DIG], "assets/sounds/step/stone1.fsb", PCM_stone1);
    loadFsbOrFallback(s.buffers[SND_PLACE], "assets/sounds/step/wood1.fsb", PCM_wood1);
    loadFsbOrFallback(s.buffers[SND_HURT], "assets/sounds/random/hurt.fsb", PCM_hurt);
    loadFsbOrFallback(s.buffers[SND_EXPLODE], "assets/sounds/random/explode1.fsb", PCM_explode);
    loadFsbOrFallback(s.buffers[SND_BOW], "assets/sounds/random/bow.fsb", PCM_bow);
    loadFsbOrFallback(s.buffers[SND_EAT], "assets/sounds/random/eat1.fsb", PCM_eat1);
    loadFsbOrFallback(s.buffers[SND_DOOR], "assets/sounds/random/door_open.fsb", PCM_door_open);
    loadFsbOrFallback(s.buffers[SND_ORB], "assets/sounds/random/orb.fsb", PCM_pop);
    loadFsbOrFallback(s.buffers[SND_FIZZ], "assets/sounds/fire/ignite.fsb", PCM_ignite);
    loadFsbOrFallback(s.buffers[SND_STEP_GRASS], "assets/sounds/step/grass1.fsb", PCM_grass1);
    loadFsbOrFallback(s.buffers[SND_STEP_STONE], "assets/sounds/step/stone1.fsb", PCM_stone1);
    loadFsbOrFallback(s.buffers[SND_STEP_WOOD], "assets/sounds/step/wood1.fsb", PCM_wood1);
    loadFsbOrFallback(s.buffers[SND_STEP_SAND], "assets/sounds/step/sand1.fsb", PCM_grass1);
    loadFsbOrFallback(s.buffers[SND_STEP_GRAVEL], "assets/sounds/step/gravel1.fsb", PCM_stone1);
    loadFsbOrFallback(s.buffers[SND_STEP_CLOTH], "assets/sounds/step/cloth1.fsb", PCM_grass1);
    loadFsbOrFallback(s.buffers[SND_DIG_GRASS], "assets/sounds/dig/grass1.fsb", PCM_grass1);
    loadFsbOrFallback(s.buffers[SND_DIG_STONE], "assets/sounds/dig/stone1.fsb", PCM_stone1);
    loadFsbOrFallback(s.buffers[SND_DIG_WOOD], "assets/sounds/dig/wood1.fsb", PCM_wood1);
    loadFsbOrFallback(s.buffers[SND_DIG_SAND], "assets/sounds/dig/sand1.fsb", PCM_grass1);
    loadFsbOrFallback(s.buffers[SND_DIG_GRAVEL], "assets/sounds/dig/gravel1.fsb", PCM_stone1);
    loadFsbOrFallback(s.buffers[SND_DIG_CLOTH], "assets/sounds/dig/cloth1.fsb", PCM_grass1);
    loadFsbOrFallback(s.buffers[SND_DIG_GLASS], "assets/sounds/random/glass1.fsb", PCM_stone1);

    // 11. SND_LEVELUP: ascending 4-note levelup chime (~480ms)
    {
        int n = SR * 480 / 1000;
        std::vector<int16_t> pcm(n);
        static const float kNotes[4] = { 523.25f, 659.25f, 783.99f, 1046.50f };
        for (int i = 0; i < n; ++i) {
            float t = static_cast<float>(i) / SR;
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                float nt = t - static_cast<float>(k) * 0.075f;
                if (nt >= 0.0f) {
                    float env = std::exp(-nt * 10.0f) * std::min(1.0f, nt * 250.0f);
                    sum += std::sin(2.0f * 3.14159265f * kNotes[k] * nt) * env * 0.35f;
                }
            }
            if (sum > 1.0f) sum = 1.0f;
            if (sum < -1.0f) sum = -1.0f;
            pcm[i] = static_cast<int16_t>(sum * 20000.0f);
        }
        fillBuffer(s.buffers[SND_LEVELUP], pcm, SR);
    }
}

inline void init() {
    State& s = getState();
    if (s.initialized) return;
    s.device = alcOpenDevice(nullptr);
    if (!s.device) return;
    s.context = alcCreateContext(s.device, nullptr);
    if (!s.context) {
        alcCloseDevice(s.device);
        s.device = nullptr;
        return;
    }
    alcMakeContextCurrent(s.context);
    alGenBuffers(SND_COUNT, s.buffers);
    alGenSources(State::MAX_SOURCES, s.sources);
    alListener3f(AL_POSITION, 0.0f, 0.0f, 0.0f);
    float orient[] = { 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f };
    alListenerfv(AL_ORIENTATION, orient);
    generateSounds(s);
    s.initialized = true;
}

inline void shutdown() {
    State& s = getState();
    if (!s.initialized) return;
    alDeleteSources(State::MAX_SOURCES, s.sources);
    alDeleteBuffers(SND_COUNT, s.buffers);
    alcMakeContextCurrent(nullptr);
    alcDestroyContext(s.context);
    alcCloseDevice(s.device);
    s.context = nullptr;
    s.device = nullptr;
    s.initialized = false;
}

inline void setMasterVolume(float vol) {
    State& s = getState();
    if (vol < 0.0f) vol = 0.0f;
    if (vol > 1.0f) vol = 1.0f;
    s.masterVolume = vol;
}

inline void setListener(float x, float y, float z, float yawDeg) {
    State& s = getState();
    s.listenerX = x;
    s.listenerY = y;
    s.listenerZ = z;
    s.listenerYaw = yawDeg;
    if (!s.initialized) return;
    alListener3f(AL_POSITION, x, y, z);
    float r = yawDeg * (3.14159265f / 180.0f);
    float orient[] = { -std::sin(r), 0.0f, std::cos(r), 0.0f, 1.0f, 0.0f };
    alListenerfv(AL_ORIENTATION, orient);
}

inline float getVolumeMult(float x, float y, float z, float maxDist = 16.0f) {
    const State& s = getState();
    float dx = x - s.listenerX;
    float dy = y - s.listenerY;
    float dz = z - s.listenerZ;
    float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    float mult = 1.1f - (dist / maxDist);
    if (mult > 1.0f) return 1.0f;
    if (mult <= 0.0f) return 0.0f;
    return mult;
}

inline ALuint acquireSource(State& s) {
    ALuint chosen = 0;
    for (int i = 0; i < State::MAX_SOURCES; ++i) {
        ALint state = AL_INITIAL;
        alGetSourcei(s.sources[i], AL_SOURCE_STATE, &state);
        if (state != AL_PLAYING) {
            alSourcei(s.sources[i], AL_BUFFER, 0);
            if (!chosen) {
                chosen = s.sources[i];
            }
        }
    }
    if (chosen) return chosen;
    ALuint src = s.sources[s.nextSource];
    s.nextSource = (s.nextSource + 1) % State::MAX_SOURCES;
    alSourceStop(src);
    alSourcei(src, AL_BUFFER, 0);
    return src;
}

inline void play(SoundId id, float volume = 1.0f, float pitch = 1.0f) {
    State& s = getState();
    if (!s.initialized || id < 0 || id >= SND_COUNT) return;
    float gain = volume * s.masterVolume;
    if (gain <= 0.001f) return;
    if (gain > 1.0f) gain = 1.0f;
    if (pitch < 0.5f) pitch = 0.5f;
    if (pitch > 2.0f) pitch = 2.0f;
    ALuint src = acquireSource(s);
    alSourcei(src, AL_SOURCE_RELATIVE, AL_TRUE);
    alSource3f(src, AL_POSITION, 0.0f, 0.0f, 0.0f);
    alSourcef(src, AL_ROLLOFF_FACTOR, 0.0f);
    alSourcei(src, AL_BUFFER, static_cast<ALint>(s.buffers[id]));
    alSourcef(src, AL_GAIN, gain);
    alSourcef(src, AL_PITCH, pitch);
    alSourcePlay(src);
}

inline void playAt(SoundId id, float x, float y, float z, float volume = 1.0f, float pitch = 1.0f) {
    State& s = getState();
    if (!s.initialized || id < 0 || id >= SND_COUNT) return;
    float gain = volume * s.masterVolume * getVolumeMult(x, y, z);
    if (gain <= 0.001f) return;
    if (gain > 1.0f) gain = 1.0f;
    if (pitch < 0.5f) pitch = 0.5f;
    if (pitch > 2.0f) pitch = 2.0f;
    ALuint src = acquireSource(s);
    alSourcei(src, AL_SOURCE_RELATIVE, AL_FALSE);
    alSource3f(src, AL_POSITION, x, y, z);
    alSourcef(src, AL_ROLLOFF_FACTOR, 0.0f);
    alSourcei(src, AL_BUFFER, static_cast<ALint>(s.buffers[id]));
    alSourcef(src, AL_GAIN, gain);
    alSourcef(src, AL_PITCH, pitch);
    alSourcePlay(src);
}

#else
inline void init() {}
inline void shutdown() {}
inline void setMasterVolume(float) {}
inline void setListener(float, float, float, float) {}
inline void play(SoundId, float = 1.0f, float = 1.0f) {}
inline void playAt(SoundId, float, float, float, float = 1.0f, float = 1.0f) {}
#endif

} // namespace SoundEngine
