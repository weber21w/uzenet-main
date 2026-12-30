#include "Emulation.h"

#ifndef PET_FAST_COLD_START
#define PET_FAST_COLD_START 1
#endif

#define PET_ROM2_RAMTEST_PC 0xE165U
#define PET_ROM2_RAMTEST_DONE_PC 0xE174U
#define PET_ROM2_RAMTEST_PTR_LO 0x0011U
#define PET_ROM2_RAMTEST_PTR_HI 0x0012U

#ifndef PET_CPU_PROFILE_OPCODE
#define PET_CPU_PROFILE_OPCODE(op, pc) do { (void)(op); (void)(pc); } while (0)
#endif


#ifndef PET_CPU_ASM
#define PET_CPU_ASM 0
#endif

#ifndef PET_CPU_IDLE_SKIP
#define PET_CPU_IDLE_SKIP 1
#endif

#define PET_ROM2_IDLE_PC 0xE29DU
#define PET_ROM2_IDLE_KEY_ZP 0x009EU
#define PET_ROM2_IDLE_COPY_ZP 0x00A7U
#define PET_ROM2_IDLE_LOOP_CYCLES 9U

#if (PET_CPU_ASM != 0) && defined(__AVR__)
extern u8 PetCpuRunAsm(PetCpu* cpu, PetEmu* emu, u8 budget);
/* pet6502_fast.s intentionally uses fixed byte offsets to avoid state copies. */
typedef char pet_cpu_off_a_must_be_0[(__builtin_offsetof(PetCpu, a) == 0) ? 1 : -1];
typedef char pet_cpu_off_x_must_be_1[(__builtin_offsetof(PetCpu, x) == 1) ? 1 : -1];
typedef char pet_cpu_off_y_must_be_2[(__builtin_offsetof(PetCpu, y) == 2) ? 1 : -1];
typedef char pet_cpu_off_p_must_be_3[(__builtin_offsetof(PetCpu, p) == 3) ? 1 : -1];
typedef char pet_cpu_off_sp_must_be_4[(__builtin_offsetof(PetCpu, sp) == 4) ? 1 : -1];
typedef char pet_cpu_off_pc_must_be_5[(__builtin_offsetof(PetCpu, pc) == 5) ? 1 : -1];
typedef char pet_emu_fast_ram_must_be_first[(__builtin_offsetof(PetEmu, fast_ram) == 0) ? 1 : -1];
typedef char pet_emu_cache_data_off[(__builtin_offsetof(PetEmu, cache_data) == 1024) ? 1 : -1];
typedef char pet_emu_cache_tag_off[(__builtin_offsetof(PetEmu, cache_tag) == 1536) ? 1 : -1];
typedef char pet_emu_cache_dirty_off[(__builtin_offsetof(PetEmu, cache_dirty_mask) == 1552) ? 1 : -1];
typedef char pet_emu_cache_victim_off[(__builtin_offsetof(PetEmu, cache_victim_mask) == 1554) ? 1 : -1];
#endif

/* ==========================================================================
 * pet_cpu.c
 * ========================================================================== */
#if (PET_COPROC == 0)

#define P_C	0x01U
#define P_Z	0x02U
#define P_I	0x04U
#define P_D	0x08U
#define P_B	0x10U
#define P_1	0x20U
#define P_V	0x40U
#define P_N	0x80U

static void PetCpuSetNZ(PetCpu* cpu, u8 value)
{
	cpu->p &= (u8)~(P_N | P_Z);

	if (value == 0U) {
		cpu->p |= P_Z;
	}
	if ((value & 0x80U) != 0U) {
		cpu->p |= P_N;
	}
}

static u8 PetCpuReadByte(PetCpu* cpu, u16 addr)
{
	return PetRead(cpu->emu, addr);
}

static void PetCpuWriteByte(PetCpu* cpu, u16 addr, u8 value)
{
	PetWrite(cpu->emu, addr, value);
}

static u16 PetCpuReadWord(PetCpu* cpu, u16 addr)
{
	u8 lo;
	u8 hi;

	lo = PetCpuReadByte(cpu, addr);
	hi = PetCpuReadByte(cpu, (u16)(addr + 1U));

	return (u16)lo | ((u16)hi << 8);
}

static u16 PetCpuReadWordBug(PetCpu* cpu, u16 addr)
{
	u8 lo;
	u8 hi;
	u16 next;

	lo = PetCpuReadByte(cpu, addr);
	next = (u16)((addr & 0xFF00U) | ((addr + 1U) & 0x00FFU));
	hi = PetCpuReadByte(cpu, next);

	return (u16)lo | ((u16)hi << 8);
}

static u16 PetCpuReadWordZp(PetCpu* cpu, u8 addr)
{
	u8 lo;
	u8 hi;
	u8 next;

	lo = PetCpuReadByte(cpu, addr);
	next = (u8)(addr + 1U);
	hi = PetCpuReadByte(cpu, next);

	return (u16)lo | ((u16)hi << 8);
}

static void PetCpuPush(PetCpu* cpu, u8 value)
{
	PetCpuWriteByte(cpu, (u16)(0x0100U | cpu->sp), value);
	cpu->sp--;
}

static u8 PetCpuPull(PetCpu* cpu)
{
	cpu->sp++;
	return PetCpuReadByte(cpu, (u16)(0x0100U | cpu->sp));
}

static void PetCpuBranch(PetCpu* cpu, u8 rel, u8* cycles)
{
	u16 old_pc;
	u16 new_pc;

	old_pc = cpu->pc;
	new_pc = (u16)(cpu->pc + (s8)rel);
	cpu->pc = new_pc;

	(*cycles)++;
	if ((old_pc & 0xFF00U) != (new_pc & 0xFF00U)) {
		(*cycles)++;
	}
}

static void PetCpuCompare(PetCpu* cpu, u8 reg, u8 value)
{
	u8 result;

	result = (u8)(reg - value);
	cpu->p &= (u8)~P_C;
	if (reg >= value) {
		cpu->p |= P_C;
	}
	PetCpuSetNZ(cpu, result);
}

static u16 PetCpuFetchAbs(PetCpu* cpu)
{
	u16 addr;

	addr = PetCpuReadWord(cpu, cpu->pc);
	cpu->pc += 2U;
	return addr;
}

static u16 PetCpuFetchAbsX(PetCpu* cpu, u8* cycles, u8 add_cycle)
{
	u16 base;
	u16 addr;

	base = PetCpuFetchAbs(cpu);
	addr = (u16)(base + cpu->x);

	if ((add_cycle != 0U) && ((base & 0xFF00U) != (addr & 0xFF00U))) {
		(*cycles)++;
	}

	return addr;
}

static u16 PetCpuFetchAbsY(PetCpu* cpu, u8* cycles, u8 add_cycle)
{
	u16 base;
	u16 addr;

	base = PetCpuFetchAbs(cpu);
	addr = (u16)(base + cpu->y);

	if ((add_cycle != 0U) && ((base & 0xFF00U) != (addr & 0xFF00U))) {
		(*cycles)++;
	}

	return addr;
}

static u16 PetCpuFetchZp(PetCpu* cpu)
{
	return PetCpuReadByte(cpu, cpu->pc++);
}

static u16 PetCpuFetchZpX(PetCpu* cpu)
{
	return (u8)(PetCpuReadByte(cpu, cpu->pc++) + cpu->x);
}

static u16 PetCpuFetchZpY(PetCpu* cpu)
{
	return (u8)(PetCpuReadByte(cpu, cpu->pc++) + cpu->y);
}

static u16 PetCpuFetchIndX(PetCpu* cpu)
{
	u8 zp;

	zp = (u8)(PetCpuReadByte(cpu, cpu->pc++) + cpu->x);
	return PetCpuReadWordZp(cpu, zp);
}

static u16 PetCpuFetchIndY(PetCpu* cpu, u8* cycles, u8 add_cycle)
{
	u8 zp;
	u16 base;
	u16 addr;

	zp = PetCpuReadByte(cpu, cpu->pc++);
	base = PetCpuReadWordZp(cpu, zp);
	addr = (u16)(base + cpu->y);

	if ((add_cycle != 0U) && ((base & 0xFF00U) != (addr & 0xFF00U))) {
		(*cycles)++;
	}

	return addr;
}

static u8 PetCpuAsl(PetCpu* cpu, u8 value)
{
	cpu->p &= (u8)~P_C;
	if ((value & 0x80U) != 0U) {
		cpu->p |= P_C;
	}

	value <<= 1;
	PetCpuSetNZ(cpu, value);
	return value;
}

static u8 PetCpuLsr(PetCpu* cpu, u8 value)
{
	cpu->p &= (u8)~P_C;
	if ((value & 0x01U) != 0U) {
		cpu->p |= P_C;
	}

	value >>= 1;
	PetCpuSetNZ(cpu, value);
	return value;
}

static u8 PetCpuRol(PetCpu* cpu, u8 value)
{
	u8 carry_in;
	u8 carry_out;

	carry_in = (cpu->p & P_C) ? 1U : 0U;
	carry_out = (value & 0x80U) ? 1U : 0U;

	value = (u8)((value << 1) | carry_in);
	cpu->p &= (u8)~P_C;
	if (carry_out != 0U) {
		cpu->p |= P_C;
	}

	PetCpuSetNZ(cpu, value);
	return value;
}

static u8 PetCpuRor(PetCpu* cpu, u8 value)
{
	u8 carry_in;
	u8 carry_out;

	carry_in = (cpu->p & P_C) ? 0x80U : 0U;
	carry_out = (value & 0x01U) ? 1U : 0U;

	value = (u8)((value >> 1) | carry_in);
	cpu->p &= (u8)~P_C;
	if (carry_out != 0U) {
		cpu->p |= P_C;
	}

	PetCpuSetNZ(cpu, value);
	return value;
}

static void PetCpuBit(PetCpu* cpu, u8 value)
{
	cpu->p &= (u8)~(P_N | P_V | P_Z);
	cpu->p |= (value & (P_N | P_V));

	if ((cpu->a & value) == 0U) {
		cpu->p |= P_Z;
	}
}

static void PetCpuAdc(PetCpu* cpu, u8 value)
{
	u8 carry_in;
	u8 old_a;
	u8 binary_result;
	u16 sum;

	carry_in = (cpu->p & P_C) ? 1U : 0U;
	old_a = cpu->a;
	sum = (u16)old_a + (u16)value + (u16)carry_in;
	binary_result = (u8)sum;

	cpu->p &= (u8)~(P_C | P_V);

	if (((u8)(~(old_a ^ value)) & (u8)(old_a ^ binary_result) & 0x80U) != 0U) {
		cpu->p |= P_V;
	}

	if ((cpu->p & P_D) == 0U) {
		if ((sum & 0x100U) != 0U) {
			cpu->p |= P_C;
		}
		cpu->a = binary_result;
		PetCpuSetNZ(cpu, cpu->a);
		return;
	}

	{
		u16 al;
		u16 ah;

		al = (u16)(old_a & 0x0FU) + (u16)(value & 0x0FU) + (u16)carry_in;
		ah = (u16)(old_a >> 4) + (u16)(value >> 4);

		if (al > 9U) {
			al += 6U;
			ah++;
		}
		if (ah > 9U) {
			ah += 6U;
			cpu->p |= P_C;
		}

		cpu->a = (u8)((ah << 4) | (al & 0x0FU));
		PetCpuSetNZ(cpu, cpu->a);
	}
}

static void PetCpuSbc(PetCpu* cpu, u8 value)
{
	u8 carry_in;
	u8 old_a;
	u8 binary_result;
	u16 diff;

	carry_in = (cpu->p & P_C) ? 1U : 0U;
	old_a = cpu->a;
	diff = (u16)old_a - (u16)value - (u16)(carry_in ? 0U : 1U);
	binary_result = (u8)diff;

	cpu->p &= (u8)~(P_C | P_V);

	if ((diff & 0x100U) == 0U) {
		cpu->p |= P_C;
	}
	if (((old_a ^ binary_result) & (old_a ^ value) & 0x80U) != 0U) {
		cpu->p |= P_V;
	}

	if ((cpu->p & P_D) == 0U) {
		cpu->a = binary_result;
		PetCpuSetNZ(cpu, cpu->a);
		return;
	}

	{
		s16 al;
		s16 ah;

		al = (s16)(old_a & 0x0FU) - (s16)(value & 0x0FU) - (s16)(carry_in ? 0U : 1U);
		ah = (s16)((old_a >> 4) & 0x0FU) - (s16)((value >> 4) & 0x0FU);

		if (al < 0) {
			al -= 6;
			ah--;
		}
		if (ah < 0) {
			ah -= 6;
			cpu->p &= (u8)~P_C;
		} else {
			cpu->p |= P_C;
		}

		cpu->a = (u8)(((u8)ah << 4) | ((u8)al & 0x0FU));
		PetCpuSetNZ(cpu, cpu->a);
	}
}

static void PetCpuAnc(PetCpu* cpu, u8 value)
{
	cpu->a &= value;
	PetCpuSetNZ(cpu, cpu->a);

	cpu->p &= (u8)~P_C;
	if ((cpu->a & 0x80U) != 0U) {
		cpu->p |= P_C;
	}
}

static void PetCpuAlr(PetCpu* cpu, u8 value)
{
	cpu->a &= value;
	cpu->a = PetCpuLsr(cpu, cpu->a);
}

static void PetCpuArr(PetCpu* cpu, u8 value)
{
	u8 carry_in;
	u8 tmp;

	carry_in = (cpu->p & P_C) ? 0x80U : 0U;
	tmp = (u8)(cpu->a & value);
	tmp = (u8)((tmp >> 1) | carry_in);

	cpu->a = tmp;
	PetCpuSetNZ(cpu, cpu->a);

	cpu->p &= (u8)~(P_C | P_V);

	if ((cpu->p & P_D) == 0U) {
		if ((tmp & 0x40U) != 0U) {
			cpu->p |= P_C;
		}
		if ((((tmp >> 6) ^ (tmp >> 5)) & 0x01U) != 0U) {
			cpu->p |= P_V;
		}
		return;
	}

	if (((tmp & 0x0FU) + (tmp & 0x01U)) > 5U) {
		cpu->a = (u8)(cpu->a + 0x06U);
	}
	if ((tmp & 0xF0U) > 0x50U) {
		cpu->a = (u8)(cpu->a + 0x60U);
		cpu->p |= P_C;
	}
	if ((((tmp >> 6) ^ (tmp >> 5)) & 0x01U) != 0U) {
		cpu->p |= P_V;
	}
	PetCpuSetNZ(cpu, cpu->a);
}

static void PetCpuAxs(PetCpu* cpu, u8 value)
{
	u8 tmp;

	tmp = (u8)(cpu->a & cpu->x);
	cpu->p &= (u8)~P_C;
	if (tmp >= value) {
		cpu->p |= P_C;
	}
	cpu->x = (u8)(tmp - value);
	PetCpuSetNZ(cpu, cpu->x);
}

static void PetCpuDoJam(PetCpu* cpu)
{
	cpu->jammed = 1U;
	if (cpu->pc != 0U) {
		cpu->pc--;
	}
}

void PetCpuInit(PetCpu* cpu, PetEmu* emu)
{
	cpu->emu = emu;
	cpu->cycles = 0U;
	cpu->jammed = 0U;
}

void PetCpuReset(PetCpu* cpu)
{
	cpu->a = 0U;
	cpu->x = 0U;
	cpu->y = 0U;
	cpu->sp = 0xFFU;
	cpu->p = P_I | P_1;
	cpu->pc = PetCpuReadWord(cpu, PET_VECTOR_RESET);
	cpu->cycles = 0U;
	cpu->jammed = 0U;
}

u8 PetCpuStep(PetCpu* cpu)
{
	u8 op;
	u8 imm;
	u8 lo;
	u8 hi;
	u8 value;
	u8 cycles;
	u16 addr;

	if (cpu->jammed != 0U) {
		return 1U;
	}

	if (cpu->emu->nmi_signal != 0U) {
		cpu->emu->nmi_signal = 0U;
		PetCpuPush(cpu, (u8)(cpu->pc >> 8));
		PetCpuPush(cpu, (u8)(cpu->pc & 0xFFU));
		PetCpuPush(cpu, cpu->p & (u8)~P_B);
		cpu->p |= P_I;
		cpu->pc = PetCpuReadWord(cpu, PET_VECTOR_NMI);
		return 7U;
	}

	if ((cpu->emu->irq_signal != 0U) && ((cpu->p & P_I) == 0U)) {
		PetCpuPush(cpu, (u8)(cpu->pc >> 8));
		PetCpuPush(cpu, (u8)(cpu->pc & 0xFFU));
		PetCpuPush(cpu, cpu->p & (u8)~P_B);
		cpu->p |= P_I;
		cpu->pc = PetCpuReadWord(cpu, PET_VECTOR_IRQ);
		return 7U;
	}

	op = PetCpuReadByte(cpu, cpu->pc++);
	PET_CPU_PROFILE_OPCODE(op, (u16)(cpu->pc - 1U));
	cycles = 2U;

	switch (op) {
	case 0x00:	/* BRK */
		cpu->pc++;
		PetCpuPush(cpu, (u8)(cpu->pc >> 8));
		PetCpuPush(cpu, (u8)(cpu->pc & 0xFFU));
		PetCpuPush(cpu, cpu->p | P_B | P_1);
		cpu->p |= P_I;
		cpu->pc = PetCpuReadWord(cpu, PET_VECTOR_IRQ);
		cycles = 7U;
		break;

	case 0x01:	/* ORA (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		cpu->a |= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;
	case 0x03:	/* SLO (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a |= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 8U;
		break;
	case 0x04:	/* NOP zp */
		(void)PetCpuFetchZp(cpu);
		cycles = 3U;
		break;
	case 0x05:	/* ORA zp */
		addr = PetCpuFetchZp(cpu);
		cpu->a |= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 3U;
		break;
	case 0x06:	/* ASL zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 5U;
		break;
	case 0x07:	/* SLO zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a |= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 5U;
		break;
	case 0x08:	/* PHP */
		PetCpuPush(cpu, cpu->p | P_B | P_1);
		cycles = 3U;
		break;
	case 0x09:	/* ORA # */
		cpu->a |= PetCpuReadByte(cpu, cpu->pc++);
		PetCpuSetNZ(cpu, cpu->a);
		break;
	case 0x0A:	/* ASL A */
		cpu->a = PetCpuAsl(cpu, cpu->a);
		break;
	case 0x0B:	/* ANC # */
	case 0x2B:	/* ANC # */
		PetCpuAnc(cpu, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0x0C:	/* NOP abs */
		(void)PetCpuFetchAbs(cpu);
		cycles = 4U;
		break;
	case 0x0D:	/* ORA abs */
		addr = PetCpuFetchAbs(cpu);
		cpu->a |= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0x0E:	/* ASL abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x0F:	/* SLO abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a |= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;

	case 0x10:	/* BPL */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_N) == 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0x11:	/* ORA (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		cpu->a |= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 3U;
		break;
	case 0x12:	/* JAM */
	case 0x22:
	case 0x32:
	case 0x42:
	case 0x52:
	case 0x62:
	case 0x72:
	case 0x92:
	case 0xB2:
	case 0xD2:
	case 0xF2:
		PetCpuDoJam(cpu);
		cycles = 1U;
		break;
	case 0x13:	/* SLO (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a |= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 6U;
		break;
	case 0x14:	/* NOP zp,X */
	case 0x34:
	case 0x54:
	case 0x74:
	case 0xD4:
	case 0xF4:
		(void)PetCpuFetchZpX(cpu);
		cycles = 4U;
		break;
	case 0x15:	/* ORA zp,X */
		addr = PetCpuFetchZpX(cpu);
		cpu->a |= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0x16:	/* ASL zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x17:	/* SLO zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a |= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;
	case 0x18:	/* CLC */
		cpu->p &= (u8)~P_C;
		break;
	case 0x19:	/* ORA abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		cpu->a |= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0x1A:	/* NOP */
	case 0x3A:
	case 0x5A:
	case 0x7A:
	case 0xDA:
	case 0xFA:
		break;
	case 0x1B:	/* SLO abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a |= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 5U;
		break;
	case 0x1C:	/* NOP abs,X */
	case 0x3C:
	case 0x5C:
	case 0x7C:
	case 0xDC:
	case 0xFC:
		(void)PetCpuFetchAbsX(cpu, &cycles, 1U);
		cycles += 2U;
		break;
	case 0x1D:	/* ORA abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		cpu->a |= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0x1E:	/* ASL abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles += 5U;
		break;
	case 0x1F:	/* SLO abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuAsl(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a |= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 5U;
		break;

	case 0x20:	/* JSR */
		addr = PetCpuFetchAbs(cpu);
		{
			u16 ret;

			ret = (u16)(cpu->pc - 1U);
			PetCpuPush(cpu, (u8)(ret >> 8));
			PetCpuPush(cpu, (u8)(ret & 0xFFU));
		}
		cpu->pc = addr;
		cycles = 6U;
		break;
	case 0x21:	/* AND (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		cpu->a &= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;
	case 0x23:	/* RLA (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a &= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 8U;
		break;
	case 0x24:	/* BIT zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuBit(cpu, PetCpuReadByte(cpu, addr));
		cycles = 3U;
		break;
	case 0x25:	/* AND zp */
		addr = PetCpuFetchZp(cpu);
		cpu->a &= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 3U;
		break;
	case 0x26:	/* ROL zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 5U;
		break;
	case 0x27:	/* RLA zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a &= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 5U;
		break;
	case 0x28:	/* PLP */
		cpu->p = (PetCpuPull(cpu) | P_1) & (u8)~P_B;
		cycles = 4U;
		break;
	case 0x29:	/* AND # */
		cpu->a &= PetCpuReadByte(cpu, cpu->pc++);
		PetCpuSetNZ(cpu, cpu->a);
		break;
	case 0x2A:	/* ROL A */
		cpu->a = PetCpuRol(cpu, cpu->a);
		break;
	case 0x2C:	/* BIT abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuBit(cpu, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0x2D:	/* AND abs */
		addr = PetCpuFetchAbs(cpu);
		cpu->a &= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0x2E:	/* ROL abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x2F:	/* RLA abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a &= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;

	case 0x30:	/* BMI */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_N) != 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0x31:	/* AND (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		cpu->a &= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 3U;
		break;
	case 0x33:	/* RLA (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a &= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 6U;
		break;
	case 0x35:	/* AND zp,X */
		addr = PetCpuFetchZpX(cpu);
		cpu->a &= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0x36:	/* ROL zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x37:	/* RLA zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a &= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;
	case 0x38:	/* SEC */
		cpu->p |= P_C;
		break;
	case 0x39:	/* AND abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		cpu->a &= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0x3B:	/* RLA abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a &= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 5U;
		break;
	case 0x3D:	/* AND abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		cpu->a &= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0x3E:	/* ROL abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles += 5U;
		break;
	case 0x3F:	/* RLA abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRol(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a &= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 5U;
		break;

	case 0x40:	/* RTI */
		cpu->p = (PetCpuPull(cpu) | P_1) & (u8)~P_B;
		lo = PetCpuPull(cpu);
		hi = PetCpuPull(cpu);
		cpu->pc = (u16)lo | ((u16)hi << 8);
		cycles = 6U;
		break;
	case 0x41:	/* EOR (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		cpu->a ^= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;
	case 0x43:	/* SRE (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a ^= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 8U;
		break;
	case 0x44:	/* NOP zp */
	case 0x64:
		(void)PetCpuFetchZp(cpu);
		cycles = 3U;
		break;
	case 0x45:	/* EOR zp */
		addr = PetCpuFetchZp(cpu);
		cpu->a ^= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 3U;
		break;
	case 0x46:	/* LSR zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 5U;
		break;
	case 0x47:	/* SRE zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a ^= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 5U;
		break;
	case 0x48:	/* PHA */
		PetCpuPush(cpu, cpu->a);
		cycles = 3U;
		break;
	case 0x49:	/* EOR # */
		cpu->a ^= PetCpuReadByte(cpu, cpu->pc++);
		PetCpuSetNZ(cpu, cpu->a);
		break;
	case 0x4A:	/* LSR A */
		cpu->a = PetCpuLsr(cpu, cpu->a);
		break;
	case 0x4B:	/* ALR # */
		PetCpuAlr(cpu, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0x4C:	/* JMP abs */
		cpu->pc = PetCpuFetchAbs(cpu);
		cycles = 3U;
		break;
	case 0x4D:	/* EOR abs */
		addr = PetCpuFetchAbs(cpu);
		cpu->a ^= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0x4E:	/* LSR abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x4F:	/* SRE abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a ^= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;

	case 0x50:	/* BVC */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_V) == 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0x51:	/* EOR (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		cpu->a ^= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 3U;
		break;
	case 0x53:	/* SRE (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a ^= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 6U;
		break;
	case 0x55:	/* EOR zp,X */
		addr = PetCpuFetchZpX(cpu);
		cpu->a ^= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0x56:	/* LSR zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x57:	/* SRE zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a ^= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;
	case 0x58:	/* CLI */
		cpu->p &= (u8)~P_I;
		break;
	case 0x59:	/* EOR abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		cpu->a ^= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0x5B:	/* SRE abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a ^= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 5U;
		break;
	case 0x5D:	/* EOR abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		cpu->a ^= PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0x5E:	/* LSR abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles += 5U;
		break;
	case 0x5F:	/* SRE abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuLsr(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cpu->a ^= value;
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 5U;
		break;

	case 0x60:	/* RTS */
		lo = PetCpuPull(cpu);
		hi = PetCpuPull(cpu);
		cpu->pc = (u16)(((u16)hi << 8) | lo);
		cpu->pc++;
		cycles = 6U;
		break;
	case 0x61:	/* ADC (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		PetCpuAdc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 6U;
		break;
	case 0x63:	/* RRA (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuAdc(cpu, value);
		cycles = 8U;
		break;
	case 0x65:	/* ADC zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuAdc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 3U;
		break;
	case 0x66:	/* ROR zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 5U;
		break;
	case 0x67:	/* RRA zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuAdc(cpu, value);
		cycles = 5U;
		break;
	case 0x68:	/* PLA */
		cpu->a = PetCpuPull(cpu);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0x69:	/* ADC # */
		PetCpuAdc(cpu, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0x6A:	/* ROR A */
		cpu->a = PetCpuRor(cpu, cpu->a);
		break;
	case 0x6B:	/* ARR # */
		PetCpuArr(cpu, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0x6C:	/* JMP (abs) */
		addr = PetCpuFetchAbs(cpu);
		cpu->pc = PetCpuReadWordBug(cpu, addr);
		cycles = 5U;
		break;
	case 0x6D:	/* ADC abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuAdc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0x6E:	/* ROR abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x6F:	/* RRA abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuAdc(cpu, value);
		cycles = 6U;
		break;

	case 0x70:	/* BVS */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_V) != 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0x71:	/* ADC (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		PetCpuAdc(cpu, PetCpuReadByte(cpu, addr));
		cycles += 3U;
		break;
	case 0x73:	/* RRA (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuAdc(cpu, value);
		cycles += 6U;
		break;
	case 0x75:	/* ADC zp,X */
		addr = PetCpuFetchZpX(cpu);
		PetCpuAdc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0x76:	/* ROR zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles = 6U;
		break;
	case 0x77:	/* RRA zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuAdc(cpu, value);
		cycles = 6U;
		break;
	case 0x78:	/* SEI */
		cpu->p |= P_I;
		break;
	case 0x79:	/* ADC abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		PetCpuAdc(cpu, PetCpuReadByte(cpu, addr));
		cycles += 2U;
		break;
	case 0x7B:	/* RRA abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuAdc(cpu, value);
		cycles += 5U;
		break;
	case 0x7D:	/* ADC abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		PetCpuAdc(cpu, PetCpuReadByte(cpu, addr));
		cycles += 2U;
		break;
	case 0x7E:	/* ROR abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		cycles += 5U;
		break;
	case 0x7F:	/* RRA abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = PetCpuReadByte(cpu, addr);
		value = PetCpuRor(cpu, value);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuAdc(cpu, value);
		cycles += 5U;
		break;

	case 0x80:	/* NOP # */
	case 0x82:
	case 0x89:
	case 0xC2:
	case 0xE2:
		cpu->pc++;
		break;
	case 0x81:	/* STA (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		PetCpuWriteByte(cpu, addr, cpu->a);
		cycles = 6U;
		break;
	case 0x83:	/* SAX (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		PetCpuWriteByte(cpu, addr, (u8)(cpu->a & cpu->x));
		cycles = 6U;
		break;
	case 0x84:	/* STY zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuWriteByte(cpu, addr, cpu->y);
		cycles = 3U;
		break;
	case 0x85:	/* STA zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuWriteByte(cpu, addr, cpu->a);
		cycles = 3U;
		break;
	case 0x86:	/* STX zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuWriteByte(cpu, addr, cpu->x);
		cycles = 3U;
		break;
	case 0x87:	/* SAX zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuWriteByte(cpu, addr, (u8)(cpu->a & cpu->x));
		cycles = 3U;
		break;
	case 0x88:	/* DEY */
		cpu->y--;
		PetCpuSetNZ(cpu, cpu->y);
		break;
	case 0x8A:	/* TXA */
		cpu->a = cpu->x;
		PetCpuSetNZ(cpu, cpu->a);
		break;
	case 0x8C:	/* STY abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuWriteByte(cpu, addr, cpu->y);
		cycles = 4U;
		break;
	case 0x8D:	/* STA abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuWriteByte(cpu, addr, cpu->a);
		cycles = 4U;
		break;
	case 0x8E:	/* STX abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuWriteByte(cpu, addr, cpu->x);
		cycles = 4U;
		break;
	case 0x8F:	/* SAX abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuWriteByte(cpu, addr, (u8)(cpu->a & cpu->x));
		cycles = 4U;
		break;

	case 0x90:	/* BCC */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_C) == 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0x91:	/* STA (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 0U);
		PetCpuWriteByte(cpu, addr, cpu->a);
		cycles += 4U;
		break;
	case 0x94:	/* STY zp,X */
		addr = PetCpuFetchZpX(cpu);
		PetCpuWriteByte(cpu, addr, cpu->y);
		cycles = 4U;
		break;
	case 0x95:	/* STA zp,X */
		addr = PetCpuFetchZpX(cpu);
		PetCpuWriteByte(cpu, addr, cpu->a);
		cycles = 4U;
		break;
	case 0x96:	/* STX zp,Y */
		addr = PetCpuFetchZpY(cpu);
		PetCpuWriteByte(cpu, addr, cpu->x);
		cycles = 4U;
		break;
	case 0x97:	/* SAX zp,Y */
		addr = PetCpuFetchZpY(cpu);
		PetCpuWriteByte(cpu, addr, (u8)(cpu->a & cpu->x));
		cycles = 4U;
		break;
	case 0x98:	/* TYA */
		cpu->a = cpu->y;
		PetCpuSetNZ(cpu, cpu->a);
		break;
	case 0x99:	/* STA abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 0U);
		PetCpuWriteByte(cpu, addr, cpu->a);
		cycles += 3U;
		break;
	case 0x9A:	/* TXS */
		cpu->sp = cpu->x;
		break;
	case 0x9D:	/* STA abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		PetCpuWriteByte(cpu, addr, cpu->a);
		cycles += 3U;
		break;

	case 0xA0:	/* LDY # */
		cpu->y = PetCpuReadByte(cpu, cpu->pc++);
		PetCpuSetNZ(cpu, cpu->y);
		break;
	case 0xA1:	/* LDA (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		cpu->a = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 6U;
		break;
	case 0xA2:	/* LDX # */
		cpu->x = PetCpuReadByte(cpu, cpu->pc++);
		PetCpuSetNZ(cpu, cpu->x);
		break;
	case 0xA3:	/* LAX (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		value = PetCpuReadByte(cpu, addr);
		cpu->a = value;
		cpu->x = value;
		PetCpuSetNZ(cpu, value);
		cycles = 6U;
		break;
	case 0xA4:	/* LDY zp */
		addr = PetCpuFetchZp(cpu);
		cpu->y = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->y);
		cycles = 3U;
		break;
	case 0xA5:	/* LDA zp */
		addr = PetCpuFetchZp(cpu);
		cpu->a = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 3U;
		break;
	case 0xA6:	/* LDX zp */
		addr = PetCpuFetchZp(cpu);
		cpu->x = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->x);
		cycles = 3U;
		break;
	case 0xA7:	/* LAX zp */
		addr = PetCpuFetchZp(cpu);
		value = PetCpuReadByte(cpu, addr);
		cpu->a = value;
		cpu->x = value;
		PetCpuSetNZ(cpu, value);
		cycles = 3U;
		break;
	case 0xA8:	/* TAY */
		cpu->y = cpu->a;
		PetCpuSetNZ(cpu, cpu->y);
		break;
	case 0xA9:	/* LDA # */
		cpu->a = PetCpuReadByte(cpu, cpu->pc++);
		PetCpuSetNZ(cpu, cpu->a);
		break;
	case 0xAA:	/* TAX */
		cpu->x = cpu->a;
		PetCpuSetNZ(cpu, cpu->x);
		break;
	case 0xAC:	/* LDY abs */
		addr = PetCpuFetchAbs(cpu);
		cpu->y = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->y);
		cycles = 4U;
		break;
	case 0xAD:	/* LDA abs */
		addr = PetCpuFetchAbs(cpu);
		cpu->a = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0xAE:	/* LDX abs */
		addr = PetCpuFetchAbs(cpu);
		cpu->x = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->x);
		cycles = 4U;
		break;
	case 0xAF:	/* LAX abs */
		addr = PetCpuFetchAbs(cpu);
		value = PetCpuReadByte(cpu, addr);
		cpu->a = value;
		cpu->x = value;
		PetCpuSetNZ(cpu, value);
		cycles = 4U;
		break;

	case 0xB0:	/* BCS */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_C) != 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0xB1:	/* LDA (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		cpu->a = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 3U;
		break;
	case 0xB3:	/* LAX (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		value = PetCpuReadByte(cpu, addr);
		cpu->a = value;
		cpu->x = value;
		PetCpuSetNZ(cpu, value);
		cycles += 3U;
		break;
	case 0xB4:	/* LDY zp,X */
		addr = PetCpuFetchZpX(cpu);
		cpu->y = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->y);
		cycles = 4U;
		break;
	case 0xB5:	/* LDA zp,X */
		addr = PetCpuFetchZpX(cpu);
		cpu->a = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles = 4U;
		break;
	case 0xB6:	/* LDX zp,Y */
		addr = PetCpuFetchZpY(cpu);
		cpu->x = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->x);
		cycles = 4U;
		break;
	case 0xB7:	/* LAX zp,Y */
		addr = PetCpuFetchZpY(cpu);
		value = PetCpuReadByte(cpu, addr);
		cpu->a = value;
		cpu->x = value;
		PetCpuSetNZ(cpu, value);
		cycles = 4U;
		break;
	case 0xB8:	/* CLV */
		cpu->p &= (u8)~P_V;
		break;
	case 0xB9:	/* LDA abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		cpu->a = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0xBA:	/* TSX */
		cpu->x = cpu->sp;
		PetCpuSetNZ(cpu, cpu->x);
		break;
	case 0xBC:	/* LDY abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		cpu->y = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->y);
		cycles += 2U;
		break;
	case 0xBD:	/* LDA abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		cpu->a = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->a);
		cycles += 2U;
		break;
	case 0xBE:	/* LDX abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		cpu->x = PetCpuReadByte(cpu, addr);
		PetCpuSetNZ(cpu, cpu->x);
		cycles += 2U;
		break;
	case 0xBF:	/* LAX abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		value = PetCpuReadByte(cpu, addr);
		cpu->a = value;
		cpu->x = value;
		PetCpuSetNZ(cpu, value);
		cycles += 2U;
		break;

	case 0xC0:	/* CPY # */
		PetCpuCompare(cpu, cpu->y, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0xC1:	/* CMP (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, addr));
		cycles = 6U;
		break;
	case 0xC3:	/* DCP (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuCompare(cpu, cpu->a, value);
		cycles = 8U;
		break;
	case 0xC4:	/* CPY zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuCompare(cpu, cpu->y, PetCpuReadByte(cpu, addr));
		cycles = 3U;
		break;
	case 0xC5:	/* CMP zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, addr));
		cycles = 3U;
		break;
	case 0xC6:	/* DEC zp */
		addr = PetCpuFetchZp(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles = 5U;
		break;
	case 0xC7:	/* DCP zp */
		addr = PetCpuFetchZp(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuCompare(cpu, cpu->a, value);
		cycles = 5U;
		break;
	case 0xC8:	/* INY */
		cpu->y++;
		PetCpuSetNZ(cpu, cpu->y);
		break;
	case 0xC9:	/* CMP # */
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0xCA:	/* DEX */
		cpu->x--;
		PetCpuSetNZ(cpu, cpu->x);
		break;
	case 0xCB:	/* AXS # */
		PetCpuAxs(cpu, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0xCC:	/* CPY abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuCompare(cpu, cpu->y, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0xCD:	/* CMP abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0xCE:	/* DEC abs */
		addr = PetCpuFetchAbs(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles = 6U;
		break;
	case 0xCF:	/* DCP abs */
		addr = PetCpuFetchAbs(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuCompare(cpu, cpu->a, value);
		cycles = 6U;
		break;

	case 0xD0:	/* BNE */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_Z) == 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0xD1:	/* CMP (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, addr));
		cycles += 3U;
		break;
	case 0xD3:	/* DCP (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuCompare(cpu, cpu->a, value);
		cycles += 6U;
		break;
	case 0xD5:	/* CMP zp,X */
		addr = PetCpuFetchZpX(cpu);
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0xD6:	/* DEC zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles = 6U;
		break;
	case 0xD7:	/* DCP zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuCompare(cpu, cpu->a, value);
		cycles = 6U;
		break;
	case 0xD8:	/* CLD */
		cpu->p &= (u8)~P_D;
		break;
	case 0xD9:	/* CMP abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, addr));
		cycles += 2U;
		break;
	case 0xDB:	/* DCP abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuCompare(cpu, cpu->a, value);
		cycles += 5U;
		break;
	case 0xDD:	/* CMP abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		PetCpuCompare(cpu, cpu->a, PetCpuReadByte(cpu, addr));
		cycles += 2U;
		break;
	case 0xDE:	/* DEC abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles += 5U;
		break;
	case 0xDF:	/* DCP abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) - 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuCompare(cpu, cpu->a, value);
		cycles += 5U;
		break;

	case 0xE0:	/* CPX # */
		PetCpuCompare(cpu, cpu->x, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0xE1:	/* SBC (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		PetCpuSbc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 6U;
		break;
	case 0xE3:	/* ISC (zp,X) */
		addr = PetCpuFetchIndX(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSbc(cpu, value);
		cycles = 8U;
		break;
	case 0xE4:	/* CPX zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuCompare(cpu, cpu->x, PetCpuReadByte(cpu, addr));
		cycles = 3U;
		break;
	case 0xE5:	/* SBC zp */
		addr = PetCpuFetchZp(cpu);
		PetCpuSbc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 3U;
		break;
	case 0xE6:	/* INC zp */
		addr = PetCpuFetchZp(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles = 5U;
		break;
	case 0xE7:	/* ISC zp */
		addr = PetCpuFetchZp(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSbc(cpu, value);
		cycles = 5U;
		break;
	case 0xE8:	/* INX */
		cpu->x++;
		PetCpuSetNZ(cpu, cpu->x);
		break;
	case 0xE9:	/* SBC # */
	case 0xEB:	/* unofficial SBC # */
		PetCpuSbc(cpu, PetCpuReadByte(cpu, cpu->pc++));
		break;
	case 0xEA:	/* NOP */
		break;
	case 0xEC:	/* CPX abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuCompare(cpu, cpu->x, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0xED:	/* SBC abs */
		addr = PetCpuFetchAbs(cpu);
		PetCpuSbc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0xEE:	/* INC abs */
		addr = PetCpuFetchAbs(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles = 6U;
		break;
	case 0xEF:	/* ISC abs */
		addr = PetCpuFetchAbs(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSbc(cpu, value);
		cycles = 6U;
		break;

	case 0xF0:	/* BEQ */
		imm = PetCpuReadByte(cpu, cpu->pc++);
		cycles = 2U;
		if ((cpu->p & P_Z) != 0U) {
			PetCpuBranch(cpu, imm, &cycles);
		}
		break;
	case 0xF1:	/* SBC (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 1U);
		PetCpuSbc(cpu, PetCpuReadByte(cpu, addr));
		cycles += 3U;
		break;
	case 0xF3:	/* ISC (zp),Y */
		addr = PetCpuFetchIndY(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSbc(cpu, value);
		cycles += 6U;
		break;
	case 0xF5:	/* SBC zp,X */
		addr = PetCpuFetchZpX(cpu);
		PetCpuSbc(cpu, PetCpuReadByte(cpu, addr));
		cycles = 4U;
		break;
	case 0xF6:	/* INC zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles = 6U;
		break;
	case 0xF7:	/* ISC zp,X */
		addr = PetCpuFetchZpX(cpu);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSbc(cpu, value);
		cycles = 6U;
		break;
	case 0xF8:	/* SED */
		cpu->p |= P_D;
		break;
	case 0xF9:	/* SBC abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 1U);
		PetCpuSbc(cpu, PetCpuReadByte(cpu, addr));
		cycles += 2U;
		break;
	case 0xFB:	/* ISC abs,Y */
		addr = PetCpuFetchAbsY(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSbc(cpu, value);
		cycles += 5U;
		break;
	case 0xFD:	/* SBC abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 1U);
		PetCpuSbc(cpu, PetCpuReadByte(cpu, addr));
		cycles += 2U;
		break;
	case 0xFE:	/* INC abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSetNZ(cpu, value);
		cycles += 5U;
		break;
	case 0xFF:	/* ISC abs,X */
		addr = PetCpuFetchAbsX(cpu, &cycles, 0U);
		value = (u8)(PetCpuReadByte(cpu, addr) + 1U);
		PetCpuWriteByte(cpu, addr, value);
		PetCpuSbc(cpu, value);
		cycles += 5U;
		break;

	default:
		/*
		 * Most unstable undocumented NMOS opcodes are intentionally not
		 * modeled yet. Treat them as 2-cycle NOPs for now rather than
		 * crashing the emulator.
		 */
		break;
	}

	cpu->p |= P_1;
	return cycles;
}

#endif /* PET_COPROC == 0 (pet_cpu.c) */

/* ==========================================================================
 * pet_emu.c
 * ========================================================================== */

extern u8 vram[];
extern u8 palette[];
extern void SetBorderColor(u8 col);
extern u8 SpiRamInitGetSize(void);
extern void SpiRamReadInto(u8 bank, u16 addr, void* dst, u16 len);
extern void SpiRamWriteFrom(u8 bank, u16 addr, const void* src, u16 len);
extern void SpiRamSeqReadStart(u8 bank, u16 addr) __attribute__((weak));
extern u8 SpiRamSeqReadU8(void) __attribute__((weak));
extern void SpiRamSeqWriteStart(u8 bank, u16 addr) __attribute__((weak));
extern void SpiRamSeqWriteU8(u8 value) __attribute__((weak));
extern void SpiRamSeqEnd(void) __attribute__((weak));

#define PET_PIA1_PA	0x10U
#define PET_PIA1_CRA	0x11U
#define PET_PIA1_PB	0x12U
#define PET_PIA1_CRB	0x13U
#define PET_PIA2_PA	0x20U
#define PET_PIA2_CRA	0x21U
#define PET_PIA2_PB	0x22U
#define PET_PIA2_CRB	0x23U
#define PET_VIA_DRB	0x40U
#define PET_VIA_DRA	0x41U
#define PET_VIA_DDRB	0x42U
#define PET_VIA_DDRA	0x43U
#define PET_VIA_T1CL	0x44U
#define PET_VIA_T1CH	0x45U
#define PET_VIA_T1LL	0x46U
#define PET_VIA_T1LH	0x47U
#define PET_VIA_T2CL	0x48U
#define PET_VIA_T2CH	0x49U
#define PET_VIA_SR	0x4AU
#define PET_VIA_ACR	0x4BU
#define PET_VIA_PCR	0x4CU
#define PET_VIA_IFR	0x4DU
#define PET_VIA_IER	0x4EU
#define PET_VIA_ANH	0x4FU

/*
 * Uzebox kernel keyboard.h returns special keys as single-byte control-range
 * codes, not as PET_KEY_FLAG_EXT values. Keep local copies here so the PET
 * matrix injector works even though this file does not include keyboard.h.
 */
#define PET_KB_INS		0x05U
#define PET_KB_DEL		0x06U
#define PET_KB_HOME		0x07U
#define PET_KB_BCKSP	0x08U
#define PET_KB_TAB		0x09U
#define PET_KB_ENTER	0x0DU
#define PET_KB_ESC		0x1BU
#define PET_KB_UP		0x1AU
#define PET_KB_DOWN		0x1CU
#define PET_KB_LEFT		0x1DU
#define PET_KB_RIGHT	0x1EU

/*
 * PET 2001 graphics-keyboard matrix mapping.
 *
 * Packed as (PET scan row << 4) | PET scan column; 0xFF means unmapped.
 * Printable entries were verified against the bundled ROM-2 keyboard scanner.
 * In particular, the PET numeric/punctuation layout is not a PC/QWERTY row.
 */
static const u8 pet_ascii_to_matrix[128] PROGMEM = {
	0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x0FU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x2AU, 0xFFU, 0xFFU,
	0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0x09U, 0xFFU, 0xFFU, 0xFFU, 0xFFU,
	0x46U, 0x00U, 0x01U, 0x02U, 0x03U, 0x04U, 0x06U, 0x05U, 0x08U, 0x09U, 0x2FU, 0x3FU, 0x37U, 0x4EU, 0x4DU, 0x1FU,
	0x4CU, 0x3CU, 0x3DU, 0x3EU, 0x2CU, 0x2DU, 0x2EU, 0x1CU, 0x1DU, 0x1EU, 0x29U, 0x38U, 0x47U, 0x4FU, 0x48U, 0x39U,
	0x42U, 0x20U, 0x34U, 0x32U, 0x22U, 0x12U, 0x23U, 0x24U, 0x25U, 0x17U, 0x26U, 0x27U, 0x28U, 0x36U, 0x35U, 0x18U,
	0x19U, 0x10U, 0x13U, 0x21U, 0x14U, 0x16U, 0x33U, 0x11U, 0x31U, 0x15U, 0x30U, 0x43U, 0x07U, 0x44U, 0x1AU, 0x0AU,
	0xFFU, 0x20U, 0x34U, 0x32U, 0x22U, 0x12U, 0x23U, 0x24U, 0x25U, 0x17U, 0x26U, 0x27U, 0x28U, 0x36U, 0x35U, 0x18U,
	0x19U, 0x10U, 0x13U, 0x21U, 0x14U, 0x16U, 0x33U, 0x11U, 0x31U, 0x15U, 0x30U, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU,
};

static u8 g_pet_spiram_ready = 0U;
static u8 g_pet_spiram_banks = 0U;

void PetStorageSetSpiRamState(u8 ready, u8 bank_count)
{
	g_pet_spiram_ready = (ready != 0U) ? 1U : 0U;
	g_pet_spiram_banks = bank_count;
}

u8 PetStorageIsSpiRamReady(void)
{
	return g_pet_spiram_ready;
}

u8 PetStorageGetSpiRamBankCount(void)
{
	return g_pet_spiram_banks;
}

#if (PET_COPROC == 0)
static u8 g_pet_fill44[PET_CLEAR_CHUNK_SIZE];
static u8 g_pet_spiram_stream_valid = 0U;
static u8 g_pet_spiram_stream_write = 0U;
static u16 g_pet_spiram_stream_addr = 0U;

static u8 PetSpiRamCanSeqRead(void)
{
	return (u8)((SpiRamSeqReadStart != 0) && (SpiRamSeqReadU8 != 0) && (SpiRamSeqEnd != 0));
}

static u8 PetSpiRamCanSeqWrite(void)
{
	return (u8)((SpiRamSeqWriteStart != 0) && (SpiRamSeqWriteU8 != 0) && (SpiRamSeqEnd != 0));
}

static void PetSpiRamSeqClose(void)
{
	if ((g_pet_spiram_stream_valid != 0U) && (SpiRamSeqEnd != 0)) {
		SpiRamSeqEnd();
	}
	g_pet_spiram_stream_valid = 0U;
	g_pet_spiram_stream_write = 0U;
	g_pet_spiram_stream_addr = 0U;
}

static void PetSpiRamRead(u16 addr, void* dst, u16 len)
{
	u8* out;
	u16 i;

	if (len == 0U) {
		return;
	}

	if (PetSpiRamCanSeqRead() == 0U) {
		PetSpiRamSeqClose();
		SpiRamReadInto(PET_SPIRAM_BANK, addr, dst, len);
		return;
	}

	if ((g_pet_spiram_stream_valid == 0U) ||
	    (g_pet_spiram_stream_write != 0U) ||
	    (g_pet_spiram_stream_addr != addr)) {
		PetSpiRamSeqClose();
		SpiRamSeqReadStart(PET_SPIRAM_BANK, addr);
		g_pet_spiram_stream_valid = 1U;
		g_pet_spiram_stream_write = 0U;
		g_pet_spiram_stream_addr = addr;
	}

	out = (u8*)dst;
	for (i = 0U; i < len; i++) {
		out[i] = SpiRamSeqReadU8();
		g_pet_spiram_stream_addr++;
	}
}

static void PetSpiRamWrite(u16 addr, const void* src, u16 len)
{
	const u8* in;
	u16 i;

	if (len == 0U) {
		return;
	}

	if (PetSpiRamCanSeqWrite() == 0U) {
		PetSpiRamSeqClose();
		SpiRamWriteFrom(PET_SPIRAM_BANK, addr, src, len);
		return;
	}

	if ((g_pet_spiram_stream_valid == 0U) ||
	    (g_pet_spiram_stream_write == 0U) ||
	    (g_pet_spiram_stream_addr != addr)) {
		PetSpiRamSeqClose();
		SpiRamSeqWriteStart(PET_SPIRAM_BANK, addr);
		g_pet_spiram_stream_valid = 1U;
		g_pet_spiram_stream_write = 1U;
		g_pet_spiram_stream_addr = addr;
	}

	in = (const u8*)src;
	for (i = 0U; i < len; i++) {
		SpiRamSeqWriteU8(in[i]);
		g_pet_spiram_stream_addr++;
	}
}

static void PetCacheInvalidateAll(PetEmu* emu)
{
	u8 i;

	PetSpiRamSeqClose();
	for (i = 0U; i < PET_CACHE_LINES; i++) {
		emu->cache_tag[i] = 0U;
	}
	emu->cache_dirty_mask = 0U;
	emu->cache_victim_mask = 0U;
}

static u16 PetCacheLineBit(u8 line)
{
	return (u16)(1U << line);
}

static u16 PetCacheLineBase(const PetEmu* emu, u8 line)
{
	u8 set;

	set = (u8)(line & (PET_CACHE_SETS - 1U));
	return (u16)(((u16)(emu->cache_tag[line] & 0x7FU) << 8) |
		((u16)set << 5));
}

static void PetCacheFlushLine(PetEmu* emu, u8 line)
{
	u16 bit;
	u16 base;

	bit = PetCacheLineBit(line);
	if (((emu->cache_tag[line] & 0x80U) == 0U) ||
	    ((emu->cache_dirty_mask & bit) == 0U)) {
		return;
	}

	if (g_pet_spiram_ready != 0U) {
		base = PetCacheLineBase(emu, line);
		PetSpiRamWrite(base, emu->cache_data[line], PET_CACHE_LINE_SIZE);
	}
	emu->cache_dirty_mask &= (u16)~bit;
}

static void PetCacheLoadLine(PetEmu* emu, u8 line, u16 addr)
{
	u16 bit;
	u16 base;
	u8 i;

	bit = PetCacheLineBit(line);
	PetCacheFlushLine(emu, line);
	base = (u16)(addr & (u16)~(PET_CACHE_LINE_SIZE - 1U));

	if (g_pet_spiram_ready == 0U) {
		for (i = 0U; i < PET_CACHE_LINE_SIZE; i++) {
			emu->cache_data[line][i] = 0x44U;
		}
	} else {
		PetSpiRamRead(base, emu->cache_data[line], PET_CACHE_LINE_SIZE);
	}

	/* Bits 5..7 select the set, leaving the address high byte as the tag. */
	emu->cache_tag[line] = (u8)((addr >> 8) | 0x80U);
	emu->cache_dirty_mask &= (u16)~bit;
}

static u8 PetGetCacheLine(PetEmu* emu, u16 addr)
{
	u8 set;
	u8 line0;
	u8 line1;
	u8 line;
	u8 tag;
	u8 set_bit;

	set = (u8)((addr >> 5) & (PET_CACHE_SETS - 1U));
	line0 = set;
	line1 = (u8)(set + PET_CACHE_WAY_STRIDE);
	tag = (u8)((addr >> 8) | 0x80U);
	set_bit = (u8)(1U << set);

	if (emu->cache_tag[line0] == tag) {
		/* Way 0 was just used: make way 1 the next victim. */
		emu->cache_victim_mask |= set_bit;
		return line0;
	}
	if (emu->cache_tag[line1] == tag) {
		/* Way 1 was just used: make way 0 the next victim. */
		emu->cache_victim_mask &= (u8)~set_bit;
		return line1;
	}

	if ((emu->cache_tag[line0] & 0x80U) == 0U) {
		line = line0;
	} else if ((emu->cache_tag[line1] & 0x80U) == 0U) {
		line = line1;
	} else if ((emu->cache_victim_mask & set_bit) != 0U) {
		line = line1;
	} else {
		line = line0;
	}

	PetCacheLoadLine(emu, line, addr);
	if (line == line0) {
		emu->cache_victim_mask |= set_bit;
	} else {
		emu->cache_victim_mask &= (u8)~set_bit;
	}
	return line;
}

static void PetCacheFlushAll(PetEmu* emu)
{
	u8 i;

	for (i = 0U; i < PET_CACHE_LINES; i++) {
		PetCacheFlushLine(emu, i);
	}
	PetSpiRamSeqClose();
}

static void PetBuildFill(u8 value)
{
	u8 i;

	for (i = 0U; i < PET_CLEAR_CHUNK_SIZE; i++) {
		g_pet_fill44[i] = value;
	}
}

static void PetMainRamClear(PetEmu* emu)
{
	u16 addr;
	u16 remain;
	u16 len;
	u16 i;

	for (i = 0U; i < PET_FAST_RAM_SIZE; i++) {
		emu->fast_ram[i] = 0x44U;
	}

	if ((g_pet_spiram_ready == 0U) || (emu->ram_size <= PET_FAST_RAM_SIZE)) {
		return;
	}

#if (PET_FAST_COLD_START != 0)
	/*
	 * ROM-2's RAM probe starts at $0401 and leaves every successfully tested
	 * byte at $AA. Seed the external RAM directly into that post-probe state.
	 * $0400 is not tested and therefore retains the emulator's power-on $44.
	 * Keeping the writes contiguous lets the sequential SPI backend perform
	 * the entire initialization as one wire transaction.
	 */
	PetBuildFill(0xAAU);
	g_pet_fill44[0] = 0x44U;
	addr = PET_FAST_RAM_SIZE;
	remain = (u16)(emu->ram_size - addr);
	len = (remain < PET_CLEAR_CHUNK_SIZE) ? remain : PET_CLEAR_CHUNK_SIZE;
	PetSpiRamWrite(addr, g_pet_fill44, len);
	addr = (u16)(addr + len);
	g_pet_fill44[0] = 0xAAU;
#else
	PetBuildFill(0x44U);
	addr = PET_FAST_RAM_SIZE;
#endif

	while (addr < emu->ram_size) {
		remain = (u16)(emu->ram_size - addr);
		len = (remain < PET_CLEAR_CHUNK_SIZE) ? remain : PET_CLEAR_CHUNK_SIZE;
		PetSpiRamWrite(addr, g_pet_fill44, len);
		addr = (u16)(addr + len);
	}
	PetSpiRamSeqClose();
}

static u8 PetMainRamRead(PetEmu* emu, u16 addr)
{
	u8 line;

	if (addr < PET_FAST_RAM_SIZE) {
		return emu->fast_ram[addr];
	}

	line = PetGetCacheLine(emu, addr);
	return emu->cache_data[line][(u8)(addr & (PET_CACHE_LINE_SIZE - 1U))];
}

static void PetMainRamWrite(PetEmu* emu, u16 addr, u8 value)
{
	u8 line;

	if (addr < PET_FAST_RAM_SIZE) {
		emu->fast_ram[addr] = value;
		return;
	}

	line = PetGetCacheLine(emu, addr);
	emu->cache_data[line][(u8)(addr & (PET_CACHE_LINE_SIZE - 1U))] = value;
	emu->cache_dirty_mask |= PetCacheLineBit(line);
}

#endif /* PET_COPROC == 0 (SPI RAM cache) */

static void PetScreenClear(void)
{
	u16 i;

	for (i = 0U; i < PET_VIDRAM_SIZE; i++) {
		vram[i] = 0x20U;
	}
}

#if (PET_COPROC == 0)
static void PetIoUpdateIrq(PetEmu* emu)
{
	u8 irq;
	PetIo* io;

	io = &emu->io;
	irq = 0U;

	if (((io->pia1_cra & 0x81U) == 0x81U) ||
	    ((io->pia1_cra & 0x48U) == 0x48U) ||
	    ((io->pia1_crb & 0x81U) == 0x81U) ||
	    ((io->pia1_crb & 0x48U) == 0x48U)) {
		irq = 1U;
	}

	if ((io->via_ifr & io->via_ier & 0x7FU) != 0U) {
		io->via_ifr |= 0x80U;
		irq = 1U;
	} else {
		io->via_ifr &= (u8)~0x80U;
	}

	emu->irq_signal = irq;
}

static void PetIoSetKeyrows(PetEmu* emu)
{
	PetIo* io;
	u8 row_index;

	io = &emu->io;
	row_index = (u8)(io->pia1_pa_out & 0x0FU);
	if (row_index < 10U) {
		io->pia1_pb_in = emu->keyrows[row_index];
	}
}

static void PetIoSync(PetEmu* emu, u8 sig)
{
	PetIo* io;

	io = &emu->io;
	if (sig != io->pia1_cb1) {
		if ((((io->pia1_crb & 0x02U) != 0U) && (sig != 0U)) ||
		    (((io->pia1_crb & 0x02U) == 0U) && (sig == 0U))) {
			io->pia1_crb |= 0x80U;
			if ((io->pia1_crb & 0x01U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		io->pia1_cb1 = sig;
	}

	if (sig != 0U) {
		io->via_drb_in |= 0x20U;
	} else {
		io->via_drb_in &= (u8)~0x20U;
	}
}

static void PetIoReset(PetEmu* emu)
{
	PetIo* io;
	u8 i;

	io = &emu->io;
	for (i = 0U; i < 10U; i++) {
		emu->keyrows[i] = 0xFFU;
	}

	io->pia1_pa_in = 0xF0U;
	io->pia1_pa_out = 0U;
	io->pia1_ddra = 0U;
	io->pia1_cra = 0U;
	io->pia1_pb_in = 0xFFU;
	io->pia1_pb_out = 0U;
	io->pia1_ddrb = 0U;
	io->pia1_crb = 0U;
	io->pia1_ca2 = 0U;
	io->pia1_cb1 = 0U;

	io->pia2_pa_in = 0xFFU;
	io->pia2_pa_out = 0U;
	io->pia2_ddra = 0U;
	io->pia2_cra = 0U;
	io->pia2_pb_in = 0xFFU;
	io->pia2_pb_out = 0U;
	io->pia2_ddrb = 0U;
	io->pia2_crb = 0U;

	io->via_drb_in = 0xC1U;
	io->via_drb_out = 0U;
	io->via_dra_in = 0xFFU;
	io->via_dra_out = 0U;
	io->via_ddrb = 0U;
	io->via_ddra = 0U;
	io->via_t1cl = 0xFFU;
	io->via_t1ch = 0xFFU;
	io->via_t1_1shot = 0U;
	io->via_t1ll = 0xFFU;
	io->via_t1lh = 0xFFU;
	io->via_t2cl = 0xFFU;
	io->via_t2ch = 0xFFU;
	io->via_t2_1shot = 0U;
	io->via_t2ll = 0xFFU;
	io->via_sr = 0U;
	io->via_acr = 0U;
	io->via_pcr = 0U;
	io->via_ifr = 0U;
	io->via_ier = 0x80U;
	io->video_cycle = 0U;

	emu->video_blank = 0U;
	emu->key_pending = 0U;
	emu->key_release_cycle = 0U;
	emu->io_pending_cycles = 0U;
	emu->io_event_countdown = 0U;
	PetIoSetKeyrows(emu);
	PetIoUpdateIrq(emu);
}

static void PetIoAdvance(PetEmu* emu, u16 cycles);
static void PetIoFlushPending(PetEmu* emu);
static void PetIoRefreshEvent(PetEmu* emu);

static u8 PetIoRead(PetEmu* emu, u16 addr)
{
	PetIo* io;
	u8 value;

	io = &emu->io;
	value = 0U;

	switch (addr) {
	case PET_PIA1_PA:
		if ((io->pia1_cra & 0x04U) != 0U) {
			if ((io->pia1_cra & 0xC0U) != 0U) {
				io->pia1_cra &= 0x3FU;
				PetIoUpdateIrq(emu);
			}
			io->pia1_pa_in |= 0x40U;
			value = (u8)((io->pia1_pa_in & (u8)~io->pia1_ddra) |
				(io->pia1_pa_out & io->pia1_ddra));
		} else {
			value = io->pia1_ddra;
		}
		break;
	case PET_PIA1_CRA:
		value = io->pia1_cra;
		break;
	case PET_PIA1_PB:
		if ((io->pia1_crb & 0x04U) != 0U) {
			if ((io->pia1_crb & 0xC0U) != 0U) {
				io->pia1_crb &= 0x3FU;
				PetIoUpdateIrq(emu);
			}
			value = (u8)((io->pia1_pb_in & (u8)~io->pia1_ddrb) |
				(io->pia1_pb_out & io->pia1_ddrb));
		} else {
			value = io->pia1_ddrb;
		}
		break;
	case PET_PIA1_CRB:
		value = io->pia1_crb;
		break;

	case PET_PIA2_PA:
		if ((io->pia2_cra & 0x04U) != 0U) {
			if ((io->pia2_cra & 0xC0U) != 0U) {
				io->pia2_cra &= 0x3FU;
				PetIoUpdateIrq(emu);
			}
			if (io->pia2_ddra == 0U) {
				io->pia2_pa_in = 0xFFU;
			}
			value = (u8)((io->pia2_pa_in & (u8)~io->pia2_ddra) |
				(io->pia2_pa_out & io->pia2_ddra));
		} else {
			value = io->pia2_ddra;
		}
		break;
	case PET_PIA2_CRA:
		value = io->pia2_cra;
		break;
	case PET_PIA2_PB:
		if ((io->pia2_crb & 0x04U) != 0U) {
			if ((io->pia2_crb & 0xC0U) != 0U) {
				io->pia2_crb &= 0x3FU;
				PetIoUpdateIrq(emu);
			}
			value = (u8)((io->pia2_pb_in & (u8)~io->pia2_ddrb) |
				(io->pia2_pb_out & io->pia2_ddrb));
		} else {
			value = io->pia2_ddrb;
		}
		break;
	case PET_PIA2_CRB:
		io->pia2_crb &= 0x7FU;
		value = io->pia2_crb;
		break;

	case PET_VIA_DRB:
		if ((io->via_pcr & 0xA0U) != 0x20U) {
			if ((io->via_ifr & 0x08U) != 0U) {
				io->via_ifr &= (u8)~0x08U;
				if ((io->via_ier & 0x08U) != 0U) {
					PetIoUpdateIrq(emu);
				}
			}
		}
		if ((io->via_ifr & 0x10U) != 0U) {
			io->via_ifr &= (u8)~0x10U;
			if ((io->via_ier & 0x10U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		io->via_drb_in |= 0xC1U;
		value = (u8)((io->via_drb_in & (u8)~io->via_ddrb) |
			(io->via_drb_out & io->via_ddrb));
		break;
	case PET_VIA_DRA:
		if ((io->via_pcr & 0x0AU) != 0x02U) {
			if ((io->via_ifr & 0x01U) != 0U) {
				io->via_ifr &= (u8)~0x01U;
				if ((io->via_ier & 0x01U) != 0U) {
					PetIoUpdateIrq(emu);
				}
			}
		}
		if ((io->via_ifr & 0x02U) != 0U) {
			io->via_ifr &= (u8)~0x02U;
			if ((io->via_ier & 0x02U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		value = (u8)((io->via_dra_in & (u8)~io->via_ddra) |
			(io->via_dra_out & io->via_ddra));
		break;
	case PET_VIA_DDRB:
		value = io->via_ddrb;
		break;
	case PET_VIA_DDRA:
		value = io->via_ddra;
		break;
	case PET_VIA_T1CL:
		if ((io->via_ifr & 0x40U) != 0U) {
			io->via_ifr &= (u8)~0x40U;
			if ((io->via_ier & 0x40U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		value = io->via_t1cl;
		break;
	case PET_VIA_T1CH:
		value = io->via_t1ch;
		break;
	case PET_VIA_T1LL:
		value = io->via_t1ll;
		break;
	case PET_VIA_T1LH:
		value = io->via_t1lh;
		break;
	case PET_VIA_T2CL:
		if ((io->via_ifr & 0x20U) != 0U) {
			io->via_ifr &= (u8)~0x20U;
			if ((io->via_ier & 0x20U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		value = io->via_t2cl;
		break;
	case PET_VIA_T2CH:
		value = io->via_t2ch;
		break;
	case PET_VIA_SR:
		if ((io->via_ifr & 0x04U) != 0U) {
			io->via_ifr &= (u8)~0x04U;
			if ((io->via_ier & 0x04U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		value = io->via_sr;
		break;
	case PET_VIA_ACR:
		value = io->via_acr;
		break;
	case PET_VIA_PCR:
		value = io->via_pcr;
		break;
	case PET_VIA_IFR:
		value = io->via_ifr;
		break;
	case PET_VIA_IER:
		value = io->via_ier;
		break;
	case PET_VIA_ANH:
		value = (u8)((io->via_dra_in & (u8)~io->via_ddra) |
			(io->via_dra_out & io->via_ddra));
		break;
	default:
		value = 0xFFU;
		break;
	}

	return value;
}

static void PetIoWrite(PetEmu* emu, u16 addr, u8 d8)
{
	PetIo* io;
	u8 old_pcr;

	io = &emu->io;

	switch (addr) {
	case PET_PIA1_PA:
		if ((io->pia1_cra & 0x04U) != 0U) {
			io->pia1_pa_out = d8;
			PetIoSetKeyrows(emu);
		} else {
			io->pia1_ddra = d8;
		}
		break;
	case PET_PIA1_CRA:
		io->pia1_cra = (u8)((io->pia1_cra & 0xC0U) | (d8 & 0x3FU));
		if (((io->pia1_cra & 0x38U) == 0x38U) && (io->pia1_ca2 == 0U)) {
			io->pia1_ca2 = 1U;
			emu->video_blank = 0U;
		} else if (((io->pia1_cra & 0x38U) == 0x30U) && (io->pia1_ca2 != 0U)) {
			io->pia1_ca2 = 0U;
			emu->video_blank = 1U;
		}
		break;
	case PET_PIA1_PB:
		if ((io->pia1_crb & 0x04U) != 0U) {
			io->pia1_pb_out = d8;
		} else {
			io->pia1_ddrb = d8;
		}
		break;
	case PET_PIA1_CRB:
		io->pia1_crb = (u8)((io->pia1_crb & 0xC0U) | (d8 & 0x3FU));
		break;

	case PET_PIA2_PA:
		if ((io->pia2_cra & 0x04U) != 0U) {
			io->pia2_pa_out = d8;
		} else {
			io->pia2_ddra = d8;
		}
		break;
	case PET_PIA2_CRA:
		io->pia2_cra = (u8)((io->pia2_cra & 0xC0U) | (d8 & 0x3FU));
		break;
	case PET_PIA2_PB:
		if ((io->pia2_crb & 0x04U) != 0U) {
			io->pia2_pb_out = d8;
		} else {
			io->pia2_ddrb = d8;
		}
		break;
	case PET_PIA2_CRB:
		io->pia2_crb = (u8)((io->pia2_crb & 0xC0U) | (d8 & 0x3FU));
		break;

	case PET_VIA_DRB:
		if ((io->via_pcr & 0xA0U) != 0x20U) {
			if ((io->via_ifr & 0x08U) != 0U) {
				io->via_ifr &= (u8)~0x08U;
				if ((io->via_ier & 0x08U) != 0U) {
					PetIoUpdateIrq(emu);
				}
			}
		}
		if ((io->via_ifr & 0x10U) != 0U) {
			io->via_ifr &= (u8)~0x10U;
			if ((io->via_ier & 0x10U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		io->via_drb_out = d8;
		break;
	case PET_VIA_DRA:
		if ((io->via_pcr & 0x0AU) != 0x02U) {
			if ((io->via_ifr & 0x01U) != 0U) {
				io->via_ifr &= (u8)~0x01U;
				if ((io->via_ier & 0x01U) != 0U) {
					PetIoUpdateIrq(emu);
				}
			}
		}
		if ((io->via_ifr & 0x02U) != 0U) {
			io->via_ifr &= (u8)~0x02U;
			if ((io->via_ier & 0x02U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		io->via_dra_out = d8;
		break;
	case PET_VIA_DDRB:
		io->via_ddrb = d8;
		break;
	case PET_VIA_DDRA:
		io->via_ddra = d8;
		break;
	case PET_VIA_T1CL:
		io->via_t1ll = d8;
		break;
	case PET_VIA_T1CH:
		if ((io->via_ifr & 0x40U) != 0U) {
			io->via_ifr &= (u8)~0x40U;
			if ((io->via_ier & 0x40U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		io->via_t1lh = d8;
		io->via_t1ch = d8;
		io->via_t1_1shot = 1U;
		io->via_t1cl = io->via_t1ll;
		break;
	case PET_VIA_T1LL:
		io->via_t1ll = d8;
		break;
	case PET_VIA_T1LH:
		if ((io->via_ifr & 0x40U) != 0U) {
			io->via_ifr &= (u8)~0x40U;
			if ((io->via_ier & 0x40U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		io->via_t1lh = d8;
		break;
	case PET_VIA_T2CL:
		io->via_t2ll = d8;
		break;
	case PET_VIA_T2CH:
		if ((io->via_ifr & 0x20U) != 0U) {
			io->via_ifr &= (u8)~0x20U;
			if ((io->via_ier & 0x20U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		if ((io->via_acr & 0x20U) == 0U) {
			io->via_t2_1shot = 1U;
		}
		io->via_t2cl = io->via_t2ll;
		io->via_t2ch = d8;
		break;
	case PET_VIA_SR:
		if ((io->via_ifr & 0x04U) != 0U) {
			io->via_ifr &= (u8)~0x04U;
			if ((io->via_ier & 0x04U) != 0U) {
				PetIoUpdateIrq(emu);
			}
		}
		io->via_sr = d8;
		break;
	case PET_VIA_ACR:
		io->via_acr = d8;
		break;
	case PET_VIA_PCR:
		old_pcr = io->via_pcr;
		io->via_pcr = d8;
		if (((old_pcr & 0x0CU) == 0x0CU) && ((d8 & 0x0CU) == 0x0CU) &&
		    (((old_pcr ^ d8) & 0x02U) != 0U)) {
			if ((d8 & 0x02U) != 0U) {
				PetEmuSetCharset(emu, PET_CHARSET_2);
			} else {
				PetEmuSetCharset(emu, PET_CHARSET_1);
			}
		}
		break;
	case PET_VIA_IFR:
		io->via_ifr &= (u8)~(d8 & 0x7FU);
		PetIoUpdateIrq(emu);
		break;
	case PET_VIA_IER:
		if ((d8 & 0x80U) != 0U) {
			io->via_ier |= d8;
		} else {
			io->via_ier &= (u8)~d8;
		}
		PetIoUpdateIrq(emu);
		break;
	case PET_VIA_ANH:
		io->via_dra_out = d8;
		break;
	default:
		break;
	}
}

static void PetIoAdvance(PetEmu* emu, u16 cycles)
{
	PetIo* io;
	u16 count;
	u16 video_next;
	u16 remain;
	u16 latch;
	u32 period;

	if (cycles == 0U) {
		return;
	}

	io = &emu->io;

	/*
	 * Advance the PET devices arithmetically. The original code executed the
	 * full VIA/video body once per emulated 6502 cycle; this produces the same
	 * instruction-boundary state without paying that inner-loop cost.
	 */
	video_next = (u16)(io->video_cycle + cycles);
	if ((io->video_cycle < 5000U) && (video_next >= 5000U)) {
		PetIoSync(emu, 0U);
	}
	if (video_next >= PET_CYCLES_PER_VBLANK) {
		PetIoSync(emu, 1U);
		video_next = (u16)(video_next - PET_CYCLES_PER_VBLANK);
	}
	io->video_cycle = video_next;

	count = (u16)io->via_t1cl | ((u16)io->via_t1ch << 8);
	if (cycles <= count) {
		count = (u16)(count - cycles);
	} else {
		remain = (u16)(cycles - (count + 1U));

		if ((io->via_acr & 0x40U) != 0U) {
			/* Continuous T1 reloads on every underflow. One event is enough to
			 * establish IFR/IRQ; fold any additional periods arithmetically. */
			latch = (u16)io->via_t1ll | ((u16)io->via_t1lh << 8);
			io->via_t1_1shot = 1U;
			period = (u32)latch + 1UL;
			if ((u32)remain >= period) {
				remain = (u16)((u32)remain % period);
			}
			count = (u16)(latch - remain);
		} else {
			count = (u16)(0xFFFFU - remain);
		}

		if (io->via_t1_1shot != 0U) {
			io->via_ifr |= 0x40U;
			if ((io->via_ier & 0x40U) != 0U) {
				PetIoUpdateIrq(emu);
			}
			io->via_t1_1shot = 0U;
		}
	}
	io->via_t1cl = (u8)count;
	io->via_t1ch = (u8)(count >> 8);

	if ((io->via_acr & 0x20U) == 0U) {
		count = (u16)io->via_t2cl | ((u16)io->via_t2ch << 8);
		if (cycles <= count) {
			count = (u16)(count - cycles);
		} else {
			remain = (u16)(cycles - (count + 1U));
			count = (u16)(0xFFFFU - remain);
			if (io->via_t2_1shot != 0U) {
				io->via_ifr |= 0x20U;
				if ((io->via_ier & 0x20U) != 0U) {
					PetIoUpdateIrq(emu);
				}
				io->via_t2_1shot = 0U;
			}
		}
		io->via_t2cl = (u8)count;
		io->via_t2ch = (u8)(count >> 8);
	}

	if ((emu->key_pending != 0U) && (emu->cpu->cycles >= emu->key_release_cycle)) {
		PetKeyboardReleaseAll(emu);
	}
}

static u16 PetIoCyclesToEvent(PetEmu* emu)
{
	PetIo* io;
	u16 delta;
	u16 count;
	u32 key_delta;

	io = &emu->io;
	if (io->video_cycle < 5000U) {
		delta = (u16)(5000U - io->video_cycle);
	} else {
		delta = (u16)(PET_CYCLES_PER_VBLANK - io->video_cycle);
	}

	/* Only interrupt-producing timer edges need to stop a straight-line CPU
	 * run. Timer reads/writes explicitly flush pending cycles before access. */
	if (((io->via_ier & 0x40U) != 0U) &&
	    (((io->via_acr & 0x40U) != 0U) || (io->via_t1_1shot != 0U))) {
		count = (u16)io->via_t1cl | ((u16)io->via_t1ch << 8);
		if (count < delta) {
			delta = (u16)(count + 1U);
		}
	}

	if (((io->via_acr & 0x20U) == 0U) &&
	    ((io->via_ier & 0x20U) != 0U) &&
	    (io->via_t2_1shot != 0U)) {
		count = (u16)io->via_t2cl | ((u16)io->via_t2ch << 8);
		if (count < delta) {
			delta = (u16)(count + 1U);
		}
	}

	if (emu->key_pending != 0U) {
		if (emu->key_release_cycle <= emu->cpu->cycles) {
			return 1U;
		}
		key_delta = emu->key_release_cycle - emu->cpu->cycles;
		if ((key_delta != 0UL) && (key_delta < delta)) {
			delta = (u16)key_delta;
		}
	}

	return (delta == 0U) ? 1U : delta;
}

static void PetIoRefreshEvent(PetEmu* emu)
{
	emu->io_event_countdown = PetIoCyclesToEvent(emu);
}

static void PetIoFlushPending(PetEmu* emu)
{
	if (emu->io_pending_cycles != 0U) {
		u16 elapsed = emu->io_pending_cycles;

		PetIoAdvance(emu, elapsed);
		/*
		 * cpu->cycles is deliberately committed only at synchronization
		 * points. The instruction hot path carries elapsed PET time in the
		 * 16-bit pending/event budgets instead of doing a 32-bit SRAM
		 * read/add/write after every 6502 instruction.
		 */
		emu->cpu->cycles += elapsed;
		emu->io_pending_cycles = 0U;
	}
	PetIoRefreshEvent(emu);
}

static u8 PetReadRomByte(PetEmu* emu, u16 addr)
{
	u16 offset;

	if (addr >= PET_IO_ADDR + PET_IO_SIZE) {
		offset = (u16)(addr - PET_ROM_ADDR - PET_IO_SIZE);
	} else {
		offset = (u16)(addr - PET_ROM_ADDR);
	}

	if (offset >= PET_ROM_SIZE) {
		return 0x55U;
	}

	return pgm_read_byte(&emu->rom_image[offset]);
}
#endif /* PET_COPROC == 0 (local PIA/VIA & ROM read) */

static void PetVideoApplyBlank(u8 blank)
{
	/*
	 * Do not clear vram here. In this build vram[] is both the PET
	 * $8000 screen RAM image and the video mode's live tile map. The PET ROM
	 * can blank the display through PIA CA2, but that must not destroy the
	 * emulated screen contents. Hide text by folding foreground color 1 into
	 * background color 0, then restore it when video is enabled again.
	 */
	palette[0] = 0x00U;
	palette[1] = (blank != 0U) ? 0x00U : 0xFFU;
	palette[2] = 0x00U;
	palette[3] = 0x00U;
}


void PetEmuSetRamSize(PetEmu* emu, u16 ram_size)
{
	if (ram_size > PET_MAX_RAM_SIZE) {
		ram_size = PET_MAX_RAM_SIZE;
	}

	emu->ram_size = ram_size;
}

void PetEmuSetRom(PetEmu* emu, u8 rom_version)
{
	emu->rom_version = rom_version;
	emu->rom_image = PetGetRomImage(rom_version);
}

void PetEmuSetCharset(PetEmu* emu, u8 charset_id)
{
	emu->charset_id = charset_id;
}

void PetEmuInit(PetEmu* emu, PetCpu* cpu, u16 ram_size, u8 rom_version, u8 charset_id)
{
	u8 i;
	emu->cpu = cpu;
	emu->border_color = 0U;
	emu->irq_signal = 0U;
	emu->nmi_signal = 0U;
	emu->video_blank = 0U;
	emu->key_pending = 0U;
	emu->key_release_cycle = 0U;
	emu->next_video_cycle = PET_CYCLES_PER_VBLANK;
	for (i = 0U; i < 10U; i++) {
		emu->keyrows[i] = 0xFFU;
	}
	PetEmuSetRamSize(emu, ram_size);
	PetEmuSetRom(emu, rom_version);
	PetEmuSetCharset(emu, charset_id);
	emu->spiram_bank_count = g_pet_spiram_banks;
	emu->storage_ready = g_pet_spiram_ready;

	PetScreenClear();

	palette[0] = 0x00U;
	palette[1] = 0xFFU;
	palette[2] = 0x00U;
	palette[3] = 0x00U;
	SetBorderColor(0U);

#if (PET_COPROC != 0)
	cpu->emu = emu;
	cpu->jammed = 0U;
	cpu->cycles = 0UL;
	cpu->pc = 0U;
	(void)PetCoprocInit(emu);
#else
	PetCacheInvalidateAll(emu);
	PetMainRamClear(emu);
	PetCpuInit(cpu, emu);
	PetIoReset(emu);
	PetCpuReset(cpu);
#endif
}

void PetEmuReset(PetEmu* emu)
{
	u8 i;
	emu->irq_signal = 0U;
	emu->nmi_signal = 0U;
	emu->video_blank = 0U;
	emu->key_pending = 0U;
	emu->next_video_cycle = PET_CYCLES_PER_VBLANK;
	for (i = 0U; i < 10U; i++) {
		emu->keyrows[i] = 0xFFU;
	}

	PetScreenClear();
#if (PET_COPROC != 0)
	emu->cpu->jammed = 0U;
	emu->cpu->cycles = 0UL;
	(void)PetCoprocResetPet(emu);
#else
	PetCacheInvalidateAll(emu);
	PetMainRamClear(emu);
	PetIoReset(emu);
	PetCpuReset(emu->cpu);
#endif
}

u8 PetRead(PetEmu* emu, u16 addr)
{
#if (PET_COPROC != 0)
	(void)emu;
	return PetCoprocReadByte(addr);
#else
	if (addr < emu->ram_size) {
		return PetMainRamRead(emu, addr);
	}

	if ((addr >= PET_ROM_ADDR) && (addr < PET_IO_ADDR)) {
		return PetReadRomByte(emu, addr);
	}

	if (addr >= (PET_IO_ADDR + PET_IO_SIZE)) {
		return PetReadRomByte(emu, addr);
	}

	if ((addr >= PET_VIDRAM_ADDR) && (addr < (PET_VIDRAM_ADDR + PET_VIDRAM_SIZE))) {
		return vram[(u16)(addr - PET_VIDRAM_ADDR)];
	}

	if ((addr >= PET_IO_ADDR) && (addr < (PET_IO_ADDR + PET_IO_SIZE))) {
		u8 value;

		PetIoFlushPending(emu);
		value = PetIoRead(emu, (u16)(addr - PET_IO_ADDR));
		PetIoRefreshEvent(emu);
		return value;
	}

	return 0x55U;
#endif
}

void PetWrite(PetEmu* emu, u16 addr, u8 value)
{
#if (PET_COPROC != 0)
	(void)emu;
	PetCoprocWriteByte(addr, value);
#else
	u16 offset;

	if (addr < emu->ram_size) {
		PetMainRamWrite(emu, addr, value);
		return;
	}

	if ((addr >= PET_VIDRAM_ADDR) && (addr < (PET_VIDRAM_ADDR + PET_VIDRAM_SIZE))) {
		offset = (u16)(addr - PET_VIDRAM_ADDR);
		vram[offset] = value;
		return;
	}

	if ((addr >= PET_IO_ADDR) && (addr < (PET_IO_ADDR + PET_IO_SIZE))) {
		PetIoFlushPending(emu);
		PetIoWrite(emu, (u16)(addr - PET_IO_ADDR), value);
		PetIoRefreshEvent(emu);
	}
#endif
}

static void PetWriteWord(PetEmu* emu, u16 addr, u16 value)
{
	PetWrite(emu, addr, (u8)(value & 0xFFU));
	PetWrite(emu, (u16)(addr + 1U), (u8)(value >> 8));
}

void PetSetBasicPointers(PetEmu* emu, u16 txttab, u16 vartab)
{
	u16 zp;

	if (emu->rom_version == PET_ROM_VERSION_1) {
		zp = 0x007AU;
	} else {
		zp = 0x0028U;
	}

	PetWriteWord(emu, zp + 0U, txttab);
	PetWriteWord(emu, zp + 2U, vartab);
	PetWriteWord(emu, zp + 4U, vartab);
	PetWriteWord(emu, zp + 6U, vartab);
}

void PetLoadPrg(PetEmu* emu, const u8* data, u16 len)
{
	u16 addr;
	u16 i;

	if (len < 2U) {
		return;
	}

	addr = (u16)data[0] | ((u16)data[1] << 8);

	for (i = 2U; i < len; i++) {
		PetWrite(emu, addr, data[i]);
		addr++;
	}
}

void PetLoadPrgBasicAware(PetEmu* emu, const u8* data, u16 len)
{
	u16 addr;
	u16 end_addr;

	if (len < 2U) {
		return;
	}

	addr = (u16)data[0] | ((u16)data[1] << 8);
	PetLoadPrg(emu, data, len);
	end_addr = (u16)(addr + (len - 2U));

	if ((addr >= 0x0400U) && (addr < 0x8000U)) {
		PetSetBasicPointers(emu, addr, end_addr);
	}
}

void PetKeyboardReleaseAll(PetEmu* emu)
{
	u8 i;

	for (i = 0U; i < 10U; i++) {
		emu->keyrows[i] = 0xFFU;
	}

	emu->key_pending = 0U;
#if (PET_COPROC != 0)
	PetCoprocMarkKeyrowsDirty();
#else
	PetIoSetKeyrows(emu);
#endif
}

void PetKeyboardPress(PetEmu* emu, u8 col, u8 row, u8 shift)
{
	u8 idx;
	u8 bit;

	PetKeyboardReleaseAll(emu);

	idx = (u8)(row * 2U);
	bit = (u8)(1U << (col >> 1));
	if ((col & 1U) != 0U) {
		idx++;
	}
	if (idx < 10U) {
		emu->keyrows[idx] &= (u8)~bit;
	}

	if (shift != 0U) {
		emu->keyrows[8] = (u8)((emu->keyrows[8] | 0x20U) & 0xFEU);
	} else {
		emu->keyrows[8] |= 0x21U;
	}

	if ((row == 4U) && (col == 5U)) {
		emu->keyrows[8] &= 0xF7U;
	} else if ((row == 4U) && (col == 6U)) {
		emu->keyrows[9] &= 0xFBU;
	} else if ((row == 2U) && (col == 10U)) {
		emu->keyrows[6] &= 0xDFU;
	} else if ((row == 3U) && (col == 10U)) {
		emu->keyrows[4] &= 0xDFU;
	}

	emu->key_pending = 1U;
	emu->key_pending_col = col;
	emu->key_pending_row = row;
	emu->key_pending_shift = shift;
	emu->key_release_cycle = emu->cpu->cycles + PET_KEY_HOLD_CYCLES;
#if (PET_COPROC != 0)
	PetCoprocMarkKeyrowsDirty();
#else
	PetIoSetKeyrows(emu);
	PetIoRefreshEvent(emu);
#endif
}

void PetKeyboardInjectAscii(PetEmu* emu, u8 ch)
{
	s8 row;
	s8 col;
	u8 shift;

	shift = 0U;
	if ((ch >= 'A') && (ch <= 'Z')) {
		/*
		 * The PET 2001 graphics/chiclet keyboard produces BASIC uppercase
		 * letters from the unshifted alpha keys. A modern keyboard may return
		 * either 'r' or 'R' depending on Shift/Caps Lock, but both should enter
		 * the same PET key for normal BASIC typing. PET Shift remains reserved
		 * for explicit matrix combinations such as cursor-left/up and insert.
		 */
		ch = (u8)(ch + 0x20U);
	}

	if (ch >= 128U) {
		return;
	}

	{
		u8 matrix;

		matrix = pgm_read_byte(&pet_ascii_to_matrix[ch]);
		if (matrix == 0xFFU) {
			return;
		}
		row = (s8)(matrix >> 4);
		col = (s8)(matrix & 0x0FU);
	}

	PetKeyboardPress(emu, (u8)col, (u8)row, shift);
}

void PetKeyboardInjectUzeboxKey(PetEmu* emu, u16 key)
{
	u16 raw;

	raw = (u16)(key & 0x01FFU);
	if ((key & PET_KEY_FLAG_EXT) != 0U) {
		switch (raw & 0xFFU) {
		case 0x6BU:	/* left */
			PetKeyboardPress(emu, 14U, 0U, 1U);
			break;
		case 0x74U:	/* right */
			PetKeyboardPress(emu, 14U, 0U, 0U);
			break;
		case 0x75U:	/* up */
			PetKeyboardPress(emu, 13U, 0U, 1U);
			break;
		case 0x72U:	/* down */
			PetKeyboardPress(emu, 13U, 0U, 0U);
			break;
		case 0x6CU:	/* home */
			PetKeyboardPress(emu, 12U, 0U, 0U);
			break;
		case 0x70U:	/* insert */
			PetKeyboardPress(emu, 15U, 0U, 1U);
			break;
		case 0x71U:	/* delete */
			PetKeyboardPress(emu, 15U, 0U, 0U);
			break;
		default:
			break;
		}
		return;
	}

	switch ((u8)raw) {
	case PET_KB_BCKSP:
	case PET_KB_DEL:
		PetKeyboardPress(emu, 15U, 0U, 0U);
		break;
	case PET_KB_INS:
		PetKeyboardPress(emu, 15U, 0U, 1U);
		break;
	case PET_KB_TAB:
		PetKeyboardPress(emu, 10U, 1U, 0U);
		break;
	case PET_KB_ENTER:
		PetKeyboardPress(emu, 10U, 2U, 0U);
		break;
	case PET_KB_ESC:
		PetKeyboardPress(emu, 9U, 0U, 0U);
		break;
	case PET_KB_HOME:
		PetKeyboardPress(emu, 12U, 0U, 0U);
		break;
	case PET_KB_LEFT:
		PetKeyboardPress(emu, 14U, 0U, 1U);
		break;
	case PET_KB_RIGHT:
		PetKeyboardPress(emu, 14U, 0U, 0U);
		break;
	case PET_KB_UP:
		PetKeyboardPress(emu, 13U, 0U, 1U);
		break;
	case PET_KB_DOWN:
		PetKeyboardPress(emu, 13U, 0U, 0U);
		break;
	case 128U:
	case 129U:
	case 130U:
	case 131U:
	case 132U:
	case 133U:
	case 134U:
	case 135U:
	case 136U:
	case 137U:
		break;
	default:
		PetKeyboardInjectAscii(emu, (u8)raw);
		break;
	}
}

void PetEmuSyncVideo(PetEmu* emu, u8 force_full)
{
	(void)force_full;

	PetVideoApplyBlank(emu->video_blank);
}

#if (PET_COPROC == 0)
#if (PET_CPU_IDLE_SKIP != 0)
/*
 * ROM-2 waits for a keyboard character at $E29D with:
 *   LDA $9E / STA $A7 / BEQ $E29D
 * When $9E is zero this is a side-effect-free 9-cycle polling loop apart from
 * repeatedly storing the same zero in ordinary RAM.  Device state cannot alter
 * $9E inside a straight CPU slice; keyboard scanning occurs at the next PET
 * hardware event.  Fold complete iterations while preserving the exact final
 * CPU/RAM state and exact number of elapsed PET cycles.
 */
static u16 PetCpuTryRom2IdleSkip(PetEmu* emu, u16 limit)
{
	u16 loops;
	u16 cycles;

	if ((emu->rom_version != PET_ROM_VERSION_2) ||
	    (emu->cpu->pc != PET_ROM2_IDLE_PC) ||
	    (emu->fast_ram[PET_ROM2_IDLE_KEY_ZP] != 0U) ||
	    (limit < PET_ROM2_IDLE_LOOP_CYCLES) ||
	    (emu->nmi_signal != 0U) ||
	    ((emu->irq_signal != 0U) && ((emu->cpu->p & P_I) == 0U))) {
		return 0U;
	}

	loops = (u16)(limit / PET_ROM2_IDLE_LOOP_CYCLES);
	cycles = (u16)(loops * PET_ROM2_IDLE_LOOP_CYCLES);

	emu->cpu->a = 0U;
	emu->cpu->p = (u8)((emu->cpu->p & (u8)~(P_N | P_Z)) | P_Z | P_1);
	emu->fast_ram[PET_ROM2_IDLE_COPY_ZP] = 0U;
	/* A taken BEQ returns to the first byte after every complete iteration. */
	emu->cpu->pc = PET_ROM2_IDLE_PC;
	return cycles;
}
#endif

#if (PET_CPU_ASM != 0) && defined(__AVR__)
static u8 PetCpuAsmEligible(const PetEmu* emu)
{
	u16 pc;

	/* Do not enter a burst with an already asserted interrupt line. This also
	 * avoids extending an IRQ across a CLI/PLP/RTI executed inside the burst. */
	if ((emu->cpu->jammed != 0U) || (emu->nmi_signal != 0U) ||
	    (emu->irq_signal != 0U)) {
		return 0U;
	}
	/* The AVR fast core's external-RAM data path is specialized for the normal
	 * SPI-backed 32K PET.  Keep the complete C decoder for the 1K fallback or
	 * deliberately smaller RAM configurations. */
	if ((emu->ram_size != PET_MAX_RAM_SIZE) ||
	    (emu->rom_version != PET_ROM_VERSION_2)) {
		return 0U;
	}
	pc = emu->cpu->pc;
	return (u8)(((pc >= PET_FAST_RAM_SIZE) && (pc < PET_MAX_RAM_SIZE)) ||
		((pc >= 0xC000U) && (pc < PET_IO_ADDR)) ||
		(pc >= (PET_IO_ADDR + PET_IO_SIZE)));
}
#endif

#if (PET_RUNTIME_D64_TRAP != 0)
static u8 PetTryRuntimeLoadTrap(PetEmu* emu)
{
	u8 lo;
	u8 hi;

	if ((emu->rom_version != PET_ROM_VERSION_2) ||
	    (emu->cpu->pc != PET_ROM2_LOAD_SUBROUTINE)) {
		return 0U;
	}
	PetIoFlushPending(emu);
	if (PetPlatformRom2LoadTrap(emu) == 0U) {
		return 0U;
	}
	lo = PetCpuPull(emu->cpu);
	hi = PetCpuPull(emu->cpu);
	emu->cpu->pc = (u16)(((u16)hi << 8) | lo);
	emu->cpu->pc++;
	emu->cpu->p &= (u8)~P_C;
	return 1U;
}
#endif

void PetEmuRunUntilEvent(PetEmu* emu)
{
	u16 frame_remaining;
	u8 step_cycles;
#if (PET_CPU_IDLE_SKIP != 0)
	u16 idle_limit;
	u16 idle_cycles;
#endif
#if (PET_CPU_ASM != 0) && defined(__AVR__)
	u8 asm_budget;
	u8 asm_left;
	u8 asm_cycles;
#endif

	if (emu->io_event_countdown == 0U) {
		PetIoRefreshEvent(emu);
	}

	if (emu->cpu->cycles >= emu->next_video_cycle) {
		PetIoFlushPending(emu);
		return;
	}

	/* A PET frame is only 16667 cycles, so the frame deadline fits in 16 bits.
	 * Keep this countdown local: on AVR gcc can hold it in registers instead of
	 * comparing/updating the 32-bit absolute cycle counter on every opcode. */
	frame_remaining = (u16)(emu->next_video_cycle - emu->cpu->cycles);

	while (frame_remaining != 0U) {
#if (PET_RUNTIME_D64_TRAP != 0)
		if (PetTryRuntimeLoadTrap(emu) != 0U) {
			step_cycles = 6U;
			emu->io_pending_cycles = (u16)(emu->io_pending_cycles + step_cycles);
			if ((u16)step_cycles >= frame_remaining) {
				frame_remaining = 0U;
			} else {
				frame_remaining = (u16)(frame_remaining - step_cycles);
			}
			if ((u16)step_cycles >= emu->io_event_countdown) {
				PetIoFlushPending(emu);
			} else {
				emu->io_event_countdown = (u16)(emu->io_event_countdown - step_cycles);
			}
			continue;
		}
#endif
#if (PET_FAST_COLD_START != 0)
		/* ROM-2's $55/$AA RAM probe runs from $E165-$E172 and only
		 * determines the first non-RAM address. The emulator already owns
		 * that decode, so present the same discovered top-of-RAM pointer
		 * and continue at the ROM's normal probe-exit path. This deliberately
		 * skips the elapsed time of the hardware RAM test. */
		if ((emu->rom_version == PET_ROM_VERSION_2) &&
		    (emu->cpu->pc == PET_ROM2_RAMTEST_PC) &&
		    (emu->ram_size >= PET_FAST_RAM_SIZE) &&
		    (emu->ram_size <= PET_MAX_RAM_SIZE)) {
			emu->fast_ram[PET_ROM2_RAMTEST_PTR_LO] = (u8)emu->ram_size;
			emu->fast_ram[PET_ROM2_RAMTEST_PTR_HI] = (u8)(emu->ram_size >> 8);
			emu->cpu->pc = PET_ROM2_RAMTEST_DONE_PC;
			continue;
		}
#endif
#if (PET_CPU_IDLE_SKIP != 0)
		/* Collapse only complete iterations and never cross the next device or
		 * PET-frame deadline.  This is exact idle-loop elimination, not reduced
		 * cycle accounting: all skipped PET cycles are still charged below. */
		idle_limit = (frame_remaining < emu->io_event_countdown) ?
			frame_remaining : emu->io_event_countdown;
		idle_cycles = PetCpuTryRom2IdleSkip(emu, idle_limit);
		if (idle_cycles != 0U) {
			emu->io_pending_cycles = (u16)(emu->io_pending_cycles + idle_cycles);
			frame_remaining = (u16)(frame_remaining - idle_cycles);
			emu->io_event_countdown = (u16)(emu->io_event_countdown - idle_cycles);
			if (emu->io_event_countdown == 0U) {
				PetIoFlushPending(emu);
			}
			continue;
		}
#endif
#if (PET_CPU_ASM != 0) && defined(__AVR__)
		/*
		 * Run the ROM hot set without touching the 32-bit absolute cycle
		 * counter.  The assembly core carries only an 8-bit cycles-to-event
		 * deadline in a register and always leaves at least the final few
		 * cycles for the complete C core, so device events cannot be skipped.
		 */
		if ((frame_remaining >= 8U) &&
		    (emu->io_event_countdown >= 8U) &&
		    (PetCpuAsmEligible(emu) != 0U)) {
			asm_budget = (frame_remaining < emu->io_event_countdown) ?
				(u8)((frame_remaining > 240U) ? 240U : frame_remaining) :
				(u8)((emu->io_event_countdown > 240U) ? 240U : emu->io_event_countdown);
			asm_left = PetCpuRunAsm(emu->cpu, emu, asm_budget);
			asm_cycles = (u8)(asm_budget - asm_left);
			if (asm_cycles != 0U) {
				emu->io_pending_cycles = (u16)(emu->io_pending_cycles + asm_cycles);
				frame_remaining = (u16)(frame_remaining - asm_cycles);
				emu->io_event_countdown = (u16)(emu->io_event_countdown - asm_cycles);
				if (emu->io_event_countdown == 0U) {
					PetIoFlushPending(emu);
				}
				continue;
			}
		}
#endif
		step_cycles = PetCpuStep(emu->cpu);
		emu->io_pending_cycles = (u16)(emu->io_pending_cycles + step_cycles);

		if ((u16)step_cycles >= frame_remaining) {
			frame_remaining = 0U;
		} else {
			frame_remaining = (u16)(frame_remaining - step_cycles);
		}

		if ((u16)step_cycles >= emu->io_event_countdown) {
			PetIoFlushPending(emu);
		} else {
			emu->io_event_countdown = (u16)(emu->io_event_countdown - step_cycles);
		}

		if (emu->cpu->jammed != 0U) {
			break;
		}
	}

	/* Externally visible state at a PET frame boundary must be current. */
	PetIoFlushPending(emu);
}

void PetEmuRunVBlank(PetEmu* emu)
{
	PetEmuRunUntilEvent(emu);
	PetEmuSyncVideo(emu, 0U);
	emu->next_video_cycle += PET_CYCLES_PER_VBLANK;
}
#else
void PetEmuRunUntilEvent(PetEmu* emu)
{
	PetCoprocRunVBlank(emu);
}

void PetEmuRunVBlank(PetEmu* emu)
{
	PetCoprocRunVBlank(emu);
}
#endif /* PET_COPROC == 0 (run loop) */

/* ==========================================================================
 * pet_d64.c
 * ========================================================================== */

#define PET_D64_DIR_TRACK	18U
#define PET_D64_DIR_SECTOR	1U
#define PET_D64_SECTOR_SIZE	256U
#define PET_D64_MAX_TRACK	42U
#define PET_D64_MAX_SECTORS	21U

#define PET_D64_DIRENT_TYPE	0U
#define PET_D64_DIRENT_TRACK	1U
#define PET_D64_DIRENT_SECTOR	2U
#define PET_D64_DIRENT_NAME	3U
#define PET_D64_DIRENT_BLOCKS_L	28U
#define PET_D64_DIRENT_BLOCKS_H	29U

static u8 g_pet_d64_sector_buf[PET_D64_SECTOR_SIZE];
static u8 g_pet_d64_seen[(PET_D64_MAX_TRACK * PET_D64_MAX_SECTORS + 7U) / 8U];

static const u8 pet_d64_track_sectors[PET_D64_MAX_TRACK + 1U] PROGMEM = {
	0,
	21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,
	19,19,19,19,19,19,19,
	18,18,18,18,18,18,
	17,17,17,17,17,17,17,17,17,17,17,17
};

static u32 PetD64GetTrackOffset(u8 track)
{
	u8 t;
	u32 offset;

	if ((track == 0U) || (track > PET_D64_MAX_TRACK)) {
		return 0xFFFFFFFFUL;
	}

	offset = 0UL;
	for (t = 1U; t < track; t++) {
		offset += (u32)pgm_read_byte(&pet_d64_track_sectors[t]) * PET_D64_SECTOR_SIZE;
	}

	return offset;
}

static u8 PetD64ReadBytes(PetD64* d64, u32 offset, u8* dst, u16 len)
{
	if ((d64 == 0) || (d64->read_at == 0) || (dst == 0)) {
		return 0U;
	}
	if (d64->size != 0UL) {
		if ((offset + len) > d64->size) {
			return 0U;
		}
	}

	return d64->read_at(d64->ctx, offset, dst, len);
}

static void PetD64SeenClear(void)
{
	u8 i;

	for (i = 0U; i < (u8)sizeof(g_pet_d64_seen); i++) {
		g_pet_d64_seen[i] = 0U;
	}
}

static u8 PetD64SeenMark(u8 track, u8 sector)
{
	u16 bit_index;
	u8 byte_index;
	u8 bit_mask;

	if ((track == 0U) || (track > PET_D64_MAX_TRACK)) {
		return 0U;
	}
	if (sector >= pgm_read_byte(&pet_d64_track_sectors[track])) {
		return 0U;
	}

	bit_index = (u16)(((u16)(track - 1U) * PET_D64_MAX_SECTORS) + sector);
	byte_index = (u8)(bit_index >> 3);
	bit_mask = (u8)(1U << (bit_index & 7U));
	if ((g_pet_d64_seen[byte_index] & bit_mask) != 0U) {
		return 0U;
	}
	g_pet_d64_seen[byte_index] |= bit_mask;
	return 1U;
}

static u8 PetD64ReadSector(PetD64* d64, u8 track, u8 sector, u8* dst)
{
	u8 sectors;
	u32 offset;

	if ((track == 0U) || (track > PET_D64_MAX_TRACK)) {
		return 0U;
	}

	sectors = pgm_read_byte(&pet_d64_track_sectors[track]);
	if (sector >= sectors) {
		return 0U;
	}

	offset = PetD64GetTrackOffset(track);
	if (offset == 0xFFFFFFFFUL) {
		return 0U;
	}
	offset += (u32)sector * PET_D64_SECTOR_SIZE;

	return PetD64ReadBytes(d64, offset, dst, PET_D64_SECTOR_SIZE);
}

static u8 PetD64NameMatch(const char* a, const char* b)
{
	u8 ca;
	u8 cb;

	for (;;) {
		ca = (u8)*a++;
		cb = (u8)*b++;
		if ((ca >= 'a') && (ca <= 'z')) {
			ca = (u8)(ca - 32);
		}
		if ((cb >= 'a') && (cb <= 'z')) {
			cb = (u8)(cb - 32);
		}
		if (ca != cb) {
			return 0U;
		}
		if (ca == 0U) {
			return 1U;
		}
	}
}

void PetD64Init(PetD64* d64, PetD64ReadAtFn read_at, void* ctx, u32 size)
{
	d64->read_at = read_at;
	d64->ctx = ctx;
	d64->size = size;
}

u8 PetD64ReadDirectoryEntry(PetD64* d64, u8 index, PetD64DirEntry* entry)
{
	u8* sector_buf;
	u8 track;
	u8 sector;
	u8 slot;
	u8 found;
	u16 i;
	u16 offset;
	u8 ch;

	if ((entry == 0) || (d64 == 0)) {
		return 0U;
	}

	sector_buf = g_pet_d64_sector_buf;
	track = PET_D64_DIR_TRACK;
	sector = PET_D64_DIR_SECTOR;
	found = 0U;
	PetD64SeenClear();

	while (track != 0U) {
		if (PetD64SeenMark(track, sector) == 0U) {
			return 0U;
		}
		if (PetD64ReadSector(d64, track, sector, sector_buf) == 0U) {
			return 0U;
		}

		for (slot = 0U; slot < 8U; slot++) {
			offset = 2U + ((u16)slot * 32U);
			if ((sector_buf[offset + PET_D64_DIRENT_TYPE] & 0x07U) != PET_D64_TYPE_PRG) {
				continue;
			}
			if (sector_buf[offset + PET_D64_DIRENT_TRACK] == 0U) {
				continue;
			}
			if (found == index) {
				entry->type = (u8)(sector_buf[offset + PET_D64_DIRENT_TYPE] & 0x07U);
				entry->track = sector_buf[offset + PET_D64_DIRENT_TRACK];
				entry->sector = sector_buf[offset + PET_D64_DIRENT_SECTOR];
				entry->blocks = (u16)sector_buf[offset + PET_D64_DIRENT_BLOCKS_L] |
					((u16)sector_buf[offset + PET_D64_DIRENT_BLOCKS_H] << 8);
				for (i = 0U; i < PET_D64_MAX_NAME; i++) {
					ch = sector_buf[offset + PET_D64_DIRENT_NAME + i];
					if ((ch == 0x00U) || (ch == 0xA0U)) {
						break;
					}
					entry->name[i] = (char)ch;
				}
				entry->name[i] = 0;
				return 1U;
			}
			found++;
		}

		track = sector_buf[0];
		sector = sector_buf[1];
	}

	return 0U;
}

u8 PetD64FindByName(PetD64* d64, const char* name, PetD64DirEntry* entry)
{
	u8 index;
	PetD64DirEntry tmp;

	for (index = 0U; PetD64ReadDirectoryEntry(d64, index, &tmp) != 0U; index++) {
		if (PetD64NameMatch(tmp.name, name) != 0U) {
			*entry = tmp;
			return 1U;
		}
	}

	return 0U;
}

u8 PetD64LoadPrgToEmu(PetD64* d64, const PetD64DirEntry* entry, PetEmu* emu, u8 basic_aware, u16* load_addr_out, u16* end_addr_out)
{
	u8* sector_buf;
	u8 track;
	u8 sector;
	u8 next_track;
	u8 next_sector;
	u16 used;
	u16 load_addr;
	u16 addr;
	u16 end_addr;
	u16 pos;

	if ((entry == 0) || (d64 == 0) || (emu == 0)) {
		return 0U;
	}

	sector_buf = g_pet_d64_sector_buf;
	PetD64SeenClear();

	track = entry->track;
	sector = entry->sector;
	load_addr = 0U;
	addr = 0U;
	end_addr = 0U;

	while (track != 0U) {
		if (PetD64SeenMark(track, sector) == 0U) {
			return 0U;
		}

		if (PetD64ReadSector(d64, track, sector, sector_buf) == 0U) {
			return 0U;
		}

		next_track = sector_buf[0];
		next_sector = sector_buf[1];
		if (next_track == 0U) {
			/*
			 * In a terminal CBM DOS block, byte 1 is the offset of the
			 * final data byte, not an exclusive byte count. Convert it
			 * to the end-exclusive index used by the copy loop below.
			 */
			if (next_sector == 0U) {
				return 0U;
			}
			used = (u16)next_sector + 1U;
		} else {
			used = PET_D64_SECTOR_SIZE;
		}

		pos = 2U;
		if (addr == 0U) {
			if (used < 4U) {
				return 0U;
			}
			addr = (u16)sector_buf[2] | ((u16)sector_buf[3] << 8);
			load_addr = addr;
			pos = 4U;
			if (load_addr_out != 0) {
				*load_addr_out = load_addr;
			}
		}

#if (PET_COPROC != 0)
		if (pos < used) {
			u16 n = (u16)(used - pos);
			PetCoprocWriteBlock(addr, sector_buf + pos, n);
			addr = (u16)(addr + n);
		}
#else
		while (pos < used) {
			PetWrite(emu, addr, sector_buf[pos]);
			addr++;
			pos++;
		}
#endif

		track = next_track;
		sector = next_sector;
	}

	end_addr = addr;
	if (end_addr_out != 0) {
		*end_addr_out = end_addr;
	}

	if ((basic_aware != 0U) && (load_addr >= 0x0400U) && (load_addr < 0x8000U)) {
		PetSetBasicPointers(emu, load_addr, end_addr);
	}

	return 1U;
}

u8 PetD64LoadPrgByIndex(PetD64* d64, u8 index, PetEmu* emu, u8 basic_aware, u16* load_addr_out, u16* end_addr_out)
{
	PetD64DirEntry entry;

	if (PetD64ReadDirectoryEntry(d64, index, &entry) == 0U) {
		return 0U;
	}

	return PetD64LoadPrgToEmu(d64, &entry, emu, basic_aware, load_addr_out, end_addr_out);
}

u8 PetD64LoadFirstPrg(PetD64* d64, PetEmu* emu, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out)
{
	PetD64DirEntry entry;

	if (PetD64ReadDirectoryEntry(d64, 0U, &entry) == 0U) {
		return 0U;
	}
	if (entry_out != 0) {
		*entry_out = entry;
	}

	return PetD64LoadPrgToEmu(d64, &entry, emu, basic_aware, load_addr_out, end_addr_out);
}

#ifdef PET_USE_PFF
u8 PetD64PffOpen(PetD64* d64, PetD64PffSource* src, const char* path)
{
	if (pf_open(path) != FR_OK) {
		return 0U;
	}

	src->path = path;
	src->size = 0UL;
	PetD64Init(d64, PetD64PffReadAt, src, 0UL);

	return 1U;
}

u8 PetD64PffReadAt(void* ctx, u32 offset, u8* dst, u16 len)
{
	UINT br;
	PetD64PffSource* src;

	src = (PetD64PffSource*)ctx;
	(void)src;
	if (pf_lseek(offset) != FR_OK) {
		return 0U;
	}
	if (pf_read(dst, len, &br) != FR_OK) {
		return 0U;
	}
	if (br != len) {
		return 0U;
	}

	return 1U;
}
#endif

