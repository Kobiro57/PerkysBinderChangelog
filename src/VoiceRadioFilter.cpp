#include "../include/VoiceRadioFilter.h"

#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <utility>

namespace keybinder {
namespace {
bool ValidPcm(const std::vector<std::int16_t>& samples, unsigned rate) {
    return rate >= 8000 && rate <= 96000 && !samples.empty()
        && samples.size() <= static_cast<std::size_t>(rate) * 30u;
}
}

bool ApplyVoiceRadioFilter(std::vector<std::int16_t>& samples, unsigned sampleRate) {
    if (!ValidPcm(samples, sampleRate)) return false;
    constexpr double pi = 3.14159265358979323846;
    const double highPass = std::exp(-2.0 * pi * 300.0 / sampleRate);
    const double lowPass = 1.0 - std::exp(-2.0 * pi * 3000.0 / sampleRate);
    double previousInput = 0.0, previousHigh = 0.0, filtered = 0.0;
    for (auto& sample : samples) {
        const double input = static_cast<double>(sample) / 32768.0;
        const double high = highPass * (previousHigh + input - previousInput);
        previousInput = input;
        previousHigh = high;
        filtered += lowPass * (high - filtered);
        // Soft saturation produces a radio-like narrow sound without wrapping.
        const double output = std::tanh(filtered * 1.8) * 30000.0;
        sample = static_cast<std::int16_t>(std::lround((std::clamp)(output, -32768.0, 32767.0)));
    }
    return true;
}

struct VoiceRadioPlayback::Impl {
    struct Audio {
        std::vector<std::int16_t> samples;
        unsigned rate = 0;
        std::uint64_t generation = 0;
        WAVEHDR header{};
    };
    std::mutex mutex;
    std::condition_variable changed;
    std::condition_variable idle;
    std::thread worker;
    std::unique_ptr<Audio> pending;
    std::atomic<std::uint64_t> generation{0};
    bool active = false;
    bool quitting = false;
    bool deviceFault = false;
    bool playbackError = false;

    Impl() : worker([this] { Run(); }) {}
    ~Impl() { Shutdown(); }

    bool Queue(std::vector<std::int16_t> data, unsigned rate) {
        if (!ValidPcm(data, rate)) return false;
        auto item = std::make_unique<Audio>();
        item->samples = std::move(data);
        item->rate = rate;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (quitting || deviceFault) return false;
            item->generation = generation.fetch_add(1, std::memory_order_acq_rel) + 1;
            pending = std::move(item);
        }
        changed.notify_one();
        return true;
    }

    void Stop() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            generation.fetch_add(1, std::memory_order_acq_rel);
            pending.reset();
        }
        changed.notify_one();
        idle.notify_all();
    }

    bool StopAndWait(std::chrono::milliseconds timeout) {
        Stop();
        std::unique_lock<std::mutex> lock(mutex);
        if (timeout.count() < 0) return false;
        return idle.wait_for(lock, timeout, [&] { return (!active && !pending) || deviceFault; })
            && !deviceFault && !active && !pending;
    }

    bool TakeError() {
        std::lock_guard<std::mutex> lock(mutex);
        const bool error = playbackError;
        playbackError = false;
        return error;
    }

    void Shutdown() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            quitting = true;
            generation.fetch_add(1, std::memory_order_acq_rel);
            pending.reset();
        }
        changed.notify_all();
        if (worker.joinable()) worker.join();
    }

    void Run() {
        for (;;) {
            std::unique_ptr<Audio> item;
            {
                std::unique_lock<std::mutex> lock(mutex);
                changed.wait(lock, [&] { return quitting || pending; });
                if (quitting) break;
                item = std::move(pending);
                active = true;
            }
            bool fault = false;
            bool outputError = false;
            HWAVEOUT device = nullptr;
            HANDLE ready = nullptr;
            if (generation.load(std::memory_order_acquire) == item->generation) {
                WAVEFORMATEX format{};
                format.wFormatTag = WAVE_FORMAT_PCM;
                format.nChannels = 1;
                format.nSamplesPerSec = item->rate;
                format.wBitsPerSample = 16;
                format.nBlockAlign = 2;
                format.nAvgBytesPerSec = item->rate * 2;
                ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                if (ready && waveOutOpen(&device, WAVE_MAPPER, &format,
                        reinterpret_cast<DWORD_PTR>(ready), 0, CALLBACK_EVENT) == MMSYSERR_NOERROR) {
                    item->header.lpData = reinterpret_cast<LPSTR>(item->samples.data());
                    item->header.dwBufferLength = static_cast<DWORD>(item->samples.size() * sizeof(std::int16_t));
                    if (waveOutPrepareHeader(device, &item->header, sizeof(item->header)) == MMSYSERR_NOERROR) {
                        bool prepared = true;
                        if (generation.load(std::memory_order_acquire) == item->generation) {
                            if (waveOutWrite(device, &item->header, sizeof(item->header)) == MMSYSERR_NOERROR) {
                                // Query the driver rather than reading WHDR_DONE
                                // concurrently while the driver updates it.
                                while (generation.load(std::memory_order_acquire) == item->generation) {
                                    WaitForSingleObject(ready, 20);
                                    const MMRESULT result = waveOutUnprepareHeader(device, &item->header, sizeof(item->header));
                                    if (result == MMSYSERR_NOERROR) { prepared = false; break; }
                                    if (result != WAVERR_STILLPLAYING) { fault = true; break; }
                                }
                            } else outputError = true;
                        }
                        // On a broken driver, never release a buffer still owned
                        // by waveOut and never claim silence to the caller.
                        MMRESULT result = WAVERR_STILLPLAYING;
                        if (prepared && !fault) {
                            if (waveOutReset(device) != MMSYSERR_NOERROR) fault = true;
                            for (int attempts = 0; !fault && attempts < 100 && result == WAVERR_STILLPLAYING; ++attempts) {
                                result = waveOutUnprepareHeader(device, &item->header, sizeof(item->header));
                                if (result == WAVERR_STILLPLAYING) Sleep(10);
                            }
                            if (result != MMSYSERR_NOERROR) fault = true;
                        }
                        if (fault) item.release();
                    } else outputError = true;
                    if (!fault && waveOutClose(device) != MMSYSERR_NOERROR) fault = true;
                } else outputError = true;
            }
            // A broken driver may still use the callback handle. Keep it alive
            // until process exit along with the quarantined device/buffer.
            if (ready && !fault) CloseHandle(ready);
            {
                std::lock_guard<std::mutex> lock(mutex);
                deviceFault = deviceFault || fault;
                playbackError = playbackError || outputError || fault;
                active = false;
                if (deviceFault) pending.reset();
            }
            idle.notify_all();
        }
        idle.notify_all();
    }
};

VoiceRadioPlayback::VoiceRadioPlayback() : impl_(std::make_unique<Impl>()) {}
VoiceRadioPlayback::~VoiceRadioPlayback() = default;
bool VoiceRadioPlayback::Play(std::vector<std::int16_t> samples, unsigned sampleRate) {
    return impl_ && impl_->Queue(std::move(samples), sampleRate);
}
void VoiceRadioPlayback::Stop() { if (impl_) impl_->Stop(); }
bool VoiceRadioPlayback::StopAndWait(std::chrono::milliseconds timeout) { return impl_ && impl_->StopAndWait(timeout); }
bool VoiceRadioPlayback::TakeError() { return impl_ && impl_->TakeError(); }
void VoiceRadioPlayback::Shutdown() { if (impl_) impl_->Shutdown(); }
}
