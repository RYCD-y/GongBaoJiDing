#ifndef __BSP_UART_H
#define __BSP_UART_H

#include <stdbool.h>

#include "main.h"
#include "usart.h"
#include "FreeRTOS.h"
#include "message_buffer.h"

/* 单帧最大长度 / DMA 接收缓冲深度 */
#define FIFO_SIZE 128

/* ZDT 驱动器命令间隔(ms): 每条命令之间必须留出处理时间, 否则会被丢弃 */
#ifndef EMM_V5_CMD_GAP_MS
#define EMM_V5_CMD_GAP_MS 5
#endif

/* 保留给上层轮询的最近一帧快照(bsp_uart_read 内部同步更新) */
extern __IO bool    rxFrameFlag;
extern __IO uint8_t rxCmd[FIFO_SIZE];
extern __IO uint8_t rxCount;

/* 初始化 USART1: 创建接收环形缓冲区并启动 IDLE + DMA 接收 */
void bsp_uart_init(void);

/* 清空接收缓冲区 */
void bsp_uart_flush(void);

/* 从接收环形缓冲区取一帧(阻塞 timeout_ms)
 * 返回帧长度, 0 表示超时/无数据 */
uint16_t bsp_uart_read(uint8_t *buf, uint16_t max_len, uint32_t timeout_ms);

void usart_SendCmd(__IO uint8_t *cmd, uint8_t len);
void usart_SendByte(uint16_t data);

#endif
