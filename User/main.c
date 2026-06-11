#include "stm32f4xx.h"
#include "Delay.h"
#include "MySPI.h"
#include "st7789_port.h"
#include "st7789.h"   // 你的官方驱动 + 颜色宏

int main(void)
{
	// 底层初始化
	Delay_Init();
	MySPI_Init();
	st7789_port_init();
	st7789_port_backlight_init();
	

	st7789_port_backlight_on();
	
	// 调用你官方初始化函数
	st7789_init();
	
	while (1)
	{
		
		st7789_clear(ST7789_COLOR_RED);
		Delay_ms(1000);
		
		st7789_clear(ST7789_COLOR_GREEN);
		Delay_ms(1000);
		
		st7789_clear(ST7789_COLOR_BLUE);
		Delay_ms(1000);
		
		st7789_clear(ST7789_COLOR_YELLOW);
		Delay_ms(1000);
		
		
	}
}