/* sdspi.c - Minimal SD over SPI implementation (read-focused)
 * Implements SD init (CMD0/CMD8/ACMD41/CMD58) and sector read (CMD17/CMD18).
 *
 * This module relies on a pre-configured HAL SPI instance (default: hspi1)
 * and a GPIO for CS (default: PA4). Adjust via macros in sdspi.h.
 */

#include "sdspi.h"
#include "stm32l4xx_hal.h"

#ifndef UNUSED
#define UNUSED(x) (void)(x)
#endif

extern SPI_HandleTypeDef SDC_SPI_HANDLE;

/* Card type flags */
#define CT_MMC     0x01
#define CT_SD1     0x02
#define CT_SD2     0x04
#define CT_SDC     (CT_SD1|CT_SD2)
#define CT_BLOCK   0x08

static uint8_t CardType = 0;

static inline void CS_LOW(void)  { HAL_GPIO_WritePin(SDC_CS_GPIO_Port, SDC_CS_Pin, GPIO_PIN_RESET); }
static inline void CS_HIGH(void) { HAL_GPIO_WritePin(SDC_CS_GPIO_Port, SDC_CS_Pin, GPIO_PIN_SET); }

static uint8_t spi_txrx(uint8_t dat)
{
    uint8_t rx;
    HAL_SPI_TransmitReceive(&SDC_SPI_HANDLE, &dat, &rx, 1, 100);
    return rx;
}

static void spi_send_multi(const uint8_t *buff, uint32_t len)
{
    HAL_SPI_Transmit(&SDC_SPI_HANDLE, (uint8_t*)buff, len, 1000);
}

static void spi_recv_multi(uint8_t *buff, uint32_t len)
{
    uint8_t dummy = 0xFF;
    while (len--) {
        *buff++ = spi_txrx(dummy);
    }
}

static void send_dummy_clocks(uint32_t n)
{
    while (n--) spi_txrx(0xFF);
}

static int wait_ready(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t d;
    do {
        d = spi_txrx(0xFF);
        if (d == 0xFF) return 0;
    } while ((HAL_GetTick() - start) < timeout_ms);
    return -1;
}

static uint8_t send_cmd(uint8_t cmd, uint32_t arg)
{
    uint8_t buf[6];
    uint8_t crc = 0x01;

    if (cmd & 0x80) { // ACMD<n> is the command sequence of CMD55-CMD<n>
        cmd &= 0x7F;
        uint8_t res = send_cmd(55, 0);
        if (res > 1) return res;
    }

    CS_LOW();
    if (wait_ready(500)) { CS_HIGH(); return 0xFF; }

    buf[0] = 0x40 | cmd;
    buf[1] = (uint8_t)(arg >> 24);
    buf[2] = (uint8_t)(arg >> 16);
    buf[3] = (uint8_t)(arg >> 8);
    buf[4] = (uint8_t)(arg);

    if (cmd == 0) crc = 0x95;         // CMD0 valid CRC
    if (cmd == 8) crc = 0x87;         // CMD8 valid CRC
    buf[5] = crc;

    spi_send_multi(buf, 6);

    for (uint8_t n = 0; n < 10; n++) {
        uint8_t r = spi_txrx(0xFF);
        if ((r & 0x80) == 0) return r;
    }
    return 0xFF;
}

static int rcvr_datablock(uint8_t *buff, uint32_t len)
{
    uint8_t token;
    uint32_t t = HAL_GetTick();
    do {
        token = spi_txrx(0xFF);
        if (token == 0xFE) break; // data token
    } while ((HAL_GetTick() - t) < 100);
    if (token != 0xFE) return -1;

    spi_recv_multi(buff, len); // data
    spi_txrx(0xFF); // CRC discard
    spi_txrx(0xFF);
    return 0;
}

int sdspi_init(void)
{
    CardType = 0;
    CS_HIGH();
    send_dummy_clocks(10); // at least 74 clocks with CS high

    // Enter idle state
    if (send_cmd(0, 0) != 1) { CS_HIGH(); return -1; }

    // Check voltage range via CMD8
    uint8_t ty = 0;
    if (send_cmd(8, 0x1AA) == 1) {
        uint8_t ocr[4];
        ocr[0] = spi_txrx(0xFF);
        ocr[1] = spi_txrx(0xFF);
        ocr[2] = spi_txrx(0xFF);
        ocr[3] = spi_txrx(0xFF);
        if (ocr[2] == 0x01 && ocr[3] == 0xAA) {
            // Wait for leaving idle state (ACMD41 with HCS)
            uint32_t start = HAL_GetTick();
            while ((HAL_GetTick() - start) < 1000) {
                if (send_cmd(0x80 | 41, 1UL << 30) == 0) break;
            }
            if ((HAL_GetTick() - start) >= 1000) { CS_HIGH(); return -2; }
            if (send_cmd(58, 0) == 0) { // Read OCR
                uint8_t o[4];
                o[0] = spi_txrx(0xFF);
                o[1] = spi_txrx(0xFF);
                o[2] = spi_txrx(0xFF);
                o[3] = spi_txrx(0xFF);
                ty = (o[0] & 0x40) ? (CT_SD2 | CT_BLOCK) : CT_SD2;
            }
        }
    } else {
        // SDSC or MMC
        uint8_t cmd;
        if (send_cmd(0x80 | 41, 0) <= 1) { // SDv1
            ty = CT_SD1;
            cmd = 0x80 | 41;
        } else { // MMC
            ty = CT_MMC;
            cmd = 1;
        }
        uint32_t start = HAL_GetTick();
        while ((HAL_GetTick() - start) < 1000) {
            if (send_cmd(cmd, 0) == 0) break;
        }
        if ((HAL_GetTick() - start) >= 1000) { CS_HIGH(); return -3; }
        if (send_cmd(16, 512) != 0) { CS_HIGH(); return -4; }
    }

    CardType = ty;
    CS_HIGH();
    spi_txrx(0xFF); // extra clock
    return (CardType ? 0 : -5);
}

int sdspi_read_blocks(uint8_t *buff, uint32_t sector, uint32_t count)
{
    if (!(CardType & CT_BLOCK)) sector *= 512; // convert to byte address if needed

    if (count == 1) {
        if (send_cmd(17, sector) == 0 && rcvr_datablock(buff, 512) == 0) {
            CS_HIGH(); spi_txrx(0xFF); return 0;
        }
        CS_HIGH(); return -1;
    }

    if (send_cmd(18, sector) != 0) { CS_HIGH(); return -2; }

    while (count--) {
        if (rcvr_datablock(buff, 512)) { CS_HIGH(); return -3; }
        buff += 512;
    }
    // stop transmission
    send_cmd(12, 0);
    CS_HIGH(); spi_txrx(0xFF);
    return 0;
}

void sdspi_deinit(void)
{
    // Nothing specific; ensure CS high
    CS_HIGH();
}
