/* * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * * *
 *   Mupen64plus - rdram.c                                                 *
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

#include "rdram.h"

#include "api/m64p_types.h"
#include "api/callbacks.h"
#include "device/device.h"
#include "device/memory/memory.h"
#include "device/r4300/r4300_core.h"
#include "device/rcp/mi/mi_controller.h"
#include "device/rcp/ri/ri_controller.h"

#include <string.h>

#define RDRAM_BCAST_ADDRESS_MASK UINT32_C(0x00080000)
#define RDRAM_MODE_CE_MASK UINT32_C(0x80000000)

/* Mask applied to RDRAM addresses before word indexing; init_rdram sets this to
 * a 64MB wrap when the opt-in 63MB RDRAM mode is active. */
uint32_t g_rdram_mask = 0xffffff;

/* RDRAM size reported to the GFX plugin; see rdram.h. init_rdram() fills it
 * during init_device(), before gfx.romOpen(), so a plugin that keeps the
 * GFX_INFO.RDRAM_SIZE pointer reads the real value in RomOpen(). */
uint32_t g_rdram_gfx_size = 0;

/* XXX: deduce # of RDRAM modules from it's total size
 * Assume only 2Mo RDRAM modules.
 * Proper way of doing it would be to declare in init_rdram
 * what kind of modules we insert and deduce dram_size from
 * that configuration.
 */
static size_t get_modules_count(const struct rdram* rdram)
{
    return (rdram->dram_size) / 0x200000;
}

static uint8_t cc_value(uint32_t mode_reg)
{
    return ((mode_reg & 0x00000040) >>  6)
        |  ((mode_reg & 0x00004000) >> 13)
        |  ((mode_reg & 0x00400000) >> 20)
        |  ((mode_reg & 0x00000080) >>  4)
        |  ((mode_reg & 0x00008000) >> 11)
        |  ((mode_reg & 0x00800000) >> 18);
}


static osal_inline uint16_t idfield_value(uint32_t device_id)
{
    return ((((device_id >> 26) & 0x3f) <<  0)
          | (((device_id >> 23) & 0x01) <<  6)
          | (((device_id >>  8) & 0xff) <<  7)
          | (((device_id >>  7) & 0x01) << 15));
}

static osal_inline uint8_t swapfield_value(uint32_t address_select)
{
    return ((((address_select >> 25) & 0x7f) << 0)
          | (((address_select >> 15) & 0x01) << 7));
}

static size_t get_module(const struct rdram* rdram, uint32_t address)
{
    size_t module;
    size_t modules = get_modules_count(rdram);
    uint16_t id_field;

    for (module = 0; module < modules; ++module) {
        id_field = ri_address_to_id_field(ri_address(address), swapfield_value(rdram->regs[module][RDRAM_ADDR_SELECT_REG]));
        if (id_field == idfield_value(rdram->regs[module][RDRAM_DEVICE_ID_REG])) {
            return module;
        }
    }

    /* can happen during memory detection because
     * it probes potentialy non present RDRAM */
    return RDRAM_MAX_MODULES_COUNT;
}

static void read_rdram_dram_corrupted(void* opaque, uint32_t address, uint32_t* value)
{
    struct rdram* rdram = (struct rdram*)opaque;
    uint32_t addr = rdram_dram_address(address);
    size_t module;

    module = get_module(rdram, address);
    if (module == RDRAM_MAX_MODULES_COUNT) {
        *value = 0;
        return;
    }

    /* corrupt read value if CC value is not calibrated */
    uint32_t mode = rdram->regs[module][RDRAM_MODE_REG] ^ UINT32_C(0xc0c0c0c0);
    if ((mode & RDRAM_MODE_CE_MASK) && (cc_value(mode) == 0)) {
        *value = 0;
        return;
    }

    if (address < rdram->dram_size) {
        *value = rdram->dram[addr];
    } else {
        *value = 0;
    }
}

static void map_corrupt_rdram(struct rdram* rdram, int corrupt)
{
    struct mem_mapping mapping;

    mapping.begin = MM_RDRAM_DRAM;
    mapping.end = MM_RDRAM_DRAM + 0x3efffff;
    mapping.type = M64P_MEM_RDRAM;
    mapping.handler.opaque = rdram;
    mapping.handler.read32 = (corrupt)
        ? read_rdram_dram_corrupted
        : read_rdram_dram;
    mapping.handler.write32 = write_rdram_dram;

    apply_mem_mapping(rdram->r4300->mem, &mapping);
#ifndef NEW_DYNAREC
    rdram->r4300->recomp.fast_memory = (corrupt) ? 0 : 1;
    invalidate_r4300_cached_code(rdram->r4300, 0, 0);
#endif
}


void init_rdram(struct rdram* rdram,
                uint32_t* dram,
                size_t dram_size,
                struct r4300_core* r4300,
                struct mi_controller* mi)
{
    rdram->dram = dram;
    rdram->dram_size = dram_size;
    rdram->r4300 = r4300;
    rdram->mi = mi;
    rdram->corrupted_handler = 0;
    rdram->repeat_hold = 0;
    g_rdram_mask = (dram_size > RDRAM_16MB_SIZE) ? 0x3ffffff : 0xffffff;
    g_rdram_gfx_size = (dram_size == RDRAM_63MB_SIZE)
        ? RDRAM_64MB_SIZE : (uint32_t) dram_size;
}

void poweron_rdram(struct rdram* rdram)
{
    size_t module;
    size_t modules = get_modules_count(rdram);

    if (modules > RDRAM_MAX_MODULES_COUNT) {
        DebugMessage(M64MSG_ERROR, "RDRAM of %u bytes requires %u modules, exceeding the supported maximum of %u; clamping to %u",
            (unsigned) rdram->dram_size, (unsigned) modules, (unsigned) RDRAM_MAX_MODULES_COUNT, (unsigned) RDRAM_MAX_MODULES_COUNT);
        modules = RDRAM_MAX_MODULES_COUNT;
    }

    memset(rdram->regs, 0, RDRAM_MAX_MODULES_COUNT*RDRAM_REGS_COUNT*sizeof(uint32_t));
    rdram->repeat_hold = 0;

    /* The dram buffer is a fixed-size slot; clear only what the configured size
     * backs, and never beyond the slot. */
    if (rdram->dram_size > RDRAM_16MB_SIZE)
        memset(rdram->dram, 0, rdram->dram_size);
    else
        memset(rdram->dram, 0, RDRAM_16MB_SIZE);

    DebugMessage(M64MSG_INFO, "Initializing %u RDRAM modules for a total of %u MB",
        (uint32_t) modules, (uint32_t) rdram->dram_size / (1024*1024));

    for (module = 0; module < modules; ++module) {
        rdram->regs[module][RDRAM_CONFIG_REG] = UINT32_C(0xb5190010);
        rdram->regs[module][RDRAM_DEVICE_ID_REG] = UINT32_C(0x00000000);
        rdram->regs[module][RDRAM_DELAY_REG] = UINT32_C(0x230b0223);
        rdram->regs[module][RDRAM_MODE_REG] = UINT32_C(0xc4c0c0c0);
        rdram->regs[module][RDRAM_REF_ROW_REG] = UINT32_C(0x00000000);
        rdram->regs[module][RDRAM_MIN_INTERVAL_REG] = UINT32_C(0x0040c0e0);
        rdram->regs[module][RDRAM_ADDR_SELECT_REG] = UINT32_C(0x00000000);
        rdram->regs[module][RDRAM_DEVICE_MANUF_REG] = UINT32_C(0x00000500);
    }
}


void read_rdram_regs(void* opaque, uint32_t address, uint32_t* value)
{
    struct rdram* rdram = (struct rdram*)opaque;
    uint32_t reg = rdram_reg(address);
    size_t module;

    if (address & RDRAM_BCAST_ADDRESS_MASK) {
        DebugMessage(M64MSG_WARNING, "Reading from broadcast address is unsupported %08x", address);
        return;
    }

    module = get_module(rdram, address);
    if (module == RDRAM_MAX_MODULES_COUNT) {
        *value = 0;
        return;
    }

    if (reg < RDRAM_REGS_COUNT) {
        *value = rdram->regs[module][reg];
    } else {
        *value = 0;
    }

    /* some bits are inverted when read */
    if (reg == RDRAM_MODE_REG) {
        *value ^= UINT32_C(0xc0c0c0c0);
    }
}

void write_rdram_regs(void* opaque, uint32_t address, uint32_t value, uint32_t mask)
{
    struct rdram* rdram = (struct rdram*)opaque;
    uint32_t reg = rdram_reg(address);
    uint32_t mode;
    uint8_t corrupted_handler = 0;
    size_t module;
    size_t modules = get_modules_count(rdram);

    if (reg >= RDRAM_REGS_COUNT) {
        return;
    }

    if (address & RDRAM_BCAST_ADDRESS_MASK) {
        for (module = 0; module < modules; ++module) {
            masked_write(&rdram->regs[module][reg], value, mask);
        }
    }
    else {
        module = get_module(rdram, address);
        if (module != RDRAM_MAX_MODULES_COUNT) {
            masked_write(&rdram->regs[module][reg], value, mask);
        }
    }

    /* toggle corrupt handler based on CC value for all modules,
     * only check values when writing to the mode register */
    if (reg == RDRAM_MODE_REG) {
        for (module = 0; module < modules; ++module) {
            mode = rdram->regs[module][RDRAM_MODE_REG] ^ UINT32_C(0xc0c0c0c0);
            corrupted_handler |= ((mode & RDRAM_MODE_CE_MASK) && (cc_value(mode) == 0));
        }
        if (rdram->corrupted_handler != corrupted_handler) {
            map_corrupt_rdram(rdram, corrupted_handler);
            rdram->corrupted_handler = corrupted_handler;
        }
    }
}


/* MI repeat mode (MI_MODE bit 7): the next CPU write to RDRAM is expanded
 * by the MI into a repeating pattern of RepeatCount+1 bytes (up to 128),
 * with the pattern phase aligned to the 64-bit bus.  The mode bit
 * auto-clears after the write.  See n64brew.dev/wiki/MIPS_Interface. */
static void rdram_repeat_fill(struct rdram* rdram, uint32_t address,
                              uint64_t pattern, uint32_t length)
{
    if (address >= rdram->dram_size) {
        return;
    }

    uint32_t end = address + length;
    if (end > rdram->dram_size) {
        end = rdram->dram_size;
    }

    /* dram is a native uint32_t array: the guest's big-endian word ordering is
     * carried by the values themselves, not by the byte layout.  Store whole
     * words so the direct read path sees the same value the CPU wrote (the
     * upper half of the 64-bit DBus value lands at the 8-byte-aligned word,
     * the lower half at +4, repeating). */
    uint32_t hi = (uint32_t)(pattern >> 32);
    uint32_t lo = (uint32_t)pattern;

    uint32_t a = address;
    while (a + 4 <= end) {
        rdram->dram[a >> 2] = ((a & 7) == 0) ? hi : lo;
        a += 4;
    }

    if (a < end) {
        /* partial tail word: only the leading (end - a) bytes are written,
         * i.e. the top bytes of the native word; keep the rest */
        uint32_t remaining = end - a;
        uint32_t word = ((a & 7) == 0) ? hi : lo;
        uint32_t mask = UINT32_C(0xffffffff) << (8 * (4 - remaining));
        uint32_t* tail = &rdram->dram[a >> 2];
        *tail = (*tail & ~mask) | (word & mask);
    }
}

/* Complete a held first half as a standalone 32-bit store: MI duplicates
 * the written word into both halves of the 64-bit DBus value. */
static void rdram_flush_repeat_hold(struct rdram* rdram)
{
    if (!rdram->repeat_hold) {
        return;
    }

    rdram->repeat_hold = 0;

    uint32_t mode = rdram->mi->regs[MI_INIT_MODE_REG];
    rdram_repeat_fill(rdram, rdram->repeat_addr,
                      ((uint64_t)rdram->repeat_hi << 32) | rdram->repeat_hi,
                      (mode & 0x7f) + 1);
    rdram->mi->regs[MI_INIT_MODE_REG] = mode & ~UINT32_C(0x80);
}

void read_rdram_dram(void* opaque, uint32_t address, uint32_t* value)
{
    struct rdram* rdram = (struct rdram*)opaque;

    /* a read ends any pending repeat store before the data is inspected */
    if (rdram->mi != NULL) {
        rdram_flush_repeat_hold(rdram);
    }

    uint32_t addr = rdram_dram_address(address);

    if (address < rdram->dram_size)
    {
        *value = rdram->dram[addr];
    }
    else
    {
        *value = 0;
    }
}

void write_rdram_dram(void* opaque, uint32_t address, uint32_t value, uint32_t mask)
{
    struct rdram* rdram = (struct rdram*)opaque;

    if (rdram->mi != NULL) {
        uint32_t mode = rdram->mi->regs[MI_INIT_MODE_REG];

        if (rdram->repeat_hold) {
            if ((mode & 0x80) && mask == UINT32_C(0xffffffff)
                && address == rdram->repeat_addr + 4) {
                /* lower half of a 64-bit store: the full 64-bit value is
                 * the pattern, exactly as the DBus FIFO would latch it */
                rdram->repeat_hold = 0;
                rdram_repeat_fill(rdram, rdram->repeat_addr,
                                  ((uint64_t)rdram->repeat_hi << 32) | value,
                                  (mode & 0x7f) + 1);
                rdram->mi->regs[MI_INIT_MODE_REG] = mode & ~UINT32_C(0x80);
                return;
            }
            /* the held call was a standalone 32-bit store after all */
            rdram_flush_repeat_hold(rdram);
            mode = rdram->mi->regs[MI_INIT_MODE_REG];
        }

        if (mode & 0x80) {
            if (mask == UINT32_C(0xffffffff) && (address & 7) == 0) {
                /* may be the upper half of a 64-bit store; wait for the
                 * lower half before deciding the pattern */
                rdram->repeat_hold = 1;
                rdram->repeat_addr = address;
                rdram->repeat_hi = value;
                return;
            }

            /* 32/16/8-bit store: MI sees the pre-shifted 32-bit word and
             * duplicates it into both halves of the 64-bit pattern */
            uint32_t w = value & mask;
            rdram_repeat_fill(rdram, address,
                              ((uint64_t)w << 32) | w, (mode & 0x7f) + 1);
            rdram->mi->regs[MI_INIT_MODE_REG] = mode & ~UINT32_C(0x80);
            return;
        }
    }

    uint32_t addr = rdram_dram_address(address);

    if (address < rdram->dram_size)
    {
        masked_write(&rdram->dram[addr], value, mask);
    }
}
