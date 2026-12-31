
#include "mx29.h"
#include "romflash_internal.h"

static unsigned int pp_14 = -1;

static void probe_message(const char *fmt, ...)
{
	va_list va;

	va_start(va, fmt);
	if ( probe_verbose )
	{
		vprintf(fmt, va);
		/* Give UDPTTY time to send the probe message before accessing flash again. */
		DelayThread(10000);
	}
	va_end(va);
}

void _wait(int count)
{
	int wait_tmp;

	for ( wait_tmp = 0; wait_tmp < count; wait_tmp += 1 )
	{
		__asm__ __volatile__("" : "+g"(wait_tmp) : :);
	}
}

#if 0
static int delay_reset()
{
	return 0;
}
#endif

void flash_reset(struct rominfo_item *rii)
{
	CpuDisableIntr();
	switch ( rii->m_write_width )
	{
		case 8:
			*((vu8 *)rii->m_base_address + rii->m_config_offset_1) = 0xF0;
			break;
		case 16:
			*((vu16 *)rii->m_base_address + rii->m_config_offset_1) = 0xF0;
			break;
		default:
			break;
	}
	CpuEnableIntr();
}

void flash_print_percentage(unsigned int in_percentage, unsigned int in_bar_size)
{
	unsigned int bar_size_x2;

	bar_size_x2 = 2 * in_bar_size;
	if ( percentage )
	{
		if ( !in_percentage )
		{
			char *barstr;

			barstr = __builtin_alloca(bar_size_x2 + 1);
			memset(barstr, '.', in_bar_size);
			memset(barstr + in_bar_size, '\b', in_bar_size);
			barstr[bar_size_x2] = 0;
			CpuEnableIntr();
			printf(barstr);
			CpuDisableIntr();
			pp_14 = 0;
		}
		if ( !in_bar_size || !(0x64 / in_bar_size) )
			__builtin_trap();
		if ( pp_14 != in_percentage / (0x64 / in_bar_size) )
		{
			CpuEnableIntr();
			printf("o");
			CpuDisableIntr();
			pp_14 = in_percentage / (0x64 / in_bar_size);
		}
	}
}

static void _byte_write(vu8 *cfg_addr_1, vu8 *cfg_addr_2, vu8 *dst_addr, u8 src_item)
{
	*cfg_addr_1 = 0xF0;
	*cfg_addr_1 = 0xAA;
	*cfg_addr_2 = 0x55;
	*cfg_addr_1 = 0xA0;
	*dst_addr = src_item;
	*((vu32 *)0xBF803100) = ~src_item;
	while ( *dst_addr != src_item )
		_wait(2);
	_wait(2);
}

static void _word_write(vu16 *cfg_addr_1, vu16 *cfg_addr_2, vu16 *dst_addr, u16 src_item)
{
	*cfg_addr_1 = 0xF0;
	*cfg_addr_1 = 0xAA;
	*cfg_addr_2 = 0x55;
	*cfg_addr_1 = 0xA0;
	*dst_addr = src_item;
	*((vu32 *)0xBF803100) = ~src_item;
	while ( *dst_addr != src_item )
		_wait(2);
	_wait(2);
}

static void flash_byte_write(
	vu8 *cfg_addr_1, vu8 *cfg_addr_2, vu8 *dst_addr, const vu8 *dst_addr_end, u8 *src_addr, unsigned int block_size)
{
	vu8 *dst_addr_cur;
	unsigned int progress_at = 0;
	unsigned int progress_step = block_size / 20 + (block_size % 20 != 0);

	if ( !block_size )
		__builtin_trap();
	for ( dst_addr_cur = dst_addr; dst_addr_cur < dst_addr_end; dst_addr_cur += 1, src_addr += 1 )
	{
		if ( percentage && (unsigned int)(dst_addr_cur - dst_addr) >= progress_at )
		{
			flash_print_percentage(100 - 100 * ((u8 *)dst_addr_end - (u8 *)dst_addr_cur) / block_size, 0x14u);
			progress_at += progress_step;
		}
		_byte_write(cfg_addr_1, cfg_addr_2, dst_addr_cur, *src_addr);
	}
	if ( percentage )
		flash_print_percentage(100, 0x14u);
}

static void flash_word_write(
	vu16 *cfg_addr_1, vu16 *cfg_addr_2, vu16 *dst_addr, const vu16 *dst_addr_end, u16 *src_addr, unsigned int block_size)
{
	vu16 *dst_addr_cur;
	unsigned int progress_at = 0;
	unsigned int progress_step = block_size / 20 + (block_size % 20 != 0);

	if ( !block_size )
		__builtin_trap();
	for ( dst_addr_cur = dst_addr; dst_addr_cur < dst_addr_end; dst_addr_cur += 1, src_addr += 1 )
	{
		if ( percentage && (unsigned int)((u8 *)dst_addr_cur - (u8 *)dst_addr) >= progress_at )
		{
			flash_print_percentage(100 - 100 * ((u8 *)dst_addr_end - (u8 *)dst_addr_cur) / block_size, 0x14u);
			progress_at += progress_step;
		}
		_word_write(cfg_addr_1, cfg_addr_2, dst_addr_cur, *src_addr);
	}
	if ( percentage )
		flash_print_percentage(100, 0x14u);
}

static void
flash_byte_write_fast(vu8 *cfg_addr_1, vu8 *cfg_addr_2, vu8 *dst_addr, const vu8 *dst_addr_end, u8 *src_addr)
{
	vu8 *dst_addr_cur;

	*cfg_addr_1 = 0xAA;
	*cfg_addr_2 = 0x55;
	*cfg_addr_1 = 32;
	for ( dst_addr_cur = dst_addr; dst_addr_cur < dst_addr_end; dst_addr_cur += 1, src_addr += 1 )
	{
		*dst_addr_cur = 0xA0;
		*dst_addr_cur = *src_addr;
		*((vu32 *)0xBF803100) = ~(u8)*src_addr;
		while ( *dst_addr_cur != *src_addr )
			_wait(2);
	}
	*cfg_addr_1 = 0x90;
	*cfg_addr_1 = 0xF0;
}

static void
flash_word_write_fast(vu16 *cfg_addr_1, vu16 *cfg_addr_2, vu16 *dst_addr, const vu16 *dst_addr_end, u16 *src_addr)
{
	vu16 *dst_addr_cur;

	*cfg_addr_1 = 0xAA;
	*cfg_addr_2 = 0x55;
	*cfg_addr_1 = 32;
	for ( dst_addr_cur = dst_addr; dst_addr_cur < dst_addr_end; dst_addr_cur += 1, src_addr += 1 )
	{
		*dst_addr_cur = 0xA0;
		*dst_addr_cur = *src_addr;
		*((vu32 *)0xBF803100) = ~(u16)*src_addr;
		while ( *dst_addr_cur != *src_addr )
			_wait(2);
	}
	*cfg_addr_1 = 0x90;
	*cfg_addr_1 = 0xF0;
}

int flash_write(struct rominfo_item *rii, int offset, void *src_addr, int block_size)
{
	u8 *effective_address_1;
	u16 *effective_address_2;
	int result = 0;

	if ( block_size <= 0 )
		return 1;
	CpuDisableIntr();
	switch ( rii->m_write_width )
	{
		case 8:
			if ( flash_mx29_is_byte_mode(rii) )
				result = flash_mx29_byte_write(rii, offset, src_addr, block_size);
			else
			{
				effective_address_1 = (u8 *)rii->m_base_address + offset;
				flash_byte_write(
					&effective_address_1[rii->m_config_offset_1],
					&effective_address_1[rii->m_config_offset_2],
					effective_address_1,
					effective_address_1 + block_size,
					src_addr,
					block_size);
			}
			break;
		case 16:
			effective_address_2 = (u16 *)((u8 *)rii->m_base_address + offset);
			flash_word_write(
				&effective_address_2[rii->m_config_offset_1],
				&effective_address_2[rii->m_config_offset_2],
				effective_address_2,
				(u16 *)((u8 *)effective_address_2 + block_size),
				src_addr,
				block_size);
			break;
		default:
			result = 1;
			break;
	}
	CpuEnableIntr();
	return result;
}

void flash_write_fast(struct rominfo_item *rii, int offset, void *src_addr, int block_size)
{
	u8 *effective_address_1;
	u16 *effective_address_2;

	CpuDisableIntr();
	switch ( rii->m_write_width )
	{
		case 8:
			effective_address_1 = (u8 *)((u8 *)rii->m_base_address + offset);
			flash_byte_write_fast(
				&effective_address_1[rii->m_config_offset_1],
				&effective_address_1[rii->m_config_offset_2],
				effective_address_1,
				(u8 *)((u8 *)effective_address_1 + block_size),
				src_addr);
			break;
		case 16:
			effective_address_2 = (u16 *)((u8 *)rii->m_base_address + offset);
			flash_word_write_fast(
				&effective_address_2[rii->m_config_offset_1],
				&effective_address_2[rii->m_config_offset_2],
				effective_address_2,
				(u16 *)((u8 *)effective_address_2 + block_size),
				src_addr);
			break;
		default:
			break;
	}
}

int flash_verify(struct rominfo_item *rii, int offset, u8 *addr, int block_size)
{
	int diff_count;
	vu8 *start_ptr;
	const u8 *end_ptr;
	u8 *base;
	unsigned int progress_at = 0;
	unsigned int progress_step;

	diff_count = 0;
	if ( block_size <= 0 )
		return 0;
	progress_step = block_size / 5 + (block_size % 5 != 0);
	start_ptr = (u8 *)rii->m_base_address + offset;
	base = (u8 *)start_ptr;
	end_ptr = (const u8 *)start_ptr + block_size;
	CpuDisableIntr();
	for ( ; start_ptr < end_ptr; start_ptr += 1, addr += 1 )
	{
		if ( percentage && (unsigned int)(start_ptr - base) >= progress_at )
		{
			flash_print_percentage(100 - 100 * (end_ptr - start_ptr) / block_size, 5u);
			progress_at += progress_step;
		}
		if ( *start_ptr != *addr )
		{
			if ( diff_count < 8 )
			{
				CpuEnableIntr();
				printf("  0x%08x: %02x -> %02x\n", (unsigned int)(uiptr)start_ptr, *start_ptr, *addr);
				CpuDisableIntr();
			}
			diff_count += 1;
		}
	}
	if ( percentage )
		flash_print_percentage(100, 5u);
	CpuEnableIntr();
	return diff_count;
}

static void readsig(struct rominfo_item *rii, struct romflash_sigcheck_res *rsr, int offset)
{
	u8 *effective_address_1;
	u16 *effective_address_2;
	int intr_state;
	int i;

	/* Restore read mode before resuming interrupts. Verbose output uses the saved data. */
	CpuSuspendIntr(&intr_state);
	switch ( rii->m_write_width )
	{
		case 8:
			effective_address_1 = (u8 *)((u8 *)rii->m_base_address + offset);
			rsr->m_config_addr_1 = &effective_address_1[rii->m_config_offset_1];
			rsr->m_config_addr_2 = &effective_address_1[rii->m_config_offset_2];
			rsr->m_base = effective_address_1;
			rsr->m_base_end = &effective_address_1[rii->m_chunk_size];
			*(vu8 *)rsr->m_config_addr_1 = 0xF0;
			*(vu8 *)rsr->m_config_addr_1 = 0xAA;
			*(vu8 *)rsr->m_config_addr_2 = 0x55;
			*(vu8 *)rsr->m_config_addr_1 = 0x90;
			if ( probe_verbose )
			{
				for ( i = 0; i < 16; i += 1 )
					rsr->m_probe_data[i] = ((vu8 *)rsr->m_base)[i];
				rsr->m_manufacturer_res = rsr->m_probe_data[0];
			}
			else
				rsr->m_manufacturer_res = *((vu8 *)rsr->m_base);
			rsr->m_device_id_res = (probe_verbose && (unsigned int)rii->m_chunk_size < 16) ?
				rsr->m_probe_data[rii->m_chunk_size] : *((vu8 *)rsr->m_base_end);
			*(vu8 *)rsr->m_config_addr_1 = 0xF0;
			break;
		case 16:
			effective_address_2 = (u16 *)((u8 *)rii->m_base_address + offset);
			rsr->m_config_addr_1 = &effective_address_2[rii->m_config_offset_1];
			rsr->m_config_addr_2 = &effective_address_2[rii->m_config_offset_2];
			rsr->m_base = effective_address_2;
			rsr->m_base_end = &effective_address_2[rii->m_chunk_size];
			*(vu16 *)rsr->m_config_addr_1 = 0xF0;
			*(vu16 *)rsr->m_config_addr_1 = 0xAA;
			*(vu16 *)rsr->m_config_addr_2 = 0x55;
			*(vu16 *)rsr->m_config_addr_1 = 0x90;
			if ( probe_verbose )
			{
				for ( i = 0; i < 8; i += 1 )
					rsr->m_probe_data[i] = ((vu16 *)rsr->m_base)[i];
				rsr->m_manufacturer_res = rsr->m_probe_data[0];
			}
			else
				rsr->m_manufacturer_res = *((vu16 *)rsr->m_base);
			rsr->m_device_id_res = (probe_verbose && (unsigned int)rii->m_chunk_size < 8) ?
				rsr->m_probe_data[rii->m_chunk_size] : *((vu16 *)rsr->m_base_end);
			*(vu16 *)rsr->m_config_addr_1 = 0xF0;
			break;
		default:
			break;
	}
	CpuResumeIntr(intr_state);
}

static int flash_signature_matches(const struct rominfo_item *rii, const struct romflash_sigcheck_res *rsr)
{
	return (!rii->m_manufacturer || rii->m_manufacturer == rsr->m_manufacturer_res) &&
		rii->m_device_id == rsr->m_device_id_res;
}

static int flash_same_probe(const struct rominfo_item *a, const struct rominfo_item *b)
{
	int a_banks = a->m_flash_blocksize ? a->m_flash_blocksize : 1;
	int b_banks = b->m_flash_blocksize ? b->m_flash_blocksize : 1;

	/* For multiple banks, match the flash size because it determines the
	 * starting address of each bank. */
	return a->m_delay_register == b->m_delay_register &&
		a->m_delay_register_value == b->m_delay_register_value &&
		a->m_base_address == b->m_base_address && a->m_chunk_size == b->m_chunk_size &&
		a->m_config_offset_1 == b->m_config_offset_1 && a->m_config_offset_2 == b->m_config_offset_2 &&
		a->m_write_width == b->m_write_width && a->m_address_register == b->m_address_register &&
		a_banks == b_banks && (a_banks == 1 || a->m_flash_size == b->m_flash_size);
}

static struct rominfo_item *flash_find_signature(
	struct rominfo_item *list, const struct rominfo_item *profile, const struct romflash_sigcheck_res *rsr)
{
	struct rominfo_item *fallback = NULL;

	for ( ; list->m_write_width; list += 1 )
	{
		if ( flash_same_probe(list, profile) && flash_signature_matches(list, rsr) )
		{
			if ( list->m_manufacturer )
				return list;
			if ( !fallback )
				fallback = list;
		}
	}
	return fallback;
}

static void flash_probe_verbose(struct rominfo_item *rii, struct romflash_sigcheck_res *rsr)
{
	int curoffs_1;
	int curoffs_2;

	probe_message(" cmd0,1  = 0x%08x,0x%08x\n", rsr->m_config_addr_1, rsr->m_config_addr_2);
	probe_message(" id_addr0,1   = 0x%08x,0x%08x\n", rsr->m_base, rsr->m_base_end);
	probe_message(" [0x%08x] = ", rsr->m_base);
	switch ( rii->m_write_width )
	{
		case 8:
			for ( curoffs_1 = 0; curoffs_1 < 16; curoffs_1 += 1 )
			{
				probe_message("%02x%c", rsr->m_probe_data[curoffs_1], (curoffs_1 < 15) ? ',' : '\n');
			}
			probe_message(" manufacturer : search %02x,   return %02x\n", rii->m_manufacturer, rsr->m_manufacturer_res);
			probe_message(" device id    : search %02x,   return %02x\n", rii->m_device_id, rsr->m_device_id_res);
			break;
		case 16:
			for ( curoffs_2 = 0; curoffs_2 < 8; curoffs_2 += 1 )
			{
				probe_message("%04x%c", rsr->m_probe_data[curoffs_2], (curoffs_2 < 7) ? ',' : '\n');
			}
			probe_message(" manufacturer : search %02x,   return %02x\n", rii->m_manufacturer, rsr->m_manufacturer_res);
			probe_message(" device id    : search %04x, return %04x\n", rii->m_device_id, rsr->m_device_id_res);
			break;
		default:
			break;
	}
}

static int flash_dev1_range_mapped(const struct rominfo_item *rii, u32 address_reg)
{
	u32 base = (uiptr)rii->m_base_address & 0x1FFFFFFF;
	u32 start = address_reg & 0x1FFFFFFF;
	u32 decode = (rii->m_delay_register_value >> 16) & 31;
	u32 window;
	u32 offset;

	if ( decode > 29 || base < start || rii->m_flash_size <= 0 )
		return 0;
	window = 1u << decode;
	offset = base - start;
	return offset < window && (u32)rii->m_flash_size <= window - offset;
}

static struct rominfo_item *flash_checksig(struct rominfo_item *rii, struct rominfo_item *list)
{
	int old_address_reg;
	int old_delay_reg;
	struct rominfo_item *matched = NULL;
	int flash_banks;
	int flash_chunks;
	int cur_flash_chunk;
	struct romflash_sigcheck_res rsr;

	memset(&rsr, 0, sizeof(rsr));
	old_address_reg = 0;
	probe_message("\ncheck%d start  \"%s\"\n", rii->m_write_width, rii->m_device_name);
	if ( (uiptr)rii->m_delay_register == 0xBF80100C )
	{
		u32 address_reg = *((vu32 *)0xBF801400);
		u32 probe_address = rii->m_address_register ? (u32)rii->m_address_register : address_reg;

		/* Skip unmapped candidates to avoid sending ID commands outside the DEV1 window. */
		if ( !flash_dev1_range_mapped(rii, probe_address) )
		{
			probe_message(" skip unmapped DEV1 candidate (base=0x%08x, dev1=0x%08x)\n",
				(unsigned int)(uiptr)rii->m_base_address, address_reg);
			return 0;
		}
	}
	old_delay_reg = 0;
	if ( rii->m_address_register )
	{
		old_address_reg = *((vu32 *)0xBF801400);
		*((vu32 *)0xBF801400) = rii->m_address_register;
		probe_message("\twrite dev1 address register [0x%08x] => [0x%08x]\n", old_address_reg, rii->m_address_register);
	}
	if ( rii->m_delay_register )
	{
		old_delay_reg = *((vu32 *)rii->m_delay_register);
		*((vu32 *)rii->m_delay_register) = rii->m_delay_register_value;
		*((vu32 *)0xBF803100) = *(vu32 *)rii->m_delay_register;
		probe_message(
			"\twrite %-4s delay   register [0x%08x] => [0x%08x]\n",
			((uiptr)rii->m_delay_register == 0xBF80100C) ? "dev1" : "rom",
			old_delay_reg,
			*((vu32 *)rii->m_delay_register));
	}
	/* A zero bank count means the device is unbanked. Read its ID at the base address. */
	flash_banks = rii->m_flash_blocksize ? rii->m_flash_blocksize : 1;
	flash_chunks = rii->m_flash_size / flash_banks;
	for ( cur_flash_chunk = 0; cur_flash_chunk < flash_banks; cur_flash_chunk += 1 )
	{
		probe_message(" signature offset = 0x%08x (enter ID mode, read, reset)\n", flash_chunks * cur_flash_chunk);
		readsig(rii, &rsr, flash_chunks * cur_flash_chunk);
		if ( !cur_flash_chunk )
			matched = flash_find_signature(list, rii, &rsr);
		else if ( !flash_signature_matches(matched, &rsr) )
			matched = NULL;
		if ( !matched )
			break;
		if ( !cur_flash_chunk )
			probe_message(" offset       = ");
		probe_message("0c%08x ", flash_chunks * cur_flash_chunk);
	}
	if ( cur_flash_chunk )
		probe_message("\n");
	if ( probe_verbose )
		flash_probe_verbose(matched ? matched : rii, &rsr);
	if ( matched )
		probe_message(" matched \"%s\"\n", matched->m_device_name);
	if ( !non_windup && !matched )
	{
		if ( rii->m_delay_register )
		{
			*((vu32 *)rii->m_delay_register) = old_delay_reg;
			*((vu32 *)0xBF803100) = *(vu32 *)rii->m_delay_register;
		}
		if ( rii->m_address_register )
			*((vu32 *)0xBF801400) = old_address_reg;
	}
	return matched;
}

struct rominfo_item *flash_probe(struct rominfo_item *rii)
{
	struct rominfo_item *list = rii;

	for ( ; rii->m_write_width; rii += 1 )
	{
		struct rominfo_item *previous;
		struct rominfo_item *matched;

		for ( previous = list; previous < rii; previous += 1 )
			if ( flash_same_probe(previous, rii) )
				break;
		if ( previous != rii )
			continue;
		matched = flash_checksig(rii, list);
		if ( matched )
			return matched;
	}
	return 0;
}

void flash_chip_erase(struct rominfo_item *rii)
{
	vu8 *effective_address_1;
	vu8 *config_address_1_1;
	vu8 *config_address_2_1;
	vu16 *effective_address_2;
	vu16 *config_address_1_2;
	vu16 *config_address_2_2;

	CpuDisableIntr();
	switch ( rii->m_write_width )
	{
		case 8:
			effective_address_1 = (u8 *)((u8 *)rii->m_base_address);
			config_address_1_1 = &effective_address_1[rii->m_config_offset_1];
			config_address_2_1 = &effective_address_1[rii->m_config_offset_2];
			*config_address_1_1 = 0xAA;
			*config_address_2_1 = 0x55;
			*config_address_1_1 = 0x80;
			*config_address_1_1 = 0xAA;
			*config_address_2_1 = 0x55;
			*config_address_1_1 = 0x10;
			_wait(500);
			while ( (u8)*config_address_1_1 != 0xFF )
				_wait(5);
			*config_address_1_1 = 0xF0;
			break;
		case 16:
			effective_address_2 = (u16 *)((u8 *)rii->m_base_address);
			config_address_1_2 = &effective_address_2[rii->m_config_offset_1];
			config_address_2_2 = &effective_address_2[rii->m_config_offset_2];
			*config_address_1_2 = 0xAA;
			*config_address_2_2 = 0x55;
			*config_address_1_2 = 0x80;
			*config_address_1_2 = 0xAA;
			*config_address_2_2 = 0x55;
			*config_address_1_2 = 0x10;
			_wait(500);
			while ( (u16)*config_address_1_2 != 0xFFFF )
				_wait(5);
			*config_address_1_2 = 0xF0;
			break;
		default:
			break;
	}
	CpuEnableIntr();
}
