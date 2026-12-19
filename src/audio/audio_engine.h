#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include <windows.h>
#include <mmsystem.h>

namespace vs {

// A tiny dependency-free synthesizer built on WinMM waveOut.
// It plays short, gently enveloped sine tones whose pitch is derived from
// the compared / accessed value. Only the most recent operation's notes are
// kept pending, so audio stays in sync with the visualiser at high speeds.
class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    bool Start();
    void Shutdown();

    bool Available() const { return available_.load(std::memory_order_relaxed); }
    bool Enabled() const { return enabled_.load(std::memory_order_relaxed); }
    void SetEnabled(bool enabled) { enabled_.store(enabled, std::memory_order_relaxed); }
    void Toggle() { SetEnabled(!Enabled()); }

    // Output volume in [0, 1]. Safe to call from the UI thread while playing.
    float Volume() const { return volume_.load(std::memory_order_relaxed); }
    void SetVolume(float volume) { volume_.store(std::clamp(volume, 0.0f, 1.0f), std::memory_order_relaxed); }

    // Plays one tone for `value`. maxValue normalises the value to [0, 1].
    void PlayValue(int value, int maxValue, int durationMs = 56);
    // Plays two tones back-to-back in a single pending batch.
    void PlayPair(int valueA, int valueB, int maxValue, int durationMs = 50);
    void ClearPending();

private:
    struct Note {
        double frequency = 0.0;
        int frames = 0;
        int gapAfter = 0;
    };

    static constexpr int kSampleRate = 44100;
    static constexpr int kFramesPerBuffer = 512;
    static constexpr int kBufferCount = 4;
    static constexpr double kBaseFrequency = 196.0;   // G3
    static constexpr double kOctaveSpan = 3.0;        // up to G6 (1568 Hz)

    void ThreadProc();
    void GenerateChunk(std::int16_t* out, int frames);
    void ReplacePending(const Note* notes, int count);
    Note MakeNote(int value, int maxValue, int durationMs, int gapFrames) const;
    bool PopPending(Note& out);

    HWAVEOUT waveOut_ = nullptr;
    HANDLE doneEvent_ = nullptr;
    WAVEHDR headers_[kBufferCount]{};
    std::vector<std::int16_t> buffers_[kBufferCount];
    std::thread thread_;

    std::atomic<bool> running_{false};
    std::atomic<bool> enabled_{true};
    std::atomic<bool> available_{false};
    std::atomic<float> volume_{0.75f};  // 75% default; preserves the original loudness at gain 0.20

    std::mutex mutex_;
    std::deque<Note> pending_;

    // Audio-thread-only synthesis state.
    bool active_ = false;
    int remainingFrames_ = 0;
    int totalFrames_ = 0;
    int noteAge_ = 0;
    int gapFramesLeft_ = 0;
    int currentGapAfter_ = 0;
    double phase_ = 0.0;
    double phaseIncrement_ = 0.0;
};

}  // namespace vs
