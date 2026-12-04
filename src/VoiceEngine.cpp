#include "../include/VoiceEngine.h"
#include "../include/VoiceRecognitionPolicy.h"
#include "../include/VoiceRadioFilter.h"

#include <windows.h>
#include <mmsystem.h>
#include <sapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cmath>
#include <deque>
#include <mutex>
#include <thread>
#include <utility>
#include <new>
#include <cwchar>

namespace keybinder {

const char* VoiceInterferenceMessage(unsigned long code) {
    switch (code) {
    case SPINTERFERENCE_NOISE: return "Störgeräusche erkannt.";
    case SPINTERFERENCE_NOSIGNAL: return "Kein Mikrofonsignal erkannt.";
    case SPINTERFERENCE_TOOLOUD: return "Mikrofon zu laut.";
    case SPINTERFERENCE_TOOQUIET: return "Mikrofon zu leise.";
    case SPINTERFERENCE_TOOFAST: return "Bitte langsamer sprechen.";
    case SPINTERFERENCE_TOOSLOW: return "Bitte flüssiger sprechen.";
    case SPINTERFERENCE_LATENCY_WARNING: return "Spracherkennung verzögert.";
    case SPINTERFERENCE_LATENCY_TRUNCATE_BEGIN: return "Audioeingang vorübergehend überlastet.";
    default: return nullptr;
    }
}

namespace {
using Microsoft::WRL::ComPtr;

// Bounded COM stream for synthesized PCM. SAPI never receives a file path;
// memory usage remains capped even if a speech engine misbehaves.
class BoundedPcmStream final : public IStream {
public:
    explicit BoundedPcmStream(IStream* inner) : inner_(inner) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** output) override {
        if (!output) return E_POINTER;
        *output = nullptr;
        if (id == IID_IUnknown || id == IID_ISequentialStream || id == IID_IStream) {
            *output = static_cast<IStream*>(this); AddRef(); return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { const auto left = --refs_; if (!left) delete this; return left; }
    HRESULT STDMETHODCALLTYPE Read(void* data, ULONG count, ULONG* read) override {
        std::lock_guard<std::mutex> lock(mutex_); return inner_->Read(data, count, read);
    }
    HRESULT STDMETHODCALLTYPE Write(const void* data, ULONG count, ULONG* written) override {
        std::lock_guard<std::mutex> lock(mutex_);
        LARGE_INTEGER zero{}; ULARGE_INTEGER position{};
        const HRESULT hr = inner_->Seek(zero, STREAM_SEEK_CUR, &position);
        if (FAILED(hr)) return hr;
        if (position.QuadPart > kMaxBytes || count > kMaxBytes - position.QuadPart) {
            if (written) *written = 0;
            return STG_E_MEDIUMFULL;
        }
        return inner_->Write(data, count, written);
    }
    HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER offset, DWORD origin, ULARGE_INTEGER* position) override {
        std::lock_guard<std::mutex> lock(mutex_); return inner_->Seek(offset, origin, position);
    }
    HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER size) override {
        if (size.QuadPart > kMaxBytes) return STG_E_MEDIUMFULL;
        std::lock_guard<std::mutex> lock(mutex_); return inner_->SetSize(size);
    }
    HRESULT STDMETHODCALLTYPE CopyTo(IStream* other, ULARGE_INTEGER count, ULARGE_INTEGER* read, ULARGE_INTEGER* written) override {
        if (other == this) return STG_E_INVALIDFUNCTION;
        std::lock_guard<std::mutex> lock(mutex_); return inner_->CopyTo(other, count, read, written);
    }
    HRESULT STDMETHODCALLTYPE Commit(DWORD flags) override { std::lock_guard<std::mutex> lock(mutex_); return inner_->Commit(flags); }
    HRESULT STDMETHODCALLTYPE Revert() override { std::lock_guard<std::mutex> lock(mutex_); return inner_->Revert(); }
    HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER offset, ULARGE_INTEGER size, DWORD type) override {
        std::lock_guard<std::mutex> lock(mutex_); return inner_->LockRegion(offset, size, type);
    }
    HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER offset, ULARGE_INTEGER size, DWORD type) override {
        std::lock_guard<std::mutex> lock(mutex_); return inner_->UnlockRegion(offset, size, type);
    }
    HRESULT STDMETHODCALLTYPE Stat(STATSTG* stat, DWORD flags) override {
        std::lock_guard<std::mutex> lock(mutex_); return inner_->Stat(stat, flags);
    }
    HRESULT STDMETHODCALLTYPE Clone(IStream**) override { return E_NOTIMPL; }
    static constexpr unsigned long long kMaxBytes = 22050ull * 2 * 30;
private:
    std::atomic<ULONG> refs_{1};
    ComPtr<IStream> inner_;
    std::mutex mutex_;
};

HRESULT Category(const wchar_t* id, ISpObjectTokenCategory** output) {
    ComPtr<ISpObjectTokenCategory> category;
    HRESULT hr = CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(category.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = category->SetId(id, FALSE);
    if (SUCCEEDED(hr)) *output = category.Detach();
    return hr;
}
HRESULT SpEnumTokens(const wchar_t* categoryId, const wchar_t* required, const wchar_t* optional, IEnumSpObjectTokens** output) {
    ComPtr<ISpObjectTokenCategory> category;
    HRESULT hr = Category(categoryId, category.GetAddressOf());
    return FAILED(hr) ? hr : category->EnumTokens(required, optional, output);
}
HRESULT SpGetTokenFromId(const wchar_t* id, ISpObjectToken** output, BOOL create = FALSE) {
    ComPtr<ISpObjectToken> token;
    HRESULT hr = CoCreateInstance(CLSID_SpObjectToken, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(token.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = token->SetId(nullptr, id, create);
    if (SUCCEEDED(hr)) *output = token.Detach();
    return hr;
}
HRESULT SpFindBestToken(const wchar_t* category, const wchar_t* required, const wchar_t* optional, ISpObjectToken** output) {
    ComPtr<IEnumSpObjectTokens> tokens;
    HRESULT hr = SpEnumTokens(category, required, optional, tokens.GetAddressOf());
    ULONG fetched = 0;
    if (SUCCEEDED(hr)) hr = tokens->Next(1, output, &fetched);
    return hr == S_OK && fetched == 1 ? S_OK : HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}
HRESULT SpGetDefaultTokenFromCategoryId(const wchar_t* categoryId, ISpObjectToken** output) {
    ComPtr<ISpObjectTokenCategory> category;
    HRESULT hr = Category(categoryId, category.GetAddressOf());
    wchar_t* id = nullptr;
    if (SUCCEEDED(hr)) hr = category->GetDefaultTokenId(&id);
    if (SUCCEEDED(hr)) hr = SpGetTokenFromId(id, output);
    CoTaskMemFree(id);
    return hr;
}
HRESULT SpGetDescription(ISpObjectToken* token, wchar_t** output) { return token->GetStringValue(nullptr, output); }

bool TokenValueEquals(ISpDataKey* key, const wchar_t* name, const wchar_t* expected) {
    wchar_t* value = nullptr;
    const bool ok = key && SUCCEEDED(key->GetStringValue(name, &value)) && value
        && CompareStringOrdinal(value, -1, expected, -1, TRUE) == CSTR_EQUAL;
    CoTaskMemFree(value);
    return ok;
}
bool SafeMicrosoftToken(ISpObjectToken* token, bool recognition) {
    if (!token) return false;
    wchar_t* id = nullptr;
    const bool haveId = SUCCEEDED(token->GetId(&id)) && id;
    std::wstring name = haveId ? id : L"";
    CoTaskMemFree(id);
    const auto slash = name.find_last_of(L'\\');
    if (slash != std::wstring::npos) name.erase(0, slash + 1);
    const wchar_t* prefix = recognition ? L"MS-1031-80-DESK" : L"TTS_MS_DE-DE_";
    const auto length = std::wcslen(prefix);
    if (name.size() < length || CompareStringOrdinal(name.data(), static_cast<int>(length), prefix,
            static_cast<int>(length), TRUE) != CSTR_EQUAL || (recognition && name.size() != length)) return false;
    ComPtr<ISpDataKey> attributes;
    if (FAILED(token->OpenKey(L"Attributes", attributes.GetAddressOf()))
        || !TokenValueEquals(attributes.Get(), L"Vendor", L"Microsoft")
        || !TokenValueEquals(attributes.Get(), L"Language", L"407")) return false;
    return TokenValueEquals(token, L"CLSID", recognition ? L"{DAC9F469-0C67-4643-9258-87EC128C5941}"
        : L"{179F3D56-1B0B-42B2-A962-59B7EF59FE1B}");
}
HRESULT FindMicrosoftDesktopToken(const wchar_t* category, bool recognition, ISpObjectToken** output) {
    ComPtr<IEnumSpObjectTokens> tokens;
    HRESULT hr = SpEnumTokens(category, L"Language=407;Vendor=Microsoft", nullptr, tokens.GetAddressOf());
    if (FAILED(hr)) return hr;
    for (unsigned i = 0; i < 100; ++i) {
        ComPtr<ISpObjectToken> token;
        ULONG fetched = 0;
        if (tokens->Next(1, token.GetAddressOf(), &fetched) != S_OK || fetched != 1) break;
        if (SafeMicrosoftToken(token.Get(), recognition)) { *output = token.Detach(); return S_OK; }
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}
void SpClearEvent(SPEVENT* event) {
    if (event->elParamType == SPET_LPARAM_IS_POINTER || event->elParamType == SPET_LPARAM_IS_STRING)
        CoTaskMemFree(reinterpret_cast<void*>(event->lParam));
    else if ((event->elParamType == SPET_LPARAM_IS_TOKEN || event->elParamType == SPET_LPARAM_IS_OBJECT) && event->lParam)
        reinterpret_cast<IUnknown*>(event->lParam)->Release();
}

std::wstring Wide(const std::string& value) {
    if (value.empty() || value.size() > 4096) return {};
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (size <= 0) return {};
    std::wstring result(size, L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), result.data(), size)) return {};
    return result;
}
std::string Utf8(const wchar_t* value) {
    if (!value || !*value) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, value, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return {};
    std::string result(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, value, -1, result.data(), size, nullptr, nullptr);
    result.pop_back();
    return result;
}

std::vector<VoiceDevice> Enumerate(const wchar_t* category, bool filterVoices = false) {
    std::vector<VoiceDevice> result;
    ComPtr<IEnumSpObjectTokens> tokens;
    if (FAILED(SpEnumTokens(category, nullptr, nullptr, tokens.GetAddressOf()))) return result;
    for (unsigned count = 0; count < 100; ++count) {
        ComPtr<ISpObjectToken> token;
        ULONG fetched = 0;
        if (tokens->Next(1, token.GetAddressOf(), &fetched) != S_OK || fetched != 1) break;
        if (filterVoices && !SafeMicrosoftToken(token.Get(), false)) continue;
        wchar_t* id = nullptr;
        wchar_t* name = nullptr;
        if (SUCCEEDED(token->GetId(&id)) && SUCCEEDED(SpGetDescription(token.Get(), &name))) {
            auto item = VoiceDevice{Utf8(id), Utf8(name)};
            if (!item.id.empty()) result.push_back(std::move(item));
        }
        CoTaskMemFree(id);
        CoTaskMemFree(name);
    }
    return result;
}
} // namespace

struct VoiceEngine::Impl {
    struct StartRequest {
        std::uint64_t generation = 0;
        std::vector<std::string> phrases;
        std::string microphone;
        std::vector<std::string> targets, offences;
    };
    struct SpeechRequest { std::string text, voice; int volume = 100; bool radio = false; };
    std::mutex mutex;
    std::condition_variable changed;
    std::condition_variable signalChanged;
    std::condition_variable signalIdle;
    std::deque<VoiceEvent> events;
    std::thread worker;
    std::thread signalWorker;
    std::atomic<bool> held{false};
    std::atomic<std::uint64_t> current{0};
    bool quitting = false, startPending = false, stopPending = false, cancelPending = false, devicePending = false, speechPending = false;
    StartRequest request;
    SpeechRequest speech;
    std::deque<std::pair<VoiceSignal, int>> signals;
    // Signal playback and microphone capture must never overlap. Both flags
    // are protected by mutex; signalBlocked is held until the audio input has
    // actually been closed by the recognizer worker.
    bool signalPlaying = false, signalBlocked = false, signalFault = false;

    Impl() {
        try {
            worker = std::thread([this] { Run(); });
            signalWorker = std::thread([this] {
                try { RunSignals(); }
                catch (...) {
                    // Fail closed on allocation/worker failure: capture must
                    // not assume that signal playback has reached silence.
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        signalFault = true; signalPlaying = false; signals.clear();
                    }
                    signalIdle.notify_all();
                }
            });
        } catch (...) {
            // If creation of the second thread fails, destroying the first
            // joinable std::thread would terminate the game. Stop it while
            // this object's state is still alive, then propagate the error.
            Shutdown();
            throw;
        }
    }
    ~Impl() { Shutdown(); }

    void Push(VoiceEvent event) {
        std::lock_guard<std::mutex> lock(mutex);
        if ((event.type == VoiceEvent::Type::Level || event.type == VoiceEvent::Type::Interference) && events.size() >= 64) return;
        if (event.type == VoiceEvent::Type::Interference) {
            const auto prior = std::find_if(events.begin(), events.end(), [&](const auto& queued) {
                return queued.type == VoiceEvent::Type::Interference && queued.generation == event.generation;
            });
            if (prior != events.end()) events.erase(prior);
        }
        if (events.size() >= 128) {
            const auto level = std::find_if(events.begin(), events.end(), [](const auto& queued) {
                return queued.type == VoiceEvent::Type::Level;
            });
            if (level != events.end()) events.erase(level);
            else events.pop_front();
        }
        events.push_back(std::move(event));
    }
    bool StillHeld(std::uint64_t generation) const {
        return held.load(std::memory_order_acquire) && current.load(std::memory_order_acquire) == generation;
    }
    void Error(std::uint64_t generation, const char* message) {
        VoiceEvent event; event.type = VoiceEvent::Type::Error; event.generation = generation; event.text = message; Push(std::move(event));
    }
    void Shutdown() {
        held.store(false, std::memory_order_release);
        { std::lock_guard<std::mutex> lock(mutex); quitting = true; }
        changed.notify_one();
        signalChanged.notify_one();
        signalIdle.notify_all();
        if (worker.joinable()) worker.join();
        if (signalWorker.joinable()) signalWorker.join();
    }

    void RunSignals() {
        for (;;) {
            std::pair<VoiceSignal, int> signal;
            {
                std::unique_lock<std::mutex> lock(mutex);
                signalChanged.wait(lock, [&] { return quitting || (!signalFault && !signalBlocked && !signals.empty()); });
                if (quitting) return;
                signal = signals.front(); signals.pop_front();
                signalPlaying = true;
            }
            struct SignalFinished {
                Impl* owner;
                bool fault = false;
                ~SignalFinished() {
                    {
                        std::lock_guard<std::mutex> lock(owner->mutex);
                        owner->signalPlaying = false;
                        if (fault) { owner->signalFault = true; owner->signals.clear(); }
                    }
                    owner->signalIdle.notify_all();
                }
            } signalFinished{this};
            constexpr int rate = 22050;
            const int duration = signal.first == VoiceSignal::Error ? 160 : 90;
            const int count = rate * duration / 1000;
            struct SignalBuffer {
                std::vector<short> samples;
                WAVEHDR header{};
                HANDLE event = nullptr;
                HWAVEOUT output = nullptr;
            };
            auto buffer = std::make_unique<SignalBuffer>();
            buffer->samples.resize(count);
            unsigned random = 0x85e2d71u;
            const float volume = (std::clamp)(signal.second, 0, 100) / 100.0f;
            for (int i = 0; i < count; ++i) {
                const double t = static_cast<double>(i) / rate;
                const double envelope = (std::min)(1.0, t * 80.0) * (std::min)(1.0, (duration / 1000.0 - t) * 55.0);
                random = random * 1664525u + 1013904223u;
                const double noise = (static_cast<int>((random >> 16) & 0xFFFF) - 32768) / 32768.0;
                const bool radio = signal.first == VoiceSignal::Begin || signal.first == VoiceSignal::End;
                const double frequency = signal.first == VoiceSignal::Error ? 320.0 : 780.0;
                const double tone = radio ? (noise * 0.6 + std::sin(6.283185307 * 1300.0 * t) * 0.2)
                                          : std::sin(6.283185307 * frequency * t) * 0.6;
                buffer->samples[i] = static_cast<short>(tone * envelope * volume * 14000.0);
            }
            WAVEFORMATEX format{};
            format.wFormatTag = WAVE_FORMAT_PCM; format.nChannels = 1; format.nSamplesPerSec = rate;
            format.wBitsPerSample = 16; format.nBlockAlign = 2; format.nAvgBytesPerSec = rate * 2;
            buffer->event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
            if (!buffer->event) continue;
            if (waveOutOpen(&buffer->output, WAVE_MAPPER, &format,
                    reinterpret_cast<DWORD_PTR>(buffer->event), 0, CALLBACK_EVENT) == MMSYSERR_NOERROR) {
                buffer->header.lpData = reinterpret_cast<LPSTR>(buffer->samples.data());
                buffer->header.dwBufferLength = static_cast<DWORD>(buffer->samples.size() * sizeof(short));
                if (waveOutPrepareHeader(buffer->output, &buffer->header, sizeof(buffer->header)) == MMSYSERR_NOERROR) {
                    bool prepared = true;
                    const MMRESULT write = waveOutWrite(buffer->output, &buffer->header, sizeof(buffer->header));
                    if (write == MMSYSERR_NOERROR) {
                        const auto end = GetTickCount64() + 1000;
                        while (GetTickCount64() < end) {
                            WaitForSingleObject(buffer->event, 50);
                            // Never inspect WHDR_DONE while the driver can mutate it.
                            const MMRESULT result = waveOutUnprepareHeader(buffer->output, &buffer->header, sizeof(buffer->header));
                            if (result == MMSYSERR_NOERROR) { prepared = false; break; }
                            if (result != WAVERR_STILLPLAYING) { signalFinished.fault = true; break; }
                        }
                    }
                    if (prepared && !signalFinished.fault) {
                        if (waveOutReset(buffer->output) != MMSYSERR_NOERROR) signalFinished.fault = true;
                        MMRESULT result = WAVERR_STILLPLAYING;
                        for (int attempt = 0; !signalFinished.fault && attempt < 100 && result == WAVERR_STILLPLAYING; ++attempt) {
                            result = waveOutUnprepareHeader(buffer->output, &buffer->header, sizeof(buffer->header));
                            if (result == WAVERR_STILLPLAYING) Sleep(10);
                        }
                        if (result != MMSYSERR_NOERROR) signalFinished.fault = true;
                    }
                }
                if (!signalFinished.fault && waveOutClose(buffer->output) != MMSYSERR_NOERROR) signalFinished.fault = true;
            }
            if (signalFinished.fault) {
                // A broken driver may still use all three: header, samples and
                // callback event. Keep them alive and refuse future capture.
                buffer.release();
                Error(0, "Signal-Audiogerät konnte nicht sicher freigegeben werden. Mikrofon bleibt gesperrt.");
            } else CloseHandle(buffer->event);
        }
    }

    void Run() {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(com)) { Error(0, "Windows-Sprachdienst konnte nicht gestartet werden."); return; }
        ComPtr<ISpRecognizer> recognizer;
        ComPtr<ISpRecoContext> context;
        ComPtr<ISpRecoGrammar> grammar;
        ComPtr<ISpVoice> voice;
        ComPtr<IStream> radioMemory;
        ComPtr<ISpStream> radioStream;
        std::unique_ptr<VoiceRadioPlayback> radio;
        try { radio = std::make_unique<VoiceRadioPlayback>(); }
        catch (...) { Error(0, "Funkfilter-Ausgabe konnte nicht gestartet werden."); }
        bool radioRendering = false;
        std::uint64_t radioGeneration = 0;
        std::uint64_t active = 0;
        std::uint64_t startingGeneration = 0;
        std::string recognition;
        std::wstring recognitionWide;
        int confidence = -2, recognizedCount = 0;
        bool recognitionAmbiguous = false, alternativesReported = false;
        bool streamEnded = false;
        auto close = [&] {
            if (grammar) grammar->SetRuleState(nullptr, nullptr, SPRS_INACTIVE);
            if (recognizer) recognizer->SetRecoState(SPRST_INACTIVE_WITH_PURGE);
            grammar.Reset(); context.Reset(); recognizer.Reset(); active = 0;
            {
                std::lock_guard<std::mutex> lock(mutex);
                signalBlocked = false;
            }
            signalChanged.notify_one();
        };
        auto collect = [&] {
            if (!context) return;
            SPEVENT event{};
            ULONG fetched = 0;
            while (context->GetEvents(1, &event, &fetched) == S_OK && fetched == 1) {
                if (event.eEventId == SPEI_SR_AUDIO_LEVEL) {
                    VoiceEvent result; result.type = VoiceEvent::Type::Level; result.generation = active;
                    result.level = (std::min)(100u, static_cast<unsigned>(event.wParam)) / 100.0f; Push(std::move(result));
                } else if (event.eEventId == SPEI_INTERFERENCE) {
                    if (const char* hint = VoiceInterferenceMessage(static_cast<unsigned long>(event.lParam))) {
                        VoiceEvent result; result.type = VoiceEvent::Type::Interference; result.generation = active;
                        result.text = hint; Push(std::move(result));
                    }
                } else if (event.eEventId == SPEI_END_SR_STREAM) {
                    streamEnded = true;
                } else if (event.eEventId == SPEI_RECOGNITION && event.lParam) {
                    auto* result = reinterpret_cast<ISpRecoResult*>(event.lParam);
                    wchar_t* text = nullptr;
                    SPPHRASE* parsed = nullptr;
                    if (SUCCEEDED(result->GetText(SP_GETWHOLEPHRASE, SP_GETWHOLEPHRASE, TRUE, &text, nullptr)) && text
                        && SUCCEEDED(result->GetPhrase(&parsed)) && parsed) {
                        if (recognizedCount == 0) {
                            ++recognizedCount;
                            recognitionWide = text;
                            recognition = Utf8(text);
                            confidence = parsed->Rule.Confidence;
                        } else if (!VoiceSamePhrase(recognitionWide, text)) {
                            // Two distinct completed phrases in one PTT session
                            // are genuinely ambiguous; do not execute either.
                            ++recognizedCount;
                            recognitionAmbiguous = true;
                        } else {
                            // Repeated reports of the same completed phrase do
                            // not constitute two different voice commands.
                            confidence = (std::min)(confidence, static_cast<int>(parsed->Rule.Confidence));
                        }
                        constexpr ULONG kMaxAlternates = 8;
                        ISpPhraseAlt* alternatives[kMaxAlternates]{};
                        ULONG returned = 0;
                        const HRESULT alternateResult = result->GetAlternates(parsed->Rule.ulFirstElement,
                            parsed->Rule.ulCountOfElements, kMaxAlternates, alternatives, &returned);
                        alternativesReported = SUCCEEDED(alternateResult) && returned > 0;
                        // SAPI orders alternatives by likelihood. Its three
                        // coarse confidence categories alone cannot establish
                        // that two alternatives have identical scores.
                        if (SUCCEEDED(alternateResult)) for (ULONG i = 0; i < (std::min)(returned, kMaxAlternates); ++i) {
                            wchar_t* candidate = nullptr;
                            SPPHRASE* details = nullptr;
                            auto* alternative = alternatives[i];
                            if (!alternative || FAILED(alternative->GetText(SP_GETWHOLEPHRASE, SP_GETWHOLEPHRASE,
                                    TRUE, &candidate, nullptr)) || !candidate
                                || FAILED(alternative->GetPhrase(&details)) || !details) {
                                recognitionAmbiguous = true; // malformed alternative: fail closed
                            } else if (VoiceAlternativeConflicts(text, parsed->Rule.Confidence, candidate,
                                    details->Rule.Confidence, true, parsed->Rule.SREngineConfidence,
                                    details->Rule.SREngineConfidence)) {
                                recognitionAmbiguous = true;
                            }
                            CoTaskMemFree(candidate);
                            CoTaskMemFree(details);
                        }
                        for (auto* alternative : alternatives) if (alternative) alternative->Release();
                        if (recognizedCount == 1 && !recognition.empty() && !recognitionAmbiguous) {
                            // Notification only: the caller still waits for PTT
                            // release and the final, confidence-checked result.
                            VoiceEvent ready;
                            ready.type = VoiceEvent::Type::PhraseReady;
                            ready.generation = active;
                            ready.confidence = confidence;
                            ready.alternativesReported = alternativesReported;
                            Push(std::move(ready));
                        }
                    }
                    CoTaskMemFree(text); CoTaskMemFree(parsed);
                }
                SpClearEvent(&event);
                event = {}; fetched = 0;
            }
        };
        for (;;) {
            StartRequest next;
            SpeechRequest speechRequest;
            bool start = false, stop = false, cancel = false, devices = false, say = false;
            {
                std::unique_lock<std::mutex> lock(mutex);
                auto pending = [&] {
                    return quitting || startPending || stopPending || cancelPending || devicePending || speechPending;
                };
                if (active || radioRendering) changed.wait_for(lock, std::chrono::milliseconds(20), pending);
                else changed.wait(lock, pending);
                if (quitting) break;
                start = startPending; if (start) { next = std::move(request); startPending = false; }
                stop = stopPending; stopPending = false;
                cancel = cancelPending; cancelPending = false;
                devices = devicePending; devicePending = false;
                say = speechPending; if (say) { speechRequest = std::move(speech); speechPending = false; }
            }
            if (radio && radio->TakeError()) Error(0, "Funkfilter-Audiogerät konnte nicht verwendet werden.");
            if (start) startingGeneration = next.generation;
            if (active && (stop || cancel || !StillHeld(active))) {
                collect();
                const auto completed = active;
                close(); // Release the microphone before reporting a result.
                if (stop && !cancel && current.load(std::memory_order_acquire) == completed) {
                    VoiceEvent result; result.generation = completed;
                    result.type = recognizedCount == 1 && !recognition.empty() && !recognitionAmbiguous
                        ? VoiceEvent::Type::Recognized : VoiceEvent::Type::NotRecognized;
                    result.text = recognition; result.confidence = confidence;
                    result.alternativesReported = alternativesReported;
                    result.ambiguous = recognitionAmbiguous || recognizedCount > 1;
                    Push(std::move(result));
                }
            }
            if (cancel && !start) startingGeneration = 0;
            if (stop && !cancel && !active && startingGeneration
                && current.load(std::memory_order_acquire) == startingGeneration) {
                VoiceEvent result; result.type = VoiceEvent::Type::NotRecognized;
                result.generation = startingGeneration; Push(std::move(result)); startingGeneration = 0;
            }
            if (devices) {
                VoiceEvent event; event.type = VoiceEvent::Type::Devices;
                event.microphones = Enumerate(SPCAT_AUDIOIN); event.voices = Enumerate(SPCAT_VOICES, true); Push(std::move(event));
            }
            if (say && !held.load(std::memory_order_acquire) && !active) {
                if (!voice && FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(voice.GetAddressOf()))))
                    Error(0, "Windows-Sprachausgabe ist nicht verfügbar.");
                if (voice) {
                    ComPtr<ISpObjectToken> token;
                    const auto id = Wide(speechRequest.voice);
                    HRESULT found = id.empty() ? FindMicrosoftDesktopToken(SPCAT_VOICES, false, token.GetAddressOf())
                                                     : SpGetTokenFromId(id.c_str(), token.GetAddressOf(), FALSE);
                    if (SUCCEEDED(found) && !SafeMicrosoftToken(token.Get(), false)) found = E_ACCESSDENIED;
                    if (FAILED(found) || FAILED(voice->SetVoice(token.Get()))) Error(0, "Eine lokale deutsche Microsoft-Stimme ist nicht verfügbar.");
                    else { HRESULT previous = voice->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
                        if (SUCCEEDED(previous)) previous = voice->WaitUntilDone(300);
                        if (previous != S_OK) { Error(0, "Vorherige Sprachausgabe konnte nicht beendet werden."); continue; }
                        if (radio) radio->Stop();
                        radioRendering = false; radioStream.Reset(); radioMemory.Reset();
                        HRESULT output = voice->SetOutput(nullptr, TRUE);
                        if (speechRequest.radio) {
                            ComPtr<IStream> memory;
                            if (!radio) output = E_OUTOFMEMORY;
                            if (SUCCEEDED(output)) output = CreateStreamOnHGlobal(nullptr, TRUE, memory.GetAddressOf());
                            if (SUCCEEDED(output)) {
                                radioMemory.Attach(new (std::nothrow) BoundedPcmStream(memory.Get()));
                                if (!radioMemory) output = E_OUTOFMEMORY;
                            }
                            if (SUCCEEDED(output)) output = CoCreateInstance(CLSID_SpStream, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(radioStream.GetAddressOf()));
                            WAVEFORMATEX fmt{};
                            fmt.wFormatTag = WAVE_FORMAT_PCM; fmt.nChannels = 1; fmt.nSamplesPerSec = 22050;
                            fmt.wBitsPerSample = 16; fmt.nBlockAlign = 2; fmt.nAvgBytesPerSec = 44100;
                            if (SUCCEEDED(output)) output = radioStream->SetBaseStream(radioMemory.Get(), SPDFID_WaveFormatEx, &fmt);
                            if (SUCCEEDED(output)) output = voice->SetOutput(radioStream.Get(), TRUE);
                        }
                        voice->SetVolume(static_cast<USHORT>((std::clamp)(speechRequest.volume, 0, 100)));
                        const auto text = Wide(speechRequest.text);
                        if (SUCCEEDED(output) && !text.empty()) output = voice->Speak(text.c_str(), SPF_ASYNC | SPF_PURGEBEFORESPEAK | SPF_IS_NOT_XML, nullptr);
                        if (FAILED(output)) { radioMemory.Reset(); radioStream.Reset(); Error(0, "Sprachausgabe konnte nicht gestartet werden."); }
                        else if (speechRequest.radio && !text.empty()) {
                            radioGeneration = current.load(std::memory_order_acquire);
                            radioRendering = true;
                        }
                    }
                }
            }
            if (radioRendering && voice && !held.load(std::memory_order_acquire)) {
                const HRESULT finished = voice->WaitUntilDone(0);
                if (finished == S_OK) {
                    STATSTG stat{}; LARGE_INTEGER offset{};
                    HRESULT read = radioMemory->Stat(&stat, STATFLAG_NONAME);
                    if (SUCCEEDED(read) && (stat.cbSize.QuadPart == 0 || stat.cbSize.QuadPart > BoundedPcmStream::kMaxBytes
                            || (stat.cbSize.QuadPart & 1))) read = E_FAIL;
                    if (SUCCEEDED(read)) read = radioMemory->Seek(offset, STREAM_SEEK_SET, nullptr);
                    std::vector<std::int16_t> pcm;
                    if (SUCCEEDED(read)) {
                        pcm.resize(static_cast<std::size_t>(stat.cbSize.QuadPart / 2));
                        ULONG bytes = 0;
                        read = radioMemory->Read(pcm.data(), static_cast<ULONG>(stat.cbSize.QuadPart), &bytes);
                        if (bytes != stat.cbSize.QuadPart) read = E_FAIL;
                    }
                    radioRendering = false;
                    voice->SetOutput(nullptr, TRUE); radioStream.Reset(); radioMemory.Reset();
                    if (SUCCEEDED(read) && radio && radioGeneration == current.load(std::memory_order_acquire)
                        && !held.load(std::memory_order_acquire) && ApplyVoiceRadioFilter(pcm, 22050)) {
                        std::lock_guard<std::mutex> lock(mutex);
                        if (!held.load(std::memory_order_acquire) && radioGeneration == current.load(std::memory_order_acquire)
                            && !radio->Play(std::move(pcm), 22050)) read = E_FAIL;
                    }
                    if (FAILED(read)) Error(0, "Funkfilter-Ausgabe fehlgeschlagen.");
                } else if (FAILED(finished)) {
                    radioRendering = false; voice->SetOutput(nullptr, TRUE); radioStream.Reset(); radioMemory.Reset();
                    Error(0, "Funkfilter-Ausgabe fehlgeschlagen.");
                }
            }
            if (start && StillHeld(next.generation)) {
                close();
                recognition.clear(); recognitionWide.clear(); confidence = -2; recognizedCount = 0; streamEnded = false;
                recognitionAmbiguous = alternativesReported = false;
                // Do not open the microphone until any own TTS playback has
                // actually stopped; a bounded wait stays on the worker.
                HRESULT voiceStopped = S_OK;
                if (voice) {
                    voiceStopped = voice->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
                    if (SUCCEEDED(voiceStopped)) voiceStopped = voice->WaitUntilDone(300);
                }
                if (voiceStopped == S_OK) {
                    radioRendering = false;
                    if (voice) voice->SetOutput(nullptr, TRUE);
                    radioStream.Reset(); radioMemory.Reset();
                    if (radio && !radio->StopAndWait(std::chrono::milliseconds(1000))) voiceStopped = E_FAIL;
                }
                ComPtr<ISpObjectToken> engine, input;
                HRESULT hr = voiceStopped == S_OK ? FindMicrosoftDesktopToken(SPCAT_RECOGNIZERS, true, engine.GetAddressOf()) : E_FAIL;
                if (SUCCEEDED(hr)) hr = CoCreateInstance(CLSID_SpInprocRecognizer, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(recognizer.GetAddressOf()));
                if (SUCCEEDED(hr)) hr = recognizer->SetRecognizer(engine.Get());
                if (SUCCEEDED(hr)) hr = recognizer->CreateRecoContext(context.GetAddressOf());
                // Older/third-party engines can ignore this request. A zero
                // alternate count cannot establish whether they support it.
                if (SUCCEEDED(hr)) context->SetMaxAlternates(8);
                if (SUCCEEDED(hr)) hr = context->SetInterest(SPFEI(SPEI_RECOGNITION) | SPFEI(SPEI_SR_AUDIO_LEVEL) | SPFEI(SPEI_END_SR_STREAM) | SPFEI(SPEI_INTERFERENCE), SPFEI(SPEI_RECOGNITION) | SPFEI(SPEI_SR_AUDIO_LEVEL) | SPFEI(SPEI_END_SR_STREAM) | SPFEI(SPEI_INTERFERENCE));
                if (SUCCEEDED(hr)) hr = context->CreateGrammar(1, grammar.GetAddressOf());
                SPSTATEHANDLE root = nullptr;
                if (SUCCEEDED(hr)) hr = grammar->GetRule(L"VoiceCommands", 1, SPRAF_TopLevel | SPRAF_Active | SPRAF_Dynamic, TRUE, &root);
                unsigned added = 0;
                if (SUCCEEDED(hr)) for (const auto& phrase : next.phrases) {
                    const auto word = Wide(phrase);
                    if (!word.empty() && SUCCEEDED(grammar->AddWordTransition(root, nullptr, word.c_str(), L" ", SPWT_LEXICAL, 1.0f, nullptr))) ++added;
                }
                // One grammar graph shares both sets; it does not allocate
                // a target/offence Cartesian product.
                if (SUCCEEDED(hr) && !next.targets.empty() && !next.offences.empty()
                    && next.targets.size() <= 2008 && next.offences.size() <= 200) {
                    SPSTATEHANDLE targets = nullptr, offences = nullptr;
                    hr = grammar->CreateNewState(root, &targets);
                    if (SUCCEEDED(hr)) hr = grammar->CreateNewState(root, &offences);
                    if (SUCCEEDED(hr)) hr = grammar->AddWordTransition(root, targets, L"Wanted", L" ", SPWT_LEXICAL, 1.0f, nullptr);
                    unsigned targetCount = 0, offenceCount = 0;
                    if (SUCCEEDED(hr)) for (const auto& item : next.targets) {
                        const auto word = Wide(item);
                        if (!word.empty() && SUCCEEDED(grammar->AddWordTransition(targets, offences, word.c_str(), L" ", SPWT_LEXICAL, 1.0f, nullptr))) ++targetCount;
                    }
                    if (SUCCEEDED(hr)) for (const auto& item : next.offences) {
                        const auto word = Wide(item);
                        if (!word.empty() && SUCCEEDED(grammar->AddWordTransition(offences, nullptr, word.c_str(), L" ", SPWT_LEXICAL, 1.0f, nullptr))) ++offenceCount;
                    }
                    if (!targetCount || !offenceCount) hr = E_INVALIDARG;
                    else ++added;
                }
                if (SUCCEEDED(hr) && !added) hr = E_INVALIDARG;
                if (SUCCEEDED(hr)) hr = grammar->Commit(0);
                if (SUCCEEDED(hr)) hr = grammar->SetRuleState(L"VoiceCommands", nullptr, SPRS_ACTIVE);
                const auto microphone = Wide(next.microphone);
                if (SUCCEEDED(hr)) hr = microphone.empty() ? SpGetDefaultTokenFromCategoryId(SPCAT_AUDIOIN, input.GetAddressOf())
                                                           : SpGetTokenFromId(microphone.c_str(), input.GetAddressOf(), FALSE);
                if (SUCCEEDED(hr) && StillHeld(next.generation)) {
                    // Finish any queued radio sound before opening the input.
                    // Block new signals atomically with observing the idle
                    // condition so a concurrently queued signal cannot race
                    // into the microphone. Never wait on the game thread.
                    std::unique_lock<std::mutex> lock(mutex);
                    const bool ready = signalIdle.wait_for(lock, std::chrono::milliseconds(1500), [&] {
                        return quitting || !StillHeld(next.generation) || signalFault || (signals.empty() && !signalPlaying);
                    });
                    if (!ready || quitting || signalFault) hr = E_FAIL;
                    else if (StillHeld(next.generation)) signalBlocked = true;
                }
                if (SUCCEEDED(hr) && StillHeld(next.generation)) {
                    // Allow speaker/mixer tail to fade after audio output before
                    // the microphone opens. Release/cancel wakes this wait.
                    std::unique_lock<std::mutex> lock(mutex);
                    signalIdle.wait_for(lock, std::chrono::milliseconds(200), [&] {
                        return quitting || !StillHeld(next.generation);
                    });
                    if (quitting) hr = E_FAIL;
                }
                if (SUCCEEDED(hr) && StillHeld(next.generation)) hr = recognizer->SetInput(input.Get(), TRUE);
                if (SUCCEEDED(hr) && StillHeld(next.generation)) hr = recognizer->SetRecoState(SPRST_ACTIVE_ALWAYS);
                if (!StillHeld(next.generation)) {
                    close();
                    bool released = false;
                    { std::lock_guard<std::mutex> lock(mutex);
                      if (current.load(std::memory_order_acquire) == next.generation && stopPending && !cancelPending) {
                          released = true; stopPending = false;
                      }
                    }
                    if (released) { VoiceEvent result; result.type = VoiceEvent::Type::NotRecognized;
                        result.generation = next.generation; Push(std::move(result)); startingGeneration = 0; }
                }
                else if (FAILED(hr)) { close(); startingGeneration = 0; Error(next.generation, "Lokale deutsche Microsoft-Desktop-Spracherkennung oder Mikrofon nicht verfügbar."); }
                else { active = next.generation; startingGeneration = 0; VoiceEvent event; event.type = VoiceEvent::Type::Listening; event.generation = active; Push(std::move(event)); }
            }
            if (active) {
                collect();
                if (streamEnded && StillHeld(active)) {
                    const auto failed = active; close();
                    Error(failed, "Mikrofon oder Windows-Spracherkennung wurde unterbrochen.");
                }
            }
        }
        close();
        if (voice) voice->Speak(nullptr, SPF_ASYNC | SPF_PURGEBEFORESPEAK, nullptr);
        if (voice) voice->WaitUntilDone(300);
        radioStream.Reset(); radioMemory.Reset();
        if (radio) radio->Shutdown();
        voice.Reset();
        CoUninitialize();
    }
};

VoiceEngine::VoiceEngine() : impl_(std::make_unique<Impl>()) {}
VoiceEngine::~VoiceEngine() = default;
std::uint64_t VoiceEngine::StartListening(const std::vector<std::string>& phrases, const std::string& microphoneId,
    const std::vector<std::string>& dispatchTargets, const std::vector<std::string>& dispatchOffences) {
    auto& p = *impl_;
    const auto generation = p.current.fetch_add(1, std::memory_order_acq_rel) + 1;
    { std::lock_guard<std::mutex> lock(p.mutex);
      p.held.store(true, std::memory_order_release); p.request = {generation, phrases, microphoneId, dispatchTargets, dispatchOffences};
      p.startPending = true; p.stopPending = p.cancelPending = false; p.speechPending = false; }
    p.changed.notify_one(); return generation;
}
void VoiceEngine::StopListening() {
    auto& p = *impl_; p.held.store(false, std::memory_order_release);
    { std::lock_guard<std::mutex> lock(p.mutex); p.stopPending = true; p.cancelPending = false; }
    p.changed.notify_one();
    p.signalIdle.notify_all();
}
void VoiceEngine::CancelListening() {
    auto& p = *impl_; p.held.store(false, std::memory_order_release);
    { std::lock_guard<std::mutex> lock(p.mutex); p.cancelPending = true; p.stopPending = false; }
    p.changed.notify_one();
    p.signalIdle.notify_all();
}
void VoiceEngine::Speak(const std::string& text, int volume, const std::string& voiceId, bool radioFilter) {
    auto& p = *impl_;
    { std::lock_guard<std::mutex> lock(p.mutex); if (p.held.load(std::memory_order_acquire)) return;
      p.speech = {text, voiceId, volume, radioFilter}; p.speechPending = true; }
    p.changed.notify_one();
}
void VoiceEngine::PlaySignal(VoiceSignal signal, int volume) {
    auto& p = *impl_;
    { std::lock_guard<std::mutex> lock(p.mutex);
      if (p.quitting || p.signalFault || p.signals.size() >= 8) return;
      p.signals.emplace_back(signal, (std::clamp)(volume, 0, 100)); }
    p.signalChanged.notify_one();
}
void VoiceEngine::RefreshDevices() {
    auto& p = *impl_; { std::lock_guard<std::mutex> lock(p.mutex); p.devicePending = true; } p.changed.notify_one();
}
bool VoiceEngine::PollEvent(VoiceEvent& event) {
    auto& p = *impl_; std::lock_guard<std::mutex> lock(p.mutex);
    if (p.events.empty()) return false;
    event = std::move(p.events.front()); p.events.pop_front(); return true;
}
void VoiceEngine::Shutdown() { if (impl_) impl_->Shutdown(); }
} // namespace keybinder
