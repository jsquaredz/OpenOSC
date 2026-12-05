/* AT32F403A / AT32F407 device definitions for OpenOSC (ZT702S).
 *
 * Written for OpenOSC from the register maps in Artery's AT32F403A/407 reference manual; only the
 * peripherals the ZT702S port uses are described. Register and field names follow the manual so a
 * reader can look each one up there. Part of OpenOSC, GPL-3.0-or-later.
 */
#ifndef OPENOSC_AT32F403A_H
#define OPENOSC_AT32F403A_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Interrupt numbers: the AT32F403A/407 vector table (16 core entries, IRQ 0..80). */
typedef enum {
    NonMaskableInt_IRQn = -14,
    HardFault_IRQn = -13,
    MemoryManagement_IRQn = -12,
    BusFault_IRQn = -11,
    UsageFault_IRQn = -10,
    SVCall_IRQn = -5,
    DebugMonitor_IRQn = -4,
    PendSV_IRQn = -2,
    SysTick_IRQn = -1,
    WWDT_IRQn = 0,
    PVM_IRQn = 1,
    TAMPER_IRQn = 2,
    RTC_IRQn = 3,
    FLASH_IRQn = 4,
    CRM_IRQn = 5,
    EXINT0_IRQn = 6,
    EXINT1_IRQn = 7,
    EXINT2_IRQn = 8,
    EXINT3_IRQn = 9,
    EXINT4_IRQn = 10,
    DMA1_Channel1_IRQn = 11,
    DMA1_Channel2_IRQn = 12,
    DMA1_Channel3_IRQn = 13,
    DMA1_Channel4_IRQn = 14,
    DMA1_Channel5_IRQn = 15,
    DMA1_Channel6_IRQn = 16,
    DMA1_Channel7_IRQn = 17,
    ADC1_2_IRQn = 18,
    USBFS_H_CAN1_TX_IRQn = 19,
    USBFS_L_CAN1_RX0_IRQn = 20,
    CAN1_RX1_IRQn = 21,
    CAN1_SE_IRQn = 22,
    EXINT9_5_IRQn = 23,
    TMR1_BRK_TMR9_IRQn = 24,
    TMR1_OVF_TMR10_IRQn = 25,
    TMR1_TRG_HALL_TMR11_IRQn = 26,
    TMR1_CH_IRQn = 27,
    TMR2_GLOBAL_IRQn = 28,
    TMR3_GLOBAL_IRQn = 29,
    TMR4_GLOBAL_IRQn = 30,
    I2C1_EVT_IRQn = 31,
    I2C1_ERR_IRQn = 32,
    I2C2_EVT_IRQn = 33,
    I2C2_ERR_IRQn = 34,
    SPI1_IRQn = 35,
    SPI2_I2S2EXT_IRQn = 36,
    USART1_IRQn = 37,
    USART2_IRQn = 38,
    USART3_IRQn = 39,
    EXINT15_10_IRQn = 40,
    RTCAlarm_IRQn = 41,
    USBFSWakeUp_IRQn = 42,
    TMR8_BRK_TMR12_IRQn = 43,
    TMR8_OVF_TMR13_IRQn = 44,
    TMR8_TRG_HALL_TMR14_IRQn = 45,
    TMR8_CH_IRQn = 46,
    ADC3_IRQn = 47,
    XMC_IRQn = 48,
    SDIO1_IRQn = 49,
    TMR5_GLOBAL_IRQn = 50,
    SPI3_I2S3EXT_IRQn = 51,
    UART4_IRQn = 52,
    UART5_IRQn = 53,
    TMR6_GLOBAL_IRQn = 54,
    TMR7_GLOBAL_IRQn = 55,
    DMA2_Channel1_IRQn = 56,
    DMA2_Channel2_IRQn = 57,
    DMA2_Channel3_IRQn = 58,
    DMA2_Channel4_5_IRQn = 59,
    SDIO2_IRQn = 60,
    I2C3_EVT_IRQn = 61,
    I2C3_ERR_IRQn = 62,
    SPI4_IRQn = 63,
    CAN2_TX_IRQn = 68,
    CAN2_RX0_IRQn = 69,
    CAN2_RX1_IRQn = 70,
    CAN2_SE_IRQn = 71,
    ACC_IRQn = 72,
    USBFS_MAPH_IRQn = 73,
    USBFS_MAPL_IRQn = 74,
    DMA2_Channel6_7_IRQn = 75,
    USART6_IRQn = 76,
    UART7_IRQn = 77,
    UART8_IRQn = 78,
    EMAC_IRQn = 79,
    EMAC_WKUP_IRQn = 80,
} IRQn_Type;

#define AT32_IRQ_COUNT 81u

extern uint32_t SystemCoreClock; /* Hz; src/platform/at32/board.cpp */

#define __CM4_REV 0x0001U
#define __MPU_PRESENT 1U
#define __NVIC_PRIO_BITS 4U
#define __Vendor_SysTickConfig 0U
#define __FPU_PRESENT 1U

#include "core_cm4.h"

/* ---- Memory map ---- */
#define AT32_FLASH_BASE 0x08000000UL
#define AT32_FLASH_BYTES 0x00100000UL       /* xG parts: 1 MiB in two 512 KiB banks */
#define AT32_FLASH_SECTOR_BYTES 2048UL      /* erase unit (both banks on 1 MiB parts) */
#define AT32_FLASH_BANK2_BASE 0x08080000UL
#define AT32_SRAM_BASE 0x20000000UL
#define AT32_SRAM_BYTES_EOPB0_224K 0x00038000UL
#define AT32_USD_BASE 0x1FFFF800UL          /* user system data; EOPB0 at +0x10 */
#define AT32_XMC_BANK1_NE1 0x60000000UL
#define UID_BASE 0x1FFFF7E8UL                /* 96-bit unique ID */

#define AT32_APB1_BASE 0x40000000UL
#define AT32_APB2_BASE 0x40010000UL
#define AT32_AHB_BASE 0x40020000UL

/* ---- Clock and reset manager (CRM) ---- */
typedef struct {
    volatile uint32_t ctrl;     /* 0x00 */
    volatile uint32_t cfg;      /* 0x04 */
    volatile uint32_t clkint;   /* 0x08 */
    volatile uint32_t apb2rst;  /* 0x0C */
    volatile uint32_t apb1rst;  /* 0x10 */
    volatile uint32_t ahben;    /* 0x14 */
    volatile uint32_t apb2en;   /* 0x18 */
    volatile uint32_t apb1en;   /* 0x1C */
    volatile uint32_t bpdc;     /* 0x20 */
    volatile uint32_t ctrlsts;  /* 0x24 */
    volatile uint32_t ahbrst;   /* 0x28 */
    uint32_t reserved0;         /* 0x2C */
    volatile uint32_t misc1;    /* 0x30 */
    uint32_t reserved1[7];      /* 0x34..0x4C */
    volatile uint32_t misc2;    /* 0x50 */
    volatile uint32_t misc3;    /* 0x54 */
} CRM_TypeDef;
#define CRM ((CRM_TypeDef *)(AT32_AHB_BASE + 0x1000UL))

#define CRM_CTRL_HICKEN (1UL << 0)
#define CRM_CTRL_HICKSTBL (1UL << 1)
#define CRM_CTRL_HEXTEN (1UL << 16)
#define CRM_CTRL_HEXTSTBL (1UL << 17)
#define CRM_CTRL_HEXTBYPS (1UL << 18)
#define CRM_CTRL_CFDEN (1UL << 19)
#define CRM_CTRL_PLLEN (1UL << 24)
#define CRM_CTRL_PLLSTBL (1UL << 25)
#define CRM_CFG_SCLKSEL_Msk (3UL << 0)
#define CRM_CFG_SCLKSEL_PLL (2UL << 0)
#define CRM_CFG_SCLKSTS_Msk (3UL << 2)
#define CRM_CFG_SCLKSTS_PLL (2UL << 2)
#define CRM_CFG_APB1DIV_Pos 8U
#define CRM_CFG_APB2DIV_Pos 11U
#define CRM_CFG_PLLRCS (1UL << 16)
#define CRM_CFG_PLLHEXTDIV (1UL << 17)
#define CRM_CFG_PLLMULT_L_Pos 18U
#define CRM_CFG_PLLMULT_H_Pos 29U
#define CRM_CFG_PLLRANGE_GT72MHZ (1UL << 31)
#define CRM_MISC3_AUTO_STEP_Msk (3UL << 4)
/* ctrlsts: reset flags, cleared by RSTFC */
#define CRM_CTRLSTS_RSTFC (1UL << 24)
#define CRM_CTRLSTS_NRSTF (1UL << 26)
#define CRM_CTRLSTS_PORRSTF (1UL << 27)
#define CRM_CTRLSTS_SWRSTF (1UL << 28)
#define CRM_CTRLSTS_WDTRSTF (1UL << 29)
#define CRM_CTRLSTS_WWDTRSTF (1UL << 30)
#define CRM_CTRLSTS_LPRSTF (1UL << 31)

/* Clock enables (bit numbers in ahben, apb2en, apb1en) */
#define CRM_AHBEN_DMA1 (1UL << 0)
#define CRM_AHBEN_DMA2 (1UL << 1)
#define CRM_AHBEN_CRC (1UL << 6)
#define CRM_AHBEN_XMC (1UL << 8)
#define CRM_APB2EN_IOMUX (1UL << 0)
#define CRM_APB2EN_GPIOA (1UL << 2)
#define CRM_APB2EN_GPIOB (1UL << 3)
#define CRM_APB2EN_GPIOC (1UL << 4)
#define CRM_APB2EN_GPIOD (1UL << 5)
#define CRM_APB2EN_GPIOE (1UL << 6)
#define CRM_APB2EN_ADC1 (1UL << 9)
#define CRM_APB2EN_TMR1 (1UL << 11)
#define CRM_APB2EN_TMR8 (1UL << 13)
#define CRM_APB2EN_USART1 (1UL << 14)
#define CRM_APB2EN_ADC3 (1UL << 15)
#define CRM_APB2EN_TMR9 (1UL << 19)
#define CRM_APB2EN_TMR10 (1UL << 20)
#define CRM_APB1EN_TMR2 (1UL << 0)
#define CRM_APB1EN_TMR3 (1UL << 1)
#define CRM_APB1EN_TMR4 (1UL << 2)
#define CRM_APB1EN_TMR5 (1UL << 3)
#define CRM_APB1EN_TMR12 (1UL << 6)
#define CRM_APB1EN_TMR13 (1UL << 7)
#define CRM_APB1EN_TMR14 (1UL << 8)
#define CRM_APB1EN_SPI2 (1UL << 14)
#define CRM_APB1EN_BPR (1UL << 27)
#define CRM_APB1EN_PWC (1UL << 28)
#define CRM_APB1EN_DAC (1UL << 29)

/* ---- Flash interface ---- */
typedef struct {
    volatile uint32_t psr;      /* 0x00 */
    volatile uint32_t unlock;   /* 0x04 */
    volatile uint32_t usd_unlock; /* 0x08 */
    volatile uint32_t sts;      /* 0x0C */
    volatile uint32_t ctrl;     /* 0x10 */
    volatile uint32_t addr;     /* 0x14 */
    uint32_t reserved0;         /* 0x18 */
    volatile uint32_t usd;      /* 0x1C */
    volatile uint32_t epps;     /* 0x20 */
    uint32_t reserved1[8];      /* 0x24..0x40 */
    volatile uint32_t unlock2;  /* 0x44: bank 2 */
    uint32_t reserved2;         /* 0x48 */
    volatile uint32_t sts2;     /* 0x4C */
    volatile uint32_t ctrl2;    /* 0x50 */
    volatile uint32_t addr2;    /* 0x54 */
} FLASH_TypeDef;
#define FLASH ((FLASH_TypeDef *)(AT32_AHB_BASE + 0x2000UL))
#define FLASH_KEY1 0x45670123UL
#define FLASH_KEY2 0xCDEF89ABUL
#define FLASH_STS_OBF (1UL << 0)
#define FLASH_STS_PRGMERR (1UL << 2)
#define FLASH_STS_EPPERR (1UL << 4)
#define FLASH_STS_ODF (1UL << 5)
#define FLASH_CTRL_FPRGM (1UL << 0)
#define FLASH_CTRL_SECERS (1UL << 1)
#define FLASH_CTRL_ERSTR (1UL << 6)
#define FLASH_CTRL_OPLK (1UL << 7)

/* ---- GPIO (F1-style configuration: 4 bits per pin in cfglr/cfghr) ---- */
typedef struct {
    volatile uint32_t cfglr; /* 0x00: pins 0-7 */
    volatile uint32_t cfghr; /* 0x04: pins 8-15 */
    volatile uint32_t idt;   /* 0x08: input */
    volatile uint32_t odt;   /* 0x0C: output */
    volatile uint32_t scr;   /* 0x10: set (low half) / clear (high half) */
    volatile uint32_t clr;   /* 0x14: clear */
    volatile uint32_t wpr;   /* 0x18: write protect */
    uint32_t reserved0[8];   /* 0x1C..0x38 */
    volatile uint32_t hdrv;  /* 0x3C: huge drive */
} GPIO_TypeDef;
#define GPIOA ((GPIO_TypeDef *)(AT32_APB2_BASE + 0x0800UL))
#define GPIOB ((GPIO_TypeDef *)(AT32_APB2_BASE + 0x0C00UL))
#define GPIOC ((GPIO_TypeDef *)(AT32_APB2_BASE + 0x1000UL))
#define GPIOD ((GPIO_TypeDef *)(AT32_APB2_BASE + 0x1400UL))
#define GPIOE ((GPIO_TypeDef *)(AT32_APB2_BASE + 0x1800UL))
/* A pin's 4-bit field: iomc (mode) in bits 1:0, iofc (configuration) in bits 3:2. */
#define GPIO_CFG_INPUT_ANALOG 0x0U
#define GPIO_CFG_INPUT_FLOATING 0x4U
#define GPIO_CFG_INPUT_PULL 0x8U          /* pull direction from odt: 1 up, 0 down */
#define GPIO_CFG_OUTPUT_PP_50MHZ 0x3U
#define GPIO_CFG_OUTPUT_OD_50MHZ 0x7U
#define GPIO_CFG_MUX_PP_50MHZ 0xBU
#define GPIO_CFG_MUX_OD_50MHZ 0xFU

/* ---- IOMUX (alternate-function remap and external-interrupt port selection) ---- */
typedef struct {
    volatile uint32_t evtout;  /* 0x00 */
    volatile uint32_t remap;   /* 0x04 */
    volatile uint32_t exintc[4]; /* 0x08..0x14: 4 bits per line, port A=0..E=4 */
    uint32_t reserved0;        /* 0x18 */
    volatile uint32_t remap2;  /* 0x1C */
    volatile uint32_t remap3;  /* 0x20 */
    volatile uint32_t remap4;  /* 0x24 */
    volatile uint32_t remap5;  /* 0x28 */
    volatile uint32_t remap6;  /* 0x2C */
    volatile uint32_t remap7;  /* 0x30 */
} IOMUX_TypeDef;
#define IOMUX ((IOMUX_TypeDef *)(AT32_APB2_BASE + 0x0000UL))
#define IOMUX_REMAP_TMR4_FULL (1UL << 12)          /* TMR4 CH1-4 on PD12-PD15 */
#define IOMUX_REMAP_SWJTAG_Pos 24U                 /* write-only field */
#define IOMUX_REMAP_SWJTAG_SWD_ONLY (2UL << 24)    /* JTAG-DP off (frees PA15, PB3, PB4), SW-DP on */

/* ---- External interrupts ---- */
typedef struct {
    volatile uint32_t inten;   /* 0x00 */
    volatile uint32_t evten;   /* 0x04 */
    volatile uint32_t polcfg1; /* 0x08: rising */
    volatile uint32_t polcfg2; /* 0x0C: falling */
    volatile uint32_t swtrg;   /* 0x10 */
    volatile uint32_t intsts;  /* 0x14: write 1 to clear */
} EXINT_TypeDef;
#define EXINT ((EXINT_TypeDef *)(AT32_APB2_BASE + 0x0400UL))

/* ---- DMA (seven channels per controller, plus the flexible request mapping) ---- */
typedef struct {
    volatile uint32_t ctrl;    /* 0x08 + 20 * (n - 1) */
    volatile uint32_t dtcnt;
    volatile uint32_t paddr;
    volatile uint32_t maddr;
    uint32_t reserved0;
} DMA_Channel_TypeDef;
typedef struct {
    volatile uint32_t sts;     /* 0x00 */
    volatile uint32_t clr;     /* 0x04 */
    DMA_Channel_TypeDef channel[7]; /* 0x08..0x8B */
    uint32_t reserved0[5];     /* 0x8C..0x9C */
    volatile uint32_t src_sel0; /* 0xA0: flexible requests, channels 1-4 */
    volatile uint32_t src_sel1; /* 0xA4: channels 5-7, and the flexible-mode enable (bit 24) */
} DMA_TypeDef;
#define DMA1 ((DMA_TypeDef *)(AT32_AHB_BASE + 0x0000UL))
#define DMA2 ((DMA_TypeDef *)(AT32_AHB_BASE + 0x0400UL))
#define DMA_CTRL_CHEN (1UL << 0)
#define DMA_CTRL_FDTIEN (1UL << 1)
#define DMA_CTRL_HDTIEN (1UL << 2)
#define DMA_CTRL_DTERRIEN (1UL << 3)
#define DMA_CTRL_DTD_M2P (1UL << 4)
#define DMA_CTRL_LM (1UL << 5)       /* circular */
#define DMA_CTRL_PINCM (1UL << 6)
#define DMA_CTRL_MINCM (1UL << 7)
#define DMA_CTRL_PWIDTH_Pos 8U       /* 0 byte, 1 halfword, 2 word */
#define DMA_CTRL_MWIDTH_Pos 10U
#define DMA_CTRL_CHPL_Pos 12U
#define DMA_CTRL_M2M (1UL << 14)
/* sts/clr: 4 bits per channel (global, full, half, error) from bit 4 * (n - 1) */
#define DMA_STS_GF(n) (1UL << (4U * ((n) - 1U)))
#define DMA_STS_FDTF(n) (2UL << (4U * ((n) - 1U)))
#define DMA_STS_HDTF(n) (4UL << (4U * ((n) - 1U)))
#define DMA_STS_DTERRF(n) (8UL << (4U * ((n) - 1U)))

/* ---- Timers (TMR1-14; F1 register layout) ---- */
typedef struct {
    volatile uint32_t ctrl1;   /* 0x00 */
    volatile uint32_t ctrl2;   /* 0x04 */
    volatile uint32_t stctrl;  /* 0x08 */
    volatile uint32_t iden;    /* 0x0C */
    volatile uint32_t ists;    /* 0x10 */
    volatile uint32_t swevt;   /* 0x14 */
    volatile uint32_t cm1;     /* 0x18 */
    volatile uint32_t cm2;     /* 0x1C */
    volatile uint32_t cctrl;   /* 0x20 */
    volatile uint32_t cval;    /* 0x24 */
    volatile uint32_t div;     /* 0x28 */
    volatile uint32_t pr;      /* 0x2C */
    volatile uint32_t rpr;     /* 0x30 */
    volatile uint32_t c1dt;    /* 0x34 */
    volatile uint32_t c2dt;    /* 0x38 */
    volatile uint32_t c3dt;    /* 0x3C */
    volatile uint32_t c4dt;    /* 0x40 */
    volatile uint32_t brk;     /* 0x44 */
    volatile uint32_t dmactrl; /* 0x48 */
    volatile uint32_t dmadt;   /* 0x4C */
} TMR_TypeDef;
#define TMR2 ((TMR_TypeDef *)(AT32_APB1_BASE + 0x0000UL))
#define TMR3 ((TMR_TypeDef *)(AT32_APB1_BASE + 0x0400UL))
#define TMR4 ((TMR_TypeDef *)(AT32_APB1_BASE + 0x0800UL))
#define TMR5 ((TMR_TypeDef *)(AT32_APB1_BASE + 0x0C00UL))
#define TMR12 ((TMR_TypeDef *)(AT32_APB1_BASE + 0x1800UL))
#define TMR13 ((TMR_TypeDef *)(AT32_APB1_BASE + 0x1C00UL))
#define TMR14 ((TMR_TypeDef *)(AT32_APB1_BASE + 0x2000UL))
#define TMR1 ((TMR_TypeDef *)(AT32_APB2_BASE + 0x2C00UL))
#define TMR8 ((TMR_TypeDef *)(AT32_APB2_BASE + 0x3400UL))
#define TMR9 ((TMR_TypeDef *)(AT32_APB2_BASE + 0x4C00UL))
#define TMR10 ((TMR_TypeDef *)(AT32_APB2_BASE + 0x5000UL))
#define TMR_CTRL1_TMREN (1UL << 0)
#define TMR_CTRL1_OCMEN (1UL << 3)   /* one-pulse */
#define TMR_CTRL1_PRBEN (1UL << 7)   /* period buffer */
#define TMR_IDEN_OVFIEN (1UL << 0)
#define TMR_ISTS_OVFIF (1UL << 0)
#define TMR_SWEVT_OVFSWTR (1UL << 0)
#define TMR_BRK_OEN (1UL << 15)      /* advanced timers' main output enable */

/* ---- USART ---- */
typedef struct {
    volatile uint32_t sts;   /* 0x00 */
    volatile uint32_t dt;    /* 0x04 */
    volatile uint32_t baudr; /* 0x08 */
    volatile uint32_t ctrl1; /* 0x0C */
    volatile uint32_t ctrl2; /* 0x10 */
    volatile uint32_t ctrl3; /* 0x14 */
    volatile uint32_t gdiv;  /* 0x18 */
} USART_TypeDef;
#define USART1 ((USART_TypeDef *)(AT32_APB2_BASE + 0x3800UL))
#define USART_STS_IDLEF (1UL << 4)
#define USART_STS_RDBF (1UL << 5)
#define USART_STS_TDC (1UL << 6)
#define USART_STS_TDBE (1UL << 7)
#define USART_CTRL1_REN (1UL << 2)
#define USART_CTRL1_TEN (1UL << 3)
#define USART_CTRL1_IDLEIEN (1UL << 4)
#define USART_CTRL1_UEN (1UL << 13)
#define USART_CTRL3_DMAREN (1UL << 6)
#define USART_CTRL3_DMATEN (1UL << 7)

/* ---- SPI ---- */
typedef struct {
    volatile uint32_t ctrl1;   /* 0x00 */
    volatile uint32_t ctrl2;   /* 0x04 */
    volatile uint32_t sts;     /* 0x08 */
    volatile uint32_t dt;      /* 0x0C */
    volatile uint32_t cpoly;   /* 0x10 */
    volatile uint32_t rcrc;    /* 0x14 */
    volatile uint32_t tcrc;    /* 0x18 */
    volatile uint32_t i2sctrl; /* 0x1C */
    volatile uint32_t i2sclk;  /* 0x20 */
} SPI_TypeDef;
#define SPI2 ((SPI_TypeDef *)(AT32_APB1_BASE + 0x3800UL))
#define SPI_CTRL1_CLKPHA (1UL << 0)
#define SPI_CTRL1_CLKPOL (1UL << 1)
#define SPI_CTRL1_MSTEN (1UL << 2)
#define SPI_CTRL1_MDIV_Pos 3U
#define SPI_CTRL1_SPIEN (1UL << 6)
#define SPI_CTRL1_SWCSIL (1UL << 8)
#define SPI_CTRL1_SWCSEN (1UL << 9)
#define SPI_CTRL2_DMAREN (1UL << 0)
#define SPI_CTRL2_DMATEN (1UL << 1)
#define SPI_STS_RDBF (1UL << 0)
#define SPI_STS_TDBE (1UL << 1)
#define SPI_STS_BF (1UL << 7)

/* ---- Watchdog (WDT, the independent watchdog) ---- */
typedef struct {
    volatile uint32_t cmd; /* 0x00 */
    volatile uint32_t div; /* 0x04 */
    volatile uint32_t rld; /* 0x08 */
    volatile uint32_t sts; /* 0x0C */
} WDT_TypeDef;
#define WDT ((WDT_TypeDef *)(AT32_APB1_BASE + 0x3000UL))
#define WDT_CMD_UNLOCK 0x5555UL
#define WDT_CMD_RELOAD 0xAAAAUL
#define WDT_CMD_ENABLE 0xCCCCUL
#define WDT_STS_DIVF (1UL << 0)
#define WDT_STS_RLDF (1UL << 1)

/* ---- Power control (PWC) ---- */
typedef struct {
    volatile uint32_t ctrl;    /* 0x00 */
    volatile uint32_t ctrlsts; /* 0x04 */
} PWC_TypeDef;
#define PWC ((PWC_TypeDef *)(AT32_APB1_BASE + 0x7000UL))

/* ---- External memory controller (XMC), bank 1 (NOR/SRAM: the LCD on NE1) ---- */
typedef struct {
    volatile uint32_t bk1ctrl1; /* 0x00 */
    volatile uint32_t bk1tmg1;  /* 0x04 */
    volatile uint32_t bk1ctrl2; /* 0x08 */
    volatile uint32_t bk1tmg2;  /* 0x0C */
    volatile uint32_t bk1ctrl3; /* 0x10 */
    volatile uint32_t bk1tmg3;  /* 0x14 */
    volatile uint32_t bk1ctrl4; /* 0x18 */
    volatile uint32_t bk1tmg4;  /* 0x1C */
    uint32_t reserved0[57];     /* 0x20..0x100 */
    volatile uint32_t bk1tmgwr1; /* 0x104 */
} XMC_Bank1_TypeDef;
#define XMC_BANK1 ((XMC_Bank1_TypeDef *)0xA0000000UL)

/* ---- Debug ---- */
typedef struct {
    volatile uint32_t pid;  /* 0x00 */
    volatile uint32_t ctrl; /* 0x04 */
} DEBUG_TypeDef;
#define DEBUGMCU ((DEBUG_TypeDef *)0xE0042000UL)
#define DEBUG_CTRL_WDT_PAUSE (1UL << 8)

#ifdef __cplusplus
}
#endif

#endif /* OPENOSC_AT32F403A_H */
