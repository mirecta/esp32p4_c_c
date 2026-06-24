// Null audio stub — I2S implementation comes later via rust_audio_* callbacks.

#include "audio.h"
#include <time.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// nanosleep is not provided by ESP-IDF's newlib for embedded targets.
// mssleep.h (pulled in by the VQA player) uses it for frame timing.
extern "C" int nanosleep(const struct timespec* req, struct timespec* rem)
{
    uint64_t us = (uint64_t)req->tv_sec * 1000000ULL + (uint64_t)req->tv_nsec / 1000ULL;
    uint32_t ms = (uint32_t)(us / 1000);
    if (ms > 0) {
        vTaskDelay(pdMS_TO_TICKS(ms));
    }
    if (rem) { rem->tv_sec = 0; rem->tv_nsec = 0; }
    return 0;
}

void (*Audio_Focus_Loss_Function)(void) = nullptr;
bool StreamLowImpact = false;

SFX_Type SoundType;
Sample_Type SampleType;

int  File_Stream_Sample_Vol(char const*, int, bool) { return 1; }
void Sound_Callback(void) {}
void* Load_Sample(char const*) { return nullptr; }
void Free_Sample(void const*) {}
bool Audio_Init(int, bool, int, bool) { return false; }
void Sound_End(void) {}
void Stop_Sample(int) {}
bool Sample_Status(int) { return false; }
bool Is_Sample_Playing(void const*) { return false; }
void Stop_Sample_Playing(void const*) {}
int  Play_Sample(void const*, int, int, signed short) { return 1; }
int  Set_Score_Vol(int) { return 0; }
void Fade_Sample(int, int) {}
int  Get_Digi_Handle(void) { return 1; }
void Restore_Sound_Buffers(void) {}
bool Set_Primary_Buffer_Format(void) { return false; }
bool Start_Primary_Sound_Buffer(bool) { return false; }
void Stop_Primary_Sound_Buffer(void) {}
