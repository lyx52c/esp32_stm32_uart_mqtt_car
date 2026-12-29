#include "serial_port.h"
#include "bsp_config.h"
#include <string.h>

extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart2;

/* ============================================================
 * 每个串口一个 64 字节环形缓冲
 * 规则：中断里只做两件事——收 1 字节入队、重开接收
 *       解析指令全部放主循环（防止中断里延时卡死）
 * ============================================================ */
#define RX_BUF_SIZE 64U

typedef struct {
    volatile uint8_t buf[RX_BUF_SIZE];
    volatile uint8_t head;    /* 写入位置（中断里移动） */
    volatile uint8_t tail;    /* 读出位置（主循环里移动） */
} Ring_t;

static Ring_t  s_ring[SERIAL_PORT_NUM];
static uint8_t s_rx_byte[SERIAL_PORT_NUM];   /* HAL 接收用的单字节缓存 */

void Serial_Init(void)
{
    memset((void *)s_ring, 0, sizeof(s_ring));

    /* 启动调试口接收中断（USART1 的 NVIC 已在 CubeMX 里使能） */
    HAL_UART_Receive_IT(&huart1, &s_rx_byte[SERIAL_DEBUG], 1U);

#if CFG_USE_LINK_UART
    /* ESP32 通信口，二期用；需要 CubeMX 里打开 USART2 global interrupt */
    HAL_UART_Receive_IT(&huart2, &s_rx_byte[SERIAL_LINK], 1U);
#endif
}

int Serial_ReadByte(serial_port_t port)
{
    Ring_t *r;

    if (port >= SERIAL_PORT_NUM) {
        return -1;
    }
    r = &s_ring[port];

    if (r->tail == r->head) {
        return -1;                      /* 缓冲空 */
    }

    uint8_t c = r->buf[r->tail];
    r->tail = (uint8_t)((r->tail + 1U) % RX_BUF_SIZE);
    return (int)c;
}

void Serial_SendByte(serial_port_t port, uint8_t c)
{
    UART_HandleTypeDef *h = (port == SERIAL_DEBUG) ? &huart1 : &huart2;
    HAL_UART_Transmit(h, &c, 1U, 20U);
}

void Serial_SendString(serial_port_t port, const char *s)
{
    UART_HandleTypeDef *h = (port == SERIAL_DEBUG) ? &huart1 : &huart2;
    HAL_UART_Transmit(h, (uint8_t *)s, (uint16_t)strlen(s), 100U);
}

/* 串口接收完成中断回调：只入队，不做任何耗时动作 */
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        Ring_t *r = &s_ring[SERIAL_DEBUG];
        uint8_t next = (uint8_t)((r->head + 1U) % RX_BUF_SIZE);
        if (next != r->tail) {          /* 缓冲满则丢弃新字节 */
            r->buf[r->head] = s_rx_byte[SERIAL_DEBUG];
            r->head = next;
        }
        HAL_UART_Receive_IT(&huart1, &s_rx_byte[SERIAL_DEBUG], 1U);
    }
#if CFG_USE_LINK_UART
    else if (huart->Instance == USART2) {
        Ring_t *r = &s_ring[SERIAL_LINK];
        uint8_t next = (uint8_t)((r->head + 1U) % RX_BUF_SIZE);
        if (next != r->tail) {
            r->buf[r->head] = s_rx_byte[SERIAL_LINK];
            r->head = next;
        }
        HAL_UART_Receive_IT(&huart2, &s_rx_byte[SERIAL_LINK], 1U);
    }
#endif
}
