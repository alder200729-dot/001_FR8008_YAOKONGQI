/*
@driver_ili9488_8080.c
@author: LH 
Creation Date：2023/07/12
*/
#include "driver_dma.h"
#include "driver_system.h"
#include "driver_if8080.h"
#include "driver_gpio.h"
#include "driver_ili9488_8080.h"

 

#define LCD_RELEASE_RESET()         gpio_write_pin(GPIO_A, GPIO_PIN_4, GPIO_PIN_SET)
#define LCD_SET_RESET()             gpio_write_pin(GPIO_A, GPIO_PIN_4, GPIO_PIN_CLEAR)


static DMA_LLI_InitTypeDef Link_Channel[52];
static DMA_HandleTypeDef ili9488_8080_DMA_Channel;
static dma_LinkParameter_t LinkParameter;
static volatile bool dma_transfer_done = true;
static void (*dma_trans_done_callback)(void) = NULL;



static void ili9488_8080_init_io(void)
{
     GPIO_InitTypeDef GPIO_Handle;
   __SYSTEM_GPIO_CLK_ENABLE();

    GPIO_Handle.Pin       = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
    GPIO_Handle.Mode      = GPIO_MODE_AF_PP;
    GPIO_Handle.Pull      = GPIO_PULLUP;
    GPIO_Handle.Alternate = GPIO_FUNCTION_D;
    gpio_init(GPIO_B, &GPIO_Handle);

    system_set_port_mux(GPIO_PORT_A, GPIO_BIT_2, PORTA2_FUNC_LCD_WRX); // 8080_WR
    system_set_port_mux(GPIO_PORT_A, GPIO_BIT_3, PORTA3_FUNC_LCD_RDX); // 8080_RD
    system_set_port_mux(GPIO_PORT_A, GPIO_BIT_6, PORTA6_FUNC_LCD_CSX); // 8080_CS
    system_set_port_mux(GPIO_PORT_A, GPIO_BIT_7, PORTA7_FUNC_LCD_DCX); // 8080_DC
    
    // reset
	GPIO_Handle.Pin       = GPIO_PIN_4;
    GPIO_Handle.Mode      = GPIO_MODE_OUTPUT_PP;
	GPIO_Handle.Alternate = GPIO_FUNCTION_0;
	GPIO_Handle.Pull      = GPIO_PULLUP;
    gpio_init(GPIO_A, &GPIO_Handle);
	
	GPIO_Handle.Pin       = GPIO_PIN_6;
    GPIO_Handle.Mode      = GPIO_MODE_OUTPUT_PP;
	GPIO_Handle.Alternate = GPIO_FUNCTION_0;
	GPIO_Handle.Pull      = GPIO_PULLUP;
    gpio_init(GPIO_D, &GPIO_Handle);
	gpio_write_pin(GPIO_D, GPIO_PIN_6, GPIO_PIN_SET);

}

static void ili9488_8080_init_8080(void)
{
    str_LCDParam_t str_LCDParam;
    
    __SYSTEM_IF8080_CLK_ENABLE();
    __SYSTEM_IF8080_CLK_SELECT_48M();
    
    str_LCDParam.LcdMode = MODE_8080;
    str_LCDParam.DataBusSelect = DATA_BUS_8_BIT;
    str_LCDParam.ReadClock = RDCLK_DIV_8;
    str_LCDParam.WriteClock = WDCLK_DIV_2; 

    if8080_init(str_LCDParam);
    IF8080->DATA_CFG.DATA_TRANS_SEQ_0 = 1;
    IF8080->DATA_CFG.DATA_TRANS_SEQ_1 = 0;
    IF8080->DATA_CFG.DATA_TRANS_SEQ_2 = 3;
    IF8080->DATA_CFG.DATA_TRANS_SEQ_3 = 2;
	
	  IF8080->INT.TE_HSYNC_INT_ENABLE = 0;
    IF8080->INT.TE_VSYNC_INT_ENABLE = 0;
    IF8080->INT.TX_AEMPT_INT_ENABLE = 0;
    IF8080->INT.TX_EMPT_INT_ENABLE = 0;
    IF8080->INT.TX_FULL_INT_ENABLE = 0;
}

static void ili9488_8080_init_dma(void)
{
    __SYSTEM_DMA_CLK_ENABLE();
    
    ili9488_8080_DMA_Channel.Channel = DMA_Channel0;
    ili9488_8080_DMA_Channel.Init.Data_Flow        = DMA_M2P_DMAC;
    ili9488_8080_DMA_Channel.Init.Request_ID       = 0;
    ili9488_8080_DMA_Channel.Init.Source_Inc       = DMA_ADDR_INC_INC;
    ili9488_8080_DMA_Channel.Init.Desination_Inc   = DMA_ADDR_INC_NO_CHANGE;
    ili9488_8080_DMA_Channel.Init.Source_Width     = DMA_TRANSFER_WIDTH_32;
    ili9488_8080_DMA_Channel.Init.Desination_Width = DMA_TRANSFER_WIDTH_32;

    dma_init(&ili9488_8080_DMA_Channel);
    
    NVIC_EnableIRQ(DMA_IRQn);
}

static void ili9488_8080_write_cmd(uint8_t cmd)
{
  if8080_cs_set();
	if8080_write_cmd(cmd);
//	co_delay_10us(1);
	if8080_cs_release();
}

static void ili9488_8080_write_param(uint8_t data)
{
	//uint32_t param = data;
	#if 1
  if8080_cs_set();
	if8080_write_param(data);
	//co_delay_10us(1);
	if8080_cs_release();
	#endif
	
}

void ili9488_8080_set_window(uint16_t x_s, uint16_t x_e, uint16_t y_s, uint16_t y_e)
{

  ili9488_8080_write_cmd(0x2A);             
	ili9488_8080_write_param(x_s>>8);             
	ili9488_8080_write_param(x_s&0xff);             
	ili9488_8080_write_param(x_e>>8);             
	ili9488_8080_write_param(x_e&0xff);             
	
//	y_s += 20;
//	y_e += 20;
	ili9488_8080_write_cmd(0x2B);             
	ili9488_8080_write_param(y_s>>8);             
	ili9488_8080_write_param(y_s&0xff);             
	ili9488_8080_write_param(y_e>>8);             
	ili9488_8080_write_param(y_e&0xff);   
	
	ili9488_8080_write_cmd(0x2c);
}

//static uint8_t color_buffer[100*100*2]={00};

void ili9488_display(uint32_t pixel_count, uint8_t pixel_width, void *data)
{
    // uint8_t frame_size;

    // if (pixel_width == 16) {
    //     frame_size = SPI_FRAME_SIZE_16BIT;
    // }
    // else if (pixel_width == 32) {
    //     frame_size = SPI_FRAME_SIZE_24BIT;
    // }
//	__DISPLAY_PARALLEL_CS_SET(display_hparallel.DISPLAYx);
//	display_Parallel_write_data(&display_hparallel,data,(pixel_count*2));
//    __DISPLAY_PARALLEL_CS_RELEASE(display_hparallel.DISPLAYx);
//	
	if8080_cs_set();
	if8080_write_data(data,(pixel_count*2));
	//co_delay_10us(1);
	 if8080_wait_bus_idle();
	if8080_cs_release();
//	extern void my_disp_flush_done(void);
 //   my_disp_flush_done();	
}

void ili9488_8080_init(void)
{
//	 lcd_sfrt_init();
//	LCD_Init();
//	 DispBand();
	
	 #if 1
    ili9488_8080_init_io();
    ili9488_8080_init_8080();
    ili9488_8080_init_dma();
	
	 LCD_RELEASE_RESET();
    co_delay_100us(10);
    LCD_SET_RESET();
    co_delay_100us(100);
    LCD_RELEASE_RESET();
    co_delay_100us(1200);
	
	ili9488_8080_write_cmd(0xC0);
    ili9488_8080_write_param(0x0f);
	ili9488_8080_write_param(0x0f);
	// 写寄存器
	ili9488_8080_write_cmd(0xC1);
	ili9488_8080_write_param(0x47);

	ili9488_8080_write_cmd(0xC5);
	ili9488_8080_write_param(0x00);
	ili9488_8080_write_param(0x4D);
	ili9488_8080_write_param(0x80);

	ili9488_8080_write_cmd(0xB1);
	ili9488_8080_write_param(0xA0);

	ili9488_8080_write_cmd(0xB4);
	ili9488_8080_write_param(0x02);

	ili9488_8080_write_cmd(0x36);
	ili9488_8080_write_param(0x48);

	ili9488_8080_write_cmd(0x3A);
	ili9488_8080_write_param(0x55);

	ili9488_8080_write_cmd(0x21);
	ili9488_8080_write_param(0x00);

	ili9488_8080_write_cmd(0xE9);
	ili9488_8080_write_param(0x00);

	ili9488_8080_write_cmd(0xF7);
	ili9488_8080_write_param(0xA9);
	ili9488_8080_write_param(0x51);
	ili9488_8080_write_param(0x2C);
	ili9488_8080_write_param(0x82);

	// 写 gamma 正向 WRITEDRIVER E0
	ili9488_8080_write_cmd(0xE0);
	ili9488_8080_write_param(0x00);
	ili9488_8080_write_param(0x07);
	ili9488_8080_write_param(0x0B);
	ili9488_8080_write_param(0x03);
	ili9488_8080_write_param(0x0F);
	ili9488_8080_write_param(0x05);
	ili9488_8080_write_param(0x30);
	ili9488_8080_write_param(0x56);
	ili9488_8080_write_param(0x47);
	ili9488_8080_write_param(0x04);
	ili9488_8080_write_param(0x0B);
	ili9488_8080_write_param(0x0A);
	ili9488_8080_write_param(0x2D);
	ili9488_8080_write_param(0x37);
	ili9488_8080_write_param(0x0F);

	// 写 gamma 反向 WRITEDRIVER E1
	ili9488_8080_write_cmd(0xE1);
	ili9488_8080_write_param(0x00);
	ili9488_8080_write_param(0x0E);
	ili9488_8080_write_param(0x13);
	ili9488_8080_write_param(0x04);
	ili9488_8080_write_param(0x11);
	ili9488_8080_write_param(0x07);
	ili9488_8080_write_param(0x39);
	ili9488_8080_write_param(0x45);
	ili9488_8080_write_param(0x50);
	ili9488_8080_write_param(0x07);
	ili9488_8080_write_param(0x10);
	ili9488_8080_write_param(0x0D);
	ili9488_8080_write_param(0x32);
	ili9488_8080_write_param(0x36);
	ili9488_8080_write_param(0x0F);

	// Sleep Out
	ili9488_8080_write_cmd(0x11);
	// delay 120ms
	co_delay_100us(1200);  // 或者你自己平台的 delay_ms(120)

	// Display On
	ili9488_8080_write_cmd(0x29);
	// delay 20ms
	co_delay_100us(200);  // 或者 delay_ms(20)

   	
	uint16_t *pdata=(uint16_t*)0x22000000;
	for(int i=0;i<480*320;i++)
	{
		pdata[i]=0x00;
	}
	ili9488_8080_display(320*480,pdata,NULL);
	uint8_t index=0;
#if 0	
	//return;
	while (1)
	{
 
		uint16_t *color_buffer = pdata;
		/* code */
		uint16_t color_16_data[5] = 
		{
			0xF800,0x07E0,0x001F,0xFFFF,0x0
		};
		for(uint32_t i=0;i<480*320;i++)
		{
			// color_buffer[i]=0xf800;
			// color_buffer[i]=0xFFFF;
			// color_buffer[i]=0x0000;
			// color_buffer[i]=0xF800;
			// color_buffer[i]=0x07E0;
			// color_buffer[i]=0x001F;
			color_buffer[i] = color_16_data[index];
		}
		ili9488_8080_set_window(0,320-1,0,480-1);
		//ili9488_display((480*320),16,color_buffer);
		ili9488_8080_display(320*480,pdata,NULL);
		ili9488_8080_display_wait_transfer_done();
		co_delay_100us(10*2000);

		index ++;
		index %= 5;
	}
#endif
 	#endif
		
}

void ili9488_8080_display_wait_transfer_done(void)
{
    while(dma_transfer_done == false);
}

 

void ili9488_8080_display(uint32_t pixel_count, uint16_t *data, void(*callback)(void))
{
    uint32_t i=0;
    uint32_t total_count = pixel_count / 2;   // accoding source width
    uint8_t link_count = total_count / 4000;
    
	 
    if(dma_transfer_done == false)
    {
        return;
    }
    else
    {
        dma_transfer_done = false;
    }
    
    dma_trans_done_callback = callback;
    
    if(total_count % 4000)
    {
        link_count++;
    }
    
    for (i = 0; i < link_count; i++)
    {
        uint8_t all_set = (total_count <= 4000);
        
        LinkParameter.SrcAddr          = (uint32_t)&data[i * 8000];
        LinkParameter.DstAddr          = (uint32_t)&IF8080->TX_FIFO;
        if(all_set)
        {
            LinkParameter.NextLink     = 0;
        }
        else
        {
            LinkParameter.NextLink     = (uint32_t)&Link_Channel[i + 1];
        }
        LinkParameter.Data_Flow        = DMA_M2P_DMAC;
        LinkParameter.Request_ID       = ili9488_8080_DMA_Channel.Init.Request_ID;
        LinkParameter.Source_Inc       = DMA_ADDR_INC_INC;
        LinkParameter.Desination_Inc   = DMA_ADDR_INC_NO_CHANGE;
        LinkParameter.Source_Width     = DMA_TRANSFER_WIDTH_32;
        LinkParameter.Desination_Width = DMA_TRANSFER_WIDTH_32;
        LinkParameter.Burst_Len        = DMA_BURST_LEN_4;
        LinkParameter.Size             = all_set ? (total_count) : 4000;
        LinkParameter.gather_enable    = 0;
        LinkParameter.scatter_enable   = 0;
        total_count -= 4000;

        dma_linked_list_init(&Link_Channel[i], &LinkParameter);
    }

    __DMA_GATHER_FUNC_DISABLE(ili9488_8080_DMA_Channel.Channel);
    IF8080->DATA_WR_LEN.LEN = pixel_count * 2;
    if8080_cs_set();
    dma_linked_list_start_IT(Link_Channel, &LinkParameter, ili9488_8080_DMA_Channel.Channel);
}

void ili9488_8080_display_gather(uint32_t pixel_count, uint16_t *data, uint16_t interval, uint16_t count)
{
#define DMA_TRANSFER_SIZE       4000
    uint32_t total_count = pixel_count / 2;   // accoding source width
    uint16_t line_count_in_single_list = DMA_TRANSFER_SIZE/(count/2);
    uint16_t src_width_count_in_single_list = line_count_in_single_list*(count/2);
    uint8_t link_count, i;
    
    if(dma_transfer_done == false)
    {
        return;
    }
    else
    {
        dma_transfer_done = false;
    }
    
    link_count = total_count / src_width_count_in_single_list;
    if(total_count % src_width_count_in_single_list)
    {
        link_count++;
    }
    
    for (i = 0; i < link_count; i++)
    {
        uint8_t all_set = (total_count <= src_width_count_in_single_list);
        
        LinkParameter.SrcAddr          = (uint32_t)&data[i * interval * line_count_in_single_list];
        LinkParameter.DstAddr          = (uint32_t)&IF8080->TX_FIFO;
        if(all_set)
        {
            LinkParameter.NextLink     = 0;
        }
        else
        {
            LinkParameter.NextLink     = (uint32_t)&Link_Channel[i + 1];
        }
        LinkParameter.Data_Flow        = DMA_M2P_DMAC;
        LinkParameter.Request_ID       = ili9488_8080_DMA_Channel.Init.Request_ID;
        LinkParameter.Source_Inc       = DMA_ADDR_INC_INC;
        LinkParameter.Desination_Inc   = DMA_ADDR_INC_NO_CHANGE;
        LinkParameter.Source_Width     = DMA_TRANSFER_WIDTH_32;
        LinkParameter.Desination_Width = DMA_TRANSFER_WIDTH_32;
        LinkParameter.Burst_Len        = DMA_BURST_LEN_4;
        LinkParameter.Size             = all_set ? (total_count) : src_width_count_in_single_list;
        LinkParameter.gather_enable    = 1;
        LinkParameter.scatter_enable   = 0;
        total_count -= src_width_count_in_single_list;

        dma_linked_list_init(&Link_Channel[i], &LinkParameter);
    }

    __DMA_GATHER_FUNC_ENABLE(ili9488_8080_DMA_Channel.Channel);
    __DMA_GATHER_INTERVAL(ili9488_8080_DMA_Channel.Channel, (interval-count)/2);
    __DMA_GATHER_COUNT(ili9488_8080_DMA_Channel.Channel, count/2);
    IF8080->DATA_WR_LEN.LEN = pixel_count * 2;
    if8080_cs_set();
    dma_linked_list_start_IT(Link_Channel, &LinkParameter, ili9488_8080_DMA_Channel.Channel);
}

__attribute__((section("ram_code"))) void ili9488_8080_dma_isr(void)
{
	//printf("time:%d\r\n",(system_get_curr_time()-start_time));
    void (*callback)();
    // CS Release
	if8080_wait_bus_idle();
	
    if8080_cs_release();

    /* Clear Transfer complete status */
    dma_clear_tfr_Status(ili9488_8080_DMA_Channel.Channel);
    /* channel Transfer complete interrupt disable */
    dma_tfr_interrupt_disable(ili9488_8080_DMA_Channel.Channel);

    dma_transfer_done = true;
    callback = dma_trans_done_callback;
    dma_trans_done_callback = NULL;
    if(callback) {
        callback();
    }
}
