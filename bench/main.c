/*
 * Headless benchmark frontend.  This is intentionally a platform port rather
 * than a test: all instrumentation lives behind NES_TEST_MODE in the core.
 */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L
#endif

#include "nes.h"
#include "nes_test.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#define BENCH_FNV_OFFSET 2166136261u
#define BENCH_FNV_PRIME  16777619u

static uint64_t bench_clock_us(void);
static uint64_t bench_draw_checksum = BENCH_FNV_OFFSET;
static uint64_t bench_sound_checksum = BENCH_FNV_OFFSET;
static int bench_full_hash;
static FILE* bench_trace;
static FILE* bench_pcm;
static int bench_pcm_error;
static uint64_t* bench_frame_times;
static uint64_t bench_frame_start, bench_total_us, bench_max_us;
static uint32_t bench_frame_limit, bench_frames, bench_worst_frame, bench_over_budget;
#if NES_TEST_PROFILE
static uint32_t previous_prg_misses, previous_chr_misses, worst_prg_misses, worst_chr_misses;
static uint64_t previous_prg_us, previous_chr_us, worst_prg_us, worst_chr_us;
#endif

static void bench_hash_sample(uint64_t* checksum, const uint8_t* data, size_t size) {
    if (!NES_TEST_PROFILE && !bench_full_hash) return;
    if (data == NULL || size == 0u) return;
    if (bench_full_hash) {
        for (size_t i = 0; i < size; ++i) {
            *checksum ^= data[i];
            *checksum *= BENCH_FNV_PRIME;
        }
        return;
    }
    *checksum ^= data[0];
    *checksum *= BENCH_FNV_PRIME;
    *checksum ^= data[size - 1u];
    *checksum *= BENCH_FNV_PRIME;
    *checksum ^= (uint64_t)size;
    *checksum *= BENCH_FNV_PRIME;
}

/* ------------------------------------------------------------------------- */
/* Platform hooks                                                            */
/* ------------------------------------------------------------------------- */

#if defined(_MSC_VER)
typedef __declspec(align(16)) union { size_t size; char padding[16]; } bench_alloc_header;
#else
typedef union { max_align_t alignment; size_t size; } bench_alloc_header;
#endif
static size_t bench_heap_live, bench_heap_peak;
void* nes_malloc(int num) {
    if (num < 0) return NULL;
    bench_alloc_header* block = malloc(sizeof(*block) + (size_t)num);
    if (!block) return NULL;
    block->size = (size_t)num;
    bench_heap_live += block->size;
    if (bench_heap_live > bench_heap_peak) bench_heap_peak = bench_heap_live;
    return block + 1;
}
void nes_free(void* address) {
    if (!address) return;
    bench_alloc_header* block = (bench_alloc_header*)address - 1;
    bench_heap_live -= block->size;
    free(block);
}
void* nes_memcpy(void* dst, const void* src, size_t n) { return memcpy(dst, src, n); }
void* nes_memset(void* dst, int c, size_t n) { return memset(dst, c, n); }
int nes_memcmp(const void* a, const void* b, size_t n) { return memcmp(a, b, n); }

FILE* nes_fopen(const char* name, const char* mode) { return fopen(name, mode); }
size_t nes_fread(void* ptr, size_t size, size_t count, FILE* file) {
    return fread(ptr, size, count, file);
}
size_t nes_fwrite(const void* ptr, size_t size, size_t count, FILE* file) {
    return fwrite(ptr, size, count, file);
}
int nes_fseek(FILE* file, long offset, int origin) { return fseek(file, offset, origin); }
long nes_ftell(FILE* file) { return ftell(file); }
int nes_fclose(FILE* file) { return fclose(file); }
int nes_remove(const char* name) { return remove(name); }

int nes_draw(int x1, int y1, int x2, int y2, nes_color_t* color_data) {
    const size_t width = (x2 >= x1) ? (size_t)(x2 - x1 + 1) : 0u;
    const size_t height = (y2 >= y1) ? (size_t)(y2 - y1 + 1) : 0u;
    bench_hash_sample(&bench_draw_checksum, (const uint8_t*)color_data,
                      width * height * sizeof(*color_data));
    return 0;
}

int nes_sound_output(uint8_t* buffer, size_t len) {
    bench_hash_sample(&bench_sound_checksum, buffer, len);
    if (bench_pcm && fwrite(buffer, 1, len, bench_pcm) != len) bench_pcm_error = 1;
    return 0;
}

int nes_initex(nes_t* nes) { (void)nes; return NES_OK; }
int nes_deinitex(nes_t* nes) { (void)nes; return NES_OK; }

void nes_frame(nes_t* nes) {
    const uint64_t elapsed = bench_clock_us() - bench_frame_start;
    bench_frame_times[bench_frames++] = elapsed;
    bench_total_us += elapsed;
    if (elapsed > 1000000u / nes->timing.frame_rate) bench_over_budget++;
#if NES_TEST_PROFILE
    const nes_test_profile_t* p = nes_test_profile_get();
    if (elapsed > bench_max_us) {
        worst_prg_misses = p->stream_prg_miss - previous_prg_misses;
        worst_chr_misses = p->stream_chr_miss - previous_chr_misses;
        worst_prg_us = p->region_us[NES_PROF_PRG_READ] - previous_prg_us;
        worst_chr_us = p->region_us[NES_PROF_CHR_READ] - previous_chr_us;
    }
    previous_prg_misses = p->stream_prg_miss;
    previous_chr_misses = p->stream_chr_miss;
    previous_prg_us = p->region_us[NES_PROF_PRG_READ];
    previous_chr_us = p->region_us[NES_PROF_CHR_READ];
#endif
    if (elapsed > bench_max_us) {
        bench_max_us = elapsed;
        bench_worst_frame = bench_frames;
    }
    if (bench_trace) fprintf(bench_trace, "%" PRIu32 ",%" PRIu64 ",%" PRIu64 "\n",
                             bench_frames, bench_draw_checksum, bench_sound_checksum);
    if (bench_frames == bench_frame_limit) nes->nes_quit = 1;
    bench_frame_start = bench_clock_us();
}

int nes_log_printf(const char* format, ...) {
    (void)format;
    return 0;
}

static uint64_t bench_clock_us(void) {
#if defined(_WIN32)
    static uint64_t frequency;
    LARGE_INTEGER counter;
    if (frequency == 0u) {
        LARGE_INTEGER queried_frequency;
        if (!QueryPerformanceFrequency(&queried_frequency) || queried_frequency.QuadPart <= 0) {
            return 1u;
        }
        frequency = (uint64_t)queried_frequency.QuadPart;
    }
    if (!QueryPerformanceCounter(&counter)) return 1u;
    return ((uint64_t)counter.QuadPart / frequency) * 1000000u +
           (((uint64_t)counter.QuadPart % frequency) * 1000000u / frequency);
#else
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 1u;
    return (uint64_t)ts.tv_sec * 1000000u + (uint64_t)(ts.tv_nsec / 1000u);
#endif
}

#if NES_TEST_PROFILE
uint64_t nes_test_time_us(void) { return bench_clock_us(); }
#endif

/* ------------------------------------------------------------------------- */
/* Reporting                                                                 */
/* ------------------------------------------------------------------------- */

static void bench_usage(const char* program) {
    fprintf(stderr, "usage,%s <rom.nes> [--frames N] [--regions 0|1] [--hash 0|1] [--trace FILE] [--pcm FILE]\n", program);
}

static int bench_parse_u32(const char* text, uint32_t* value) {
    char* end = NULL;
    unsigned long parsed;
    if (text == NULL || *text < '0' || *text > '9' || value == NULL) return 0;
    errno = 0;
    parsed = strtoul(text, &end, 10);
    if (*end != '\0' || errno == ERANGE || parsed > UINT32_MAX) return 0;
    *value = (uint32_t)parsed;
    return 1;
}

#if NES_TEST_PROFILE
static const char* bench_region_name(nes_test_profile_region_t region) {
    static const char* const names[NES_PROF_COUNT] = {
        "frame", "cpu", "bg", "sprite", "apu", "draw", "prg_read", "chr_read"
    };
    return (region >= 0 && region < NES_PROF_COUNT) ? names[region] : "unknown";
}
#endif

static int bench_compare_time(const void* a, const void* b) {
    const uint64_t left = *(const uint64_t*)a, right = *(const uint64_t*)b;
    return (left > right) - (left < right);
}

static void bench_report(const nes_t* nes, int hash_enabled) {
    const uint64_t draw_bytes = (uint64_t)NES_DRAW_SIZE * sizeof(nes_color_t);
    uint64_t prg_bytes;
    uint64_t chr_bytes;
    uint64_t total_bytes;
    const uint64_t total_us = bench_total_us;
    const uint64_t frames = bench_frames;
    const double avg_us = frames ? (double)total_us / (double)frames : 0.0;
    const double fps = total_us ? ((double)frames * 1000000.0) / (double)total_us : 0.0;
    uint32_t frame_hash = 0;
    if (hash_enabled) {
        const uint8_t* pixels = (const uint8_t*)nes->nes_draw_data;
        frame_hash = BENCH_FNV_OFFSET;
        for (size_t i = 0; i < sizeof(nes->nes_draw_data); ++i)
            frame_hash = (frame_hash ^ pixels[i]) * BENCH_FNV_PRIME;
    }
    qsort(bench_frame_times, bench_frames, sizeof(*bench_frame_times), bench_compare_time);

#if (NES_ROM_STREAM == 1)
    prg_bytes = (uint64_t)NES_PRG_CACHE_SLOTS * 8192u;
    chr_bytes = (uint64_t)NES_CHR_CACHE_SLOTS * 1024u;
#else
    prg_bytes = (uint64_t)nes->nes_rom.prg_rom_size * PRG_ROM_UNIT_SIZE;
    chr_bytes = (uint64_t)(nes->nes_rom.chr_rom_size ? nes->nes_rom.chr_rom_size : 1u) * CHR_ROM_UNIT_SIZE;
#endif
    /* nes_draw_data is embedded in nes_t; do not count it twice. */
    total_bytes = (uint64_t)sizeof(nes_t) + prg_bytes + chr_bytes;

    printf("build,color_depth=%d,ram_lack=%d,stream=%d,frameskip=%d,sram=%d,sound=%d,expansion=%d,test_mode=%d\n",
           NES_COLOR_DEPTH, NES_RAM_LACK, NES_ROM_STREAM, NES_FRAME_SKIP,
           NES_USE_SRAM, NES_ENABLE_SOUND, NES_ENABLE_EXPANSION_AUDIO, NES_TEST_MODE);
    printf("ram,nes_t_bytes=%zu,draw_bytes=%" PRIu64 ",prg_bytes=%" PRIu64
           ",chr_bytes=%" PRIu64 ",total_bytes=%" PRIu64 "\n",
           sizeof(nes_t), draw_bytes, prg_bytes, chr_bytes, total_bytes);
    printf("frame,frames=%" PRIu64 ",total_us=%" PRIu64 ",avg_us=%.3f,max_us=%" PRIu64
           ",fps=%.3f,p99_us=%" PRIu64 ",over_budget=%" PRIu32 ",worst_frame=%" PRIu32
           ",frame_rate=%u\n", frames, total_us, avg_us, bench_max_us, fps,
           bench_frame_times[bench_frames - bench_frames / 100u - 1u], bench_over_budget,
           bench_worst_frame, (unsigned)nes->timing.frame_rate);
    printf("heap,live_bytes=%zu,peak_bytes=%zu\n", bench_heap_live, bench_heap_peak);
#if (NES_ROM_STREAM == 1)
    printf("cache,prg_slots=%d,chr_slots=%d\n", NES_PRG_CACHE_SLOTS, NES_CHR_CACHE_SLOTS);
#endif
#if NES_TEST_PROFILE
    const nes_test_profile_t* profile = nes_test_profile_get();
    printf("diagnostic,regions_enabled=%d,worst_prg_miss=%" PRIu32 ",worst_chr_miss=%" PRIu32
           ",worst_prg_read_us=%" PRIu64 ",worst_chr_read_us=%" PRIu64 "\n",
           nes_test_profile_regions_enabled(), worst_prg_misses, worst_chr_misses, worst_prg_us, worst_chr_us);
    for (int region = NES_PROF_CPU; region < NES_PROF_COUNT; ++region) {
        const double percent = total_us ?
            ((double)profile->region_us[region] * 100.0) / (double)total_us : 0.0;
        printf("region,name=%s,us=%" PRIu64 ",calls=%" PRIu32 ",pct_of_frame_total=%.3f\n",
               bench_region_name((nes_test_profile_region_t)region),
               profile->region_us[region], profile->region_calls[region], percent);
    }
    printf("stream,prg_hit=%" PRIu32 ",prg_miss=%" PRIu32
           ",chr_hit=%" PRIu32 ",chr_miss=%" PRIu32 "\n",
           profile->stream_prg_hit, profile->stream_prg_miss,
           profile->stream_chr_hit, profile->stream_chr_miss);
#endif
    printf("verify,frame_hash=%" PRIu32 ",draw_checksum=%" PRIu64
           ",sound_checksum=%" PRIu64 "\n",
           frame_hash, bench_draw_checksum, bench_sound_checksum);
}

int main(int argc, char** argv) {
    const char* rom_path;
    uint32_t frames = 300u;
    uint32_t regions = NES_TEST_PROFILE;
    uint32_t hash_enabled = 0u;
    const char* trace_path = NULL;
    const char* pcm_path = NULL;
    nes_t* nes;

    if (argc < 2) {
        bench_usage(argv[0]);
        return 2;
    }
    rom_path = argv[1];
    for (int i = 2; i < argc; ++i) {
        uint32_t value;
        if (strcmp(argv[i], "--trace") == 0 && i + 1 < argc) {
            trace_path = argv[++i];
            continue;
        }
        if (strcmp(argv[i], "--pcm") == 0 && i + 1 < argc) {
            pcm_path = argv[++i];
            continue;
        }
        if ((strcmp(argv[i], "--frames") == 0 || strcmp(argv[i], "--regions") == 0 ||
             strcmp(argv[i], "--hash") == 0) && i + 1 < argc) {
            const char* option = argv[i++];
            if (!bench_parse_u32(argv[i], &value)) {
                bench_usage(argv[0]);
                return 2;
            }
            if (strcmp(option, "--frames") == 0) {
                if (value == 0u) {
                    bench_usage(argv[0]);
                    return 2;
                }
                frames = value;
            } else if (strcmp(option, "--regions") == 0) {
                if (value > NES_TEST_PROFILE) {
                    bench_usage(argv[0]);
                    return 2;
                }
                regions = value;
            } else {
                if (value > 1u) {
                    bench_usage(argv[0]);
                    return 2;
                }
                hash_enabled = value;
            }
        } else {
            bench_usage(argv[0]);
            return 2;
        }
    }

    bench_draw_checksum = BENCH_FNV_OFFSET;
    bench_sound_checksum = BENCH_FNV_OFFSET;
    nes = nes_init();
    if (nes == NULL) {
        fprintf(stderr, "error,stage=init,reason=allocation_failed\n");
        return 1;
    }
    if (nes_load_file(nes, rom_path) != NES_OK) {
        fprintf(stderr, "error,stage=load_file,path=%s,reason=invalid_or_unsupported_rom\n", rom_path);
        nes_deinit(nes);
        return 1;
    }

    if (trace_path) hash_enabled = 1;
    bench_full_hash = (int)hash_enabled;
    bench_frame_times = calloc(frames, sizeof(*bench_frame_times));
    if (!bench_frame_times || (trace_path && !(bench_trace = fopen(trace_path, "w"))) ||
        (pcm_path && !(bench_pcm = fopen(pcm_path, "wb")))) {
        fprintf(stderr, "error,stage=prepare_frame_report\n");
        if (bench_trace) fclose(bench_trace);
        free(bench_frame_times);
        nes_unload_file(nes);
        nes_deinit(nes);
        return 1;
    }
    if (bench_trace) fputs("frame,draw_checksum,sound_checksum\n", bench_trace);
#if NES_TEST_PROFILE
    nes_test_profile_regions((int)regions);
    nes_test_profile_begin(nes);
#else
    (void)regions;
#endif
    bench_frame_limit = frames;
    nes->nes_quit = 0;
    bench_frame_start = bench_clock_us();
    nes_run(nes);
    int failed = bench_frames != frames;
#if NES_ROM_STREAM
    failed |= nes_rom_stream_error(nes) != NES_STREAM_OK;
#endif
    if (bench_trace) {
        failed |= ferror(bench_trace) != 0;
        if (fclose(bench_trace) != 0) failed = 1;
    }
    if (bench_pcm) {
        failed |= bench_pcm_error;
        if (fclose(bench_pcm) != 0) failed = 1;
    }
    if (failed) fprintf(stderr, "error,stage=run_or_trace\n");
    if (bench_frames) bench_report(nes, (int)hash_enabled);
    free(bench_frame_times);
    nes_unload_file(nes);
    nes_deinit(nes);
    return failed;
}
