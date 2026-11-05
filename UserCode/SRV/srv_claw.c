//
// Created by ye on 2026/11/5.
//

#include "srv_claw.h"

#include "bsp_servo.h"
#include "srv_gripper.h"


void Claw_Grab()
{

        Gripper_Grip();
}
void Claw_Release();