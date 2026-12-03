#include <windows.h>
#include <sapi.h>
#include <wrl/client.h>
#include <cstdio>
#include <cwchar>

// Integration test for the locally installed German desktop SAPI engines.
// The only audio input and output are explicit COM memory streams: this test
// never selects a microphone, speaker, network service, or audio file.
namespace {
using Microsoft::WRL::ComPtr;

bool TokenValueEquals(ISpDataKey* key, const wchar_t* name, const wchar_t* expected) {
    wchar_t* value = nullptr;
    const bool match = key && SUCCEEDED(key->GetStringValue(name, &value)) && value
        && CompareStringOrdinal(value, -1, expected, -1, TRUE) == CSTR_EQUAL;
    CoTaskMemFree(value);
    return match;
}

HRESULT FindDesktopToken(const wchar_t* categoryId, bool recognition, ISpObjectToken** output) {
    *output = nullptr;
    ComPtr<ISpObjectTokenCategory> category;
    ComPtr<IEnumSpObjectTokens> tokens;
    HRESULT hr = CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(category.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = category->SetId(categoryId, FALSE);
    if (SUCCEEDED(hr)) hr = category->EnumTokens(L"Language=407;Vendor=Microsoft", nullptr, tokens.GetAddressOf());
    if (FAILED(hr)) return hr;
    for (unsigned i = 0; i < 100; ++i) {
        ComPtr<ISpObjectToken> token;
        ULONG fetched = 0;
        if (tokens->Next(1, token.GetAddressOf(), &fetched) != S_OK || fetched != 1) break;
        wchar_t* id = nullptr;
        const bool gotId = SUCCEEDED(token->GetId(&id)) && id;
        const wchar_t* name = gotId ? std::wcsrchr(id, L'\\') : nullptr;
        name = name ? name + 1 : id;
        const wchar_t* prefix = recognition ? L"MS-1031-80-DESK" : L"TTS_MS_DE-DE_";
        const auto prefixLength = std::wcslen(prefix);
        const bool matches = name && std::wcslen(name) >= prefixLength
            && CompareStringOrdinal(name, static_cast<int>(prefixLength), prefix, static_cast<int>(prefixLength), TRUE) == CSTR_EQUAL
            && (!recognition || std::wcslen(name) == prefixLength);
        CoTaskMemFree(id);
        ComPtr<ISpDataKey> attrs;
        if (matches && SUCCEEDED(token->OpenKey(L"Attributes", attrs.GetAddressOf()))
            && TokenValueEquals(attrs.Get(), L"Vendor", L"Microsoft") && TokenValueEquals(attrs.Get(), L"Language", L"407")
            && TokenValueEquals(token.Get(), L"CLSID", recognition ? L"{DAC9F469-0C67-4643-9258-87EC128C5941}"
                : L"{179F3D56-1B0B-42B2-A962-59B7EF59FE1B}")) {
            *output = token.Detach(); return S_OK;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
}

void ClearEvent(SPEVENT& event) {
    if (event.elParamType == SPET_LPARAM_IS_POINTER || event.elParamType == SPET_LPARAM_IS_STRING)
        CoTaskMemFree(reinterpret_cast<void*>(event.lParam));
    else if ((event.elParamType == SPET_LPARAM_IS_TOKEN || event.elParamType == SPET_LPARAM_IS_OBJECT) && event.lParam)
        reinterpret_cast<IUnknown*>(event.lParam)->Release();
}

HRESULT RunPhrase(ISpObjectToken* voiceToken, ISpObjectToken* recognizerToken, const wchar_t* phrase,
                  bool& matched, int& recognitionCount) {
    matched = false; recognitionCount = 0;
    ComPtr<IStream> memory;
    ComPtr<ISpStream> stream;
    ComPtr<ISpVoice> voice;
    ComPtr<ISpRecognizer> recognizer;
    ComPtr<ISpRecoContext> context;
    ComPtr<ISpRecoGrammar> grammar;
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM; format.nChannels = 1; format.nSamplesPerSec = 22050;
    format.wBitsPerSample = 16; format.nBlockAlign = 2; format.nAvgBytesPerSec = 44100;
    HRESULT hr = CreateStreamOnHGlobal(nullptr, TRUE, memory.GetAddressOf());
    if (SUCCEEDED(hr)) hr = CoCreateInstance(CLSID_SpStream, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(stream.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = stream->SetBaseStream(memory.Get(), SPDFID_WaveFormatEx, &format);
    if (SUCCEEDED(hr)) hr = CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(voice.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = voice->SetVoice(voiceToken);
    if (SUCCEEDED(hr)) hr = voice->SetOutput(stream.Get(), FALSE);
    // Silence helps the speech recognizer establish start and end boundaries.
    char silence[22050]{};
    ULONG written = 0;
    if (SUCCEEDED(hr)) hr = stream->Write(silence, sizeof(silence), &written);
    if (SUCCEEDED(hr) && written != sizeof(silence)) hr = E_FAIL;
    if (SUCCEEDED(hr)) hr = voice->Speak(phrase, SPF_DEFAULT, nullptr);
    if (SUCCEEDED(hr)) hr = stream->Write(silence, sizeof(silence), &written);
    if (SUCCEEDED(hr) && written != sizeof(silence)) hr = E_FAIL;
    LARGE_INTEGER start{};
    if (SUCCEEDED(hr)) hr = stream->Seek(start, STREAM_SEEK_SET, nullptr);

    if (SUCCEEDED(hr)) hr = CoCreateInstance(CLSID_SpInprocRecognizer, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(recognizer.GetAddressOf()));
    if (SUCCEEDED(hr)) hr = recognizer->SetRecognizer(recognizerToken);
    if (SUCCEEDED(hr)) hr = recognizer->CreateRecoContext(context.GetAddressOf());
    if (SUCCEEDED(hr)) hr = context->SetNotifyWin32Event();
    if (SUCCEEDED(hr)) hr = context->SetInterest(SPFEI(SPEI_RECOGNITION) | SPFEI(SPEI_END_SR_STREAM),
                                                   SPFEI(SPEI_RECOGNITION) | SPFEI(SPEI_END_SR_STREAM));
    if (SUCCEEDED(hr)) hr = context->CreateGrammar(1, grammar.GetAddressOf());
    SPSTATEHANDLE root = nullptr, targets = nullptr, offences = nullptr;
    if (SUCCEEDED(hr)) hr = grammar->GetRule(L"VoiceCommands", 1, SPRAF_TopLevel | SPRAF_Active | SPRAF_Dynamic, TRUE, &root);
    if (SUCCEEDED(hr)) hr = grammar->AddWordTransition(root, nullptr, L"Statistik", L" ", SPWT_LEXICAL, 1.0f, nullptr);
    if (SUCCEEDED(hr)) hr = grammar->CreateNewState(root, &targets);
    if (SUCCEEDED(hr)) hr = grammar->CreateNewState(root, &offences);
    if (SUCCEEDED(hr)) hr = grammar->AddWordTransition(root, targets, L"Wanted", L" ", SPWT_LEXICAL, 1.0f, nullptr);
    if (SUCCEEDED(hr)) hr = grammar->AddWordTransition(targets, offences, L"3", L" ", SPWT_LEXICAL, 1.0f, nullptr);
    if (SUCCEEDED(hr)) hr = grammar->AddWordTransition(offences, nullptr, L"Beleidigung", L" ", SPWT_LEXICAL, 1.0f, nullptr);
    if (SUCCEEDED(hr)) hr = grammar->Commit(0);
    if (SUCCEEDED(hr)) hr = grammar->SetRuleState(L"VoiceCommands", nullptr, SPRS_ACTIVE);
    if (SUCCEEDED(hr)) hr = recognizer->SetInput(stream.Get(), TRUE);
    if (SUCCEEDED(hr)) hr = recognizer->SetRecoState(SPRST_ACTIVE_ALWAYS);
    const ULONGLONG deadline = GetTickCount64() + 10000;
    bool ended = false;
    while (SUCCEEDED(hr) && !ended && GetTickCount64() < deadline) {
        const HRESULT wait = context->WaitForNotifyEvent(200);
        if (FAILED(wait)) { hr = wait; break; }
        SPEVENT event{}; ULONG fetched = 0;
        while (context->GetEvents(1, &event, &fetched) == S_OK && fetched == 1) {
            if (event.eEventId == SPEI_END_SR_STREAM) ended = true;
            if (event.eEventId == SPEI_RECOGNITION && event.lParam) {
                auto* result = reinterpret_cast<ISpRecoResult*>(event.lParam);
                wchar_t* text = nullptr;
                if (SUCCEEDED(result->GetText(SP_GETWHOLEPHRASE, SP_GETWHOLEPHRASE, TRUE, &text, nullptr)) && text) {
                    ++recognitionCount;
                    matched = matched || CompareStringOrdinal(text, -1, phrase, -1, TRUE) == CSTR_EQUAL;
                }
                CoTaskMemFree(text);
            }
            ClearEvent(event); event = {}; fetched = 0;
        }
    }
    if (SUCCEEDED(hr) && !ended) hr = HRESULT_FROM_WIN32(WAIT_TIMEOUT);
    if (recognizer) recognizer->SetRecoState(SPRST_INACTIVE_WITH_PURGE);
    return hr;
}
}

int RunVoiceSapiStreamTests() {
    const HRESULT init = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool uninitialize = SUCCEEDED(init);
    if (FAILED(init) && init != RPC_E_CHANGED_MODE) {
        std::printf("VoiceSapiStreamTests: SKIPPED (COM unavailable: 0x%08lx)\n", static_cast<unsigned long>(init)); return 0;
    }
    int failures = 0;
    {
        ComPtr<ISpObjectToken> voice, recognizer;
        const HRESULT voiceHr = FindDesktopToken(SPCAT_VOICES, false, voice.GetAddressOf());
        const HRESULT recognitionHr = FindDesktopToken(SPCAT_RECOGNIZERS, true, recognizer.GetAddressOf());
        if (FAILED(voiceHr) || FAILED(recognitionHr)) {
            std::printf("VoiceSapiStreamTests: SKIPPED (German 32-bit desktop SAPI voice or recognizer unavailable)\n");
        } else {
            const wchar_t* phrases[] = {L"Statistik", L"Wanted 3 Beleidigung"};
            for (const auto* phrase : phrases) {
                bool matched = false; int count = 0;
                const HRESULT hr = RunPhrase(voice.Get(), recognizer.Get(), phrase, matched, count);
                if (FAILED(hr) || !matched || count != 1) {
                    ++failures;
                    std::printf("[FAIL] VoiceSapiStream: phrase=%ls hr=0x%08lx results=%d matched=%d\n",
                        phrase, static_cast<unsigned long>(hr), count, matched ? 1 : 0);
                }
            }
            std::printf("VoiceSapiStreamTests: 2 checks, %d failures\n", failures);
        }
    }
    if (uninitialize) CoUninitialize();
    return failures;
}
