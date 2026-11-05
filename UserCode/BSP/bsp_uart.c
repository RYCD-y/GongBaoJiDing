#include "bsp_uart.h"

#include "task.h"

/**********************************************************
***	Emm_V5.0 串口收发 (HAL + FreeRTOS 环形缓冲区)
***	移植自 ZHANGDATOU 的 Emm_V5 例程
***	串口: USART1 (huart1)
***
***	接收:
***	  HAL_UARTEx_ReceiveToIdle_DMA()  —— IDLE 中断即一帧结束(参考
***	  QX_CK/Project/Commnuicate_Drivers/USART_Driver.c 的写法)
***	  HAL_UARTEx_RxEventCallback()    —— 本帧写入 FreeRTOS 环形缓冲区
***	  bsp_uart_read()                 —— 任务侧阻塞取一帧
***	发送:
***	  HAL_UART_Transmit()
**********************************************************/

/* DMA 接收缓冲 */
static uint8_t s_rx_dma_buf[FIFO_SIZE];

/* FreeRTOS 环形缓冲区(MessageBuffer 内部即 StreamBuffer, 保留帧边界) */
static MessageBufferHandle_t s_rx_mb = NULL;

__IO bool    rxFrameFlag = false;
__IO uint8_t rxCmd[FIFO_SIZE] = {0};
__IO uint8_t rxCount = 0;

/**
	* @brief   初始化 USART1: 创建环形缓冲区并启动 IDLE + DMA 接收
	* @param   无
	* @retval  无
	*/
void bsp_uart_init(void)
{
	if (s_rx_mb == NULL)
	{
		/* 每条消息带长度头, 容量按 2 帧留余量 */
		s_rx_mb = xMessageBufferCreate(FIFO_SIZE * 2u);
		configASSERT(s_rx_mb != NULL);
	}

	rxFrameFlag = false;
	rxCount     = 0;

	HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, FIFO_SIZE);
	__HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
}

/**
	* @brief   清空接收缓冲区
	* @param   无
	* @retval  无
	*/
void bsp_uart_flush(void)
{
	if (s_rx_mb != NULL)
	{
		xMessageBufferReset(s_rx_mb);
	}

	rxFrameFlag = false;
	rxCount     = 0;
}

/**
	* @brief   从环形缓冲区取一帧(任务上下文)
	* @param   buf     输出缓冲
	* @param   max_len 缓冲长度
	* @param   timeout_ms 超时(ms)
	* @retval  帧长度, 0 表示超时
	*/
uint16_t bsp_uart_read(uint8_t *buf, uint16_t max_len, uint32_t timeout_ms)
{
	size_t   n;
	uint16_t i;

	if (s_rx_mb == NULL || buf == NULL || max_len == 0u)
	{
		return 0;
	}

	n = xMessageBufferReceive(s_rx_mb, buf, max_len, pdMS_TO_TICKS(timeout_ms));

	if (n > 0u)
	{
		/* 同步一份最近帧快照, 兼容轮询用法 */
		if (n > FIFO_SIZE)
		{
			n = FIFO_SIZE;
		}
		for (i = 0; i < n; i++)
		{
			rxCmd[i] = buf[i];
		}
		rxCount     = (uint8_t) n;
		rxFrameFlag = true;
	}

	return (uint16_t) n;
}

/**
	* @brief   HAL 空闲/DMA 接收完成回调: 一帧结束
	* @param   huart 串口句柄
	* @param   Size  本帧长度
	* @retval  无
	*/
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
	BaseType_t woken = pdFALSE;

	if (huart->Instance != USART1)
	{
		return;
	}

	if (Size > FIFO_SIZE)
	{
		Size = FIFO_SIZE;
	}

	if (s_rx_mb != NULL && Size > 0u)
	{
		xMessageBufferSendFromISR(s_rx_mb, s_rx_dma_buf, Size, &woken);
	}

	/* 重新挂起接收 */
	HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, FIFO_SIZE);
	__HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);

	portYIELD_FROM_ISR(woken);
}

/**
	* @brief   HAL 错误回调: 重新挂起接收
	* @param   huart 串口句柄
	* @retval  无
	*/
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
	if (huart->Instance == USART1)
	{
		HAL_UARTEx_ReceiveToIdle_DMA(&huart1, s_rx_dma_buf, FIFO_SIZE);
		__HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
	}
}

/**
	* @brief   USART 发送多个字节
	* @param   cmd 待发送数据
	* @param   len 长度
	* @retval  无
	*/
void usart_SendCmd(__IO uint8_t *cmd, uint8_t len)
{
	HAL_UART_Transmit(&huart1, (uint8_t *) cmd, len, 10);

	/* 驱动器需要处理时间, 命令之间留间隔 */
	HAL_Delay(EMM_V5_CMD_GAP_MS);
}

/**
	* @brief   USART 发送一个字节
	* @param   data 待发送数据
	* @retval  无
	*/
void usart_SendByte(uint16_t data)
{
	uint8_t byte = (uint8_t) (data & (uint16_t) 0x01FF);

	HAL_UART_Transmit(&huart1, &byte, 1, 2);
}
