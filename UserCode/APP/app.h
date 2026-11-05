//
// Created by ye on 2026/10/28.
//

#ifndef GONGBAOJIDING_APP_H
#define GONGBAOJIDING_APP_H
#include "controller.h"
#include "FreeRTOS.h"
#include "task.h"

extern PID_t pid_lifting_speed;
extern PID_t pid_lifting_angle;

void App_Task(void *p);

#endif //GONGBAOJIDING_APP_H
