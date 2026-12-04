#ifndef NOTHING_WRITEBACK_KMSG_H
#define NOTHING_WRITEBACK_KMSG_H

#include <linux/printk.h>
#include <linux/version.h>

#define NT_rkl_info_print(fmt,arg...) \
pr_info("[NT_reserve_kernel_log] "fmt, ##arg)

#define NT_rkl_err_print(fmt,arg...) \
pr_err("[NT_reserve_kernel_log] "fmt, ##arg)

#define RETRY_COUNT_FOR_GET_DEV_T 200
#define PER_LOOP_MS 30
#define NT_MAJOR 14
#define NT_MINOR 7
#define NT_KMSG_MAJOR 259
#define NT_KMSG_MIN 52
#define NT_UEFI_MAJOR 259
#define NT_UEFI_MIN 53
#define NT_K_MULT 1024
#define NT_M_MULT 1048576
#define NT_64M_MULT (64 * NT_M_MULT)
#define NT_512M_MULT (512 * NT_M_MULT)
#define PREFIX_BUFFER_SIZE 32
#define NT_PAGE_SIZE 4096
#define BOOT_LOG_SIZE (2048 * NT_K_MULT)
#define MAX_BOOT_LOG_COUNT 16
#define BOOT_LOG_PAGES (BOOT_LOG_SIZE / NT_PAGE_SIZE)
#define BOOT_LOG_SIZE_OF_LINE 2048
#define COMPUTE_BOOT_LOG_OFFSET(x) ((NT_BOOT_KMSG_LOG_OFFSET)+(((x)%(MAX_BOOT_LOG_COUNT))*(BOOT_LOG_SIZE)))
#define PANIC_LOG_SIZE (256 * NT_K_MULT)
#define MAX_PANIC_LOG_COUNT 16
#define COMPUTE_PANIC_LOG_OFFSET(x) ((NT_PANIC_KMSG_LOG_OFFSET)+(((x)%(MAX_PANIC_LOG_COUNT))*(PANIC_LOG_SIZE)))
#define NT_MAGIC_SIZE 16
#define NT_KMSG_PARTITION_LABEL "PARTLABEL=nt_kmsg"
#define NT_UEFI_PARTITION_LABEL "PARTLABEL=nt_uefi"
#define LOGDUMP_PARTITION_LABEL "PARTLABEL=logdump"

#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 10, 0))
#define NT_RESERVE_N_HEADER_OFFSET 0
#define NT_RESERVE_N_HEADER_SIZE (1 * NT_M_MULT)
#define NT_BOOT_KMSG_LOG_OFFSET (NT_RESERVE_N_HEADER_OFFSET + NT_RESERVE_N_HEADER_SIZE)
#define NT_BOOT_KMSG_LOG_SIZE (63 * NT_M_MULT)
#define NT_CHECK_LAYOUT_END_OFFSET (NT_BOOT_KMSG_LOG_OFFSET + NT_BOOT_KMSG_LOG_SIZE)
#define NT_MAGIC_SIZE 16
#else
#define NT_MINIDUMP_OFFSET 0
#define NT_MINIDUMP_SIZE (256 * NT_M_MULT)
#define NT_AP_LOG_OFFSET (NT_MINIDUMP_OFFSET + NT_MINIDUMP_SIZE)
#define NT_AP_LOG_SIZE (128 * NT_M_MULT)
#define NT_RESERVE_N_HEADER_OFFSET (NT_AP_LOG_OFFSET + NT_AP_LOG_SIZE)
#define NT_RESERVE_N_HEADER_SIZE (32 * NT_M_MULT)
#define NT_PANIC_KMSG_LOG_OFFSET (NT_RESERVE_N_HEADER_OFFSET + NT_RESERVE_N_HEADER_SIZE)
#define NT_PANIC_KMSG_LOG_SIZE (32 * NT_M_MULT)
#define NT_BOOT_KMSG_LOG_OFFSET (NT_PANIC_KMSG_LOG_OFFSET + NT_PANIC_KMSG_LOG_SIZE)
#define NT_BOOT_KMSG_LOG_SIZE (32 * NT_M_MULT)
#define NT_BOOTLOADER_LOG_OFFSET (NT_BOOT_KMSG_LOG_OFFSET + NT_BOOT_KMSG_LOG_SIZE)
#define NT_BOOTLOADER_LOG_SIZE (32 * NT_M_MULT)
#define NT_CHECK_LAYOUT_END_OFFSET (NT_BOOTLOADER_LOG_OFFSET + NT_BOOTLOADER_LOG_SIZE)
#endif

const char* NT_LOG_MAGIC = "NOTING_RKL_V0";

typedef struct
{
	char magic[NT_MAGIC_SIZE];
	unsigned char boot_count;
	unsigned char panic_count;
	unsigned char last_reboot_is_panic;
	unsigned char last_boot_is_fail;
	unsigned char bootloader_count;
} NT_reserve_log_header;

typedef enum {
	NT_COMPARE_HEADER_MAGIC,
	NT_RESET_HEADER,
	NT_ADD_BOOT_COUNT,
	NT_ADD_PANIC_COUNT,
	NT_SET_LAST_BOOT_IS_FAILED,
	NT_SET_LAST_REBOOT_IS_PANIC,
} NT_reserve_kernel_log_header_actions;

typedef struct
{
	u32 sig;
	u32 offset;
	u32 reserve_flag[11];
} lk_log_emmc_header;

typedef enum {
	UART_LOG = 0x00,
	LOG_INDEX = 0X01,
	PRINTK_RATELIMIT = 0X02,
	KEDUMP_CTL = 0x03,
	BOOT_STEP = 0x04,
	EMMC_STORE_FLAG_TYPE_NR,
} LK_EMMC_STORE_FLAG_TYPE;

#endif
