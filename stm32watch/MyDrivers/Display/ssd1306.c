#include "ssd1306.h"

/* Software I2C on PB6(SCL)/PB7(SDA) — same as working 4-1 OLED example */
#define OLED_W_SCL(x)   GPIO_WriteBit(GPIOB, GPIO_Pin_6, (BitAction)(x))
#define OLED_W_SDA(x)   GPIO_WriteBit(GPIOB, GPIO_Pin_7, (BitAction)(x))

static void OLED_I2C_Start(void)
{
    OLED_W_SDA(1);
    OLED_W_SCL(1);
    OLED_W_SDA(0);
    OLED_W_SCL(0);
}

static void OLED_I2C_Stop(void)
{
    OLED_W_SDA(0);
    OLED_W_SCL(1);
    OLED_W_SDA(1);
}

static void OLED_I2C_SendByte(uint8_t Byte)
{
    uint8_t i;
    for (i = 0; i < 8; i++)
    {
        OLED_W_SDA(!!(Byte & (0x80 >> i)));
        OLED_W_SCL(1);
        OLED_W_SCL(0);
    }
    OLED_W_SCL(1); //额外的一个时钟，不处理应答信号
    OLED_W_SCL(0);
}

/* Screenbuffer */
static uint8_t SSD1306_Buffer[SSD1306_WIDTH * SSD1306_HEIGHT / 8];

/* Screen object */
static SSD1306_t SSD1306;

/*  Send a byte to the command register  */
static uint8_t ssd1306_WriteCommand(I2C_HandleTypeDef *hi2c, uint8_t command)
{
    (void)hi2c;
    OLED_I2C_Start();
    OLED_I2C_SendByte(0x78);
    OLED_I2C_SendByte(0x00);
    OLED_I2C_SendByte(command);
    OLED_I2C_Stop();
    return 0;
}

//
//  Initialize the oled screen
//
uint8_t ssd1306_Init(I2C_HandleTypeDef *hi2c)
{
    (void)hi2c;

    /* Software I2C GPIO init (PB6=SCL, PB7=SDA, open-drain) */
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_7;
    GPIO_Init(GPIOB, &GPIO_InitStructure);
    OLED_W_SCL(1);
    OLED_W_SDA(1);

    /* Power-on delay */
    uint32_t i, j;
    for (i = 0; i < 1000; i++)
        for (j = 0; j < 1000; j++);

    /* Init sequence */
    ssd1306_WriteCommand(hi2c, 0xAE);   // Display off

    ssd1306_WriteCommand(hi2c, 0xD5);   // Set display clock divide ratio/oscillator frequency
    ssd1306_WriteCommand(hi2c, 0x80);

    ssd1306_WriteCommand(hi2c, 0xA8);   // Set multiplex ratio
    ssd1306_WriteCommand(hi2c, 0x3F);

    ssd1306_WriteCommand(hi2c, 0xD3);   // Set display offset
    ssd1306_WriteCommand(hi2c, 0x00);

    ssd1306_WriteCommand(hi2c, 0x40);   // Set start line

    ssd1306_WriteCommand(hi2c, 0x8D);   // Set charge pump
    ssd1306_WriteCommand(hi2c, 0x14);   // Enable charge pump

    ssd1306_WriteCommand(hi2c, 0xA1);   // Segment remap (reversed)
    ssd1306_WriteCommand(hi2c, 0xC8);   // COM scan direction (reversed)

    ssd1306_WriteCommand(hi2c, 0xDA);   // COM pins hardware config
    ssd1306_WriteCommand(hi2c, 0x12);

    ssd1306_WriteCommand(hi2c, 0x81);   // Contrast control
    ssd1306_WriteCommand(hi2c, 0xCF);

    ssd1306_WriteCommand(hi2c, 0xD9);   // Pre-charge period
    ssd1306_WriteCommand(hi2c, 0xF1);

    ssd1306_WriteCommand(hi2c, 0xDB);   // VCOMH deselect level
    ssd1306_WriteCommand(hi2c, 0x30);

    ssd1306_WriteCommand(hi2c, 0xA4);   // Display follows RAM content

    ssd1306_WriteCommand(hi2c, 0xA6);   // Normal display (not inverted)

    ssd1306_WriteCommand(hi2c, 0xAF);   // Display ON

    /* Clear screen */
    ssd1306_Fill(Black);
    ssd1306_UpdateScreen(hi2c);

    SSD1306.CurrentX = 0;
    SSD1306.CurrentY = 0;
    SSD1306.Initialized = 1;

    return 0;
}

//
//  Fill the whole screen with the given color
//
void ssd1306_Fill(SSD1306_COLOR color)
{
    uint32_t i;
    for(i = 0; i < sizeof(SSD1306_Buffer); i++)
    {
        SSD1306_Buffer[i] = (color == Black) ? 0x00 : 0xFF;
    }
}

//
//  Write the screenbuffer to the screen
//
void ssd1306_UpdateScreen(I2C_HandleTypeDef *hi2c)
{
    uint8_t i, j;
    for (i = 0; i < 8; i++) {
        ssd1306_WriteCommand(hi2c, 0xB0 + i);
        ssd1306_WriteCommand(hi2c, 0x00);
        ssd1306_WriteCommand(hi2c, 0x10);

        /* Send 128 bytes of data */
        OLED_I2C_Start();
        OLED_I2C_SendByte(0x78);
        OLED_I2C_SendByte(0x40);
        for (j = 0; j < SSD1306_WIDTH; j++)
            OLED_I2C_SendByte(SSD1306_Buffer[SSD1306_WIDTH * i + j]);
        OLED_I2C_Stop();
    }
}

//
//  Draw one pixel in the screenbuffer
//
void ssd1306_DrawPixel(uint8_t x, uint8_t y, SSD1306_COLOR color)
{
    if (x >= SSD1306_WIDTH || y >= SSD1306_HEIGHT)
        return;

    if (SSD1306.Inverted)
        color = (SSD1306_COLOR)!color;

    if (color == White)
        SSD1306_Buffer[x + (y / 8) * SSD1306_WIDTH] |= 1 << (y % 8);
    else
        SSD1306_Buffer[x + (y / 8) * SSD1306_WIDTH] &= ~(1 << (y % 8));
}

void ssd1306_DrawShape(uint8_t x, uint8_t y, ShapeDef shape){
    uint16_t row_data;
    for(int i = 0; i < shape.height; i++){
        row_data = shape.data[i];
        for(int j = 0; j < shape.width; j++)
            if((row_data << j) & 0x8000)
                ssd1306_DrawPixel(x+j, y+i, White);
    }
}

char ssd1306_WriteChar(char ch, FontDef Font, SSD1306_COLOR color)
{
    uint32_t i, b, j;

    if (SSD1306_WIDTH <= (SSD1306.CurrentX + Font.FontWidth) ||
        SSD1306_HEIGHT <= (SSD1306.CurrentY + Font.FontHeight))
        return 0;

    for (i = 0; i < Font.FontHeight; i++)
    {
        b = Font.data[new_map[(ch - 32)] * Font.FontHeight + i];
        for (j = 0; j < Font.FontWidth; j++)
        {
            if ((b << j) & 0x8000)
                ssd1306_DrawPixel(SSD1306.CurrentX + j, (SSD1306.CurrentY + i), (SSD1306_COLOR) color);
            else
                ssd1306_DrawPixel(SSD1306.CurrentX + j, (SSD1306.CurrentY + i), (SSD1306_COLOR)!color);
        }
    }

    SSD1306.CurrentX += Font.FontWidth;
    return ch;
}

char ssd1306_WriteString(char* str, FontDef Font, SSD1306_COLOR color)
{
    while (*str)
    {
        if (ssd1306_WriteChar(*str, Font, color) != *str)
            return *str;
        str++;
    }
    return *str;
}

void ssd1306_InvertColors(void)
{
    SSD1306.Inverted = !SSD1306.Inverted;
}

void ssd1306_SetCursor(uint8_t x, uint8_t y)
{
    SSD1306.CurrentX = x;
    SSD1306.CurrentY = y;
}
