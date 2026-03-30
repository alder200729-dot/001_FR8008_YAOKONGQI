
#ifndef __DRIVER_ST7735_H__
#define __DRIVER_ST7735_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

//*****************************************************************************
//
// External function definitions
//
//*****************************************************************************

/************************************************************************************
 * @fn      st7735_init
 *
 * @brief   Initial SPI, GPIO and DMA used by st7735, and init st7735 registers.
 */
void st7735_init(void);

/************************************************************************************
 * @fn      st7735_set_window
 *
 * @brief   used to define area of frame memory where MCU can access. 
 *
 * @param   x_s: SC.
 *          x_e: EC.
 *          y_s: SP.
 *          y_e: EP.
 */
void st7735_set_window(uint16_t x_s, uint16_t x_e, uint16_t y_s, uint16_t y_e);

/************************************************************************************
 * @fn      st7735_display_wait_transfer_done
 *
 * @brief   Used to wait for all data have been sent to st7735 when DMA is used.
 */
void st7735_display_wait_transfer_done(void);

/************************************************************************************
 * @fn      st7735_display
 *
 * @brief   Receive an amount of data in blocking mode.(Dual¡¢Quad mode)
 *
 * @param   pixel_count: total pixels count to be sent.
 *          data: pointer to data buffer
 *          callback: used to notify caller after DMA transfer is done.
 */
void st7735_display(uint32_t pixel_count, uint16_t *data, void (*callback)(void));

/************************************************************************************
 * @fn      st7735_display_gather
 *
 * @brief   used to send left or right part of frame with DMA gather mode
 *
 * @param   pixel_count: total pixels count to be sent.
 *          data: address of first pixel to be sent
 *          interval: lcd width
 *          count: data to be sent in a single line
 */
void st7735_display_gather(uint32_t pixel_count, uint16_t *data, uint16_t interval, uint16_t count);

/************************************************************************************
 * @fn      st7735_dma_isr
 *
 * @brief   DMA isr handler for st7735.
 */
void st7735_dma_isr(void);

void st7735_init(void);
 void st7735_sleep_in(void);
void st7735_backlight_open(void);
void st7735_backlight_close(void);
void st7735_sleep_out(void);

void st7735_hard_init(void);
void st7735_hard_deinit(void);


#ifdef __cplusplus
}
#endif

#endif	/* __DRIVER_GC9C01_H__ */

