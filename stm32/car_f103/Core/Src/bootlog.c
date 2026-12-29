#include "bootlog.h"

/* 用 Flash 最后一页（64KB 的 C8T6：0x0800FC00，1KB）保存开机日志：
 *   magic / 开机次数 / 本次复位原因 / 上次复位原因
 * 每次上电或复位时 BootLog_Init() 读旧记录、次数 +1、写回新记录。
 * 用途：拔掉串口线落地试跑后，重新接上串口就能从 BOOT 行看到期间是否发生过复位、复位了几次。
 * 注意：Flash 擦写寿命约 1 万次，仅调试期使用，不要高频循环调用。
 */
#define BOOTLOG_ADDR    0x0800FC00U
#define BOOTLOG_MAGIC   0x43415242U   /* 'CARB' */

typedef struct {
    uint32_t magic;
    uint32_t count;
    uint32_t last_rst;
    uint32_t prev_rst;
} BootLog_t;

static uint32_t s_count = 0U;
static uint32_t s_last_rst = 0U;
static uint32_t s_prev_rst = 0U;

/* 读取并清除 RCC 复位标志，转成位掩码 */
static uint32_t read_and_clear_reset_flags(void)
{
    uint32_t m = 0U;

    if (__HAL_RCC_GET_FLAG(RCC_FLAG_PORRST))  { m |= BOOT_RST_POR; }
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_PINRST))  { m |= BOOT_RST_PIN; }
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_SFTRST))  { m |= BOOT_RST_SOFT; }
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST)) { m |= BOOT_RST_IWDG; }
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_WWDGRST)) { m |= BOOT_RST_WWDG; }
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_LPWRRST)) { m |= BOOT_RST_LPWR; }

    __HAL_RCC_CLEAR_RESET_FLAGS();
    return m;
}

void BootLog_Init(void)
{
    s_last_rst = read_and_clear_reset_flags();

    const volatile uint32_t *p = (const volatile uint32_t *)BOOTLOG_ADDR;
    BootLog_t old;
    old.magic    = p[0];
    old.count    = p[1];
    old.last_rst = p[2];
    old.prev_rst = p[3];

    if (old.magic == BOOTLOG_MAGIC) {
        s_count    = old.count + 1U;
        s_prev_rst = old.last_rst;
    } else {
        s_count    = 1U;
        s_prev_rst = 0U;
    }

    uint32_t w[4];
    w[0] = BOOTLOG_MAGIC;
    w[1] = s_count;
    w[2] = s_last_rst;
    w[3] = s_prev_rst;

    HAL_FLASH_Unlock();
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_PGERR | FLASH_FLAG_WRPERR);

    FLASH_EraseInitTypeDef erase = {0};
    uint32_t page_err = 0U;
    erase.TypeErase   = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = BOOTLOG_ADDR;
    erase.NbPages     = 1U;

    if (HAL_FLASHEx_Erase(&erase, &page_err) == HAL_OK) {
        for (uint32_t i = 0U; i < 4U; i++) {
            HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, BOOTLOG_ADDR + i * 4U, w[i]);
        }
    }
    HAL_FLASH_Lock();
}

uint32_t BootLog_Count(void)
{
    return s_count;
}

uint32_t BootLog_LastReset(void)
{
    return s_last_rst;
}

uint32_t BootLog_PrevReset(void)
{
    return s_prev_rst;
}
