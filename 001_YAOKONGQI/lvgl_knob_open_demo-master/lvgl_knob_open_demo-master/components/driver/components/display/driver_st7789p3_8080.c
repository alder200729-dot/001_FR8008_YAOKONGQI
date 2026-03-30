/*
@driver_st7789p3_8080.c
@author: LH 
Creation Date£º2025/06/12
*/
#include "driver_dma.h"
#include "driver_system.h"
#include "driver_if8080.h"
#include "driver_gpio.h"
#include "driver_st7789p3_8080.h"


#define LCD_RELEASE_RESET()         gpio_write_pin(GPIO_A, GPIO_PIN_4, GPIO_PIN_SET)
#define LCD_SET_RESET()             gpio_write_pin(GPIO_A, GPIO_PIN_4, GPIO_PIN_CLEAR)


static DMA_LLI_InitTypeDef Link_Channel[30];
static DMA_HandleTypeDef st7789p3_8080_DMA_Channel;
static dma_LinkParameter_t LinkParameter;
static volatile bool dma_transfer_done = true;
static void (*dma_trans_done_callback)(void) = NULL;



static void st7789p3_8080_init_io(void)
{
     GPIO_InitTypeDef GPIO_Handle;
   __SYSTEM_GPIO_CLK_ENABLE();

    GPIO_Handle.Pin       = GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5|GPIO_PIN_6|GPIO_PIN_7;
    GPIO_Handle.Mode      = GPIO_MODE_AF_PP;
    GPIO_Handle.Pull      = GPIO_PULLDOWN;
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
	//	gpio_write_pin(GPIO_E,GPIO_PIN_0,1);

}

static void st7789p3_8080_init_8080(void)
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

static void st7789p3_8080_init_dma(void)
{
    __SYSTEM_DMA_CLK_ENABLE();
    
    st7789p3_8080_DMA_Channel.Channel = DMA_Channel0;
    st7789p3_8080_DMA_Channel.Init.Data_Flow        = DMA_M2P_DMAC;
    st7789p3_8080_DMA_Channel.Init.Request_ID       = 0;
    st7789p3_8080_DMA_Channel.Init.Source_Inc       = DMA_ADDR_INC_INC;
    st7789p3_8080_DMA_Channel.Init.Desination_Inc   = DMA_ADDR_INC_NO_CHANGE;
    st7789p3_8080_DMA_Channel.Init.Source_Width     = DMA_TRANSFER_WIDTH_32;
    st7789p3_8080_DMA_Channel.Init.Desination_Width = DMA_TRANSFER_WIDTH_32;

    dma_init(&st7789p3_8080_DMA_Channel);
    
    NVIC_EnableIRQ(DMA_IRQn);
}

static void st7789p3_8080_write_cmd(uint8_t cmd)
{
   if8080_cs_set();
	if8080_write_cmd(cmd);
 	co_delay_10us(1);
	if8080_cs_release();
}

static void st7789p3_8080_write_param(uint8_t data)
{
	//uint32_t param = data;
	#if 1
    if8080_cs_set();
	if8080_write_param(data);
	 co_delay_10us(1);
	if8080_cs_release();
	#endif
	
}

void st7789p3_8080_set_window(uint16_t x_s, uint16_t x_e, uint16_t y_s, uint16_t y_e)
{

	st7789p3_8080_write_cmd(0x2A);             
	st7789p3_8080_write_param(x_s>>8);             
	st7789p3_8080_write_param(x_s&0xff);             
	st7789p3_8080_write_param(x_e>>8);             
	st7789p3_8080_write_param(x_e&0xff);             
	
//	y_s += 20;
//	y_e += 20;
	st7789p3_8080_write_cmd(0x2B);             
	st7789p3_8080_write_param(y_s>>8);             
	st7789p3_8080_write_param(y_s&0xff);             
	st7789p3_8080_write_param(y_e>>8);             
	st7789p3_8080_write_param(y_e&0xff);   
	
	st7789p3_8080_write_cmd(0x2c);
}

//static uint8_t color_buffer[100*100*2]={00};


void st7789p3_8080_init(void)
{
 
    st7789p3_8080_init_io();
    st7789p3_8080_init_8080();
    st7789p3_8080_init_dma();
	
	 LCD_RELEASE_RESET();
    co_delay_100us(10);
    LCD_SET_RESET();
    co_delay_100us(100);
    LCD_RELEASE_RESET();
    co_delay_100us(1200);
	
		
	st7789p3_8080_write_cmd(0x11);
	co_delay_100us(1200);
	
    
	st7789p3_8080_write_cmd(0xB2);     
	st7789p3_8080_write_param(0x0C);   
	st7789p3_8080_write_param(0x0C);   
	st7789p3_8080_write_param(0x00);   
	st7789p3_8080_write_param(0x33);   
	st7789p3_8080_write_param(0x33);   

	st7789p3_8080_write_cmd(0x35);     
	st7789p3_8080_write_param(0x00);   

	st7789p3_8080_write_cmd(0x36);     
	st7789p3_8080_write_param(0x00);   

	st7789p3_8080_write_cmd(0x3A);     
//	st7789p3_8080_write_param(0x05);   
	st7789p3_8080_write_param(0x55);   

	
	 if8080_cs_set();
	 uint8_t buf[2];
	if8080_read_data_8bit(0xDA,buf,2);
	co_printf("r DA:%x %x\r\n",buf[0],buf[1]);
 	co_delay_10us(1);
	if8080_cs_release();
	
	if8080_cs_set();
	 
	if8080_read_data_8bit(0xDB,buf,2);
	co_printf("r DB:%x %x\r\n",buf[0],buf[1]);
 	co_delay_10us(1);
	if8080_cs_release();
	
	st7789p3_8080_write_cmd(0xB7);     
	st7789p3_8080_write_param(0x75);   

	st7789p3_8080_write_cmd(0xBB);     
	st7789p3_8080_write_param(0x1a);   

	st7789p3_8080_write_cmd(0xC0);     
	st7789p3_8080_write_param(0x2C);   

	st7789p3_8080_write_cmd(0xC2);     
	st7789p3_8080_write_param(0x01);   

	st7789p3_8080_write_cmd(0xC3);     
	st7789p3_8080_write_param(0x0F);   

	st7789p3_8080_write_cmd(0xC4);     
	st7789p3_8080_write_param(0x20);   

	st7789p3_8080_write_cmd(0xC6);     
	st7789p3_8080_write_param(0x0F);   

	st7789p3_8080_write_cmd(0xD0);     
	st7789p3_8080_write_param(0xA7);   
	st7789p3_8080_write_param(0xA1);   

	st7789p3_8080_write_cmd(0xD0);     
	st7789p3_8080_write_param(0xA4);   
	st7789p3_8080_write_param(0xA1);   

	st7789p3_8080_write_cmd(0xD6);     
	st7789p3_8080_write_param(0xA1);   

	st7789p3_8080_write_cmd(0xE0);
	st7789p3_8080_write_param(0xF0);
	st7789p3_8080_write_param(0x03);
	st7789p3_8080_write_param(0x05);
	st7789p3_8080_write_param(0x07);
	st7789p3_8080_write_param(0x06);
	st7789p3_8080_write_param(0x23);
	st7789p3_8080_write_param(0x24);
	st7789p3_8080_write_param(0x44);
	st7789p3_8080_write_param(0x3A);
	st7789p3_8080_write_param(0x3A);
	st7789p3_8080_write_param(0x15);
	st7789p3_8080_write_param(0x13);
	st7789p3_8080_write_param(0x28);
	st7789p3_8080_write_param(0x30);

	st7789p3_8080_write_cmd(0xE1);
	st7789p3_8080_write_param(0xF0);
	st7789p3_8080_write_param(0x01);
	st7789p3_8080_write_param(0x06);
	st7789p3_8080_write_param(0x08);
	st7789p3_8080_write_param(0x08);
	st7789p3_8080_write_param(0x04);
	st7789p3_8080_write_param(0x23);
	st7789p3_8080_write_param(0x33);
	st7789p3_8080_write_param(0x3A);
	st7789p3_8080_write_param(0x38);
	st7789p3_8080_write_param(0x13);
	st7789p3_8080_write_param(0x14);
	st7789p3_8080_write_param(0x26);
	st7789p3_8080_write_param(0x2E); 

	//st7789p3_8080_write_cmd(0x21);  
	st7789p3_8080_write_cmd(0x29);     

	st7789p3_8080_write_cmd(0x2C);     


	 
	st7789p3_8080_write_cmd(0x2A);
	st7789p3_8080_write_param(0x00);
	st7789p3_8080_write_param(0x00);
	st7789p3_8080_write_param(0x00);
	st7789p3_8080_write_param(0xef);

	st7789p3_8080_write_cmd(0x2B);
	st7789p3_8080_write_param(0x00);
	st7789p3_8080_write_param(0x0);
	st7789p3_8080_write_param(0x01);
	st7789p3_8080_write_param(0x3F);
	st7789p3_8080_write_cmd(0x2c); 
		
//  	st7789p3_8080_set_window(0,240-1,0,320-1);
//	 	uint16_t *pdata=(uint16_t*)0x22000000;
//	for(int i=0;i<240*320;i++)
//	{
//		pdata[i]=0xffff;
//	}
//	st7789p3_8080_display(240*320,pdata,NULL);
//	uint8_t index=0;
	
	//return;
//	while (1)
//	{
// 
//		uint16_t *color_buffer = pdata;
//		/* code */
//		uint16_t color_16_data[5] = 
//		{
//			0xF800,0x07E0,0x001F,0xFFFF,0x0
//		};
//		for(uint32_t i=0;i<240*320;i++)
//		{
//			// color_buffer[i]=0xf800;
//			// color_buffer[i]=0xFFFF;
//			// color_buffer[i]=0x0000;
//			// color_buffer[i]=0xF800;
//			// color_buffer[i]=0x07E0;
//			// color_buffer[i]=0x001F;
//			color_buffer[i] = color_16_data[index];
//		}
//		st7789p3_8080_set_window(0,240-1,0,320-1);
//		//ili9488_display((480*320),16,color_buffer);
//		st7789p3_8080_display(240*320,pdata,NULL);
//		st7789p3_8080_display_wait_transfer_done();
//		co_delay_100us(10*2000);

//		index ++;
//		index %= 5;
//	}
		
}

void st7789p3_8080_display_wait_transfer_done(void)
{
    while(dma_transfer_done == false);
}

 

void st7789p3_8080_display(uint32_t pixel_count, uint16_t *data, void(*callback)(void))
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
        LinkParameter.Request_ID       = st7789p3_8080_DMA_Channel.Init.Request_ID;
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

    __DMA_GATHER_FUNC_DISABLE(st7789p3_8080_DMA_Channel.Channel);
    IF8080->DATA_WR_LEN.LEN = pixel_count * 2;
    if8080_cs_set();
    dma_linked_list_start_IT(Link_Channel, &LinkParameter, st7789p3_8080_DMA_Channel.Channel);
}

void st7789p3_8080_display_gather(uint32_t pixel_count, uint16_t *data, uint16_t interval, uint16_t count)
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
        LinkParameter.Request_ID       = st7789p3_8080_DMA_Channel.Init.Request_ID;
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

    __DMA_GATHER_FUNC_ENABLE(st7789p3_8080_DMA_Channel.Channel);
    __DMA_GATHER_INTERVAL(st7789p3_8080_DMA_Channel.Channel, (interval-count)/2);
    __DMA_GATHER_COUNT(st7789p3_8080_DMA_Channel.Channel, count/2);
    IF8080->DATA_WR_LEN.LEN = pixel_count * 2;
    if8080_cs_set();
    dma_linked_list_start_IT(Link_Channel, &LinkParameter, st7789p3_8080_DMA_Channel.Channel);
}

__attribute__((section("ram_code"))) void st7789p3_8080_dma_isr(void)
{
	 co_printf("st7789p3_8080_dma_isr\r\n");
    void (*callback)();
    // CS Release
	if8080_wait_bus_idle();
	
    if8080_cs_release();

    /* Clear Transfer complete status */
    dma_clear_tfr_Status(st7789p3_8080_DMA_Channel.Channel);
    /* channel Transfer complete interrupt disable */
    dma_tfr_interrupt_disable(st7789p3_8080_DMA_Channel.Channel);

    dma_transfer_done = true;
    callback = dma_trans_done_callback;
    dma_trans_done_callback = NULL;
    if(callback) {
        callback();
    }
}
