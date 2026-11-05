//
// Created by ye on 2026/10/28.
//

#include "app.h"

#include "../BSP/motor/bsp_emm_v5.h"
#include "bsp_servo.h"
#include "CAN_Driver.h"
#include "controller.h"
#include "usart.h"
#include "SRV/srv_gripper.h"

PID_t pid_lifting_speed = {};
PID_t pid_lifting_angle = {};

void App_Task(void *p)
{
        static float speed_max  = 1000;
        static float torque_max = 1000;
        int          i          = 0, j = 0;
        PID_Init(
                 &pid_lifting_speed,
                 torque_max, torque_max * 0.5f,
                 3,
                 0.04f, 0.005f, 0,
                 0, 0,
                 0.0f, 0,
                 0,
                 Integral_Limit | OutputFilter | ErrorHandle
                );

        PID_Init(
                 &pid_lifting_angle,
                 speed_max, speed_max * 0.5f,
                 0,
                 7.0f, 0, 0.6,
                 0, 0,
                 0.02f, 0,
                 0,
                 Integral_Limit | OutputFilter
                );


        // 碰撞校准示例: 上电执行一次. 调试时可在此处打断点看返回值
        // (0 成功 / 1 超时 / 2 堵转 / 3 应答异常)
        // uint8_t calib_result = Collision_Calibrate(CALIB_ADDR);
        // (void) calib_result;


        TickType_t xLastWakeTime = xTaskGetTickCount();

        for (;;)
        {
                i++;
                // 每 1s 切换一次夹爪, 用于观察任务是否正常运行
                if (i % 1000 == 0)
                {
                        if (j)
                        {
                                // Gripper_Release();
                        }
                        else
                        {
                                // Gripper_Grip();
                        }

                        j = !j;
                }

                vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1));
        }
}
