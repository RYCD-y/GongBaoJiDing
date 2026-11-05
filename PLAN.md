# 移植 Emm_V5 步进闭环串口驱动（USART1）

## Context

为「碰撞校准」准备电机通信基础：把张大头 Emm_V5 闭环步进的**命令库**与**串口收发**移植到当前 STM32F407 工程。本次只做驱动与串口回调，不做上层校准逻辑。

来源：`/home/ye/Documents/examples/例程_STM32F103/例程_STM32/串口_RS232_RS485通讯控制/STM32_串口通讯__位置模式`

| 源文件 | 内容 | 处理方式 |
|---|---|---|
| `BSP/Emm_V5.c/.h` | 13 个命令帧构造函数，固定 `0x6B` 校验，无 CRC | **逐字移植**，命令码/字节序/长度不变 |
| `BSP/usart.c` | SPL 风格：RXNE→FIFO，IDLE→拼帧，暴露 `rxFrameFlag/rxCmd/rxCount` | 改写为 HAL 的 IDLE+DMA，**变量名与语义保持一致** |
| `DRIVERS/fifo.c/.h` | 128 深 8 位环形队列 | 不移植（HAL IDLE 回调直接给出本帧长度） |
| `BSP/board.c` | SPL 的 GPIO/USART/NVIC 初始化 | 不移植（CubeMX 已配好） |

当前工程现状（已确认）：

- USART1：`115200 8N1`，**PB7 = RX / PA9 = TX**（AF7，注意不是源例程的 PA10）
- USART1 已配置 RX DMA（`DMA2_Stream5`，NORMAL）、TX DMA（`DMA2_Stream7`）
- `Src/stm32f4xx_it.c` 已有 `USART1_IRQHandler → HAL_UART_IRQHandler(&huart1)`
- NVIC：USART1 / DMA2_Stream5 / DMA2_Stream7 均为优先级 5
- `UserCode/Common/vofa.c` 使用 `HAL_UARTEx_ReceiveToIdle_DMA` + `HAL_UART_RegisterRxEventCallback`，但 `VOFA_Ctor()` 尚未被调用，USART1 空闲
- CMake 会 glob `UserCode/**/*.c`，新增文件无需改构建脚本

## 已确认的决策

1. **碰撞校准方式：A** —— 用驱动器自带的「多圈无限位碰撞回零」（`o_mode = 2`，电机内部检测电流），STM32 只负责发命令/读结果。
2. **接收帧交付：轮询** —— 保留源库的 `rxFrameFlag` / `rxCmd` / `rxCount` 全局变量，上层按源例程方式轮询；不引入任务通知、消息队列。
3. **同步读接口：提供** —— 作为独立辅助函数（`Emm_V5_Read_Sync`），不修改原命令函数、不影响原逻辑。
4. **两个步进电机**挂在同一条 USART1 总线上，通过 `addr` 参数区分（默认地址 `1`，第二个地址由电机本体设置，驱动无需改动）。
5. **VOFA** 不占用 USART1；若将来接入，改绑 `huart6`（已确认 `115200 8N1`，PG14=TX / PG9=RX，带 DMA）。本次不改 `vofa.c`。

## Approach

新建 `UserCode/BSP/bsp_emm_v5.{h,c}`，分两层，尽量做到「命令函数零改动」：

1. **串口底层（HAL 版）**
   - 保留源函数名 `usart_SendByte()` / `usart_SendCmd()`，内部改用 `HAL_UART_Transmit()`（超时 10ms）。
   - 接收用 `HAL_UARTEx_ReceiveToIdle_DMA()` + `HAL_UART_RegisterRxEventCallback()`；IDLE 回调里等价实现源例程的 IDLE 分支：把本帧 `size` 字节拷进 `rxCmd[]`、置 `rxCount` / `rxFrameFlag`，然后重新挂起接收。
   - 不移植 FIFO：源例程用 FIFO 只是为了在 ISR 里缓存字节、IDLE 时拼帧；HAL 的 DMA+IDLE 回调已经直接给出「一帧」的长度，二者语义等价。

2. **命令层**
   - `BSP/Emm_V5.c` 的 13 个函数**函数体逐字保留**，只把 `#include "usart.h"` 改为 `#include "bsp_emm_v5.h"`；因为 `usart_SendCmd()` 同名保留，函数体无需任何改动。
   - 源 `usart.h` 中的 `rxFrameFlag / rxCmd / rxCount` 与 `SysParams_t` 原样搬进 `bsp_emm_v5.h`（`__IO` → `volatile`）。

3. **同步读辅助（新增，独立）**
   - `Emm_V5_Read_Sync(addr, s, buf, len, timeout_ms)`：清标志 → 调 `Emm_V5_Read_Sys_Params()` → 用 `HAL_GetTick()` 超时轮询 `rxFrameFlag` → 拷贝帧并返回结果。只读原始帧，不解析内容（解析留给上层碰撞校准逻辑）。
   - 不依赖 FreeRTOS，调度器启动前后都能用。

4. **并发**：按「不加功能、保持原逻辑」的要求，不加互斥锁；调用方保证串行发送（当前规划为单任务）。`HAL_UART_Transmit` 若返回 `HAL_BUSY` 会记录一个错误计数供调试。

## Files to modify

- 新增 `UserCode/BSP/motor/bsp_emm_v5.h` — `SysParams_t`、`EMM_V5_RX_SIZE`、收发变量声明、命令 API、同步读 API
- 新增 `UserCode/BSP/motor/bsp_emm_v5.c` — HAL 串口底层 + IDLE/DMA 接收 + 13 个命令函数 + 同步读
- 修改 `UserCode/APP/app.c` — 初始化时调用一次 `Emm_V5_Init(&huart1)` 启动接收（也可放在 `Src/freertos.c` 的 USER CODE 区）

## Reuse

- `HAL_UARTEx_ReceiveToIdle_DMA` / `HAL_UART_RegisterRxEventCallback`：与 `UserCode/Common/vofa.c` 相同的工程用法
- `HAL_UART_Transmit`：HAL 现有阻塞发送
- `HAL_GetTick`：同步读超时
- CMake `UserCode` glob：自动收集新文件与 include 目录
- `UserCode/Common/utils.h`：需要限幅时复用（本驱动暂不需要）

## API 草案

```c
/* 帧参数枚举沿用源库 */
typedef enum {
    S_VER = 0, S_RL = 1, S_PID = 2, S_VBUS = 3, S_CPHA = 5, S_ENCL = 7,
    S_TPOS = 8, S_VEL = 9, S_CPOS = 10, S_PERR = 11, S_FLAG = 13,
    S_Conf = 14, S_State = 15, S_ORG = 16,
} SysParams_t;

#define EMM_V5_RX_SIZE 128

extern volatile bool    rxFrameFlag;          /* 与源库同名 */
extern volatile uint8_t rxCmd[EMM_V5_RX_SIZE];
extern volatile uint8_t rxCount;

uint8_t Emm_V5_Init(UART_HandleTypeDef *huart);   /* 绑定串口 + 启动 IDLE/DMA 接收 */

/* 源库底层函数，同名保留 */
void usart_SendCmd(const uint8_t *cmd, uint8_t len);
void usart_SendByte(uint16_t data);

/* 源库命令，函数名/参数/函数体保持不变 */
void Emm_V5_Reset_CurPos_To_Zero(uint8_t addr);
void Emm_V5_Reset_Clog_Pro(uint8_t addr);
void Emm_V5_Read_Sys_Params(uint8_t addr, SysParams_t s);
void Emm_V5_Modify_Ctrl_Mode(uint8_t addr, bool svF, uint8_t ctrl_mode);
void Emm_V5_En_Control(uint8_t addr, bool state, bool snF);
void Emm_V5_Vel_Control(uint8_t addr, uint8_t dir, uint16_t vel, uint8_t acc, bool snF);
void Emm_V5_Pos_Control(uint8_t addr, uint8_t dir, uint16_t vel, uint8_t acc,
                        uint32_t clk, bool raF, bool snF);
void Emm_V5_Stop_Now(uint8_t addr, bool snF);
void Emm_V5_Synchronous_motion(uint8_t addr);
void Emm_V5_Origin_Set_O(uint8_t addr, bool svF);
void Emm_V5_Origin_Modify_Params(uint8_t addr, bool svF, uint8_t o_mode, uint8_t o_dir,
                                 uint16_t o_vel, uint32_t o_tm, uint16_t sl_vel,
                                 uint16_t sl_ma, uint16_t sl_ms, bool potF);
void Emm_V5_Origin_Trigger_Return(uint8_t addr, uint8_t o_mode, bool snF);
void Emm_V5_Origin_Interrupt(uint8_t addr);

/* 新增同步读辅助: 0 成功(帧写入 buf/len), 1 超时/未初始化 */
uint8_t Emm_V5_Read_Sync(uint8_t addr, SysParams_t s,
                         uint8_t *buf, uint8_t *len, uint32_t timeout_ms);
```

## Steps

- [x] `bsp_emm_v5.h`：`SysParams_t`、`EMM_V5_RX_SIZE`、`rxFrameFlag/rxCmd/rxCount` 声明、API 声明（含 `<stdbool.h>`）
- [x] `bsp_emm_v5.c` 串口底层：静态 `huart` 句柄、DMA 接收缓冲、`Emm_V5_Init`、RxEvent 回调、`usart_SendCmd/usart_SendByte`、发送错误计数
- [x] 逐字移植 13 个 `Emm_V5_*` 命令函数（只改 include）
- [x] 实现 `Emm_V5_Read_Sync`
- [x] 在 `app.c` 初始化处调用 `Emm_V5_Init(&huart1)`
- [x] 编译验证（`-Wall -Wextra` + 全工程 `ninja`）

## Verification

1. 全工程编译通过，无新增警告。
2. 逻辑分析仪 / USB 转串口接 **PB7(RX) / PA9(TX)**：
   - 调用 `Emm_V5_Read_Sys_Params(1, S_VER)`，线上应出现 `01 1F 6B`；
   - 电机返回帧能被 `rxFrameFlag/rxCmd/rxCount` 捕获，`Emm_V5_Read_Sync` 也能拿到同样的原始帧。
3. 接 Emm_V5 电机（地址 1）：
   - `S_VER` 读到固件版本 → 波特率/接线/校验正确；
   - `Emm_V5_Pos_Control(1, 0, 1000, 0, 3200, 0, 0)` 电机按预期转一圈；
   - 两个电机分别用 `addr=1` / 第二个地址测试，互不干扰。
4. 碰撞校准路径预验证（不写上层逻辑）：`Emm_V5_Origin_Modify_Params(1, 0, 2, ...)` 后 `Emm_V5_Origin_Trigger_Return(1, 2, 0)`，用 `rxFrameFlag` 轮询确认驱动器有回帧。

## 备注

- 源文件是 GBK 编码，移植后统一 UTF-8 中文注释，命令数值不变。
- `Emm_V5_Origin_Modify_Params` 里 `sl_vel/sl_ma/sl_ms`（碰撞回零检测转速/电流/时间）参数原样保留，上层调参时直接使用。
- 若后续 VOFA 要用串口，绑定 `huart6`，不要占用 `huart1`。
