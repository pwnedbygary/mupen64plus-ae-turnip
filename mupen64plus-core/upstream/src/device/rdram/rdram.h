/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 *   Mupen64plus - rdram.h                                                 *
 *   Mupen64Plus homepage: https://mupen64plus.org/                        *
 *   Copyright (C) 2014 Bobby Smiles                                       *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.          *
 * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * */

#ifndef M64P_DEVICE_RCP_RI_RDRAM_H
#define M64P_DEVICE_RCP_RI_RDRAM_H

#include <stddef.h>
#include <stdint.h>

#include "osal/preproc.h"

struct r4300_core;
struct mi_controller;

enum rdram_registers
{
    RDRAM_CONFIG_REG,
    RDRAM_DEVICE_ID_REG,
    RDRAM_DELAY_REG,
    RDRAM_MODE_REG,
    RDRAM_REF_INTERVAL_REG,
    RDRAM_REF_ROW_REG,
    RDRAM_RAS_INTERVAL_REG,
    RDRAM_MIN_INTERVAL_REG,
    RDRAM_ADDR_SELECT_REG,
    RDRAM_DEVICE_MANUF_REG,
    RDRAM_REGS_COUNT
};

/* IPL3 rdram initialization accepts up to 32 RDRAM modules */
enum { RDRAM_MAX_MODULES_COUNT = 32 };

/* Mask applied to RDRAM addresses before word indexing (see rdram_dram_address).
 * Defaults to a 16MB wrap; init_rdram widens it to a 64MB wrap for the opt-in
 * 63MB RDRAM mode. */
extern uint32_t g_rdram_mask;

/* Power-of-two RDRAM size reported to the GFX plugin through GFX_INFO.RDRAM_SIZE.
 * Plugins mask addresses with (size - 1), so the 63MB mode reports the full
 * 64MB slot. Zero until init_rdram() runs; plugins read it in RomOpen(), after
 * init_device(), so the value is current by then. */
extern uint32_t g_rdram_gfx_size;

struct rdram
{
    uint32_t regs[RDRAM_MAX_MODULES_COUNT][RDRAM_REGS_COUNT];

    uint32_t* dram;
    size_t dram_size;

    uint8_t corrupted_handler;

    struct r4300_core* r4300;

    /* MI repeat mode (MI_MODE bit 7) expands a CPU store into a repeating
     * pattern of RepeatCount+1 bytes.  A 64-bit store reaches the 32-bit
     * DRAM handler as two consecutive calls (upper word first); hold the
     * first half until the second arrives so the pattern matches the single
     * 64-bit DBus transfer real hardware sees. */
    struct mi_controller* mi;
    int repeat_hold;
    uint32_t repeat_addr;
    uint32_t repeat_hi;
};

static osal_inline uint32_t rdram_reg(uint32_t address)
{
    return (address & 0x3ff) >> 2;
}

static osal_inline uint32_t rdram_dram_address(uint32_t address)
{
    return (address & g_rdram_mask) >> 2;
}

void init_rdram(struct rdram* rdram,
                uint32_t* dram,
                size_t dram_size,
                struct r4300_core* r4300,
                struct mi_controller* mi);

void poweron_rdram(struct rdram* rdram);

void read_rdram_regs(void* opaque, uint32_t address, uint32_t* value);
void write_rdram_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask);

void read_rdram_dram(void* opaque, uint32_t address, uint32_t* value);
void write_rdram_dram(void* opaque, uint32_t address, uint32_t value, uint32_t mask);

#endif
