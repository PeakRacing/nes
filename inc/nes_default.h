/*
 * Copyright PeakRacing
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "nes_conf.h"

#ifdef __cplusplus
    extern "C" {
#endif

#if defined(__ARMCC_VERSION)
#define NES_WEAK                     __attribute__((weak))
#elif defined(__IAR_SYSTEMS_ICC__)
#define NES_WEAK                     __weak
#elif defined(__GNUC__)
#define NES_WEAK                     __attribute__((weak))
#elif defined(_MSC_VER)
#define NES_WEAK                    
#else
#define NES_WEAK                     __attribute__((weak))
#endif

#ifndef NES_ENABLE_SOUND
#define NES_ENABLE_SOUND        (0)
#endif

#ifndef NES_USE_FS
#define NES_USE_FS              (0)
#endif

#ifndef NES_FRAME_SKIP
#define NES_FRAME_SKIP          (0)
#endif

#ifndef NES_RAM_LACK
#define NES_RAM_LACK            (0)
#endif

#ifndef NES_PATH_MAX
#define NES_PATH_MAX            (256)     /* max ROM/state path length kept in nes_t (FS builds) */
#endif
#ifndef NES_STATE_BATTERY_FILE
#define NES_STATE_BATTERY_FILE  (1)       /* also write the game's battery RAM as <game>.sav */
#endif
#ifndef NES_ROM_STREAM
#define NES_ROM_STREAM          (0)       /* page large ROMs from file; keep ROMs fitting the cache budget in RAM */
#endif

/* Nintendo VS. System arcade boards: mapper 99, the RP2C04-xxxx RGB palettes and the cabinet's
 * coin/credit/service switches that share the controller ports' upper bits.  Off by default - it
 * pulls in ~1.3KB of palette tables plus a handful of state bytes, and those boards are not
 * functionally complete yet (see AGENTS.md). */
#ifndef NES_VS_SYSTEM
#define NES_VS_SYSTEM           (0)
#endif

#if (NES_ROM_STREAM == 1)
#ifndef NES_ROM_STREAM_COMPAT
#define NES_ROM_STREAM_COMPAT   (0)       /* apply ROM DB overrides and load direct-access boards in RAM */
#endif
#ifndef NES_PRG_CACHE_SLOTS
#define NES_PRG_CACHE_SLOTS     (6)       /* number of 8KB PRG-ROM LRU cache slots (must > 4) */
#endif
#ifndef NES_CHR_CACHE_SLOTS
#define NES_CHR_CACHE_SLOTS     (12)      /* number of 1KB CHR-ROM LRU cache slots (must > 8) */
#endif
#endif

#if (NES_RAM_LACK == 1)
#define NES_DRAW_SIZE           (NES_WIDTH * NES_HEIGHT / 2) 
#else
#define NES_DRAW_SIZE           (NES_WIDTH * NES_HEIGHT)
#endif

#ifndef NES_COLOR_SWAP
#define NES_COLOR_SWAP          (0)
#endif

/* Color depth:
 * - 16: RGB565
 * - 32: ARGB8888
 */
#ifndef NES_COLOR_DEPTH
#define NES_COLOR_DEPTH         (32)
#endif

#if (NES_COLOR_DEPTH == 32)
#define nes_color_t uint32_t
#elif (NES_COLOR_DEPTH == 16)
#define nes_color_t uint16_t
#else
#error "no supprt color depth"
#endif

#ifndef NES_ENABLE_HEAVY_MAPPERS
#define NES_ENABLE_HEAVY_MAPPERS        (0)
#endif

/* Cartridge expansion audio (VRC6 / Sunsoft 5B / Namco 163 / MMC5 / VRC7).  Desktop SDL
 * targets enable it next to NES_ENABLE_SOUND; core and MCU builds leave it at 0, where the
 * whole module compiles away and the APU mixer keeps its original shape. */
#ifndef NES_ENABLE_EXPANSION_AUDIO
#define NES_ENABLE_EXPANSION_AUDIO      (0)
#endif

#ifndef NES_ENABLE_PLANE1_MAPPERS
#define NES_ENABLE_PLANE1_MAPPERS       (0)
#endif

#ifndef NES_ENABLE_PLANE2_MAPPERS
#define NES_ENABLE_PLANE2_MAPPERS       (0)
#endif

/* memory */
void *nes_malloc(int num);
void nes_free(void *address);
void *nes_memcpy(void *str1, const void *str2, size_t n);
void *nes_memset(void *str, int c, size_t n);
int nes_memcmp(const void *str1, const void *str2, size_t n);

#if (NES_USE_FS == 1)

/* io */
FILE *nes_fopen(const char * filename, const char * mode );
size_t nes_fread(void *ptr, size_t size, size_t nmemb, FILE *stream);
size_t nes_fwrite(const void *ptr, size_t size, size_t nmemb, FILE *stream);
int nes_fseek(FILE *stream, long int offset, int whence);
int nes_fclose(FILE *stream );
long nes_ftell(FILE *stream );
int nes_remove(const char * filename );

#endif

int nes_draw(int x1, int y1, int x2, int y2, nes_color_t* color_data);
int nes_sound_output(uint8_t *buffer, size_t len);

#ifdef __cplusplus          
    }
#endif
