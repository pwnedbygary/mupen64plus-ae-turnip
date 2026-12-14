#include "../state.hpp"

#ifdef TRACE_COP2
#include <stdio.h>
#define TRACE_LS(op) printf(#op " v%u, %u, %d(r%u)\n", rt, e, offset, base)
#else
#define TRACE_LS(op) ((void)0)
#endif

extern "C"
{
	// Using mostly CXD4 implementation as a base here since it's easier to follow.
	// CEN64's implementation seems much better, but takes more effort to port for now.
	// Reading wide words together with SSE4 blend, SSSE3 pshufb, etc should make this much faster.

	// Load 8-bit
	void RSP_LBV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LBV);
		unsigned addr = (rsp->sr[base] + offset * 1) & 0xfff;
		reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e)[MES(e)] = READ_MEM_U8(rsp->dmem, addr);
	}

	// Store 8-bit
	void RSP_SBV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SBV);
		unsigned addr = (rsp->sr[base] + offset * 1) & 0xfff;
		uint8_t v = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e)[MES(e)];

#ifdef INTENSE_DEBUG
		fprintf(stderr, "SBV: 0x%x (0x%x)\n", addr, v);
#endif

		WRITE_MEM_U8(rsp->dmem, addr, v);
	}

	// Load 16-bit: Ares/hardware byte semantics (DSV field selects byte offset in the 128-bit register).
	void RSP_LSV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LSV);
		uint32_t address = rsp->sr[base] + offset * 2;
		const unsigned start = e & 0xf;
		unsigned end = start + 2;
		if (end > 16)
			end = 16;
		auto *bytes = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			bytes[MES(off & 0xf)] = READ_MEM_U8(rsp->dmem, (address++) & 0xfff);
	}

	// Store 16-bit
	void RSP_SSV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SSV);
		unsigned addr = (rsp->sr[base] + offset * 2) & 0xfff;
		uint8_t v0 = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e)[MES(e)];
		uint8_t v1 = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e)[MES((e + 1) & 0xf)];

#ifdef INTENSE_DEBUG
		fprintf(stderr, "SSV: 0x%x (0x%x, 0x%x)\n", addr, v0, v1);
#endif

		WRITE_MEM_U8(rsp->dmem, addr, v0);
		WRITE_MEM_U8(rsp->dmem, (addr + 1) & 0xfff, v1);
	}

	// Load 32-bit: Ares/hardware byte semantics.
	void RSP_LLV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LLV);
		uint32_t address = rsp->sr[base] + offset * 4;
		const unsigned start = e & 0xf;
		unsigned end = start + 4;
		if (end > 16)
			end = 16;
		auto *bytes = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			bytes[MES(off & 0xf)] = READ_MEM_U8(rsp->dmem, (address++) & 0xfff);
	}

	// Store 32-bit: Ares/hardware byte semantics.
	void RSP_SLV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SLV);
		uint32_t address = rsp->sr[base] + offset * 4;
		const unsigned start = e & 0xf;
		const unsigned end = start + 4;
		const auto *bytes = reinterpret_cast<const uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			WRITE_MEM_U8(rsp->dmem, (address++) & 0xfff, bytes[MES(off & 0xf)]);
	}

	// Load 64-bit: Ares/hardware byte semantics.
	void RSP_LDV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LDV);
		uint32_t address = rsp->sr[base] + offset * 8;
		const unsigned start = e & 0xf;
		unsigned end = start + 8;
		if (end > 16)
			end = 16;
		auto *bytes = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			bytes[MES(off & 0xf)] = READ_MEM_U8(rsp->dmem, (address++) & 0xfff);
	}

	// Store 64-bit: Ares/hardware byte semantics.
	void RSP_SDV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SDV);
		uint32_t address = rsp->sr[base] + offset * 8;
		const unsigned start = e & 0xf;
		const unsigned end = start + 8;
		const auto *bytes = reinterpret_cast<const uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			WRITE_MEM_U8(rsp->dmem, (address++) & 0xfff, bytes[MES(off & 0xf)]);
	}

	// Load 8x8-bit into high bits: Ares/hardware lane semantics.
	void RSP_LPV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LPV);
		const uint32_t address = rsp->sr[base] + offset * 8;
		const int index = int(address & 7) - int(e & 0xf);
		const uint32_t base_addr = address & ~7u;
		auto *reg = rsp->cp2.regs[rt].e;
		for (unsigned i = 0; i < 8; ++i)
		{
			const uint32_t a = (base_addr + ((index + int(i)) & 15)) & 0xfff;
			reg[i] = READ_MEM_U8(rsp->dmem, a) << 8;
		}
	}

	// Store packed bytes: Ares/hardware lane semantics.
	void RSP_SPV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SPV);
		uint32_t address = rsp->sr[base] + offset * 8;
		const unsigned start = e & 0xf;
		const unsigned end = start + 8;
		const auto *reg = rsp->cp2.regs[rt].e;
		const auto *bytes = reinterpret_cast<const uint8_t *>(reg);
		for (unsigned off = start; off < end; ++off)
		{
			uint8_t value;
			if ((off & 0xf) < 8)
				value = bytes[MES((off & 7) << 1)];
			else
				value = static_cast<uint8_t>(reg[off & 7] >> 7);
			WRITE_MEM_U8(rsp->dmem, (address++) & 0xfff, value);
		}
	}

	// Load 8x8-bit into high bits, but shift by 7 instead of 8: Ares/hardware lane semantics.
	void RSP_LUV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LUV);
		const uint32_t address = rsp->sr[base] + offset * 8;
		const int index = int(address & 7) - int(e & 0xf);
		const uint32_t base_addr = address & ~7u;
		auto *reg = rsp->cp2.regs[rt].e;
		for (unsigned i = 0; i < 8; ++i)
		{
			const uint32_t a = (base_addr + ((index + int(i)) & 15)) & 0xfff;
			reg[i] = READ_MEM_U8(rsp->dmem, a) << 7;
		}
	}

	void RSP_SUV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SUV);
		unsigned addr = (rsp->sr[base] + offset * 8) & 0xfff;
		auto *reg = rsp->cp2.regs[rt].e;
		const unsigned start = e & 0xf;
		for (unsigned i = 0; i < 8; i++)
		{
			const unsigned lane = (start + i) & 0xf;
			uint8_t value;
			if (lane < 8)
				value = uint8_t(uint16_t(reg[lane]) >> 7);
			else
				value = reinterpret_cast<const uint8_t *>(reg)[MES((lane & 7) << 1)];
			WRITE_MEM_U8(rsp->dmem, (addr + i) & 0xfff, value);
		}
	}

	// Load 8x8-bits into high bits, but shift by 7 instead of 8: Ares/hardware lane semantics.
	void RSP_LHV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LHV);
		const uint32_t address = rsp->sr[base] + offset * 16;
		const int index = int(address & 7) - int(e & 0xf);
		const uint32_t base_addr = address & ~7u;
		auto *reg = rsp->cp2.regs[rt].e;
		for (unsigned i = 0; i < 8; ++i)
		{
			const uint32_t a = (base_addr + ((index + int(i) * 2) & 15)) & 0xfff;
			reg[i] = READ_MEM_U8(rsp->dmem, a) << 7;
		}
	}

	// Store 8x8-bits from high bits: Ares/hardware byte semantics.
	void RSP_SHV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SHV);
		const uint32_t address = rsp->sr[base] + offset * 16;
		const unsigned index = address & 7;
		const uint32_t base_addr = address & ~7u;
		const auto *bytes = reinterpret_cast<const uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned i = 0; i < 8; ++i)
		{
			const unsigned byte = (e + i * 2) & 0xf;
			const uint8_t value = static_cast<uint8_t>(
			    (bytes[MES((byte + 0) & 0xf)] << 1) |
			    (bytes[MES((byte + 1) & 0xf)] >> 7));
			const uint32_t a = (base_addr + ((index + i * 2) & 15)) & 0xfff;
			WRITE_MEM_U8(rsp->dmem, a, value);
		}
	}

	// Store 8x8-bits packed from high bits: Ares/hardware byte semantics.
	void RSP_SFV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SFV);
		const uint32_t address = rsp->sr[base] + offset * 16;
		const unsigned align = address & 7;
		const uint32_t base_addr = address & ~7u;
		const auto *reg = rsp->cp2.regs[rt].e;
		const unsigned elem = e & 0xf;
		unsigned indices[4] = {0, 0, 0, 0};
		bool valid = true;
		switch (elem)
		{
		case 0: case 15: indices[0] = 0; indices[1] = 1; indices[2] = 2; indices[3] = 3; break;
		case 1:  indices[0] = 6; indices[1] = 7; indices[2] = 4; indices[3] = 5; break;
		case 4:  indices[0] = 1; indices[1] = 2; indices[2] = 3; indices[3] = 0; break;
		case 5:  indices[0] = 7; indices[1] = 4; indices[2] = 5; indices[3] = 6; break;
		case 8:  indices[0] = 4; indices[1] = 5; indices[2] = 6; indices[3] = 7; break;
		case 11: indices[0] = 3; indices[1] = 0; indices[2] = 1; indices[3] = 2; break;
		case 12: indices[0] = 5; indices[1] = 6; indices[2] = 7; indices[3] = 4; break;
		default: valid = false; break;
		}
		for (unsigned i = 0; i < 4; ++i)
		{
			const uint32_t a = (base_addr + ((align + i * 4) & 15)) & 0xfff;
			const uint8_t value = valid ? static_cast<uint8_t>(reg[indices[i]] >> 7) : 0;
			WRITE_MEM_U8(rsp->dmem, a, value);
		}
	}

	// Load quadword: Ares/hardware byte-granular semantics.
	void RSP_LQV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LQV);
		const uint32_t address = rsp->sr[base] + offset * 16;
		const unsigned start = e & 0xf;
		unsigned end = 16 + start - (address & 0xf);
		if (end > 16)
			end = 16;
		auto *bytes = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			bytes[MES(off & 0xf)] = READ_MEM_U8(rsp->dmem, (address + (off - start)) & 0xfff);
	}

	void RSP_SQV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SQV);
		uint32_t address = rsp->sr[base] + offset * 16;
		const unsigned start = e & 0xf;
		const unsigned end = start + (16 - (address & 0xf));
		const auto *bytes = reinterpret_cast<const uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			WRITE_MEM_U8(rsp->dmem, (address++) & 0xfff, bytes[MES(off & 0xf)]);
	}

	// Complements LQV: Ares/hardware byte-granular semantics.
	void RSP_LRV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LRV);
		uint32_t address = rsp->sr[base] + offset * 16;
		const uint32_t start = 16u - ((address & 0xf) - uint32_t(e & 0xf));
		address &= ~0xfu;
		auto *bytes = reinterpret_cast<uint8_t *>(rsp->cp2.regs[rt].e);
		for (uint32_t off = start; off < 16; ++off)
			bytes[MES(off & 0xf)] = READ_MEM_U8(rsp->dmem, (address++) & 0xfff);
	}

	void RSP_SRV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(SRV);
		uint32_t address = rsp->sr[base] + offset * 16;
		const unsigned start = e & 0xf;
		const unsigned end = start + (address & 0xf);
		const unsigned rot = 16 - (address & 0xf);
		address &= ~0xfu;
		const auto *bytes = reinterpret_cast<const uint8_t *>(rsp->cp2.regs[rt].e);
		for (unsigned off = start; off < end; ++off)
			WRITE_MEM_U8(rsp->dmem, (address++) & 0xfff, bytes[MES((off + rot) & 0xf)]);
	}

	// Load transpose: Ares/hardware byte semantics.
	void RSP_LTV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(LTV);
		const uint32_t address = rsp->sr[base] + offset * 16;
		const uint32_t begin = address & ~7u;
		const unsigned rel = (e + (address & 8)) & 0xf;
		const unsigned vtbase = rt & ~7u;
		unsigned vtoff = (e & 0xf) >> 1;
		for (unsigned i = 0; i < 8; ++i)
		{
			auto *bytes = reinterpret_cast<uint8_t *>(rsp->cp2.regs[vtbase + vtoff].e);
			bytes[MES((i * 2 + 0) & 0xf)] = READ_MEM_U8(rsp->dmem, (begin + ((rel + i * 2 + 0) & 0xf)) & 0xfff);
			bytes[MES((i * 2 + 1) & 0xf)] = READ_MEM_U8(rsp->dmem, (begin + ((rel + i * 2 + 1) & 0xf)) & 0xfff);
			vtoff = (vtoff + 1) & 7;
		}
	}

	void RSP_STV(RSP::CPUState *rsp, unsigned rt, unsigned e, int offset, unsigned base)
	{
		TRACE_LS(STV);
		const uint32_t address = rsp->sr[base] + offset * 16;
		const unsigned start = rt & ~7u;
		unsigned element = (16 - (e & ~1u));
		int base_idx = int(address & 7) - int(e & ~1u);
		const uint32_t aligned = address & ~7u;
		for (unsigned i = 0; i < 8; ++i)
		{
			const auto *bytes = reinterpret_cast<const uint8_t *>(rsp->cp2.regs[start + i].e);
			for (unsigned k = 0; k < 2; ++k)
			{
				const unsigned idx = (base_idx + int(k)) & 0xf;
				WRITE_MEM_U8(rsp->dmem, (aligned + idx) & 0xfff, bytes[MES((element + k) & 0xf)]);
			}
			base_idx += 2;
			element += 2;
		}
	}
}
