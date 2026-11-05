//=====================================================================================
//                    CAN_Driver[CAN通信驱动, 普通 bxCAN 版]
//      包含了一些CAN通信相关的封装好的函数
//
//      CAN初始化 CAN_Init(void)
//      CAN发送   CAN_Send_Data_STD / CAN_Send_Data_EXD
//      接收回调   HAL_CAN_RxFifo0MsgPendingCallback, 默认按大疆电机反馈 ID 分发
//=====================================================================================

#include "CAN_Driver.h"

#include "can.h"
#include "Motor_DJI_Driver.h"
#include "Motor_Driver.h"

uint16_t CAN1_Err_Ticker;
uint16_t CAN2_Err_Ticker;

uint8_t CAN_RX_Data1[8];

/**
 * @brief  CAN 接收回调(FIFO0)
 * @note   默认按大疆电机反馈 ID 0x201~0x208 分发, 其他帧交给 CAN_Rx_Callback
 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan)
{
	CAN_RxHeaderTypeDef RxHeader;

	if (HAL_CAN_GetRxMessage(hcan, CAN_RX_FIFO0, &RxHeader, CAN_RX_Data1) != HAL_OK)
	{
		return;
	}

	if (hcan->Instance == CAN1)
	{
		CAN1_Err_Ticker = 0;
	}
	else if (hcan->Instance == CAN2)
	{
		CAN2_Err_Ticker = 0;
	}

	/* 只处理标准帧 */
	if (RxHeader.IDE != CAN_ID_STD)
	{
		return;
	}

	uint32_t CAN_RX_ID = RxHeader.StdId;

	/*===| 大疆电机反馈 (M3508/M2006, 0x201~0x208) |===*/
	switch (CAN_RX_ID)
	{
	case 0x201: Motor_DJI_Storage_Data(CAN_RX_Data1, &motor_lifting); break;
	default:   break;
	}


}



//CAN-发送标准帧(普通CAN, CANID，发送数据数组（八字节）)
void CAN_Send_Data_STD(CAN_HandleTypeDef *hcan, uint16_t ID, uint8_t *TX_Data)
{
	CAN_TxHeaderTypeDef TxHeader;
	uint32_t TxMailbox;
	uint32_t OverTick = 0;

	TxHeader.StdId = ID;
	TxHeader.ExtId = 0;
	TxHeader.IDE = CAN_ID_STD;
	TxHeader.RTR = CAN_RTR_DATA;
	TxHeader.DLC = 8;
	TxHeader.TransmitGlobalTime = DISABLE;

	while (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0)
	{
		if (++OverTick > 1000)
		{
			break;
		}
	}

	HAL_CAN_AddTxMessage(hcan, &TxHeader, TX_Data, &TxMailbox);
}

//CAN-发送拓展帧(普通CAN, CANID，发送数据数组，发送数据长度）
void CAN_Send_Data_EXD(CAN_HandleTypeDef *hcan, uint32_t ID, uint8_t *TX_Data, uint8_t Length)
{
	CAN_TxHeaderTypeDef TxHeader;
	uint32_t TxMailbox;
	uint32_t OverTick = 0;

	TxHeader.StdId = 0;
	TxHeader.ExtId = ID;
	TxHeader.IDE = CAN_ID_EXT;
	TxHeader.RTR = CAN_RTR_DATA;
	TxHeader.DLC = Length;
	TxHeader.TransmitGlobalTime = DISABLE;

	while (HAL_CAN_GetTxMailboxesFreeLevel(hcan) == 0)
	{
		if (++OverTick > 1000)
		{
			break;
		}
	}

	HAL_CAN_AddTxMessage(hcan, &TxHeader, TX_Data, &TxMailbox);
}

/**
 * @brief  CAN 初始化: 配置过滤器并启动 CAN1 / CAN2
 * @note   波特率等由 CubeMX 的 MX_CAN1_Init / MX_CAN2_Init 配好
 */
void CAN_Init(void)
{
	CAN_Filter_Init(&hcan1);
	CAN_Filter_Init(&hcan2);

	HAL_CAN_Start(&hcan1);
	HAL_CAN_Start(&hcan2);

	HAL_CAN_ActivateNotification(&hcan1, CAN_IT_RX_FIFO0_MSG_PENDING);
	HAL_CAN_ActivateNotification(&hcan2, CAN_IT_RX_FIFO0_MSG_PENDING);
}

/**
 * @brief  CAN 过滤器初始化: 32 位掩码全接收, 进 FIFO0
 * @param  hcan 串口句柄(CAN1 / CAN2)
 */
void CAN_Filter_Init(CAN_HandleTypeDef *hcan)
{
	CAN_FilterTypeDef sFilterConfig = {0};

	/* F407 共 28 组过滤器: CAN1 用 0~13, CAN2 用 14~27 */
	sFilterConfig.FilterBank = (hcan->Instance == CAN2) ? 14 : 0;
	sFilterConfig.FilterMode = CAN_FILTERMODE_IDMASK;
	sFilterConfig.FilterScale = CAN_FILTERSCALE_32BIT;
	sFilterConfig.FilterIdHigh = 0x0000;
	sFilterConfig.FilterIdLow = 0x0000;
	sFilterConfig.FilterMaskIdHigh = 0x0000;
	sFilterConfig.FilterMaskIdLow = 0x0000;
	sFilterConfig.FilterFIFOAssignment = CAN_RX_FIFO0;
	sFilterConfig.FilterActivation = ENABLE;
	sFilterConfig.SlaveStartFilterBank = 14;

	HAL_CAN_ConfigFilter(hcan, &sFilterConfig);
}
