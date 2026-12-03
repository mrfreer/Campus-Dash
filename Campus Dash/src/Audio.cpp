#include "Audio.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace kendall {

namespace {

constexpr int SAMPLE_RATE = 44100;
constexpr int BUFFER_FRAMES = 1024;
constexpr int NUM_BUFFERS = 4;
constexpr float TWO_PI = 6.28318530717958647692f;

float midiToFreq(int midi) {
    return 440.0f * std::pow(2.0f, (static_cast<float>(midi) - 69.0f) / 12.0f);
}

// Upbeat Miami tropical marimba groove (64 sixteenth-note loop in bright F major / D minor)
const std::array<int, 64> kLeadMelody = {{
    77, -1, 81, -1, 84, -1, 81, 79,  77, -1, 74, -1, 72, -1, -1, -1,
    74, -1, 77, -1, 81, -1, 79, 77,  76, -1, 79, -1, 76, -1, -1, -1,
    77, -1, 81, -1, 86, -1, 84, 81,  79, -1, 77, -1, 74, -1, 77, -1,
    79, -1, 81, -1, 84, -1, 79, -1,  77, -1, -1, -1, 72, -1, 74, -1
}};

const std::array<int, 64> kBassLine = {{
    41, -1, -1, 41, -1, -1, 48, -1,  41, -1, -1, 45, -1, -1, 48, -1,
    46, -1, -1, 46, -1, -1, 53, -1,  48, -1, -1, 48, -1, -1, 43, -1,
    45, -1, -1, 45, -1, -1, 52, -1,  50, -1, -1, 50, -1, -1, 45, -1,
    46, -1, -1, 48, -1, -1, 48, -1,  41, -1, -1, -1, 48, -1, -1, -1
}};

} // namespace

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
    stop();
}

void AudioEngine::start() {
    if (m_running.exchange(true)) return;
    m_thread = std::thread(&AudioEngine::audioLoop, this);
}

void AudioEngine::stop() {
    if (!m_running.exchange(false)) return;
    if (m_thread.joinable()) {
        m_thread.join();
    }
}

void AudioEngine::setMuted(bool muted) {
    m_muted.store(muted);
}

void AudioEngine::addVoice(float freqStart, float freqEnd, float dur, float vol, int waveType, float delaySec) {
    if (m_muted.load()) return;
    std::lock_guard<std::mutex> lock(m_voiceMutex);
    if (m_voices.size() > 48) return;
    Voice v;
    v.freq = freqStart;
    v.freqEnd = freqEnd;
    v.age = -delaySec;
    v.duration = dur;
    v.volume = vol;
    v.waveType = waveType;
    m_voices.push_back(v);
}

void AudioEngine::playClick() {
    addVoice(640.0f, 880.0f, 0.055f, 0.14f, 1);
}

void AudioEngine::playCountdownBeep(bool isGo) {
    if (isGo) {
        addVoice(587.3f, 880.0f, 0.18f, 0.22f, 2, 0.0f);
        addVoice(880.0f, 1174.6f, 0.28f, 0.22f, 2, 0.07f);
    } else {
        addVoice(523.25f, 523.25f, 0.11f, 0.19f, 1);
    }
}

void AudioEngine::playBoost() {
    addVoice(523.25f, 659.25f, 0.09f, 0.20f, 2, 0.00f);
    addVoice(659.25f, 783.99f, 0.10f, 0.20f, 2, 0.055f);
    addVoice(783.99f, 1046.5f, 0.18f, 0.22f, 2, 0.11f);
}

void AudioEngine::playDash() {
    addVoice(260.0f, 440.0f, 0.09f, 0.11f, 0);
}

void AudioEngine::playFinish(bool newRecord) {
    addVoice(523.25f, 523.25f, 0.14f, 0.22f, 2, 0.00f);
    addVoice(659.25f, 659.25f, 0.14f, 0.22f, 2, 0.10f);
    addVoice(783.99f, 783.99f, 0.16f, 0.22f, 2, 0.20f);
    addVoice(1046.5f, 1046.5f, 0.36f, 0.25f, 2, 0.31f);
    if (newRecord) {
        addVoice(1318.5f, 1318.5f, 0.20f, 0.22f, 2, 0.44f);
        addVoice(1567.98f, 1567.98f, 0.42f, 0.24f, 2, 0.56f);
    }
}

void AudioEngine::audioLoop() {
    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = SAMPLE_RATE;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 2;
    wfx.nAvgBytesPerSec = SAMPLE_RATE * 2;

    HWAVEOUT hWaveOut = nullptr;
    if (waveOutOpen(&hWaveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
        return;
    }

    std::array<std::vector<int16_t>, NUM_BUFFERS> pcm;
    std::array<WAVEHDR, NUM_BUFFERS> headers{};
    for (int i = 0; i < NUM_BUFFERS; ++i) {
        pcm[i].assign(BUFFER_FRAMES, 0);
        headers[i].lpData = reinterpret_cast<LPSTR>(pcm[i].data());
        headers[i].dwBufferLength = BUFFER_FRAMES * sizeof(int16_t);
        waveOutPrepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
        waveOutWrite(hWaveOut, &headers[i], sizeof(WAVEHDR));
    }

    double stepTimer = 0.0;
    int stepIdx = 0;
    float leadPhase = 0.0f, leadFreq = 440.0f, leadEnv = 0.0f;
    float bassPhase = 0.0f, bassFreq = 110.0f, bassEnv = 0.0f;
    constexpr float invSr = 1.0f / static_cast<float>(SAMPLE_RATE);

    while (m_running.load()) {
        bool anyWritten = false;
        for (int b = 0; b < NUM_BUFFERS; ++b) {
            if ((headers[b].dwFlags & WHDR_DONE) == 0) continue;
            anyWritten = true;

            bool muted = m_muted.load();
            double stepDur = m_fastTempo.load() ? 0.118 : 0.145;

            std::vector<Voice> localVoices;
            {
                std::lock_guard<std::mutex> lock(m_voiceMutex);
                localVoices.swap(m_voices);
            }

            // Re-merge any surviving voices at end of buffer
            auto& out = pcm[b];
            for (int i = 0; i < BUFFER_FRAMES; ++i) {
                stepTimer += invSr;
                if (stepTimer >= stepDur) {
                    stepTimer -= stepDur;
                    int ln = kLeadMelody[stepIdx];
                    if (ln > 0) {
                        leadFreq = midiToFreq(ln);
                        leadEnv = 1.0f;
                    }
                    int bn = kBassLine[stepIdx];
                    if (bn > 0) {
                        bassFreq = midiToFreq(bn);
                        bassEnv = 1.0f;
                    }
                    stepIdx = (stepIdx + 1) % 64;
                }

                float mix = 0.0f;
                if (!muted) {
                    // Gentle tropical marimba melody
                    leadPhase += TWO_PI * leadFreq * invSr;
                    if (leadPhase > TWO_PI) leadPhase -= TWO_PI;
                    float marimba = std::sin(leadPhase) + 0.28f * std::sin(leadPhase * 4.0f) * leadEnv;
                    mix += marimba * leadEnv * 0.055f;
                    leadEnv *= 0.99945f;

                    // Warm soft bass
                    bassPhase += TWO_PI * bassFreq * invSr;
                    if (bassPhase > TWO_PI) bassPhase -= TWO_PI;
                    mix += std::sin(bassPhase) * bassEnv * 0.075f;
                    bassEnv *= 0.99965f;

                    // Active SFX voices
                    for (auto& v : localVoices) {
                        v.age += invSr;
                        if (v.age < 0.0f || v.age > v.duration) continue;
                        float t = v.age / v.duration;
                        float freq = v.freq + (v.freqEnd - v.freq) * t;
                        v.phase += TWO_PI * freq * invSr;
                        if (v.phase > TWO_PI) v.phase -= TWO_PI;

                        float env = (t < 0.06f) ? (t / 0.06f) : (1.0f - (t - 0.06f) / 0.94f);
                        float sample = 0.0f;
                        if (v.waveType == 0) {
                            sample = std::sin(v.phase);
                        } else if (v.waveType == 1) {
                            sample = (2.0f / 3.14159f) * std::asin(std::sin(v.phase));
                        } else {
                            sample = std::sin(v.phase) * 0.72f + std::sin(v.phase * 2.0f) * 0.28f;
                        }
                        mix += sample * env * v.volume;
                    }
                }

                mix = std::clamp(mix, -0.92f, 0.92f);
                out[i] = static_cast<int16_t>(mix * 32000.0f);
            }

            // Keep unfinished voices
            {
                std::lock_guard<std::mutex> lock(m_voiceMutex);
                for (const auto& v : localVoices) {
                    if (v.age <= v.duration) {
                        m_voices.push_back(v);
                    }
                }
            }

            waveOutWrite(hWaveOut, &headers[b], sizeof(WAVEHDR));
        }

        if (!anyWritten) {
            Sleep(4);
        }
    }

    waveOutReset(hWaveOut);
    for (int i = 0; i < NUM_BUFFERS; ++i) {
        waveOutUnprepareHeader(hWaveOut, &headers[i], sizeof(WAVEHDR));
    }
    waveOutClose(hWaveOut);
}

} // namespace kendall
