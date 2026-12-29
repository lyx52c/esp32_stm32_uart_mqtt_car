#ifndef __BOOTLOG_H__
#define __BOOTLOG_H__

#include "main.h"

/* 复位原因位掩码 */
#define BOOT_RST_POR    0x01U
#define BOOT_RST_PIN    0x02U
#define BOOT_RST_SOFT   0x04U
#define BOOT_RST_IWDG   0x08U
#define BOOT_RST_WWDG   0x10U
#define BOOT_RST_LPWR   0x20U

void BootLog_Init(void);
uint32_t BootLog_Count(void);
uint32_t BootLog_LastReset(void);
uint32_t BootLog_PrevReset(void);

#endif /* __BOOTLOG_H__ */
