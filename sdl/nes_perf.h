/* Included only by the SDL profiling ports. All counters belong to one session. */
#pragma once
#include <inttypes.h>
#include <stdlib.h>

static FILE* perf_log;
static int perf_ready;
static uint64_t perf_core_start, perf_previous_present, perf_output_ticks;
static unsigned long perf_frames, perf_limit;
#if SDL_MAJOR_VERSION >= 3
static SDL_AtomicInt perf_audio_started, perf_underruns;
#define PERF_GET SDL_GetAtomicInt
#define PERF_SET SDL_SetAtomicInt
#define PERF_ADD SDL_AddAtomicInt
#else
static SDL_atomic_t perf_audio_started, perf_underruns;
#define PERF_GET SDL_AtomicGet
#define PERF_SET SDL_AtomicSet
#define PERF_ADD SDL_AtomicAdd
#endif

static int sdl_perf_open(void) {
    const char* path = getenv("NES_PERF_LOG");
    const char* limit = getenv("NES_PERF_FRAMES");
    perf_log = (path && *path) ? fopen(path, "w") : stderr;
    if (!perf_log) { SDL_Log("Cannot open NES_PERF_LOG"); return -1; }
    perf_frames = 0;
    perf_limit = limit ? strtoul(limit, NULL, 10) : 0;
    perf_core_start = perf_previous_present = perf_output_ticks = 0;
    PERF_SET(&perf_audio_started, 0);
    PERF_SET(&perf_underruns, 0);
    fputs("frame,core_us,output_us,present_interval_us,audio_underruns,present_work_us,events_us,pace_us\n", perf_log);
    return 0;
}

static uint64_t sdl_perf_us(uint64_t ticks) {
    const uint64_t freq = SDL_GetPerformanceFrequency();
    return ticks / freq * 1000000u + ticks % freq * 1000000u / freq;
}

static void sdl_perf_finish_frame(nes_t* nes, uint64_t entry, uint64_t present, uint64_t after_events) {
    const uint64_t end = SDL_GetPerformanceCounter();
    ++perf_frames;
    fprintf(perf_log, "%lu,", perf_frames);
    fprintf(perf_log, "%" PRIu64, sdl_perf_us(entry - perf_core_start - perf_output_ticks));
    fprintf(perf_log, ",%" PRIu64 ",", sdl_perf_us(perf_output_ticks));
    if (perf_previous_present)
        fprintf(perf_log, "%" PRIu64, sdl_perf_us(present - perf_previous_present));
    fprintf(perf_log, ",%d,%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
            PERF_GET(&perf_underruns), sdl_perf_us(present - entry),
            sdl_perf_us(after_events - present), sdl_perf_us(end - after_events));
    if (perf_limit && perf_frames >= perf_limit) nes->nes_quit = 1;
    perf_previous_present = present;
    perf_output_ticks = 0;
    perf_core_start = SDL_GetPerformanceCounter();
}

static void sdl_perf_close(void) {
    if (perf_log && perf_log != stderr) fclose(perf_log);
    perf_log = NULL;
    perf_ready = 0;
}

int nes_sdl_perf_run(nes_t* nes) {
    if (!perf_ready) { SDL_Log("SDL profiling output is unavailable"); return NES_ERROR; }
    SDL_Log("NES perf video=%s audio=%s", SDL_GetCurrentVideoDriver(), SDL_GetCurrentAudioDriver());
    perf_output_ticks = 0;
    perf_core_start = SDL_GetPerformanceCounter();
    nes_run(nes);
    return (fflush(perf_log) == 0 && !ferror(perf_log)) ? NES_OK : NES_ERROR;
}
