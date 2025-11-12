/* sdcard.h - microSD helper (FatFS-based, SPI or SDMMC)
 * Provides simple API to mount and stream a file to target with existing
 * programmer functions. FatFS must be present in the project.
 */
#ifndef __SDCARD_H
#define __SDCARD_H

#include "main.h"
#include <stdint.h>

int sd_mount(void);
int sd_unmount(void);

/* Stream `filename` from the mounted FAT volume and write to target using
 * the provided UART and stm32_write_memory() API. Returns 0 on success.
 */
int sd_program_from_file(const char *filename, UART_HandleTypeDef *huart, uint32_t target_address);

#endif // __SDCARD_H
