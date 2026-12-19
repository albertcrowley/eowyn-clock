#include "chime_output.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <mmsystem.h>
#include <process.h>

enum { BLOCK_FRAMES = 512, BLOCK_COUNT = 4 };
static struct {
    WAVEHDR header;
    int16_t samples[BLOCK_FRAMES * 2];
} blocks[BLOCK_COUNT];
static HWAVEOUT device;
static HANDLE audio_done;
static HANDLE request_ready;
static CRITICAL_SECTION request_lock;
static int pending_request;
static int has_request;
static unsigned current_block;
static size_t filled;
static void (*play)(int);

static void check_audio(MMRESULT result)
{
    if (result != MMSYSERR_NOERROR) {
        fprintf(stderr, "Windows audio failed (%u)\n", result);
        abort();
    }
}

static void wait_block(unsigned index)
{
    WAVEHDR *header = &blocks[index].header;
    while (header->dwFlags & WHDR_INQUEUE) {
        WaitForSingleObject(audio_done, INFINITE);
    }
    if (header->dwFlags & WHDR_PREPARED) {
        check_audio(waveOutUnprepareHeader(device, header, sizeof(*header)));
    }
}

static void submit_block(void)
{
    WAVEHDR *header = &blocks[current_block].header;
    memset(header, 0, sizeof(*header));
    header->lpData = (LPSTR)blocks[current_block].samples;
    header->dwBufferLength = (DWORD)(filled * 2 * sizeof(int16_t));
    check_audio(waveOutPrepareHeader(device, header, sizeof(*header)));
    check_audio(waveOutWrite(device, header, sizeof(*header)));
    current_block = (current_block + 1) % BLOCK_COUNT;
    filled = 0;
}

static unsigned __stdcall audio_thread(void *argument)
{
    (void)argument;
    for (;;) {
        WaitForSingleObject(request_ready, INFINITE);
        EnterCriticalSection(&request_lock);
        int request = pending_request;
        int ready = has_request;
        has_request = 0;
        LeaveCriticalSection(&request_lock);
        if (ready) {
            play(request);
        }
    }
    return 0;
}

void chime_output_init(void (*play_request)(int))
{
    play = play_request;
    InitializeCriticalSection(&request_lock);
    request_ready = CreateEventW(NULL, FALSE, FALSE, NULL);
    audio_done = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!request_ready || !audio_done) {
        abort();
    }
    WAVEFORMATEX format = {
        .wFormatTag = WAVE_FORMAT_PCM, .nChannels = 2,
        .nSamplesPerSec = CHIME_SAMPLE_RATE, .nAvgBytesPerSec = CHIME_SAMPLE_RATE * 4,
        .nBlockAlign = 4, .wBitsPerSample = 16,
    };
    MMRESULT result = waveOutOpen(&device, WAVE_MAPPER, &format,
                                 (DWORD_PTR)audio_done, 0, CALLBACK_EVENT);
    if (result != MMSYSERR_NOERROR) {
        device = NULL;
        fprintf(stderr, "No Windows audio output (%u); simulator will run silently.\n", result);
    }
    uintptr_t thread = _beginthreadex(NULL, 0, audio_thread, NULL, 0, NULL);
    if (!thread) {
        abort();
    }
    CloseHandle((HANDLE)thread);
}

void chime_output_submit(int request)
{
    EnterCriticalSection(&request_lock);
    pending_request = request;
    has_request = 1;
    LeaveCriticalSection(&request_lock);
    SetEvent(request_ready);
}

void chime_output_begin(void)
{
}

void chime_output_write(const int16_t *samples, size_t frames)
{
    if (!device) {
        Sleep((DWORD)(frames * 1000 / CHIME_SAMPLE_RATE));
        return;
    }
    while (frames) {
        if (!filled) {
            wait_block(current_block);
        }
        size_t count = BLOCK_FRAMES - filled;
        if (count > frames) {
            count = frames;
        }
        memcpy(&blocks[current_block].samples[filled * 2], samples, count * 2 * sizeof(int16_t));
        filled += count;
        samples += count * 2;
        frames -= count;
        if (filled == BLOCK_FRAMES) {
            submit_block();
        }
    }
}

void chime_output_end(void)
{
    if (device) {
        if (filled) {
            submit_block();
        }
        for (unsigned i = 0; i < BLOCK_COUNT; ++i) {
            wait_block(i);
        }
    }
}
