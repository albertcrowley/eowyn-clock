#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <cstdint>
#include <cstdio>

static bool ok(HRESULT result)
{
    if (SUCCEEDED(result)) return true;
    std::fprintf(stderr, "Media Foundation error 0x%08lx\n", static_cast<unsigned long>(result));
    return false;
}

static bool decode(const wchar_t *path, FILE *output)
{
    constexpr DWORD audio = MF_SOURCE_READER_FIRST_AUDIO_STREAM;
    IMFSourceReader *reader = nullptr;
    IMFMediaType *type = nullptr;
    bool success = false;
    if (ok(MFCreateSourceReaderFromURL(path, nullptr, &reader)) &&
        ok(MFCreateMediaType(&type)) &&
        ok(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) &&
        ok(type->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)) &&
        ok(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16)) &&
        ok(reader->SetCurrentMediaType(audio, nullptr, type))) {
        type->Release();
        type = nullptr;
        UINT32 header[2], bits;
        success = ok(reader->GetCurrentMediaType(audio, &type)) &&
                  ok(type->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &header[0])) &&
                  ok(type->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &header[1])) &&
                  ok(type->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits)) && bits == 16 &&
                  std::fwrite(header, sizeof(UINT32), 2, output) == 2;
        while (success) {
            DWORD flags;
            IMFSample *sample = nullptr;
            if (!ok(reader->ReadSample(audio, 0, nullptr, &flags, nullptr, &sample))) {
                success = false;
                break;
            }
            if (sample) {
                IMFMediaBuffer *buffer = nullptr;
                BYTE *bytes;
                DWORD size;
                success = ok(sample->ConvertToContiguousBuffer(&buffer));
                if (success && (success = ok(buffer->Lock(&bytes, nullptr, &size)))) {
                    success = std::fwrite(bytes, 1, size, output) == size;
                    buffer->Unlock();
                }
                if (buffer) buffer->Release();
                sample->Release();
            }
            if (flags & MF_SOURCE_READERF_ENDOFSTREAM) break;
        }
    }
    if (type) type->Release();
    if (reader) reader->Release();
    return success;
}

int wmain(int argc, wchar_t **argv)
{
    if (argc != 3 || !ok(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return 1;
    if (!ok(MFStartup(MF_VERSION))) {
        CoUninitialize();
        return 1;
    }
    FILE *output = _wfopen(argv[2], L"wb");
    bool success = output && decode(argv[1], output);
    if (output && std::fclose(output)) success = false;
    MFShutdown();
    CoUninitialize();
    return success ? 0 : 1;
}
