#include "stm32f4xx_hal.h"

#define LDR_PORT          GPIOA
#define LDR_PIN           GPIO_PIN_1       

#define LED_PORT          GPIOB
#define LED_PIN           GPIO_PIN_0     
#define LED_ON            GPIO_PIN_SET
#define LED_OFF           GPIO_PIN_RESET

#define SMA_SIZE          16               
#define THRESHOLD_DARK    1500         
#define THRESHOLD_LIGHT   2000         
#define SAMPLE_PERIOD_MS  20

static ADC_HandleTypeDef hadc1;

volatile uint16_t g_raw;
volatile uint16_t g_filtered;

static uint16_t sma_buf[SMA_SIZE];       
static uint32_t sma_sum;                
static uint8_t  sma_index;                 

static void Error_Handler(void)
{
    __disable_irq();
    while (1) { }
}

static void GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};

    gpio.Pin  = LDR_PIN;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(LDR_PORT, &gpio);

    HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_OFF);
    gpio.Pin   = LED_PIN;
    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED_PORT, &gpio);
}

static void ADC1_Init(void)
{
    __HAL_RCC_ADC1_CLK_ENABLE();

    hadc1.Instance                   = ADC1;
    hadc1.Init.ClockPrescaler        = ADC_CLOCK_SYNC_PCLK_DIV2;  
    hadc1.Init.Resolution            = ADC_RESOLUTION_12B;       
    hadc1.Init.ScanConvMode          = DISABLE;                  
    hadc1.Init.ContinuousConvMode    = DISABLE;                  
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.ExternalTrigConv      = ADC_SOFTWARE_START;       
    hadc1.Init.DataAlign             = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion       = 1;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection          = ADC_EOC_SINGLE_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) Error_Handler();

    ADC_ChannelConfTypeDef channel = {0};
    channel.Channel      = ADC_CHANNEL_1;                     
    channel.Rank         = 1;
    channel.SamplingTime = ADC_SAMPLETIME_84CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &channel) != HAL_OK) Error_Handler();
}

/* Один запуск = один результат */
static uint16_t ADC1_ReadOneShot(void)
{
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK) Error_Handler();
    uint16_t value = (uint16_t)HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
    return value;
}

static void SMA_Init(uint16_t first)
{
    for (uint8_t i = 0; i < SMA_SIZE; i++) sma_buf[i] = first;
    sma_sum   = (uint32_t)first * SMA_SIZE;
    sma_index = 0;
}

static uint16_t SMA_Update(uint16_t sample)
{
    sma_sum -= sma_buf[sma_index];
    sma_buf[sma_index] = sample;
    sma_sum += sample;
    sma_index = (sma_index + 1) % SMA_SIZE;
    return (uint16_t)(sma_sum / SMA_SIZE);
}

int main(void)
{
    HAL_Init();                     
    GPIO_Init();
    ADC1_Init();

    SMA_Init(ADC1_ReadOneShot());

    while (1)
    {
        g_raw      = ADC1_ReadOneShot();
        g_filtered = SMA_Update(g_raw);

        if (g_filtered < THRESHOLD_DARK)
        {
            HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_ON);
        }
        else if (g_filtered > THRESHOLD_LIGHT)
        {
            HAL_GPIO_WritePin(LED_PORT, LED_PIN, LED_OFF);
        }

        HAL_Delay(SAMPLE_PERIOD_MS);
    }
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}
