//
// Created by ye on 2026/10/30.
//
// CoreXY 龙门平台服务层(SRV)
//   - 两个 ZDT(Emm_V5) 步进闭环通过 USART1 控制
//   - 运动学: pA = x + y, pB = x - y
//   - 开机回零: 两次多圈无限位碰撞回零(先 X 后 Y), 完成后角落为 (0,0)
//   - 所有参数集中在下方宏里, 首次测试给了保守值
//

#ifndef GONGBAOJIDING_SRV_GANTRY_H
#define GONGBAOJIDING_SRV_GANTRY_H

#include <stdint.h>

/*===| 电机地址 |===*/
#define GANTRY_ADDR_A 1
#define GANTRY_ADDR_B 2

/*===| 机械参数(需实测标定) ===*/
/* 每毫米脉冲数: 200 * 细分 / (皮带轮齿数 * 齿距) 或直接实测 100mm 读编码器 */
#define GANTRY_PULSE_PER_MM (200.0f * 16.0f)

/* 电机安装方向取反(实测后按需改 0/1) */
#define GANTRY_A_INVERT 0
#define GANTRY_B_INVERT 0

/*===| 回零参数(首次测试保守值) ===*/
/* 手册 Rev1.3 范围(超出会被驱动器拒绝, 0x4C 返回 00 EE):
 *   回零速度 O_Vel         30 ~ 300 RPM
 *   回零超时 O_Tmo_Ms      2000 ~ 20000 ms
 *   碰撞检测转速 O_SL_Rpm  30 ~ 300 RPM
 *   碰撞检测电流 O_SL_Ma   400 ~ 3000 mA
 *   碰撞检测时间 O_SL_Ms   20 ~ 200 ms
 */
#define GANTRY_HOME_VEL     60    /* 回零速度 RPM */
#define GANTRY_HOME_O_TM    12000 /* 驱动器内部回零超时 ms */
#define GANTRY_HOME_SL_VEL  100   /* 碰撞检测转速 RPM */
#define GANTRY_HOME_SL_MA   400   /* 碰撞检测电流 mA(实测运行电流略大) */
#define GANTRY_HOME_SL_MS   100   /* 碰撞检测时间 ms(20 太易误触发) */
#define GANTRY_HOME_DELAY   300   /* 触发后等待进入回零状态 ms */
#define GANTRY_HOME_WAIT    15000 /* 主机等待回零完成 ms */

/* 回零方向: 0=CW, 1=CCW. 第一遍两电机同向(平台走 -X), 第二遍反向(平台走 -Y) */
#define GANTRY_HOME_DIR_A 1
#define GANTRY_HOME_DIR_B 1

/*===| 运动参数(首次测试保守值) ===*/
#define GANTRY_MOVE_VEL     1500   /* RPM */
#define GANTRY_MOVE_ACC     500   /* 0~255, 越小越缓 */
#define GANTRY_MOVE_WAIT    20000 /* 单次移动等待到位超时 ms */

/* 探测两台电机是否在线(读版本). 返回 0 正常, 1 A 无应答, 2 B 无应答 */
uint8_t Gantry_Init(void);

/* 开机回零: 两次碰撞回零(先 X 后 Y). 返回 0 成功, 1 X 回零失败, 2 Y 回零失败 */
uint8_t Gantry_Home(void);

/* 相对/绝对移动(mm), 返回 0 成功 */
uint8_t Gantry_MoveRel(float dx_mm, float dy_mm, uint16_t vel, uint8_t acc);
uint8_t Gantry_MoveTo(float x_mm, float y_mm, uint16_t vel, uint8_t acc);

/* 等待两轴到位, 返回 0 成功 */
uint8_t Gantry_WaitIdle(uint32_t timeout_ms);

/* 本地坐标(mm), 回零后为 (0,0) */
void Gantry_GetPos(float *x_mm, float *y_mm);
void Gantry_SetPos(float x_mm, float y_mm);

#endif //GONGBAOJIDING_SRV_GANTRY_H
