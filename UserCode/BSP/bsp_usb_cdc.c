//
// USB CDC 位置帧接收: FreeRTOS stream buffer + 拆帧
//

#include "bsp_usb_cdc.h"

#include <string.h>

#include "FreeRTOS.h"
#include "stream_buffer.h"
#include "task.h"

#define USB_RX_STREAM_SIZE 512

static StreamBufferHandle_t s_rx_stream = NULL;

void UsbCdc_StreamInit(void)
{
        if (s_rx_stream == NULL)
        {
                s_rx_stream = xStreamBufferCreate(USB_RX_STREAM_SIZE, 1);
        }
}

void UsbCdc_StreamPushFromISR(const uint8_t *buf, uint32_t len)
{
        BaseType_t woken = pdFALSE;

        if (s_rx_stream == NULL || len == 0)
        {
                return;
        }
        /* 满了就丢新字节, 不影响后续重新对齐帧头 */
        xStreamBufferSendFromISR(s_rx_stream, buf, len, &woken);
        portYIELD_FROM_ISR(woken);
}

bool UsbPos_Receive(UsbPos_t *pos)
{
        static uint8_t frame[USB_POS_FRAME_LEN];
        static uint8_t idx = 0;
        uint8_t        b;

        if (s_rx_stream == NULL)
        {
                return false;
        }

        while (xStreamBufferReceive(s_rx_stream, &b, 1, 0) == 1)
        {
                if (idx == 0)
                {
                        /* 等帧头 AA */
                        if (b == USB_POS_HEADER0)
                        {
                                frame[idx++] = b;
                        }
                        continue;
                }

                if (idx == 1)
                {
                        if (b == USB_POS_HEADER1)
                        {
                                frame[idx++] = b;
                        }
                        else if (b == USB_POS_HEADER0)
                        {
                                frame[0] = b; /* 重新对齐 */
                        }
                        else
                        {
                                idx = 0;
                        }
                        continue;
                }

                frame[idx++] = b;
                if (idx < USB_POS_FRAME_LEN)
                {
                        continue;
                }
                idx = 0;

                uint8_t chk = 0;
                for (uint8_t i = 2; i < 10; i++)
                {
                        chk ^= frame[i];
                }
                if (chk != frame[10])
                {
                        continue; /* 校验错, 丢帧 */
                }

                memcpy(&pos->x, &frame[2], sizeof(float));
                memcpy(&pos->y, &frame[6], sizeof(float));
                return true;
        }
        return false;
}
