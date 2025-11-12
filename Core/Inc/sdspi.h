/* sdspi.h - Minimal SD card over SPI (read-focused) for FatFS diskio
 *
 * Defaults:
 * - Uses HAL SPI handle `hspi1`
 * - CS on `GPIOA`/`GPIO_PIN_4`
 *
 * You can override with defines at compile time:
 *   - SDC_SPI_HANDLE   -> SPI handle symbol (e.g., hspi2)
 *   - SDC_CS_GPIO_Port -> GPIO port symbol (e.g., GPIOB)
 *   - SDC_CS_Pin       -> GPIO pin  symbol (e.g., GPIO_PIN_12)
 */
#ifndef __SDSPI_H
#define __SDSPI_H

#include "main.h"
#include <stdint.h>

#ifndef SDC_SPI_HANDLE
#define SDC_SPI_HANDLE hspi1
#endif

#ifndef SDC_CS_GPIO_Port
#define SDC_CS_GPIO_Port GPIOA
#endif

#ifndef SDC_CS_Pin
#define SDC_CS_Pin GPIO_PIN_4
#endif

/* Initialize SD card into SPI mode and go ready. Returns 0 on success. */
int sdspi_init(void);

/* Read `count` sectors (512B) starting at `sector` into `buff`. Returns 0 on success. */
int sdspi_read_blocks(uint8_t *buff, uint32_t sector, uint32_t count);

/* Optional: deinit or power off card (not strictly necessary). */
void sdspi_deinit(void);

#endif /* __SDSPI_H */
