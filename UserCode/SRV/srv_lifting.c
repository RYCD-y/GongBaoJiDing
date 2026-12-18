//
// Created by ye on 2026/11/5.
//

#include "srv_lifting.h"

#include <stdlib.h>

#include "app.h"
#include "can.h"
#include "controller.h"
#include "Motor_DJI_Driver.h"
#include "FreeRTOS.h"
#include "task.h"
#include "vofa.h"

#define LIFTING_DOWN_ANGLE (-3600.0f * 20.0f)
#define LIFTING_UP_ANGLE 0.0f

void lifting_calibration()
{
        int i = 0;
        while (motor_lifting.Total_Angle_Speed_RPM > 10.0f || i < 1000)
        {
                lifting_setSpeed(5000);
                i++;
                vTaskDelay(1);
        }
        Motor_DJI_SendCurrent(&hcan1, 0x200, 0, 0, 0, 0);
        vTaskDelay(1);
        Motor_Set_Zero_Offset(&motor_lifting);
        lifting_setAngle(-3600.0f);
        Motor_Set_Zero_Offset(&motor_lifting);

}

void lifting_setSpeed(float speed)
{
        float target_torque = PID_Calculate(&pid_lifting_speed, motor_lifting.Total_Angle_Speed_RPM, speed);
        Motor_DJI_SendCurrent(&hcan1, 0x200, (int16_t) target_torque, 0, 0, 0);

}

void lifting_setAngle(float angle)
{
        while (fabs(motor_lifting.Total_Angle - angle) > 30.0f)
        {
                float target_speed  = PID_Calculate(&pid_lifting_angle, motor_lifting.Total_Angle, angle);
                float target_torque = PID_Calculate(&pid_lifting_speed, motor_lifting.Total_Angle_Speed_RPM, target_speed);
                Motor_DJI_SendCurrent(&hcan1, 0x200, (int16_t) target_torque, 0, 0, 0);
                vTaskDelay(1);
                VOFA_Send_Data(0, angle);
                VOFA_Send_Data(1, motor_lifting.Total_Angle);
                VOFA_Send_Data(2, target_torque);
        }
        Motor_DJI_SendCurrent(&hcan1, 0x200, 0, 0, 0, 0);
}


void lifting_up()
{
        lifting_setAngle(LIFTING_UP_ANGLE);
}

void lifting_down()
{
        lifting_setAngle(LIFTING_DOWN_ANGLE);
}
