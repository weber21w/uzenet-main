/*
 * BootJacker SPI RAM Auto-Flash Mailbox Contract (BJMB v1)
 *
 * Lives in SPI RAM Bank 1 at 0xA000..0xB01F (linear 0x1A000..0x1B01F), strictly
 * within the standard 128 KiB SPI RAM window and below UN_TOOL's tool marker
 * (0x1C000), radio return handoff (0x1D180), diagnostics (0x1D300), credential
 * staging (0x1E000), and BL6 custom loading-screen mailbox (0x1F400).
 *
 * Header (32 B @ Bank 1, 0xA000):
 *   [0..3]   Magic "BJMB" (0x42, 0x4A, 0x4D, 0x42)
 *   [4]      Version = 1
 *   [5]      Flags (BJ_MB_FLAG_*)
 *   [6..7]   Payload length LE (must equal 4096)
 *   [8..11]  IEEE CRC-32 LE of 4096-byte payload at 0xA020..0xB01F
 *   [12..15] Bitwise complement (~payload_crc) LE
 *   [16..27] Reserved (0)
 *   [28..31] IEEE CRC-32 LE of header bytes [0..27]
 *
 * Payload (4096 B @ Bank 1, 0xA020..0xB01F):
 *   Raw 4 KiB image of ATmega644 boot section 0xF000..0xFFFF (0xFF padding).
 *
 * One-shot consumption & result record (16 B written back @ Bank 1, 0xA000):
 *   BootJacker clears byte 0 immediately on header match (preventing boot-loop
 *   re-triggers) and writes a 16-byte result header upon completion/rejection:
 *   [0..3]   "BJOK" (BJ_OK / BJ_ALREADY) or "BJER" (any error / abort)
 *   [4]      Version = 1
 *   [5]      BootJacker status code (BJ_*)
 *   [6..7]   Target bootloader version LE (BCD, e.g. 0x6000)
 *   [8..11]  Installed/target bootloader CRC-32 LE
 *   [12..15] IEEE CRC-32 LE of result bytes [0..11]
 */
#ifndef BJ_MAILBOX_H
#define BJ_MAILBOX_H

#include <stdint.h>

#define BJ_MB_BANK               1u
#define BJ_MB_HDR_ADDR           0xA000u
#define BJ_MB_HDR_SIZE           32u
#define BJ_MB_DATA_ADDR          0xA020u
#define BJ_MB_DATA_SIZE          4096u
#define BJ_MB_VERSION            1u
#define BJ_MB_RES_SIZE           16u

#define BJ_MB_FLAG_AUTO_WRITE    (1u << 0) /* Skip menu & 3s hold; auto-install after preflight */
#define BJ_MB_FLAG_RETURN_UNTOOL (1u << 1) /* Auto-return to UN_TOOL.UZE after verified write */
#define BJ_MB_FLAG_REBOOT_MENU   (1u << 2) /* WDT-reboot into newly installed bootloader */

#endif /* BJ_MAILBOX_H */
