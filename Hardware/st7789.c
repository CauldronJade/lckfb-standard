#include "st7789.h"
#include "st7789_port.h"


/*=================== 内部宏与静态变量 ===================*/
#define ST7789_CMD_COL_ADDR_SET            0x2A
#define ST7789_CMD_ROW_ADDR_SET            0x2B
#define ST7789_CMD_MEMORY_WRITE            0x2C
#define ST7789_CMD_MEMORY_DATA_ACCESS_CTRL 0x36
#define ST7789_CMD_INTERFACE_PIXEL_FORMAT  0x3A
#define ST7789_CMD_SLEEP_OUT               0x11
#define ST7789_CMD_DISPLAY_ON              0x29

typedef struct
{
    uint16_t width;
    uint16_t height;
    st7789_dir_t dir;
} st7789_dev_t;

static st7789_dev_t s_lcd =
{
    .width  = ST7789_CFG_DEFAULT_WIDTH,
    .height = ST7789_CFG_DEFAULT_HEIGHT,
    .dir    = ST7789_DIR_PORTRAIT_0
};

/*=================== 辅助宏：颜色字节交换 ===================*/
#define SWAP_BYTES(color) ((uint16_t)(((color) >> 8) | ((color) << 8)))

/*=================== 底层写命令/数据 ===================*/
static void st7789_write_cmd(uint8_t cmd)
{
    st7789_port_select();
    st7789_port_dc_clr();
    st7789_port_spi_tx(&cmd, 1);
    st7789_port_dc_set();
    st7789_port_unselect();
}

static void st7789_write_data8(uint8_t data)
{
    st7789_port_select();
    st7789_port_dc_set();
    st7789_port_spi_tx(&data, 1);
    st7789_port_unselect();
}

static void st7789_write_data16(uint16_t data)
{
    uint8_t buf[2] = { (uint8_t)(data >> 8), (uint8_t)(data & 0xFF) };
    st7789_port_select();
    st7789_port_dc_set();
    st7789_port_spi_tx(buf, 2);
    st7789_port_unselect();
}

static void st7789_write_datas(const uint8_t *data, size_t len)
{
    if (len == 0U) return;
    st7789_port_select();
    st7789_port_dc_set();
    st7789_port_spi_tx(data, len);
    st7789_port_unselect();
}

/*=================== 复位 ===================*/
static void st7789_reset(void)
{
    st7789_port_reset_clr();
    st7789_port_delay_ms(50);
    st7789_port_reset_set();
    st7789_port_delay_ms(120);
}

/*=================== 方向设置 ===================*/
void st7789_set_direction(st7789_dir_t dir)
{
    s_lcd.dir = dir;
    st7789_write_cmd(ST7789_CMD_MEMORY_DATA_ACCESS_CTRL);
    switch(dir)
    {
    case ST7789_DIR_PORTRAIT_0:
        s_lcd.width  = ST7789_CFG_DEFAULT_WIDTH;
        s_lcd.height = ST7789_CFG_DEFAULT_HEIGHT;
        st7789_write_data8(0x00);
        break;
    case ST7789_DIR_LANDSCAPE_90:
        s_lcd.width  = ST7789_CFG_DEFAULT_HEIGHT;
        s_lcd.height = ST7789_CFG_DEFAULT_WIDTH;
        st7789_write_data8(0xC0);
        break;
    case ST7789_DIR_PORTRAIT_180:
        s_lcd.width  = ST7789_CFG_DEFAULT_WIDTH;
        s_lcd.height = ST7789_CFG_DEFAULT_HEIGHT;
        st7789_write_data8(0x70);
        break;
    case ST7789_DIR_LANDSCAPE_270:
        s_lcd.width  = ST7789_CFG_DEFAULT_HEIGHT;
        s_lcd.height = ST7789_CFG_DEFAULT_WIDTH;
        st7789_write_data8(0xA0);
        break;
    default:
        break;
    }
}

/*=================== 设置窗口 ===================*/
static void st7789_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    uint16_t xs = x0 + ST7789_CFG_X_OFFSET;
    uint16_t xe = x1 + ST7789_CFG_X_OFFSET;
    uint16_t ys = y0 + ST7789_CFG_Y_OFFSET;
    uint16_t ye = y1 + ST7789_CFG_Y_OFFSET;

    st7789_write_cmd(ST7789_CMD_COL_ADDR_SET);
    st7789_write_data8(xs >> 8); 
    st7789_write_data8(xs & 0xFF);
    st7789_write_data8(xe >> 8); 
    st7789_write_data8(xe & 0xFF);

    st7789_write_cmd(ST7789_CMD_ROW_ADDR_SET);
    st7789_write_data8(ys >> 8); 
    st7789_write_data8(ys & 0xFF);
    st7789_write_data8(ye >> 8); 
    st7789_write_data8(ye & 0xFF);

    st7789_write_cmd(ST7789_CMD_MEMORY_WRITE);
}

uint16_t st7789_width(void)
{
    return s_lcd.width;
}

uint16_t st7789_height(void)
{
    return s_lcd.height;
}

/*=================== 填充矩形 & 清屏 ===================*/
void st7789_fill_rect(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
    if (x0 > x1 || y0 > y1) return;
    if (x1 >= s_lcd.width)  x1 = s_lcd.width - 1;
    if (y1 >= s_lcd.height) y1 = s_lcd.height - 1;

    st7789_set_window(x0, y0, x1, y1);

    uint32_t pixels = (uint32_t)(x1 - x0 + 1) * (uint32_t)(y1 - y0 + 1);
    
    // 准备颜色缓冲区（预交换字节序）
    uint16_t color_swapped = SWAP_BYTES(color);
    uint16_t buffer[256];
    uint32_t block_size = 256;
    
    for (uint32_t i = 0; i < block_size; i++)
    {
        buffer[i] = color_swapped;
    }

    st7789_port_select();
    st7789_port_dc_set();

    while (pixels)
    {
        uint32_t batch = (pixels > block_size) ? block_size : pixels;
        st7789_port_spi_tx((const uint8_t *)buffer, batch * 2);
        pixels -= batch;
    }

    st7789_port_unselect();
}

void st7789_clear(uint16_t color)
{
    st7789_fill_rect(0, 0, s_lcd.width - 1, s_lcd.height - 1, color);
}

/*=================== 像素/位图 ===================*/
void st7789_draw_pixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= s_lcd.width || y >= s_lcd.height) return;
    st7789_set_window(x, y, x, y);
    st7789_write_data16(color);
}

void st7789_draw_bitmap565(uint16_t x, uint16_t y, uint16_t w, uint16_t h, const uint8_t *data)
{
    if (x + w > s_lcd.width || y + h > s_lcd.height) return;
    st7789_set_window(x, y, x + w - 1, y + h - 1);
    st7789_write_datas(data, (size_t)w * h * 2);
}

/*=================== 字符绘制 ===================*/
void st7789_draw_char(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bg, uint8_t scale)
{
    if (c < 0x20 || c > 0x7E) c = '?';
    const uint8_t *glyph = st7789_font5x7[c - 0x20];

    uint16_t color_swapped = SWAP_BYTES(color);
    uint16_t bg_swapped    = SWAP_BYTES(bg);

    for (uint8_t col = 0; col < 5; col++)
    {
        uint8_t line = glyph[col];
        for (uint8_t row = 0; row < 7; row++)
        {
            uint16_t draw_color = (line & 0x01) ? color_swapped : bg_swapped;
            if (draw_color != bg_swapped)
            {
                for (uint8_t dx = 0; dx < scale; dx++)
                    for (uint8_t dy = 0; dy < scale; dy++)
                        st7789_draw_pixel(x + col * scale + dx, y + row * scale + dy, draw_color);
            }
            else if (bg != 0xFFFF)
            {
                for (uint8_t dx = 0; dx < scale; dx++)
                    for (uint8_t dy = 0; dy < scale; dy++)
                        st7789_draw_pixel(x + col * scale + dx, y + row * scale + dy, draw_color);
            }
            line >>= 1;
        }
    }
    
    // 列间隔
    if (bg != 0xFFFF)
    {
        for (uint8_t rowp = 0; rowp < 7 * scale; rowp++)
            for (uint8_t dx = 0; dx < scale; dx++)
                st7789_draw_pixel(x + 5 * scale + dx, y + rowp, bg);
    }
}

void st7789_draw_string(uint16_t x, uint16_t y, const char *str, uint16_t color, uint16_t bg, uint8_t scale)
{
    uint16_t cursor_x = x;
    while (*str)
    {
        if (*str == '\n')
        {
            cursor_x = x;
            y += (7 * scale + 2);
            str++;
            continue;
        }
        st7789_draw_char(cursor_x, y, *str, color, bg, scale);
        cursor_x += (6 * scale);
        str++;
    }
}

void st7789_draw_int(uint16_t x, uint16_t y, int32_t value, uint16_t color, uint16_t bg, uint8_t scale)
{
    char buf[16];
    int len = 0;
    
    if (value < 0)
    {
        buf[len++] = '-';
        value = -value;
    }
    
    char tmp[12];
    int ti = 0;
    if (value == 0) tmp[ti++] = '0';
    while (value > 0 && ti < 11)
    {
        tmp[ti++] = '0' + (value % 10);
        value /= 10;
    }
    for (int i = ti - 1; i >= 0; i--)
        buf[len++] = tmp[i];
    buf[len] = '\0';
    
    st7789_draw_string(x, y, buf, color, bg, scale);
}

void st7789_draw_uint(uint16_t x, uint16_t y, uint32_t value, uint16_t color, uint16_t bg, uint8_t scale)
{
    char buf[16];
    int ti = 0;
    
    if (value == 0) buf[ti++] = '0';
    while (value > 0 && ti < 15)
    {
        buf[ti++] = '0' + (value % 10);
        value /= 10;
    }
    buf[ti] = '\0';
    
    // 反转字符串
    for (int i = 0; i < ti / 2; i++)
    {
        char c = buf[i];
        buf[i] = buf[ti - 1 - i];
        buf[ti - 1 - i] = c;
    }
    
    st7789_draw_string(x, y, buf, color, bg, scale);
}

void st7789_draw_hex(uint16_t x, uint16_t y, uint32_t value, uint8_t width, uint16_t color, uint16_t bg, uint8_t scale)
{
    char buf[16];
    const char *hex = "0123456789ABCDEF";
    
    for (int i = width - 1; i >= 0; i--)
    {
        buf[width - 1 - i] = hex[(value >> (i * 4)) & 0x0F];
    }
    buf[width] = '\0';
    
    st7789_draw_string(x, y, buf, color, bg, scale);
}

/*=================== 进度条 ===================*/
void st7789_draw_progress_bar(uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                              uint8_t percent, uint16_t color_fg, uint16_t color_bg, uint16_t frame_color)
{
    if (w < 2 || h < 2) return;
    if (percent > 100) percent = 100;

    // 边框
    st7789_fill_rect(x, y, x + w - 1, y, frame_color);
    st7789_fill_rect(x, y + h - 1, x + w - 1, y + h - 1, frame_color);
    st7789_fill_rect(x, y, x, y + h - 1, frame_color);
    st7789_fill_rect(x + w - 1, y, x + w - 1, y + h - 1, frame_color);

    uint16_t inner_w = w - 2;
    uint16_t inner_h = h - 2;
    uint16_t filled = (inner_w * percent) / 100;

    // 背景
    st7789_fill_rect(x + 1, y + 1, x + inner_w, y + inner_h, color_bg);

    // 进度
    if (filled > 0)
    {
        st7789_fill_rect(x + 1, y + 1, x + filled, y + inner_h, color_fg);
    }
}

/**
 * @brief ST7789 屏幕初始化函数
 * @param 无
 * @retval 无
 * 初始化序列说明：
 * 1. 硬件初始化（背光、复位）
 * 2. 退出睡眠模式
 * 3. 设置显示方向
 * 4. 配置像素格式和显示参数
 * 5. 伽马校准（不同厂家屏幕差异较大）
 * 6. 开启显示并清屏
*/
void st7789_init(void)
{
    // ==================== 1. 硬件初始化 ====================
    st7789_port_backlight_init();  							// 初始化背光 PWM
    st7789_port_backlight_off();    						// 初始关闭背光（防止上电瞬间闪屏）
    st7789_reset();                 						// 硬件复位屏幕
    
    // ==================== 2. 核心唤醒 ====================
    st7789_write_cmd(ST7789_CMD_SLEEP_OUT);  				// 0x11: 退出睡眠模式
    st7789_port_delay_ms(200);               				// 等待屏幕稳定
    
    // ==================== 3. 显示方向设置 ====================
    st7789_set_direction(ST7789_DIR_PORTRAIT_0);  			// 0x36: 设置竖屏显示
    
    // ==================== 4. 像素格式配置 ====================
    st7789_write_cmd(ST7789_CMD_INTERFACE_PIXEL_FORMAT); 	 // 0x3A: 像素格式命令
    st7789_write_data8(0x05);                            	 // 0x05: 16-bit RGB565
    
    // ==================== 5. 帧率控制（FRMCTR1）====================
    st7789_write_cmd(0xB2);                               	// 帧率控制命令
    {
        uint8_t seq[] = {0x0C, 0x0C, 0x00, 0x33, 0x33};   	// 帧率、刷新率等参数
        st7789_write_datas(seq, sizeof(seq));
    }
    
    // ==================== 6. 帧率控制（FRMCTR2）====================
    st7789_write_cmd(0xB7);            					 	// 帧率控制命令2
    st7789_write_data8(0x35);         						// 设置第二帧率
    
    // ==================== 7. 电源控制（PORCTRL）====================
    st7789_write_cmd(0xBB);            						// 电源控制命令
    st7789_write_data8(0x32);          						// 设置内部电源电压
    
    // ==================== 8. 电源控制（GCTRL）====================
    st7789_write_cmd(0xC2);           						// 电源控制命令
    st7789_write_data8(0x01);         						// 设置内部参考电压
    
    // ==================== 9. VCOM 控制（VCOMS）====================
    st7789_write_cmd(0xC3);            						// VCOM 控制命令
    st7789_write_data8(0x15);          						// 设置 VCOM 电压
    
    // ==================== 10. LCM 控制（LCMCTRL）====================
    st7789_write_cmd(0xC4);            						// LCM 控制命令
    st7789_write_data8(0x20);          						// 设置 LCM 极性
							
    // ==================== 11. VDV 和 VRH 控制（VDVVRHEN）====================
    st7789_write_cmd(0xC6);            						// VDV/VRH 使能命令
    st7789_write_data8(0x0F);          						// 使能并设置值
    
    // ==================== 12. 电源控制（PWRCTRL1）====================
    st7789_write_cmd(0xD0);            						// 电源控制命令1
    {
        uint8_t seq[] = {0xA4, 0xA1};   					// 设置内部电源参数
        st7789_write_datas(seq, sizeof(seq));
    }
    
    // ==================== 13. 正电压伽马校准（PVGAMCTRL）====================
    // 注：这部分参数不同厂家屏幕差异较大，需要根据数据手册调整
    st7789_write_cmd(0xE0);            						// 正电压伽马命令
    {
        uint8_t seq[] = {0xD0, 0x08, 0x0E, 0x09, 0x09, 0x05, 0x31, 
                         0x33, 0x48, 0x17, 0x14, 0x15, 0x31, 0x34};
        st7789_write_datas(seq, sizeof(seq));
    }
    
    // ==================== 14. 负电压伽马校准（NVGAMCTRL）====================
    st7789_write_cmd(0xE1);           						 // 负电压伽马命令
    {
        uint8_t seq[] = {0xD0, 0x08, 0x0E, 0x09, 0x09, 0x15, 0x31, 
                         0x33, 0x48, 0x17, 0x14, 0x15, 0x31, 0x34};
        st7789_write_datas(seq, sizeof(seq));
    }
    
    // ==================== 15. 显示模式设置 ====================
    st7789_write_cmd(0x21);                         		// 0x21: 反转显示模式（增强对比度）
    st7789_write_cmd(ST7789_CMD_DISPLAY_ON);        		// 0x29: 开启显示
    st7789_write_cmd(ST7789_CMD_MEMORY_WRITE);      		// 0x2C: 写内存命令（准备接收图像数据）
    
    // ==================== 16. 清屏并开背光 ====================
    st7789_clear(ST7789_COLOR_BLACK);               		// 清屏为黑色
    st7789_port_backlight_on();                     		// 打开背光（显示画面）
}


///**
// * @brief ST7789 通用初始化函数
// * @param 无
// * @retval 无
// * 
// * 使用说明：
// * 1. 根据屏幕厂家提供的数据手册，修改对应的寄存器配置
// * 2. 常见的几个变体已经用注释标注，按需取消注释
// */
//void st7789_init(void)
//{
//    // ========== 1. 硬件初始化（这部分通常不用改）==========
//    back_light_init();
//    st7789_port_backlight_off();
//    
//    // 复位
//    st7789_port_reset_clr();
//    st7789_port_delay_ms(50);
//    st7789_port_reset_set();
//    st7789_port_delay_ms(120);
//    
//    // 退出睡眠模式
//    st7789_write_cmd(0x11);
//    st7789_port_delay_ms(120);
//    
//    // ========== 2. 核心配置（必须，根据屏幕微调）==========
//    
//    // 像素格式 (RGB 接口格式)
//    // 0x05: 16-bit RGB565 格式 (最常用)
//    // 0x06: 18-bit RGB666 格式
//    // 0x03: 12-bit RGB444 格式
//    st7789_write_cmd(0x3A);
//    st7789_write_data8(0x05);   // 16-bit RGB565
//    
//    // 内存访问控制 (MADCTL) - 控制显示方向、RGB/BGR
//    // 0x00: 正常方向, RGB 顺序
//    // 0x60: 正常方向, BGR 顺序 (部分屏幕需要)
//    // 0xC0: X 轴镜像 (90度横屏)
//    // 0xA0: Y 轴镜像 (270度横屏)
//    st7789_write_cmd(0x36);
//    st7789_write_data8(0x00);   // 默认竖屏，RGB 顺序
//    
//    // ========== 3. 厂家特定的扩展寄存器（这部分最容易不同）==========
//    // 下面这些寄存器配置不同厂家差异很大，需要根据手册修改
//    
//    // 方案 A: 最简初始化（大多数屏幕都能工作）
//    // 如果下面的完整序列不工作，试试只保留核心配置，注释掉这部分
//    
//    /*
//    // 方案 B: 完整初始化（参考官方示例）
//    // 帧率控制 (FRMCTR1)
//    st7789_write_cmd(0xB2);
//    st7789_write_datas((uint8_t[]){0x0C, 0x0C, 0x00, 0x33, 0x33}, 5);
//    
//    // 帧率控制 (FRMCTR2)
//    st7789_write_cmd(0xB7);
//    st7789_write_data8(0x35);
//    
//    // 电源控制 (PORCTRL)
//    st7789_write_cmd(0xBB);
//    st7789_write_data8(0x32);
//    
//    // 电源控制 (GCTRL)
//    st7789_write_cmd(0xC2);
//    st7789_write_data8(0x01);
//    
//    // VCOM 控制 (VCOMS)
//    st7789_write_cmd(0xC3);
//    st7789_write_data8(0x15);
//    
//    // LCM 控制 (LCMCTRL)
//    st7789_write_cmd(0xC4);
//    st7789_write_data8(0x20);
//    
//    // VDV 和 VRH 控制 (VDVVRHEN)
//    st7789_write_cmd(0xC6);
//    st7789_write_data8(0x0F);
//    
//    // 电源控制 (PWRCTRL1)
//    st7789_write_cmd(0xD0);
//    st7789_write_datas((uint8_t[]){0xA4, 0xA1}, 2);
//    
//    // 正电压 gamma 校准 (PVGAMCTRL)
//    st7789_write_cmd(0xE0);
//    st7789_write_datas((uint8_t[]){0xD0, 0x08, 0x0E, 0x09, 0x09, 0x05, 0x31, 0x33, 0x48, 0x17, 0x14, 0x15, 0x31, 0x34}, 14);
//    
//    // 负电压 gamma 校准 (NVGAMCTRL)
//    st7789_write_cmd(0xE1);
//    st7789_write_datas((uint8_t[]){0xD0, 0x08, 0x0E, 0x09, 0x09, 0x15, 0x31, 0x33, 0x48, 0x17, 0x14, 0x15, 0x31, 0x34}, 14);
//    
//    // 反转模式 (INVON)
//    st7789_write_cmd(0x21);
//    */
//    
//    // ========== 4. 唤醒显示 ==========
//    st7789_write_cmd(0x29);   // Display On
//    st7789_port_delay_ms(20);
//    
//    // ========== 5. 清屏并开背光 ==========
//    st7789_clear(ST7789_COLOR_BLACK);
//    st7789_port_backlight_on();
//}


/*=================== Demo ===================*/
void st7789_demo(void)
{
    st7789_clear(ST7789_COLOR_BLACK);
    st7789_draw_string(10, 10, "LCKFB ST7789 DEMO", ST7789_COLOR_YELLOW, ST7789_COLOR_BLACK, 2);
    st7789_draw_string(10, 40, "Number:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 1);
    st7789_draw_int(80, 40, -12345, ST7789_COLOR_GREEN, ST7789_COLOR_BLACK, 1);
    st7789_draw_string(10, 55, "Hex:", ST7789_COLOR_CYAN, ST7789_COLOR_BLACK, 1);
    st7789_draw_hex(50, 55, 0x1A2B3C, 6, ST7789_COLOR_MAGENTA, ST7789_COLOR_BLACK, 1);

    // 进度条演示
    for (int p = 0; p <= 100; p += 5)
    {
        st7789_draw_progress_bar(10, 80, 200, 16, (uint8_t)p,
                                 ST7789_COLOR_GREEN, ST7789_COLOR_GRAY, ST7789_COLOR_WHITE);
        st7789_port_delay_ms(50);
    }

    // 彩色渐变字母演示
    const uint16_t colors[5] = {
        ST7789_COLOR_RED, ST7789_COLOR_GREEN, ST7789_COLOR_BLUE, ST7789_COLOR_YELLOW, ST7789_COLOR_CYAN
    };
    const char *letters = "LCKFB";
    for (int i = 0; i < 5; i++)
    {
        st7789_draw_char(20 + i * 30, 120, letters[i], colors[i], ST7789_COLOR_BLACK, 4);
    }

    // 动态放大缩小
    const uint16_t demo_x0 = 10, demo_x1 = 220, demo_y0 = 170, demo_y1 = 210;
    for (uint8_t scale = 1; scale <= 4; scale++)
    {
        st7789_fill_rect(demo_x0, demo_y0, demo_x1, demo_y1, ST7789_COLOR_BLACK);
        st7789_draw_string(20, 175, "LCKFB", ST7789_COLOR_ORANGE, ST7789_COLOR_BLACK, scale);
        st7789_port_delay_ms(500);
    }
    for (uint8_t scale = 4; scale >= 1; scale--)
    {
        st7789_fill_rect(demo_x0, demo_y0, demo_x1, demo_y1, ST7789_COLOR_BLACK);
        st7789_draw_string(20, 175, "LCKFB", ST7789_COLOR_ORANGE, ST7789_COLOR_BLACK, scale);
        st7789_port_delay_ms(500);
        if (scale == 1) break;
    }
}
