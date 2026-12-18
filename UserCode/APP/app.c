//
// Created by ye on 2026/10/28.
//

#include "app.h"

#include <math.h>

#include "bsp_buzzer.h"
#include "../BSP/motor/bsp_emm_v5.h"
#include "bsp_servo.h"
#include "bsp_usb_cdc.h"
#include "can.h"
#include "CAN_Driver.h"
#include "controller.h"
#include "Motor_DJI_Driver.h"
#include "srv_gantry.h"
#include "srv_lifting.h"
#include "usart.h"
#include "vofa.h"
#include "SRV/srv_gripper.h"

PID_t pid_lifting_speed = {};
PID_t pid_lifting_angle = {};

static void grab()
{
        Gripper_Release();
        vTaskDelay(500);

        lifting_down();

        Gripper_Grip();
        vTaskDelay(500);

        lifting_up();
        vTaskDelay(500);

}
static void release()
{
        Gripper_Release();
        vTaskDelay(500);
}

/* 龙门画圆 demo: 圆心 (R, R), 半径 10mm, 36 段近似 */
static void Gantry_CircleDemo(void)
{
        const float radius = 1.0f;
        const float center = radius + 0.0f;
        const int   seg    = 36;
        const float pi     = 3.14159265f;

        for (int k = 0; k <= seg; k++)
        {
                float th = 2.0f * pi * (float) k / (float) seg;

                Gantry_MoveTo(center + radius * cosf(th),
                              center + radius * sinf(th),
                              GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
                Gantry_WaitIdle(GANTRY_MOVE_WAIT);
        }

        /* 画完回原点 */
        Gantry_MoveTo(0.0f, 0.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
        Gantry_WaitIdle(GANTRY_MOVE_WAIT);
}
                        UsbPos_t usb_pos;

void App_Task(void *p)
{
        static float speed_max  = 120000;
        static float torque_max = 24000;
        int          i          = 0, j = 0;
        PID_Init(
                 &pid_lifting_speed,
                 torque_max, torque_max * 0.5f,
                 3,
                 15.0f, 0.0f, 0,
                 0, 0,
                 0.0f, 0,
                 0,
                 Integral_Limit | OutputFilter | ErrorHandle
                );

        PID_Init(
                 &pid_lifting_angle,
                 speed_max, speed_max * 0.5f,
                 0,
                 7.0f, 0, 0.6f,
                 0, 0,
                 0.02f, 0,
                 0,
                 Integral_Limit | OutputFilter
                );

        Gripper_Init();
        // 绑定 USART1(115200 8N1, PB7=RX / PA9=TX)并启动 Emm_V5 接收
        Emm_V5_Init(&huart1);

        // 启动 CAN1 / CAN2(波特率由 CubeMX 配, 过滤器与中断在 CAN_Driver 里)
        CAN_Init();

        vTaskDelay(2000);


        // 龙门平台: 探测两台 ZDT -> 开机碰撞回零 -> 画一个圆
        // if (Gantry_Init() == 0)
        // {
        //         if (Gantry_Home() == 0)
        //         {
        // Buzzer_SetSoundEffect(Buzzer_SoundEffect_SuperCap_ON);
        // Gantry_CircleDemo();
        //         }
        // }


        // lifting_calibration();
        vTaskDelay(1000);
        // Gantry_MoveTo(1.0f, 1.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);

        TickType_t xLastWakeTime = xTaskGetTickCount();

        for (;;)
        {
                i++;
                {
                        if (UsbPos_Receive(&usb_pos))
                        {
                                VOFA_Send_Data(0, usb_pos.x);
                                VOFA_Send_Data(1, usb_pos.y);
                        }
                }
                // 每 1s 切换一次夹爪, 用于观察任务是否正常运行
                if (i % 1000 == 0)
                {
                        // Gantry_MoveTo(0.0f, 0.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
                        // Gantry_WaitIdle(GANTRY_MOVE_WAIT);
                        // grab();
                        //
                        // Gantry_MoveTo(4.0f, 4.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
                        // Gantry_WaitIdle(GANTRY_MOVE_WAIT);
                        // release();
                        //
                        // Gantry_MoveTo(0.0f, 0.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
                        // Gantry_WaitIdle(GANTRY_MOVE_WAIT);
                        // grab();
                        //
                        // Gantry_MoveTo(4.0f, 0.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
                        // Gantry_WaitIdle(GANTRY_MOVE_WAIT);
                        // release();
                        //
                        // Gantry_MoveTo(0.0f, 0.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
                        // Gantry_WaitIdle(GANTRY_MOVE_WAIT);
                        // grab();
                        //
                        // Gantry_MoveTo(0.0f, 4.0f, GANTRY_MOVE_VEL, GANTRY_MOVE_ACC);
                        // Gantry_WaitIdle(GANTRY_MOVE_WAIT);
                        // release();


                        if (j)
                        {}
                        else
                        {}
                        j = !j;
                }
                vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1));
        }
}
