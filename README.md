# STM32 host programmer implementation using USART AN3155
How to program a STM32 with another STM32 using the system bootloader interface

## Example
This example an implementaiton following the AN3155 protocol and AN2606 entry points.

## Hardware and Tools required
- Nucleo-L4R5ZI
- USB A to Micro USB B Cable 
- STM32CubeIDE (Tested on v1.13.2)
- STM32CubeProg (Tested on v2.14.0)
- Teraterm(v4.106 or higher) is recommended, although any terminal emulator software can be used.

## Description of stm32-host-programmer-an3155
This directory contains a set of sources files and pre-configured projects that 
describes how to create the stm32 host to program other stm32s using USART interface following the AN3155 protocol.

## Details
Please refer to the Knowledge Base Article for a full code explanation and implementation: https://community.st.com/t5/stm32-mcus/how-to-program-a-stm32-with-another-stm32-using-the-native/ta-p/612362

**Caution** : Issues and the pull-requests are **not supported** to submit problems or suggestions related to the software delivered in this repository. The stm32 host programmer example is being delivered as-is, and not necessarily supported by ST.

**For any other question** related to the product, the hardware performance or characteristics, the tools, the environment, you can submit it to the **ST Community** on the STM32 MCUs related [page](https://community.st.com/s/topic/0TO0X000000BSqSWAW/stm32-mcus).

## microSD Programming (SPI + FatFS)

This fork adds optional programming from a microSD card. If a file named `prog.bin` exists on the card (root folder), pressing the PC13 button will:
- Mount the card via FatFS
- Stream `prog.bin` in 256-byte chunks to the target using the existing AN3155 `stm32_write_memory()` API
- Verify a few bytes and jump with `stm32_go()`

If mounting or reading fails, the app falls back to the original method reading from `IMAGE_ADDRESS`.

### Wiring (default pins)
- `SPI1_SCK` (PA5)  -> microSD SCK
- `SPI1_MISO` (PA6) -> microSD DO
- `SPI1_MOSI` (PA7) -> microSD DI
- `CS` (PA4, GPIO output, active low) -> microSD CS
- 3V3 and GND to card socket

Tip: Add 10k pull-ups on CS/DI/DO/CLK for stability if needed.

### CubeMX configuration
1) Open `L4R5_PROGRAMMER.ioc` in STM32CubeMX.
2) Enable `SPI1` as Full-Duplex Master, Mode 0 (CPOL=0, CPHA=0), 8-bit, slow prescaler for init (e.g., 256). Set `NSS = Software`.
3) Configure pins: PA5=SCK, PA6=MISO, PA7=MOSI. Configure PA4 as GPIO Output (default High) for CS.
4) Middleware → `FatFS`: Enable. Keep default settings. CubeMX will add FatFS sources and include paths.
5) Generate code. Keep the custom files in this repo:
	- `Core/Src/diskio.c` (read-only binding to SPI SD)
	- `Core/Inc/sdspi.h` and `Core/Src/sdspi.c`
	- `Core/Inc/sdcard.h` and `Core/Src/sdcard.c`

Note: If CubeMX also generates its own `diskio.c`, prefer the one in `Core/Src/` from this repo (read-only, using SPI1 + PA4).

### Changing SPI or CS pin
Edit the macros in `Core/Inc/sdspi.h` (or define them via compiler flags):
- `SDC_SPI_HANDLE` (default `hspi1`)
- `SDC_CS_GPIO_Port` (default `GPIOA`)
- `SDC_CS_Pin` (default `GPIO_PIN_4`)

### File expectations
- Place your binary at the root of the microSD as `prog.bin`.
- On button press (PC13 high), the app attempts SD programming first.

### Logs
`printf` outputs are sent via `LPUART1` (see `__io_putchar` in `Core/Src/main.c`). Use a USB-UART bridge to monitor progress.

