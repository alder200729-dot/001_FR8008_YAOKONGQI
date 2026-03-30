/*
@driver_gc9106_8080.c
@author: LH 
Creation Date£º2025/06/12
*/
#include "driver_dma.h"
#include "driver_system.h"
#include "driver_if8080.h"
#include "driver_gpio.h"
#include "driver_gc9106_8080.h"


#define LCD_RELEASE_RESET()         gpio_write_pin(GPIO_A, GPIO_PIN_4, GPIO_PIN_SET)
#define LCD_SET_RESET()             gpio_write_pin(GPIO_A, GPIO_PIN_4, GPIO_PIN_CLEAR)


static DMA_LLI_InitTypeDef Link_Channel[30];
static DMA_HandleTypeDef gc9106_8080_DMA_Channel;
static dma_LinkParameter_t LinkParameter;
static volatile bool dma_transfer_done = true;
static void (*dma_trans_done_callback)(void) = NULL;



static void gc9106_8080_init_io(void)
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

static void gc9106_8080_init_interface(void)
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

static void gc9106_8080_init_dma(void)
{
    __SYSTEM_DMA_CLK_ENABLE();
    
    gc9106_8080_DMA_Channel.Channel = DMA_Channel0;
    gc9106_8080_DMA_Channel.Init.Data_Flow        = DMA_M2P_DMAC;
    gc9106_8080_DMA_Channel.Init.Request_ID       = 0;
    gc9106_8080_DMA_Channel.Init.Source_Inc       = DMA_ADDR_INC_INC;
    gc9106_8080_DMA_Channel.Init.Desination_Inc   = DMA_ADDR_INC_NO_CHANGE;
    gc9106_8080_DMA_Channel.Init.Source_Width     = DMA_TRANSFER_WIDTH_32;
    gc9106_8080_DMA_Channel.Init.Desination_Width = DMA_TRANSFER_WIDTH_32;

    dma_init(&gc9106_8080_DMA_Channel);
    
    NVIC_EnableIRQ(DMA_IRQn);
}

static void gc9106_8080_write_cmd(uint8_t cmd)
{
   if8080_cs_set();
	if8080_write_cmd(cmd);
 	co_delay_10us(1);
	if8080_cs_release();
}

static void gc9106_8080_write_param(uint8_t data)
{
	//uint32_t param = data;
	#if 1
    if8080_cs_set();
	if8080_write_param(data);
	 co_delay_10us(1);
	if8080_cs_release();
	#endif
	
}

void gc9106_8080_set_window(uint16_t x_s, uint16_t x_e, uint16_t y_s, uint16_t y_e)
{

	gc9106_8080_write_cmd(0x2A);       
//	x_s += 8;
//	x_e += 8;	
	gc9106_8080_write_param(x_s>>8);             
	gc9106_8080_write_param(x_s&0xff);             
	gc9106_8080_write_param(x_e>>8);             
	gc9106_8080_write_param(x_e&0xff);             
	
	
	gc9106_8080_write_cmd(0x2B);             
	gc9106_8080_write_param(y_s>>8);             
	gc9106_8080_write_param(y_s&0xff);             
	gc9106_8080_write_param(y_e>>8);             
	gc9106_8080_write_param(y_e&0xff);   
	
	gc9106_8080_write_cmd(0x2c);
}

//static uint8_t color_buffer[100*100*2]={00};


void gc9106_8080_init(void)
{
 
    gc9106_8080_init_io();
    gc9106_8080_init_interface();
    gc9106_8080_init_dma();
	
	 LCD_RELEASE_RESET();
    co_delay_100us(10);
    LCD_SET_RESET();
    co_delay_100us(100);
    LCD_RELEASE_RESET();
    co_delay_100us(1200);
	
		
	gc9106_8080_write_cmd(0xfe); 
	gc9106_8080_write_cmd(0xfe);
	gc9106_8080_write_cmd(0xef);

	gc9106_8080_write_cmd(0xb3);  
	gc9106_8080_write_param(0x03);

	gc9106_8080_write_cmd(0xb6);  
	gc9106_8080_write_param(0x11);

	gc9106_8080_write_cmd(0xa3);  
	gc9106_8080_write_param(0x11);

	gc9106_8080_write_cmd(0xac);  
	gc9106_8080_write_param(0x0b);
//	gc9106_8080_write_cmd(0x21);

	gc9106_8080_write_cmd(0x36);  
	gc9106_8080_write_param(0xd0); 
	//gc9106_8080_write_cmd(0x21);  
	gc9106_8080_write_cmd(0x3a);  
	gc9106_8080_write_param(0x05);

	gc9106_8080_write_cmd(0xb4);  
	gc9106_8080_write_param(0x21);

	gc9106_8080_write_cmd(0xAF); 
	gc9106_8080_write_param(0x80);

	gc9106_8080_write_cmd(0xB0); 
	gc9106_8080_write_param(0x40);

	gc9106_8080_write_cmd(0xC6); 
	gc9106_8080_write_param(0x19);

	gc9106_8080_write_cmd(0xF3); 
	gc9106_8080_write_param(0x01);
	gc9106_8080_write_param(0x55);

	gc9106_8080_write_cmd(0xF0);
	gc9106_8080_write_param(0x2E);
	gc9106_8080_write_param(0x4B);
	gc9106_8080_write_param(0x24);
	gc9106_8080_write_param(0x58);
	gc9106_8080_write_param(0x37);
	gc9106_8080_write_param(0x28);
	gc9106_8080_write_param(0x2F);
	gc9106_8080_write_param(0x00);
	gc9106_8080_write_param(0x2A);
	gc9106_8080_write_param(0x0A);
	gc9106_8080_write_param(0x0A);
	gc9106_8080_write_param(0x05);
	gc9106_8080_write_param(0x05);
	gc9106_8080_write_param(0x0F);

	gc9106_8080_write_cmd(0xF1); 
	gc9106_8080_write_param(0x0B);
	gc9106_8080_write_param(0x2C);
	gc9106_8080_write_param(0x24);
	gc9106_8080_write_param(0x3E);
	gc9106_8080_write_param(0x28);
	gc9106_8080_write_param(0x28);
	gc9106_8080_write_param(0x2F);
	gc9106_8080_write_param(0x00);
	gc9106_8080_write_param(0x08);
	gc9106_8080_write_param(0x0B);
	gc9106_8080_write_param(0x0B);
	gc9106_8080_write_param(0x04);
	gc9106_8080_write_param(0x03);
	gc9106_8080_write_param(0x0F);

	gc9106_8080_write_cmd(0xfe);
	gc9106_8080_write_cmd(0xff);

	gc9106_8080_write_cmd(0x35);
	gc9106_8080_write_param(0x00);

	gc9106_8080_write_cmd(0x44);
	gc9106_8080_write_param(0x00);

	gc9106_8080_write_cmd(0x11);
	co_delay_100us(1200);
	gc9106_8080_write_cmd(0x29);
	gc9106_8080_write_cmd(0x2c);

#if 0		
  	gc9106_8080_set_window(0,128-1,0,160-1);
	uint16_t *pdata=(uint16_t*)0x22000000;
	for(int i=0;i<128*160;i++)
	{
		pdata[i]=0;
	}
	gc9106_8080_display(128*160,pdata,NULL);
	uint8_t index=0;
	gc9106_8080_display_wait_transfer_done();
	//return;
	 
	while (1)
	{
 
		uint16_t *color_buffer = pdata;
		/* code */
		uint16_t color_16_data[5] = 
		{
			0xF800,0x07E0,0x001F,0xFFFF,0x0
		};
		for(uint32_t i=0;i<128*160;i++)
		{
			// color_buffer[i]=0xf800;
			// color_buffer[i]=0xFFFF;
			// color_buffer[i]=0x0000;
			// color_buffer[i]=0xF800;
			// color_buffer[i]=0x07E0;
			// color_buffer[i]=0x001F;
			color_buffer[i] = color_16_data[index];
		}
		gc9106_8080_set_window(0,128-1,0,160-1);
		//ili9488_display((480*320),16,color_buffer);
		gc9106_8080_display(128*160,pdata,NULL);
		gc9106_8080_display_wait_transfer_done();
		co_delay_100us(10*2000);

		index ++;
		index %= 5;
	}
#endif
		
}

void gc9106_8080_display_wait_transfer_done(void)
{
    while(dma_transfer_done == false);
}

 

void gc9106_8080_display(uint32_t pixel_count, uint16_t *data, void(*callback)(void))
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
        LinkParameter.Request_ID       = gc9106_8080_DMA_Channel.Init.Request_ID;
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

    __DMA_GATHER_FUNC_DISABLE(gc9106_8080_DMA_Channel.Channel);
    IF8080->DATA_WR_LEN.LEN = pixel_count * 2;
    if8080_cs_set();
    dma_linked_list_start_IT(Link_Channel, &LinkParameter, gc9106_8080_DMA_Channel.Channel);
}

void gc9106_8080_display_gather(uint32_t pixel_count, uint16_t *data, uint16_t interval, uint16_t count)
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
        LinkParameter.Request_ID       = gc9106_8080_DMA_Channel.Init.Request_ID;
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

    __DMA_GATHER_FUNC_ENABLE(gc9106_8080_DMA_Channel.Channel);
    __DMA_GATHER_INTERVAL(gc9106_8080_DMA_Channel.Channel, (interval-count)/2);
    __DMA_GATHER_COUNT(gc9106_8080_DMA_Channel.Channel, count/2);
    IF8080->DATA_WR_LEN.LEN = pixel_count * 2;
    if8080_cs_set();
    dma_linked_list_start_IT(Link_Channel, &LinkParameter, gc9106_8080_DMA_Channel.Channel);
}

__attribute__((section("ram_code"))) void gc9106_8080_dma_isr(void)
{
	 co_printf("gc9106_8080_dma_isr\r\n");
    void (*callback)();
    // CS Release
	if8080_wait_bus_idle();
	
    if8080_cs_release();

    /* Clear Transfer complete status */
    dma_clear_tfr_Status(gc9106_8080_DMA_Channel.Channel);
    /* channel Transfer complete interrupt disable */
    dma_tfr_interrupt_disable(gc9106_8080_DMA_Channel.Channel);

    dma_transfer_done = true;
    callback = dma_trans_done_callback;
    dma_trans_done_callback = NULL;
    if(callback) {
        callback();
    }
}
