#ifndef ROMFLASH_MX29_H
#define ROMFLASH_MX29_H

#include <tamtypes.h>

struct rominfo_item;
struct flash_rom_work;

int flash_mx29_is_byte_mode(const struct rominfo_item *rii);
int flash_mx29_byte_write(const struct rominfo_item *rii, int offset, const u8 *src, unsigned int block_size);
int flash_mx29_erase_sectors(const struct rominfo_item *rii, const struct flash_rom_work *frw);

#endif
