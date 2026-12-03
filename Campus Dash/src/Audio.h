#pragma once

#include <atomic>
#include <mutex>
#include <thread>
#include <vector>

namespace kendall {

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    void start();
    void stop();

    void setMuted(bool muted);
    bool isMuted() const { return m_muted.load(); }
    void toggleMute() { setMuted(!isMuted()); }

    void setMusicFast(bool fast) { m_fastTempo.store(fast); }

    void playClick();
    void playCountdownBeep(bool isGo);
    void playBoost();
    void playDash();
    void playFinish(bool newRecord);

private:
    struct Voice {
        float freq = 440.0f;
        float freqEnd = 440.0f;
        float phase = 0.0f;
        float age = 0.0f;
        float duration = 0.15f;
        float volume = 0.2f;
        int waveType = 0; // 0 = sine, 1 = triangle, 2 = bright pluck
    };

    void addVoice(float freqStart, float freqEnd, float dur, float vol, int waveType, float delaySec = 0.0f);
    void audioLoop();

    std::atomic<bool> m_running{ false };
    std::atomic<bool> m_muted{ false };
    std::atomic<bool> m_fastTempo{ false };
    std::thread m_thread;

    std::mutex m_voiceMutex;
    std::vector<Voice> m_voices;
};

} // namespace kendall
