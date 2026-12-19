#include "audio/audio_engine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace vs {

namespace {
constexpr double kTwoPi = 6.28318530717958647692;
}

AudioEngine::~AudioEngine() {
    Shutdown();
}

bool AudioEngine::Start() {
    if (available_.load(std::memory_order_relaxed)) return true;

    doneEvent_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!doneEvent_) return false;

    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 1;
    format.nSamplesPerSec = kSampleRate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = static_cast<WORD>(format.nChannels * format.wBitsPerSample / 8);
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    format.cbSize = 0;

    const MMRESULT result = waveOutOpen(&waveOut_, WAVE_MAPPER, &format,
                                        reinterpret_cast<DWORD_PTR>(doneEvent_), 0, CALLBACK_EVENT);
    if (result != MMSYSERR_NOERROR) {
        CloseHandle(doneEvent_);
        doneEvent_ = nullptr;
        waveOut_ = nullptr;
        return false;
    }

    for (int i = 0; i < kBufferCount; ++i) {
        buffers_[i].assign(kFramesPerBuffer, 0);
        std::memset(&headers_[i], 0, sizeof(WAVEHDR));
    }

    running_.store(true, std::memory_order_relaxed);
    try {
        thread_ = std::thread(&AudioEngine::ThreadProc, this);
    } catch (...) {
        running_.store(false, std::memory_order_relaxed);
        waveOutClose(waveOut_);
        waveOut_ = nullptr;
        CloseHandle(doneEvent_);
        doneEvent_ = nullptr;
        return false;
    }

    available_.store(true, std::memory_order_relaxed);
    return true;
}

void AudioEngine::Shutdown() {
    if (!waveOut_ && !doneEvent_) return;

    running_.store(false, std::memory_order_relaxed);
    if (doneEvent_) SetEvent(doneEvent_);
    if (thread_.joinable()) thread_.join();

    if (waveOut_) {
        waveOutReset(waveOut_);
        for (int i = 0; i < kBufferCount; ++i) {
            if (headers_[i].dwFlags & WHDR_PREPARED) {
                waveOutUnprepareHeader(waveOut_, &headers_[i], sizeof(WAVEHDR));
            }
        }
        waveOutClose(waveOut_);
        waveOut_ = nullptr;
    }
    if (doneEvent_) {
        CloseHandle(doneEvent_);
        doneEvent_ = nullptr;
    }
    available_.store(false, std::memory_order_relaxed);
}

AudioEngine::Note AudioEngine::MakeNote(int value, int maxValue, int durationMs, int gapFrames) const {
    Note note;
    const double denom = static_cast<double>(std::max(1, maxValue));
    const double t = std::clamp(static_cast<double>(value) / denom, 0.0, 1.0);
    note.frequency = kBaseFrequency * std::pow(2.0, t * kOctaveSpan);
    note.frames = std::max(1, (kSampleRate * std::clamp(durationMs, 8, 400)) / 1000);
    note.gapAfter = gapFrames;
    return note;
}

void AudioEngine::ReplacePending(const Note* notes, int count) {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.clear();
    for (int i = 0; i < count; ++i) pending_.push_back(notes[i]);
}

void AudioEngine::PlayValue(int value, int maxValue, int durationMs) {
    if (!available_.load(std::memory_order_relaxed)) return;
    // Only queue anything if sound is on; disabled mode is handled by the audio thread.
    if (!enabled_.load(std::memory_order_relaxed)) return;
    const Note note = MakeNote(value, maxValue, durationMs, kSampleRate * 11 / 1000);
    ReplacePending(&note, 1);
}

void AudioEngine::PlayPair(int valueA, int valueB, int maxValue, int durationMs) {
    if (!available_.load(std::memory_order_relaxed)) return;
    if (!enabled_.load(std::memory_order_relaxed)) return;
    Note notes[2];
    notes[0] = MakeNote(valueA, maxValue, durationMs, kSampleRate * 6 / 1000);
    notes[1] = MakeNote(valueB, maxValue, durationMs, kSampleRate * 11 / 1000);
    ReplacePending(notes, 2);
}

void AudioEngine::ClearPending() {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.clear();
}

bool AudioEngine::PopPending(Note& out) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (pending_.empty()) return false;
    out = pending_.front();
    pending_.pop_front();
    return true;
}

void AudioEngine::GenerateChunk(std::int16_t* out, int frames) {
    if (!enabled_.load(std::memory_order_relaxed)) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            pending_.clear();
        }
        active_ = false;
        remainingFrames_ = 0;
        gapFramesLeft_ = 0;
        std::fill(out, out + frames, static_cast<std::int16_t>(0));
        return;
    }

    // 0.20 * default volume (0.75) keeps the original 0.15 peak gain.
    const double amplitude = 0.20 * static_cast<double>(volume_.load(std::memory_order_relaxed));
    constexpr int kAttackFrames = kSampleRate * 3 / 1000;
    constexpr int kReleaseFrames = kSampleRate * 9 / 1000;

    for (int n = 0; n < frames; ++n) {
        if (!active_ && gapFramesLeft_ <= 0) {
            Note next;
            if (PopPending(next)) {
                active_ = true;
                phase_ = 0.0;
                totalFrames_ = next.frames;
                remainingFrames_ = next.frames;
                noteAge_ = 0;
                currentGapAfter_ = next.gapAfter;
                phaseIncrement_ = kTwoPi * next.frequency / static_cast<double>(kSampleRate);
            }
        }

        if (active_) {
            double envelope = 1.0;
            if (noteAge_ < kAttackFrames) {
                envelope = static_cast<double>(noteAge_) / static_cast<double>(kAttackFrames);
            }
            if (remainingFrames_ < kReleaseFrames) {
                const double release = static_cast<double>(remainingFrames_) / static_cast<double>(kReleaseFrames);
                envelope = std::min(envelope, release);
            }
            // Soft fundamental with a touch of second/third harmonic.
            const double sample = std::sin(phase_) + 0.16 * std::sin(2.0 * phase_) + 0.05 * std::sin(3.0 * phase_);
            double value = amplitude * envelope * sample;
            value = std::clamp(value, -1.0, 1.0);
            out[n] = static_cast<std::int16_t>(value * 32767.0);

            phase_ += phaseIncrement_;
            if (phase_ > kTwoPi) phase_ -= kTwoPi;
            ++noteAge_;
            --remainingFrames_;
            if (remainingFrames_ <= 0) {
                active_ = false;
                gapFramesLeft_ = currentGapAfter_;
            }
        } else {
            out[n] = 0;
            if (gapFramesLeft_ > 0) --gapFramesLeft_;
        }
    }
}

void AudioEngine::ThreadProc() {
    auto submit = [this](int index) {
        WAVEHDR& header = headers_[index];
        header.lpData = reinterpret_cast<LPSTR>(buffers_[index].data());
        header.dwBufferLength = static_cast<DWORD>(buffers_[index].size() * sizeof(std::int16_t));
        header.dwFlags = 0;
        waveOutPrepareHeader(waveOut_, &header, sizeof(WAVEHDR));
        waveOutWrite(waveOut_, &header, sizeof(WAVEHDR));
    };

    for (int i = 0; i < kBufferCount; ++i) {
        std::fill(buffers_[i].begin(), buffers_[i].end(), static_cast<std::int16_t>(0));
        submit(i);
    }

    while (running_.load(std::memory_order_relaxed)) {
        WaitForSingleObject(doneEvent_, 15);
        if (!running_.load(std::memory_order_relaxed)) break;

        for (int i = 0; i < kBufferCount; ++i) {
            WAVEHDR& header = headers_[i];
            if ((header.dwFlags & WHDR_DONE) == 0) continue;
            if (header.dwFlags & WHDR_PREPARED) {
                waveOutUnprepareHeader(waveOut_, &header, sizeof(WAVEHDR));
            }
            GenerateChunk(buffers_[i].data(), static_cast<int>(buffers_[i].size()));
            submit(i);
        }
    }
}

}  // namespace vs
