#ifndef __CAN_Driver__
#define __CAN_Driver__

#include "main.h"

extern uint16_t CAN1_Err_Ticker;
extern uint16_t CAN2_Err_Ticker;

void CAN_Init(void);

void CAN_Send_Data_STD(CAN_HandleTypeDef *hcan, uint16_t ID, uint8_t *TX_Data);
void CAN_Send_Data_EXD(CAN_HandleTypeDef *hcan, uint32_t ID, uint8_t *TX_Data, uint8_t Length);

void CAN_Filter_Init(CAN_HandleTypeDef *hcan);

#endif
