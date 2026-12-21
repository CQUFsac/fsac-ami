#include "sdram.h"
#include "app_delay.h"

SDRAM_HandleTypeDef hsdram;

/* HAL 鑷姩璋冪敤鐨� MSP 鍒濆鍖� */
void HAL_SDRAM_MspInit(SDRAM_HandleTypeDef *hsdram)
{
    GPIO_InitTypeDef gpio_init = {0};

    __HAL_RCC_FMC_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();

    /* SDRAM 鏁版嵁绾�: PD0,PD1,PD8,PD9,PD10,PD14,PD15
       PE7,PE8,PE9,PE10,PE11,PE12,PE13,PE14,PE15 */
    gpio_init.Mode = GPIO_MODE_AF_PP;
    gpio_init.Pull = GPIO_PULLUP;
    gpio_init.Speed = GPIO_SPEED_HIGH;
    gpio_init.Alternate = GPIO_AF12_FMC;

    /* GPIOD */
    gpio_init.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_8 | GPIO_PIN_9 |
                    GPIO_PIN_10 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOD, &gpio_init);

    /* GPIOE */
    gpio_init.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_7 | GPIO_PIN_8 |
                    GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 | GPIO_PIN_12 |
                    GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOE, &gpio_init);

    /* GPIOF: 鍦板潃绾� */
    gpio_init.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 |
                    GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_11 | GPIO_PIN_12 |
                    GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOF, &gpio_init);

    /* GPIOG: 鎺у埗绾� */
    gpio_init.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_4 |
                    GPIO_PIN_5 | GPIO_PIN_8 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOG, &gpio_init);

    /* GPIOC: SDCKE0, SDNE0, SDNWE */
    gpio_init.Pin = GPIO_PIN_0 | GPIO_PIN_2 | GPIO_PIN_3;
    HAL_GPIO_Init(GPIOC, &gpio_init);
}

void SDRAM_Init(void)
{
    FMC_SDRAM_TimingTypeDef timing = {0};

    /* 閰嶇疆 PLL2 涓� FMC 鎻愪緵 SDRAM 鏃堕挓 */
    {
        RCC_PeriphCLKInitTypeDef periph_clk = {0};
        periph_clk.PeriphClockSelection = RCC_PERIPHCLK_FMC;
        periph_clk.FmcClockSelection = RCC_FMCCLKSOURCE_PLL2;  /* FMC 浣跨敤 PLL2 */
        periph_clk.PLL2.PLL2M = 4;
        periph_clk.PLL2.PLL2N = 25;
        periph_clk.PLL2.PLL2P = 2;
        periph_clk.PLL2.PLL2Q = 2;
        periph_clk.PLL2.PLL2R = 2;
        periph_clk.PLL2.PLL2RGE = RCC_PLL2VCIRANGE_2;
        periph_clk.PLL2.PLL2VCOSEL = RCC_PLL2VCOWIDE;
        periph_clk.PLL2.PLL2FRACN = 0;
        if (HAL_RCCEx_PeriphCLKConfig(&periph_clk) != HAL_OK) {
            /* 澶辫触鍒欐棤闄愬惊鐜紙LED 鎸囩ず锛� */
            while (1) { HAL_GPIO_TogglePin(GPIOB, RED_LED_Pin|GREEN_LED_Pin); HAL_Delay(100); }
        }
    }

    hsdram.Instance = FMC_SDRAM_DEVICE;
    hsdram.Init.SDBank           = FMC_SDRAM_BANK1;
    hsdram.Init.ColumnBitsNumber = FMC_SDRAM_COLUMN_BITS_NUM_9;
    hsdram.Init.RowBitsNumber    = FMC_SDRAM_ROW_BITS_NUM_13;
    hsdram.Init.MemoryDataWidth  = FMC_SDRAM_MEM_BUS_WIDTH_16;
    hsdram.Init.InternalBankNumber = FMC_SDRAM_INTERN_BANKS_NUM_4;
    hsdram.Init.CASLatency       = FMC_SDRAM_CAS_LATENCY_2;
    hsdram.Init.WriteProtection  = FMC_SDRAM_WRITE_PROTECTION_DISABLE;
    hsdram.Init.SDClockPeriod    = FMC_SDRAM_CLOCK_PERIOD_2;
    hsdram.Init.ReadBurst        = FMC_SDRAM_RBURST_ENABLE;
    hsdram.Init.ReadPipeDelay    = FMC_SDRAM_RPIPE_DELAY_1;

    timing.LoadToActiveDelay    = 2;
    timing.ExitSelfRefreshDelay = 8;
    timing.SelfRefreshTime      = 7;
    timing.RowCycleDelay        = 7;
    timing.WriteRecoveryTime    = 2;
    timing.RPDelay              = 2;
    timing.RCDDelay             = 2;

    HAL_SDRAM_Init(&hsdram, &timing);

    /* SDRAM 鍒濆鍖栧簭鍒� */
    {
        FMC_SDRAM_CommandTypeDef cmd;

        /* 鏃堕挓浣胯兘 */
        cmd.CommandMode         = FMC_SDRAM_CMD_CLK_ENABLE;
        cmd.CommandTarget       = FMC_SDRAM_CMD_TARGET_BANK1;
        cmd.AutoRefreshNumber   = 1;
        cmd.ModeRegisterDefinition = 0;
        HAL_SDRAM_SendCommand(&hsdram, &cmd, 0x1000);
        HAL_Delay(1);  /* 绛夊緟鏃堕挓绋冲畾 */

        /* 棰勫厖鐢� */
        cmd.CommandMode = FMC_SDRAM_CMD_PALL;
        HAL_SDRAM_SendCommand(&hsdram, &cmd, 0x1000);
        HAL_Delay(1);

        /* 鑷姩鍒锋柊 x8 */
        cmd.CommandMode       = FMC_SDRAM_CMD_AUTOREFRESH_MODE;
        cmd.AutoRefreshNumber = 8;
        HAL_SDRAM_SendCommand(&hsdram, &cmd, 0x1000);
        HAL_Delay(1);

        /* 鍔犺浇妯″紡瀵勫瓨鍣�: Burst=1, CAS=2, 椤哄簭, 鏍囧噯鎿嶄綔 */
        cmd.CommandMode = FMC_SDRAM_CMD_LOAD_MODE;
        cmd.AutoRefreshNumber = 1;
        cmd.ModeRegisterDefinition = (uint32_t)SDRAM_MODEREG_BURST_LENGTH_1 |
                                     SDRAM_MODEREG_BURST_TYPE_SEQUENTIAL |
                                     SDRAM_MODEREG_CAS_LATENCY_2 |
                                     SDRAM_MODEREG_OPERATING_MODE_STANDARD |
                                     SDRAM_MODEREG_WRITEBURST_MODE_SINGLE;
        HAL_SDRAM_SendCommand(&hsdram, &cmd, 0x1000);
        HAL_Delay(1);
    }

    /* 璁剧疆鍒锋柊鐜�: SDCLK=25MHz, 64ms/8192琛� */
    HAL_SDRAM_ProgramRefreshRate(&hsdram, 175);
}
