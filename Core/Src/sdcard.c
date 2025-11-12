/* sdcard.c - microSD helper using FatFS (SPI-friendly)
 *
 * Exposes sd_mount/sd_unmount and sd_program_from_file which streams a file
 * in 256B chunks to the existing stm32_write_memory() over UART.
 */

#include "sdcard.h"
#include "bootloader.h"
#include "ff.h"
#include "stdio.h"

static FATFS fs;

int sd_mount(void)
{
    FRESULT res = f_mount(&fs, "", 1);
    if (res != FR_OK)
    {
        printf("sd_mount: f_mount failed: %d\r\n", res);
        return -1;
    }
    return 0;
}

int sd_unmount(void)
{
    FRESULT res = f_mount(NULL, "", 1);
    if (res != FR_OK)
    {
        printf("sd_unmount: f_mount(NULL) failed: %d\r\n", res);
        return -1;
    }
    return 0;
}

int sd_program_from_file(const char *filename, UART_HandleTypeDef *huart, uint32_t target_address)
{
    FIL fil;
    FRESULT res;
    UINT br;
    uint8_t buf[256];
    uint32_t addr = target_address;

    res = f_open(&fil, filename, FA_READ);
    if (res != FR_OK)
    {
        printf("sd_program_from_file: failed to open %s (err=%d)\r\n", filename, res);
        return -1;
    }

    while (1)
    {
        res = f_read(&fil, buf, sizeof(buf), &br);
        if (res != FR_OK)
        {
            printf("sd_program_from_file: f_read error %d\r\n", res);
            f_close(&fil);
            return -2;
        }

        if (br == 0) break; // EOF

        stm32_write_memory(huart, addr, buf, br);
        addr += br;
    }

    f_close(&fil);
    return 0;
}
