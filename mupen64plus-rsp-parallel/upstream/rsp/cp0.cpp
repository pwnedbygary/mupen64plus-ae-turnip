#include "../state.hpp"
#include <string.h>

#ifdef PARALLEL_INTEGRATION
#include "../rsp_1.1.h"
#include "../dd_policy.hpp"
#include "m64p_plugin.h"
namespace RSP
{
extern RSP_INFO rsp;
extern short MFC0_count[32];
extern int SP_STATUS_TIMEOUT;
} // namespace RSP
#endif

using namespace RSP;

extern "C"
{

	int RSP_MFC0(RSP::CPUState *rsp, unsigned rt, unsigned rd)
	{
		rd &= 15;
		uint32_t res = *rsp->cp0.cr[rd];
		if (rt)
			rsp->sr[rt] = res;

			// CFG_MEND_SEMAPHORE_LOCK == 0 by default,
			// so don't bother implementing semaphores.
			// It makes Mario Golf run terribly for some reason.

#ifdef PARALLEL_INTEGRATION
		// WAIT_FOR_CPU_HOST. From CXD4.
		if (rd == CP0_REGISTER_SP_STATUS)
		{
			RSP::MFC0_count[rt] += 1;
			if (RSP::MFC0_count[rt] >= RSP::SP_STATUS_TIMEOUT)
			{
				*RSP::rsp.SP_STATUS_REG |= SP_STATUS_HALT;
				return MODE_CHECK_FLAGS;
			}
		}
#endif

		//if (rd == 4) // SP_STATUS_REG
		//   fprintf(stderr, "READING STATUS REG!\n");

		return MODE_CONTINUE;
	}

	static inline int rsp_status_write(RSP::CPUState *rsp, uint32_t rt)
	{
		//fprintf(stderr, "Writing 0x%x to status reg!\n", rt);

		uint32_t status = *rsp->cp0.cr[CP0_REGISTER_SP_STATUS];

		if (rt & SP_CLR_HALT)
			status &= ~SP_STATUS_HALT;
		else if (rt & SP_SET_HALT)
			status |= SP_STATUS_HALT;

		if (rt & SP_CLR_BROKE)
			status &= ~SP_STATUS_BROKE;

		if (rt & SP_CLR_INTR)
			*rsp->cp0.irq &= ~1;
		else if (rt & SP_SET_INTR)
			*rsp->cp0.irq |= 1;

		if (rt & SP_CLR_SSTEP)
			status &= ~SP_STATUS_SSTEP;
		else if (rt & SP_SET_SSTEP)
			status |= SP_STATUS_SSTEP;

		if (rt & SP_CLR_INTR_BREAK)
			status &= ~SP_STATUS_INTR_BREAK;
		else if (rt & SP_SET_INTR_BREAK)
			status |= SP_STATUS_INTR_BREAK;

		if (rt & SP_CLR_SIG0)
			status &= ~SP_STATUS_SIG0;
		else if (rt & SP_SET_SIG0)
			status |= SP_STATUS_SIG0;

		if (rt & SP_CLR_SIG1)
			status &= ~SP_STATUS_SIG1;
		else if (rt & SP_SET_SIG1)
			status |= SP_STATUS_SIG1;

		if (rt & SP_CLR_SIG2)
			status &= ~SP_STATUS_SIG2;
		else if (rt & SP_SET_SIG2)
			status |= SP_STATUS_SIG2;

		if (rt & SP_CLR_SIG3)
			status &= ~SP_STATUS_SIG3;
		else if (rt & SP_SET_SIG3)
			status |= SP_STATUS_SIG3;

		if (rt & SP_CLR_SIG4)
			status &= ~SP_STATUS_SIG4;
		else if (rt & SP_SET_SIG4)
			status |= SP_STATUS_SIG4;

		if (rt & SP_CLR_SIG5)
			status &= ~SP_STATUS_SIG5;
		else if (rt & SP_SET_SIG5)
			status |= SP_STATUS_SIG5;

		if (rt & SP_CLR_SIG6)
			status &= ~SP_STATUS_SIG6;
		else if (rt & SP_SET_SIG6)
			status |= SP_STATUS_SIG6;

		if (rt & SP_CLR_SIG7)
			status &= ~SP_STATUS_SIG7;
		else if (rt & SP_SET_SIG7)
			status |= SP_STATUS_SIG7;

		*rsp->cp0.cr[CP0_REGISTER_SP_STATUS] = status;
		return ((*rsp->cp0.irq & 1) || (status & SP_STATUS_HALT)) ? MODE_CHECK_FLAGS : MODE_CONTINUE;
	}

#ifdef PARALLEL_INTEGRATION
	/*
	 * Internal RSP DMA, Ares/hardware semantics (docs/P01_DMA_POLICY_LEDGER.md
	 * section 4): the SP bank (DMEM/IMEM) is latched from DMA cache bit 12 for
	 * the whole transfer and the 12-bit offset wraps inside that bank; the row
	 * length is the full round-up-8(raw+1) with no bank-boundary clamp; skip is
	 * 8-byte aligned and applied between rows only; registers expose the final
	 * latched bank + wrapped offset and 24-bit DRAM address.
	 *
	 * This matters on real games: e.g. libdragon's rdpq_clear_z issues an
	 * RSP->RDRAM DMA of 75 x 2048-byte rows from DMEM offset 0 with the DMEM
	 * bank latched. Walking the bank bit would read IMEM into every other 4 KiB
	 * block of the depth buffer.
	 */
	static int rsp_dma_read_corrected(RSP::CPUState *rsp, uint32_t length_reg)
	{
		const uint32_t row_length = ((length_reg & 0xFFF) | 7) + 1;
		const unsigned rows = ((length_reg >> 12) & 0xFF) + 1;
		const uint32_t skip = ((length_reg >> 20) & 0xFFF) & 0xFF8;
		const uint32_t cache13 =
		    *rsp->cp0.cr[CP0_REGISTER_DMA_CACHE] & 0x1fff;
		const uint32_t region = (cache13 >> 12) & 1;
		uint32_t dest_offset = cache13 & 0xFF8;
		uint32_t source = *rsp->cp0.cr[CP0_REGISTER_DMA_DRAM] & ~0x7u;

		for (unsigned i = 0; i < rows; ++i)
		{
			for (uint32_t j = 0; j < row_length; j += 8)
			{
				const uint32_t source_addr = source & 0x7FFFFC;
				const uint32_t word_lo = rsp->rdram[source_addr >> 2];
				const uint32_t source_addr_hi = (source + 4) & 0x7FFFFC;
				const uint32_t word_hi = rsp->rdram[source_addr_hi >> 2];
				if (region)
				{
					const uint32_t dest_a = 0x1000u | dest_offset;
					const uint32_t dest_b = 0x1000u | (dest_offset + 4);
					const unsigned block_a = (dest_a & 0xfff) / CODE_BLOCK_SIZE;
					const unsigned block_b = (dest_b & 0xfff) / CODE_BLOCK_SIZE;
					rsp->dirty_blocks |= (0x3 << block_a) >> 1;
					rsp->dirty_blocks |= (0x3 << block_b) >> 1;
					rsp->imem[dest_offset >> 2] = word_lo;
					rsp->imem[(dest_offset + 4) >> 2] = word_hi;
				}
				else
				{
					rsp->dmem[dest_offset >> 2] = word_lo;
					rsp->dmem[(dest_offset + 4) >> 2] = word_hi;
				}

				dest_offset = (dest_offset + 8) & 0xFFF;
				source += 8;
			}
			/* Skip advances the DRAM address only between rows. */
			if (i + 1 < rows)
				source += skip;
		}

		*rsp->cp0.cr[CP0_REGISTER_DMA_DRAM] = source & 0x00ffffff;
		*rsp->cp0.cr[CP0_REGISTER_DMA_CACHE] = (region << 12) | dest_offset;

		return rsp->dirty_blocks ? MODE_CHECK_FLAGS : MODE_CONTINUE;
	}

	static int rsp_dma_read(RSP::CPUState *rsp)
	{
		uint32_t length_reg = *rsp->cp0.cr[CP0_REGISTER_DMA_READ_LENGTH];
		return rsp_dma_read_corrected(rsp, length_reg);
	}

	static void rsp_dma_write_corrected(RSP::CPUState *rsp, uint32_t length_reg)
	{
		const uint32_t row_length = ((length_reg & 0xFFF) | 7) + 1;
		const unsigned rows = ((length_reg >> 12) & 0xFF) + 1;
		const uint32_t skip = ((length_reg >> 20) & 0xFFF) & 0xFF8;
		const uint32_t cache13 =
		    *rsp->cp0.cr[CP0_REGISTER_DMA_CACHE] & 0x1fff;
		const uint32_t region = (cache13 >> 12) & 1;
		uint32_t source_offset = cache13 & 0xFF8;
		uint32_t dest = *rsp->cp0.cr[CP0_REGISTER_DMA_DRAM] & ~0x7u;

		for (unsigned i = 0; i < rows; ++i)
		{
			for (uint32_t j = 0; j < row_length; j += 8)
			{
				const uint32_t dest_addr = (dest + j) & 0x7FFFFC;
				const uint32_t dest_addr_hi = (dest + j + 4) & 0x7FFFFC;
				const uint32_t word_lo = region ? rsp->imem[source_offset >> 2]
				                                 : rsp->dmem[source_offset >> 2];
				const uint32_t word_hi = region ? rsp->imem[(source_offset + 4) >> 2]
				                                 : rsp->dmem[(source_offset + 4) >> 2];
				rsp->rdram[dest_addr >> 2] = word_lo;
				rsp->rdram[dest_addr_hi >> 2] = word_hi;
				source_offset = (source_offset + 8) & 0xFFF;
			}
			dest += row_length;
			/* Skip advances the DRAM address only between rows. */
			if (i + 1 < rows)
				dest += skip;
		}

		*rsp->cp0.cr[CP0_REGISTER_DMA_CACHE] = (region << 12) | source_offset;
		*rsp->cp0.cr[CP0_REGISTER_DMA_DRAM] = dest & 0x00ffffff;
	}

	static void rsp_dma_write(RSP::CPUState *rsp)
	{
		uint32_t length_reg = *rsp->cp0.cr[CP0_REGISTER_DMA_WRITE_LENGTH];
		rsp_dma_write_corrected(rsp, length_reg);
	}
#endif

	int RSP_MTC0(RSP::CPUState *rsp, unsigned rd, unsigned rt)
	{
		uint32_t val = rsp->sr[rt];

		switch (static_cast<CP0Registers>(rd & 15))
		{
		case CP0_REGISTER_DMA_CACHE:
			*rsp->cp0.cr[CP0_REGISTER_DMA_CACHE] = val & 0x1fff;
			break;

		case CP0_REGISTER_DMA_DRAM:
			*rsp->cp0.cr[CP0_REGISTER_DMA_DRAM] = val & 0xffffff;
			break;

		case CP0_REGISTER_DMA_READ_LENGTH:
			*rsp->cp0.cr[CP0_REGISTER_DMA_READ_LENGTH] = val;
#ifdef PARALLEL_INTEGRATION
			return rsp_dma_read(rsp);
#else
			return MODE_DMA_READ;
#endif

		case CP0_REGISTER_DMA_WRITE_LENGTH:
			*rsp->cp0.cr[CP0_REGISTER_DMA_WRITE_LENGTH] = val;
#ifdef PARALLEL_INTEGRATION
			rsp_dma_write(rsp);
#endif
			break;

		case CP0_REGISTER_SP_STATUS:
			return rsp_status_write(rsp, val);

		case CP0_REGISTER_SP_RESERVED:
			// CXD4 forces this to 0.
			*rsp->cp0.cr[CP0_REGISTER_SP_RESERVED] = 0;
			break;

		case CP0_REGISTER_CMD_START:
			*rsp->cp0.cr[CP0_REGISTER_CMD_START] = *rsp->cp0.cr[CP0_REGISTER_CMD_CURRENT] =
			    *rsp->cp0.cr[CP0_REGISTER_CMD_END] = val & 0xfffffff8u;
			break;

		case CP0_REGISTER_CMD_END:
			*rsp->cp0.cr[CP0_REGISTER_CMD_END] = val & 0xfffffff8u;

#ifdef PARALLEL_INTEGRATION
			RSP::rsp.ProcessRdpList();
#endif
			break;

		case CP0_REGISTER_CMD_CLOCK:
			*rsp->cp0.cr[CP0_REGISTER_CMD_CLOCK] = val;
			break;

		case CP0_REGISTER_CMD_STATUS:
			*rsp->cp0.cr[CP0_REGISTER_CMD_STATUS] &= ~(!!(val & 0x1) << 0);
			*rsp->cp0.cr[CP0_REGISTER_CMD_STATUS] |= (!!(val & 0x2) << 0);
			*rsp->cp0.cr[CP0_REGISTER_CMD_STATUS] &= ~(!!(val & 0x4) << 1);
			*rsp->cp0.cr[CP0_REGISTER_CMD_STATUS] |= (!!(val & 0x8) << 1);
			*rsp->cp0.cr[CP0_REGISTER_CMD_STATUS] &= ~(!!(val & 0x10) << 2);
			*rsp->cp0.cr[CP0_REGISTER_CMD_STATUS] |= (!!(val & 0x20) << 2);
			*rsp->cp0.cr[CP0_REGISTER_CMD_TMEM_BUSY] &= !(val & 0x40) * -1;
			*rsp->cp0.cr[CP0_REGISTER_CMD_CLOCK] &= !(val & 0x200) * -1;
			break;

		case CP0_REGISTER_CMD_CURRENT:
		case CP0_REGISTER_CMD_BUSY:
		case CP0_REGISTER_CMD_PIPE_BUSY:
		case CP0_REGISTER_CMD_TMEM_BUSY:
			break;

		default:
			*rsp->cp0.cr[rd & 15] = val;
			break;
		}

		return MODE_CONTINUE;
	}
}
