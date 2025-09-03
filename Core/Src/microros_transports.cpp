#include "microros_transports.hpp"

extern "C" int clock_gettime(int clk_id, struct timespec *tp)
{
    (void)clk_id; // 避免未使用参数警告
    
    // 使用HAL_GetTick()获取系统时间
    uint32_t tick = HAL_GetTick();
    tp->tv_sec = tick / 1000;
    tp->tv_nsec = (tick % 1000) * 1000000;
    
    return 0;
}



#ifdef RMW_UXRCE_TRANSPORT_CUSTOM

// --- USB CDC Handles ---
extern USBD_CDC_ItfTypeDef USBD_Interface_fops_FS;
extern USBD_HandleTypeDef hUsbDeviceFS;

// --- Reimplemented USB CDC callbacks ---
static int8_t CDC_TransmitCplt_FS(uint8_t *Buf, uint32_t *Len, uint8_t epnum);
static int8_t CDC_Control_FS(uint8_t cmd, uint8_t* pbuf, uint16_t length);
static int8_t CDC_Receive_FS(uint8_t* Buf, uint32_t *Len);

// Line coding: Rate: 115200bps; CharFormat: 1 Stop bit; Parity: None; Data: 8 bits
static uint8_t line_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08};

// --- micro-ROS Transports ---
#define USB_BUFFER_SIZE 2048
#define WRITE_TIMEOUT_MS 100U

volatile uint8_t storage_buffer[USB_BUFFER_SIZE] = {0};
volatile bool g_write_complete = false;
bool initialized = false;


bool cubemx_transport_open(struct uxrCustomTransport * transport){

    if (!initialized)
    {
        // USB is initialized on generated main code: Replace default callbacks here
        USBD_Interface_fops_FS.Control = CDC_Control_FS;
        USBD_Interface_fops_FS.Receive = CDC_Receive_FS;
        USBD_Interface_fops_FS.TransmitCplt = CDC_TransmitCplt_FS;
        initialized = true;
    }

    return true;
}

bool cubemx_transport_close(struct uxrCustomTransport * transport){
    return true;
}

size_t cubemx_transport_write(struct uxrCustomTransport* transport, uint8_t * buf, size_t len, uint8_t * err){
	uint8_t ret = CDC_Transmit_FS(buf, len);

	if (USBD_OK != ret)
	{
		return 0;
	}

    int64_t start = uxr_millis();
    while(!g_write_complete && (uxr_millis() -  start) < WRITE_TIMEOUT_MS)
    {
    	vTaskDelay( 1 / portTICK_PERIOD_MS);
    }

    size_t writed = g_write_complete ? len : 0;
    g_write_complete = false;

	return writed;
}

size_t cubemx_transport_read(struct uxrCustomTransport* transport, uint8_t* buf, size_t len, int timeout, uint8_t* err){

    int64_t start = uxr_millis();
    size_t readed = 0;

    do
    {
        if (it_head != it_tail)
        {
            while ((it_head != it_tail) && (readed < len)){
                buf[readed] = storage_buffer[it_head];
                it_head = (it_head + 1) % USB_BUFFER_SIZE;
                readed++;
            }

            break;
        }

       vTaskDelay( 1 / portTICK_PERIOD_MS );
    } while ((uxr_millis() -  start) < timeout);

    return readed;
}

#endif