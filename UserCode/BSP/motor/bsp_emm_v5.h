//
// Created by ye on 2026/10/29.
//
// Emm_V5 步进闭环驱动(BSP 层), 移植自 C 例程:
//   /home/ye/Documents/examples/例程_STM32F103/例程_STM32/串口_RS232_RS485通讯控制/STM32_串口通讯__位置模式
//     - BSP/Emm_V5.c/.h   命令库(逐字移植, 命令码/字节序/长度不变)
//     - BSP/usart.c       USART1 接收(改为 HAL 的 IDLE + DMA 实现)
//
// 与源例程的差异仅限串口底层:
//   - 源例程: SPL 的 RXNE 中断把字节压入软件 FIFO, IDLE 中断拼帧
//   - 本工程: HAL_UARTEx_ReceiveToIdle_DMA 在 IDLE 时直接给出整帧长度, 无需 FIFO
//   rxFrameFlag / rxCmd / rxCount 三个变量与源例程同名同义, 上层照旧轮询
//
// 用法:
//   Emm_V5_Init(&huart1);                        // 启动接收(115200 8N1, PB7=RX/PA9=TX)
//   Emm_V5_Read_Sys_Params(1, S_VER);            // 发命令
//   while (rxFrameFlag == false);                // 轮询应答
//   rxFrameFlag = false;                         // 取走并清标志
//   // rxCmd[0..rxCount-1] 为原始应答帧
//
//   // 或使用同步读:
//   uint8_t frame[EMM_V5_RX_SIZE], len;
//   if (Emm_V5_Read_Sync(1, S_VER, frame, &len, 50) == 0) { ... }
//

#ifndef INC_2026GCXL_BSP_EMM_V5_H
#define INC_2026GCXL_BSP_EMM_V5_H

#include "main.h"
#include "stdint.h"
#include <stdbool.h>

#include "bsp_uart.h"

/* 接收帧缓冲深度(等于 bsp_uart 的 FIFO_SIZE) */
#define EMM_V5_RX_SIZE FIFO_SIZE

#define ABS(x) ((x) > 0 ? (x) : -(x))

/* 系统参数类型(源库定义) */
typedef enum
{
        S_VER   = 0,  /* 读取固件版本和对应的硬件版本 */
        S_RL    = 1,  /* 读取读取相电阻和相电感 */
        S_PID   = 2,  /* 读取PID参数 */
        S_VBUS  = 3,  /* 读取总线电压 */
        S_CPHA  = 5,  /* 读取相电流 */
        S_ENCL  = 7,  /* 读取经过线性化校准后的编码器值 */
        S_TPOS  = 8,  /* 读取电机目标位置角度 */
        S_VEL   = 9,  /* 读取电机实时转速 */
        S_CPOS  = 10, /* 读取电机实时位置角度 */
        S_PERR  = 11, /* 读取电机位置误差角度 */
        S_FLAG  = 13, /* 读取使能/到位/堵转状态标志位 */
        S_Conf  = 14, /* 读取驱动参数 */
        S_State = 15, /* 读取系统状态参数 */
        S_ORG   = 16, /* 读取回零状态标志位 */
} SysParams_t;

/* 接收帧(与源例程同名同义, 由 bsp_uart.c 定义) */

/* 初始化: 绑定串口并启动接收, 返回 0 成功 */
uint8_t Emm_V5_Init(UART_HandleTypeDef *huart);

/* 源库底层发送函数(由 bsp_uart.c 实现) */
void usart_SendCmd(__IO uint8_t *cmd, uint8_t len);
void usart_SendByte(uint16_t data);

/*===| 命令库(与源例程完全一致) |===*/

void Emm_V5_Reset_CurPos_To_Zero(uint8_t addr);  /* 将当前位置清零 */
void Emm_V5_Reset_Clog_Pro(uint8_t addr);        /* 解除堵转保护 */
void Emm_V5_Read_Sys_Params(uint8_t addr, SysParams_t s);  /* 读取系统参数 */
void Emm_V5_Modify_Ctrl_Mode(uint8_t addr, bool svF, uint8_t ctrl_mode);  /* 修改开环/闭环控制模式 */
void Emm_V5_En_Control(uint8_t addr, bool state, bool snF);  /* 使能信号控制 */
void Emm_V5_Vel_Control(uint8_t addr, uint8_t dir, uint16_t vel, uint8_t acc, bool snF);  /* 速度模式 */
void Emm_V5_Pos_Control(uint8_t addr, uint8_t dir, uint16_t vel, uint8_t acc, uint32_t clk, bool raF, bool snF);  /* 位置模式 */
void Emm_V5_Stop_Now(uint8_t addr, bool snF);    /* 立即停止 */
void Emm_V5_Synchronous_motion(uint8_t addr);    /* 多机同步运动 */
void Emm_V5_Origin_Set_O(uint8_t addr, bool svF);  /* 设置单圈回零的零点位置 */
void Emm_V5_Origin_Modify_Params(uint8_t addr, bool svF, uint8_t o_mode, uint8_t o_dir, uint16_t o_vel, uint32_t o_tm, uint16_t sl_vel, uint16_t sl_ma, uint16_t sl_ms, bool potF);  /* 修改回零参数 */
void Emm_V5_Origin_Trigger_Return(uint8_t addr, uint8_t o_mode, bool snF);  /* 触发回零 */
void Emm_V5_Origin_Interrupt(uint8_t addr);      /* 强制中断并退出回零 */

uint8_t Collision_Calibrate(uint8_t addr);


/*===| 同步读辅助(独立于源库, 方便上层读取应答帧) |===*/

/* 发送读取命令并等待应答帧, 只返回原始帧不解析
 * 返回 0 成功(buf/len 有效), 1 未初始化/超时 */
uint8_t Emm_V5_Read_Sync(uint8_t addr, SysParams_t s, uint8_t *buf, uint8_t *len, uint32_t timeout_ms);

#endif //INC_2026GCXL_BSP_EMM_V5_H
