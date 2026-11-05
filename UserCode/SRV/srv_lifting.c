//
// Created by ye on 2026/11/5.
//

#include "srv_lifting.h"

#include "app.h"
#include "can.h"
#include "controller.h"
#include "Motor_DJI_Driver.h"
#include "FreeRTOS.h"
#include "task.h"

#define LIFTING_UP_ANGLE 0.0f
#define LIFTING_DOWN_ANGLE 0.0f

void lifting_calibration()
{
        Motor_DJI_SendCurrent(&hcan1, 0x200, 100, 0, 0, 0);
        vTaskDelay(100);
        while (motor_lifting.Total_Angle_Speed_RPM > 10.0f);

        Motor_DJI_SendCurrent(&hcan1, 0x200, 0, 0, 0, 0);
        Motor_Set_Zero_Offset(&motor_lifting);
}

void lifting_setAngle(float angle)
{
        while(motor_lifting.Total_Angle - angle > .0f)
        {
                float target_speed = PID_Calculate(&pid_lifting_angle, motor_lifting.Total_Angle, angle);
                float target_torque = PID_Calculate(&pid_lifting_speed, motor_lifting.Total_Angle_Speed_RPM, target_speed);
                Motor_DJI_SendCurrent(&hcan1, 0x200, (int16_t)target_torque, 0, 0, 0);
                vTaskDelay(1);
        }
}


void lifting_up()
{
        lifting_setAngle(LIFTING_UP_ANGLE);
}
void lifting_down()
{
        lifting_setAngle(LIFTING_DOWN_ANGLE);

}
