# 龙门（CoreXY）限位开关回零方案

## Context

- 机械：CoreXY，两台 ZDT Emm_V5（ID1/ID2，USART1），皮带传动。
- 放弃堵转碰撞回零（皮带打滑导致电流/转速判据失效）。
- 改用**限位开关**：X/Y 各一个，接到 STM32，由 STM32 自己跑回零状态机。
- 现有 `UserCode/SRV/srv_gantry.c`：`Gantry_Home()` 走的是驱动器 `o_mode=2`（碰撞），需要改成限位回零。

## 为什么不直接用 ZDT 驱动器的限位输入

手册（`Emm_V5.0步进闭环驱动说明书Rev1.3`）里，驱动器限位输入有两种复用：

- `P_Pul = ESI_RCO`：脉冲口复用为限位输入 + 到位输出（串口保持 `UART_FUN` 可用）
- `P_Serial = ESI_ALO`：通讯口 R/A/H 复用为限位输入，**会占用串口**

用它们做 CoreXY 回零的问题：

1. **单机逻辑**：驱动器检测到自己的限位就停自己。CoreXY 撞 X 限位时必须 A、B 两台**同时**停（按运动学协调），单机限位做不到联动，另一台还在转会拉斜皮带。
2. **一分二接线**：要让两台同时停，X 限位要同时接两台驱动器的限位口，Y 也要，共 4 根线，且两台驱动器的限位极性/脱开行为必须一致。
3. **脱开不同步**：`o_mode=3` 撞限位后的回退/寻零由各驱动器独立执行，两台不同步会把平台拉歪。
4. `P_Serial=ESI_ALO` 还会把串口占掉，无法再用串口控制。

结论：**ZDT 自带限位回零不适合 CoreXY**，限位开关应接 STM32，由 STM32 读限位后同步停两台电机。

## 硬件方案（C 板没有专用带滤波的中断输入）

「专用带滤波的中断输入」不是必需的：限位是慢速信号，稳定性取决于**整形/隔离**和**布线**，不取决于引脚本身。
按可靠性三档，推荐 A 或 B：

### A. 工业 NPN 传感器 + 光耦隔离模块（最稳，推荐）

- 限位用 10~30V NPN 常开接近/光电开关（如 LJ12A3-4-Z/BX、EE-SX670 系列）
- 经现成光耦隔离板（4/8 路，24V → 3.3V 输出，自带 RC/施密特）进 STM32 GPIO
- 优点：完全隔离电机动力回路，输出干净；缺点：体积/成本略高

### B. 3.3V/5V 开关 + 施密特整形（体积小、成本低）

```
3.3V ──[10kΩ]──┬── 74LVC1G14(施密特) ── STM32 GPIO(输入)
                │
              [100nF]
                │
               GND
                │
           限位开关(常开) ── GND
```

- 只有 RC 的问题：边沿变缓，直接进普通 GPIO（无施密特）时在阈值附近可能多次翻转；
  **RC 后面加一级施密特（74LVC1G14 / 74HC14）整形**，输出干净，比纯 RC 稳得多。
- 开关选常开微动（接 GND）或 NPN 光电（输出上拉到 3.3V）

### C. 不外加元件（仅桌面/低干扰环境可用）

- GPIO 内部上拉 + 2ms 采样 + 连续 5 次一致消抖（10ms）
- 回零时同时监控 `S_PERR`（位置误差）兜底：限位没触发但位置误差持续增大也停

### 布线（三档都适用）

- 限位线用双绞/屏蔽线，屏蔽层单端接 GND，远离电机动力线/PWM 线
- 限位回路地就近单点接 MCU 地
- 选 2 个空闲 GPIO：PA1/PA2/PA3、PB1/PB2/PB8/PB9、PE0~PE8 等（避开 ADC 专用脚与已用脚）
- 不用 EXTI 直接停电机，用定时采样 + 消抖

## 软件方案

在 `UserCode/SRV/srv_gantry.c` 里实现（或新建 `bsp_limit.c` 放 GPIO 读取）：

1. **限位读取**：`Gantry_LimitX()` / `Gantry_LimitY()` → 读 GPIO（上拉，低电平=触发），内部做 2ms×3 次消抖。
2. **回零状态机**（`Gantry_Home()` 重写）：
   - X 轴：
     - 两台电机用速度模式（`Emm_V5_Vel_Control`，snF=true + 同步广播），慢速 30~60 RPM，方向按 CoreXY 运动学（A、B 同向 → 平台走 -X）
     - 每 2ms 轮询 X 限位；触发后两台**同步 Stop**（`Emm_V5_Stop_Now(addr, true)` × 2 + `Emm_V5_Synchronous_motion(0)`）
     - （可选二次精找）反向走 3mm 脱开 → 更低速再逼近 → 触发 → 同步 Stop
   - Y 轴：A、B 反向 → 平台走 -Y，同样流程
   - 完成后：`Gantry_SetPos(0, 0)`；可选 `Emm_V5_Reset_CurPos_To_Zero` 让驱动器内部位置清零
   - 全程 30s 超时保护
3. **同步停止**：
   ```c
   Emm_V5_Stop_Now(GANTRY_ADDR_A, true);
   vTaskDelay(pdMS_TO_TICKS(5));
   Emm_V5_Stop_Now(GANTRY_ADDR_B, true);
   vTaskDelay(pdMS_TO_TICKS(5));
   Emm_V5_Synchronous_motion(0);
   ```
4. **复用**：
   - `Emm_V5_Vel_Control` / `Emm_V5_Stop_Now` / `Emm_V5_Synchronous_motion`：`UserCode/BSP/motor/bsp_emm_v5.c`
   - `Emm_V5_Read_Sync`（读 `S_FLAG`/`S_ORG` 判到位/状态）
   - `Gantry_SetPos` / `Gantry_MoveRel` 已有
   - 按键 `Key_Task` 的 20ms 轮询风格可作参考（`UserCode/BSP/bsp_key.c`）

## 待确认（需要用户回答）

1. 限位开关类型和电压：机械常开微动、还是 NPN 光电（5V/24V）？
2. C 板上哪两个空闲引脚方便引出（或让用户指定 PB1/PB2 等）？
3. 回零精度要求：是否需要「撞→脱开→二次慢速逼近」的精找流程？
4. 是否要回零完成后把驱动器内部位置也清零（`Emm_V5_Reset_CurPos_To_Zero`）？
