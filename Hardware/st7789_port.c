#include "st7789_port.h"
#include "stm32f4xx.h"
#include "Delay.h"
#include "MySPI.h"

/*---------- 引脚定义 ----------*/
#define ST7789_DC_GPIO_Port    GPIOD
#define ST7789_DC_Pin          GPIO_Pin_14
#define ST7789_CS_GPIO_Port    GPIOE
#define ST7789_CS_Pin          GPIO_Pin_14
#define ST7789_RST_GPIO_Port   GPIOE
#define ST7789_RST_Pin         GPIO_Pin_1

// 亮度范围 0-100
#define BACKLIGHT_MAX_BRIGHTNESS 100
#define BACKLIGHT_DEFAULT_BRIGHTNESS 50

// 当前亮度记录
static uint8_t current_brightness = BACKLIGHT_DEFAULT_BRIGHTNESS;

/* PWM 配置参数 */
#define PWM_PERIOD_VALUE       1000 

//背光相关
/**
 * @brief 初始化背光 PWM
 *        Pin: PB8 (TIM10_CH1)
 *        Freq: 10kHz
 */
void back_light_init(void)
{
    // 1. 开启时钟
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOB, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM10, ENABLE);
    
    // 2. 配置 GPIO (PB8 -> TIM10) - 必须是复用功能
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
    GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
    GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_8;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    GPIO_PinAFConfig(GPIOB, GPIO_PinSource8, GPIO_AF_TIM10);
    
    // 3. 配置定时器
    TIM_TimeBaseInitTypeDef TIM_TimeBaseInitStructure;
    TIM_TimeBaseInitStructure.TIM_Prescaler = 168 - 1;
    TIM_TimeBaseInitStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInitStructure.TIM_Period = 100 - 1;
    TIM_TimeBaseInitStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInitStructure.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM10, &TIM_TimeBaseInitStructure);
    
    // 4. 配置 PWM
    TIM_OCInitTypeDef TIM_OCInitStructure;
    TIM_OCStructInit(&TIM_OCInitStructure);
    TIM_OCInitStructure.TIM_OCMode = TIM_OCMode_PWM1;
    TIM_OCInitStructure.TIM_OCPolarity = TIM_OCPolarity_Low;
    TIM_OCInitStructure.TIM_OutputState = TIM_OutputState_Enable;
    TIM_OCInitStructure.TIM_Pulse = 0;
    TIM_OC1Init(TIM10, &TIM_OCInitStructure);
    
    // 5. 使能自动重载预装载
    TIM_ARRPreloadConfig(TIM10, ENABLE);
    
    // 6. 启动定时器
    TIM_Cmd(TIM10, ENABLE);
}

/**
 * @brief 设置屏幕亮度
 * @param brightness 0-100
 */
void back_light_set(uint8_t brightness)
{
    if (brightness > 100) brightness = 100;
    TIM_SetCompare1(TIM10, brightness);
}

/**
 * @brief 获取当前亮度
 */
uint8_t back_light_get(void)
{
    return current_brightness;
}

//
//
//ST7789相关
//
//
// ========== 引脚配置 ==========
void st7789_port_init(void)
{   
	/*开启时钟*/
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOD |RCC_AHB1Periph_GPIOE, ENABLE);//开启GPIOD和GPIOE的时钟

	/*GPIO初始化*/
	GPIO_InitTypeDef GPIO_InitStructure;
	
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
	GPIO_InitStructure.GPIO_Pin = ST7789_DC_Pin; 				
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(ST7789_DC_GPIO_Port, &GPIO_InitStructure);
	
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
	GPIO_InitStructure.GPIO_Pin = ST7789_RST_Pin; 				
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
	GPIO_Init(ST7789_RST_GPIO_Port, &GPIO_InitStructure);	
}

// ========== 端口控制函数 ==========
void st7789_port_select(void)
{
    GPIO_ResetBits(ST7789_CS_GPIO_Port, ST7789_CS_Pin);
}

void st7789_port_unselect(void)
{
    GPIO_SetBits(ST7789_CS_GPIO_Port, ST7789_CS_Pin);
}

void st7789_port_dc_set(void)
{
    GPIO_SetBits(ST7789_DC_GPIO_Port, ST7789_DC_Pin);
}

void st7789_port_dc_clr(void)
{
    GPIO_ResetBits(ST7789_DC_GPIO_Port, ST7789_DC_Pin);
}


void st7789_port_reset_set(void)
{
    GPIO_SetBits(ST7789_RST_GPIO_Port, ST7789_RST_Pin);
}

void st7789_port_reset_clr(void)
{
    GPIO_ResetBits(ST7789_RST_GPIO_Port, ST7789_RST_Pin);
}

// ========== 背光控制 ==========
void st7789_port_backlight_init(void)
{
	back_light_init();
}	

void st7789_port_backlight_on(void)
{
    back_light_set(100);  // 全亮
}

void st7789_port_backlight_off(void)
{
    back_light_set(0);
}

// ========== 延时 ==========
void st7789_user_delay_ms(uint32_t ms )
{
    Delay_ms(ms);
}

// ==========  SPI发送函数 ==========
void st7789_port_spi_tx(const uint8_t *data, size_t len)
{
//   MySPI_Start();  // CS拉低
    
    for (size_t i = 0; i < len; i++)
    {
        MySPI_SwapByte(data[i]);
    }
    
//    MySPI_Stop();   // CS拉高
}

// ==========  DMA发送函数 ==========

//void st7789_port_spi_tx_dma(const uint8_t *data, size_t len)
//{
//#ifdef ST7789_USING_DMA
//    if (len == 0U) return;
//    HAL_StatusTypeDef status = HAL_SPI_Transmit_DMA(&hspi1, (uint8_t*)data, (uint16_t)len);
//    if (status != HAL_OK) {
//        HAL_SPI_Transmit(&hspi1, (uint8_t*)data, (uint16_t)len, HAL_MAX_DELAY);
//    }
//#else
//    st7789_port_spi_tx(data, len);
//#endif
//}
