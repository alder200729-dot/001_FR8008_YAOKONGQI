
#ifndef __DRIVER_ILI9488_8080_H__
#define __DRIVER_ILI9488_8080_H__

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
 * @fn      ili9488_8080_init
 *
 * @brief   Initial 8080, GPIO and DMA used by ili9488_8080, and init ili9488_8080 registers.
 */
void ili9488_8080_init(void);

/************************************************************************************
 * @fn      ili9488_8080_set_window
 *
 * @brief   used to define area of frame memory where MCU can access. 
 *
 * @param   x_s: SC.
 *          x_e: EC.
 *          y_s: SP.
 *          y_e: EP.
 */
void ili9488_8080_set_window(uint16_t x_s, uint16_t x_e, uint16_t y_s, uint16_t y_e);

/************************************************************************************
 * @fn      ili9488_8080_display_wait_transfer_done
 *
 * @brief   Used to wait for all data have been sent to ili9488_8080 when DMA is used.
 */
void ili9488_8080_display_wait_transfer_done(void);

/************************************************************************************
 * @fn      ili9488_8080_display
 *
 * @brief   transfer data to framebuffer of ili9488_8080 with DMA
 *
 * @param   pixel_count: total pixels count to be sent.
 *          data: pointer to data buffer
 *          callback: used to notify caller after DMA transfer is done.
 */
void ili9488_8080_display(uint32_t pixel_count, uint16_t *data, void(*callback)(void));

/************************************************************************************
 * @fn      ili9488_8080_display_gather
 *
 * @brief   used to send left or right part of frame with DMA gather mode
 *
 * @param   pixel_count: total pixels count to be sent.
 *          data: address of first pixel to be sent
 *          interval: lcd width
 *          count: data to be sent in a single line
 */
void ili9488_8080_display_gather(uint32_t pixel_count, uint16_t *data, uint16_t interval, uint16_t count);
void ili9488_8080_set_window(uint16_t x_s, uint16_t x_e, uint16_t y_s, uint16_t y_e);


/************************************************************************************
 * @fn      ili9488_8080_dma_isr
 *
 * @brief   DMA isr handler for ili9488_8080.
 */
void ili9488_8080_dma_isr(void);

#ifdef __cplusplus
}
#endif

#endif	/* __DRIVER_JD9854_H__ */

