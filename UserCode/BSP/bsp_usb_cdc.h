//
// USB CDC 位置帧接收: FreeRTOS stream buffer + 拆帧
//   帧格式(定长 11 字节, 小端):
//     AA 55 | x float32 LE | y float32 LE | xor(x、y 共 8 字节逐字节异或)
//

#ifndef BSP_USB_CDC_H
#define BSP_USB_CDC_H

#include <stdbool.h>
#include <stdint.h>

#define USB_POS_FRAME_LEN 11
#define USB_POS_HEADER0   0xAA
#define USB_POS_HEADER1   0x55

typedef struct
{
        float x;
        float y;
} UsbPos_t;

/* 建 stream buffer(512 字节). 调度器启动前后调用都行, 只建一次 */
void UsbCdc_StreamInit(void);

/* 在 CDC_Receive_FS(USB 中断)里调用, 把收到的字节塞进 stream buffer */
void UsbCdc_StreamPushFromISR(const uint8_t *buf, uint32_t len);

/* 非阻塞: 从 stream buffer 取字节、找 AA 55 头、验 XOR, 解出一帧返回 true */
bool UsbPos_Receive(UsbPos_t *pos);

#endif //BSP_USB_CDC_H
