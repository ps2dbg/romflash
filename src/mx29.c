#include "mx29.h"
#include "romflash_internal.h"

int flash_mx29_is_byte_mode(const struct rominfo_item *rii)
{
	return rii->m_manufacturer == 0xC2 && rii->m_device_id == 0xA8 && rii->m_write_width == 8 &&
		rii->m_flash_blocksize <= 1;
}

static inline void mx29_command8(vu8 *address, u8 command)
{
	*address = command;
}

static inline u8 mx29_status8(vu8 *address)
{
	return *address;
}

static inline int mx29_program_byte(vu8 *cfg1, vu8 *cfg2, vu8 *dst, u8 data)
{
	unsigned int poll;

	if ( data == 0xFF && mx29_status8(dst) == 0xFF )
		return 0;
	mx29_command8(cfg1, 0xAA);
	mx29_command8(cfg2, 0x55);
	mx29_command8(cfg1, 0xA0);
	mx29_command8(dst, data);
	/* Bit 7 reads inverted while programming. Poll for a match, with a
	 * read limit in case the flash stops responding. */
	for ( poll = 0; poll < 100000; poll += 1 )
	{
		u8 status = mx29_status8(dst);

		if ( !((status ^ data) & 0x80) )
			break;
		if ( status & 0x20 )
		{
			/* Recheck bit 7 before treating the timeout flag as a failure. */
			if ( (mx29_status8(dst) ^ data) & 0x80 )
				goto failed;
			break;
		}
	}
	/* Read back the full byte once bit 7 matches. */
	if ( poll < 100000 && mx29_status8(dst) == data )
		return 0;
failed:
	mx29_command8(cfg1, 0xF0);
	return 1;
}

int flash_mx29_byte_write(const struct rominfo_item *rii, int offset, const u8 *src, unsigned int block_size)
{
	vu8 *dst = (vu8 *)rii->m_base_address + offset;
	vu8 *cfg1 = dst + rii->m_config_offset_1;
	vu8 *cfg2 = dst + rii->m_config_offset_2;
	const vu8 *end = dst + block_size;
	vu8 *current;
	unsigned int progress_at = 0;
	unsigned int progress_step = block_size / 20 + (block_size % 20 != 0);

	if ( !block_size )
		return 1;
	/* Reset before the first byte. Successful programs return to read mode on their own. */
	mx29_command8(cfg1, 0xF0);
	for ( current = dst; current < end; current += 1, src += 1 )
	{
		if ( percentage && (unsigned int)(current - dst) >= progress_at )
		{
			flash_print_percentage(100 - 100 * (end - current) / block_size, 20);
			progress_at += progress_step;
		}
		if ( mx29_program_byte(cfg1, cfg2, current, *src) )
			return 1;
	}
	if ( percentage )
		flash_print_percentage(100, 20);
	return 0;
}

int flash_mx29_erase_sectors(const struct rominfo_item *rii, const struct flash_rom_work *frw)
{
	const struct type_list_item *tli = frw->m_type_list_element;
	vu8 *base = rii->m_base_address;
	vu8 *cfg1 = base + rii->m_config_offset_1;
	vu8 *cfg2 = base + rii->m_config_offset_2;
	int first = frw->m_update_sector_lower;
	int last = frw->m_update_sector_upper;
	int intr_state;
	int i;
	int result = 0;

	if ( !flash_mx29_is_byte_mode(rii) || !tli || !tli->m_sector_range || first < 0 || last < first ||
		last >= tli->m_sector_range_elements )
		return 1;
	for ( i = first; i <= last; i += 1 )
	{
		int offset = tli->m_sector_range[i].m_offset;
		int length = tli->m_sector_range[i].m_length;

		if ( offset < 0 || offset >= rii->m_flash_size || length <= 0 || length > rii->m_flash_size - offset )
			return 1;
	}
	CpuSuspendIntr(&intr_state);
	while ( first <= last )
	{
		int next;
		vu8 *status_address = base + tli->m_sector_range[first].m_offset;

		mx29_command8(cfg1, 0xF0);
		mx29_command8(cfg1, 0xAA);
		mx29_command8(cfg2, 0x55);
		mx29_command8(cfg1, 0x80);
		mx29_command8(cfg1, 0xAA);
		mx29_command8(cfg2, 0x55);
		mx29_command8(status_address, 0x30);
		/* Add sectors while the erase selection window is open.
		 * Each 30h command restarts the 50 us timer.
		 * Avoid logging or yielding while the timer is running. */
		for ( next = first + 1; next <= last; next += 1 )
		{
			if ( mx29_status8(status_address) & 0x08 )
				break;
			mx29_command8(base + tli->m_sector_range[next].m_offset, 0x30);
		}
		for ( i = first; i < next; i += 1 )
		{
			vu8 *sector = base + tli->m_sector_range[i].m_offset;

			while ( mx29_status8(sector) != 0xFF )
			{
				/* If the timeout flag is set, check again for 0xFF before failing. */
				if ( (mx29_status8(sector) & 0x20) && mx29_status8(sector) != 0xFF )
				{
					result = 1;
					goto done;
				}
				_wait(5);
			}
		}
		first = next;
	}
done:
	mx29_command8(cfg1, 0xF0);
	CpuResumeIntr(intr_state);
	return result;
}
