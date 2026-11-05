//
// Created by ye on 2026/10/30.
//
// CoreXY 龙门平台服务层(SRV)实现: 见 srv_gantry.h
//

#include "srv_gantry.h"

#include <math.h>

#include "bsp_emm_v5.h"

#include "FreeRTOS.h"
#include "task.h"

/* 本地坐标(mm), 回零后为 (0,0) */
static float s_x_mm = 0.0f;
static float s_y_mm = 0.0f;

/*===| 内部工具 |===*/

// 脉冲方向: 0=CW, 其余=CCW, 可按安装方向取反
static uint8_t gantry_dir(int32_t pulse, uint8_t invert)
{
        uint8_t dir = (pulse >= 0) ? 0u : 1u;

        return invert ? (uint8_t) !dir : dir;
}

static uint32_t gantry_abs(int32_t pulse)
{
        return (pulse >= 0) ? (uint32_t) pulse : (uint32_t) (-pulse);
}

// 读一次系统参数, 把状态字节放到 status(应答帧 [addr, 功能码, 状态, 0x6B])
static uint8_t gantry_read_status(uint8_t addr, SysParams_t s, uint8_t *status)
{
        uint8_t f[EMM_V5_RX_SIZE];
        uint8_t l = 0;

        if (Emm_V5_Read_Sync(addr, s, f, &l, 100) != 0 || l < 3)
        {
                return 1;
        }

        *status = f[2];

        return 0;
}

// 等回零结束: S_ORG 回零状态位
//   bit0 编码器就绪 / bit1 校准表就绪 / bit2 正在回零 / bit3 回零失败
static uint8_t gantry_wait_org(uint8_t addr, uint32_t timeout_ms)
{
        uint8_t  status;
        uint32_t start = HAL_GetTick();

        while ((HAL_GetTick() - start) < timeout_ms)
        {
                if (gantry_read_status(addr, S_ORG, &status) == 0)
                {
                        if (status & 0x08)
                        {
                                return 2;   // 回零失败
                        }
                        if ((status & 0x04) == 0)
                        {
                                return 0;   // 不在回零中 -> 结束
                        }
                }

                vTaskDelay(pdMS_TO_TICKS(20));
        }

        return 1;   // 超时
}

// 等到位: S_FLAG bit1 = 1
static uint8_t gantry_wait_inpos(uint8_t addr, uint32_t timeout_ms)
{
        uint8_t  status;
        uint32_t start = HAL_GetTick();

        while ((HAL_GetTick() - start) < timeout_ms)
        {
                if (gantry_read_status(addr, S_FLAG, &status) == 0 && (status & 0x02))
                {
                        return 0;
                }

                vTaskDelay(pdMS_TO_TICKS(20));
        }

        return 1;
}

// 一次碰撞回零: 两台电机按给定方向同步触发, 撞限位后各自停止并清零
static uint8_t gantry_home_pass(uint8_t dir_a, uint8_t dir_b)
{
        Emm_V5_Origin_Modify_Params(GANTRY_ADDR_A,
                                    false, 2, dir_a,
                                    GANTRY_HOME_VEL, GANTRY_HOME_O_TM,
                                    GANTRY_HOME_SL_VEL, GANTRY_HOME_SL_MA, GANTRY_HOME_SL_MS,
                                    false);
        vTaskDelay(pdMS_TO_TICKS(20));

        Emm_V5_Origin_Modify_Params(GANTRY_ADDR_B,
                                    false, 2, dir_b,
                                    GANTRY_HOME_VEL, GANTRY_HOME_O_TM,
                                    GANTRY_HOME_SL_VEL, GANTRY_HOME_SL_MA, GANTRY_HOME_SL_MS,
                                    false);
        vTaskDelay(pdMS_TO_TICKS(100));

        // snF=true 先缓存, 再广播同步触发, 避免两台先后起步把平台拉斜
        Emm_V5_Origin_Trigger_Return(GANTRY_ADDR_A, 2, true);
        vTaskDelay(pdMS_TO_TICKS(20));
        Emm_V5_Origin_Trigger_Return(GANTRY_ADDR_B, 2, true);
        vTaskDelay(pdMS_TO_TICKS(20));
        Emm_V5_Synchronous_motion(0);

        vTaskDelay(pdMS_TO_TICKS(GANTRY_HOME_DELAY));

        uint8_t ret;

        ret = gantry_wait_org(GANTRY_ADDR_A, GANTRY_HOME_WAIT);
        if (ret != 0)
        {
                return ret;   // 1 超时 / 2 回零失败
        }

        ret = gantry_wait_org(GANTRY_ADDR_B, GANTRY_HOME_WAIT);
        if (ret != 0)
        {
                return ret;
        }

        return 0;
}

/*===| 对外接口 |===*/

uint8_t Gantry_Init(void)
{
        uint8_t f[EMM_V5_RX_SIZE];
        uint8_t l = 0;

        s_x_mm = 0.0f;
        s_y_mm = 0.0f;

        // 先探测两台是否在线, 避免回零时白等
        if (Emm_V5_Read_Sync(GANTRY_ADDR_A, S_VER, f, &l, 100) != 0)
        {
                return 1;
        }
        if (Emm_V5_Read_Sync(GANTRY_ADDR_B, S_VER, f, &l, 100) != 0)
        {
                return 2;
        }

        Emm_V5_En_Control(GANTRY_ADDR_A, true, false);
        vTaskDelay(pdMS_TO_TICKS(20));
        Emm_V5_En_Control(GANTRY_ADDR_B, true, false);
        vTaskDelay(pdMS_TO_TICKS(100));

        return 0;
}

uint8_t Gantry_Home(void)
{
        // 第一遍: A、B 同向 -> 平台沿 -X 撞限位
        if (gantry_home_pass(GANTRY_HOME_DIR_A, GANTRY_HOME_DIR_B) != 0)
        {
                return 1;
        }
        vTaskDelay(pdMS_TO_TICKS(300));

        // 第二遍: A、B 反向 -> 平台沿 -Y 撞限位
        if (gantry_home_pass(GANTRY_HOME_DIR_A, (uint8_t) !GANTRY_HOME_DIR_B) != 0)
        {
                return 2;
        }

        // 两遍后平台停在角落, 驱动器内部位置已清零
        s_x_mm = 0.0f;
        s_y_mm = 0.0f;

        return 0;
}

uint8_t Gantry_MoveRel(float dx_mm, float dy_mm, uint16_t vel, uint8_t acc)
{
        int32_t pa;
        int32_t pb;

        // CoreXY 运动学
        pa = (int32_t) lroundf((dx_mm + dy_mm) * GANTRY_PULSE_PER_MM);
        pb = (int32_t) lroundf((dx_mm - dy_mm) * GANTRY_PULSE_PER_MM);

        Emm_V5_Pos_Control(GANTRY_ADDR_A, gantry_dir(pa, GANTRY_A_INVERT),
                           vel, acc, gantry_abs(pa), false, true);
        vTaskDelay(pdMS_TO_TICKS(10));

        Emm_V5_Pos_Control(GANTRY_ADDR_B, gantry_dir(pb, GANTRY_B_INVERT),
                           vel, acc, gantry_abs(pb), false, true);
        vTaskDelay(pdMS_TO_TICKS(10));

        // 同步启动
        Emm_V5_Synchronous_motion(0);

        s_x_mm += dx_mm;
        s_y_mm += dy_mm;

        return 0;
}

uint8_t Gantry_MoveTo(float x_mm, float y_mm, uint16_t vel, uint8_t acc)
{
        return Gantry_MoveRel(x_mm - s_x_mm, y_mm - s_y_mm, vel, acc);
}

uint8_t Gantry_WaitIdle(uint32_t timeout_ms)
{
        uint32_t start = HAL_GetTick();

        if (gantry_wait_inpos(GANTRY_ADDR_A, timeout_ms) != 0)
        {
                return 1;
        }

        // 剩余时间给 B 轴
        if ((HAL_GetTick() - start) < timeout_ms)
        {
                if (gantry_wait_inpos(GANTRY_ADDR_B, timeout_ms - (HAL_GetTick() - start)) != 0)
                {
                        return 2;
                }
        }
        else
        {
                return 2;
        }

        return 0;
}

void Gantry_GetPos(float *x_mm, float *y_mm)
{
        if (x_mm != NULL)
        {
                *x_mm = s_x_mm;
        }
        if (y_mm != NULL)
        {
                *y_mm = s_y_mm;
        }
}

void Gantry_SetPos(float x_mm, float y_mm)
{
        s_x_mm = x_mm;
        s_y_mm = y_mm;
}
