/**
 ******************************************************************************
 * @brief     STM32G071xx device vector table for GCC toolchain.
 *            Cortex-M0+ / ARMv6-M
 ******************************************************************************
 */

.syntax unified
.cpu cortex-m0plus
.fpu softvfp
.thumb

.global g_pfnVectors
.global Default_Handler

.word _sidata
.word _sdata
.word _edata
.word _sbss
.word _ebss

  .section .text.Reset_Handler
  .weak Reset_Handler
  .type Reset_Handler, %function
Reset_Handler:
  ldr   r0, =_estack
  mov   sp, r0          /* set stack pointer */
/* Call the clock system initialization function.*/
  bl  SystemInit

/* Copy the data segment initializers from flash to SRAM */
  ldr r0, =_sdata
  ldr r1, =_edata
  ldr r2, =_sidata
  movs r3, #0
  b LoopCopyDataInit

CopyDataInit:
  ldr r4, [r2, r3]
  str r4, [r0, r3]
  adds r3, r3, #4

LoopCopyDataInit:
  adds r4, r0, r3
  cmp r4, r1
  bcc CopyDataInit

/* Zero fill the bss segment. */
  ldr r2, =_sbss
  ldr r4, =_ebss
  movs r3, #0
  b LoopFillZerobss

FillZerobss:
  str  r3, [r2]
  adds r2, r2, #4

LoopFillZerobss:
  cmp r2, r4
  bcc FillZerobss

/* Call static constructors */
  bl __libc_init_array
/* Call the application's entry point.*/
  bl main

LoopForever:
  b LoopForever

  .size Reset_Handler, .-Reset_Handler

/**
 * Default SystemInit (empty) — 리셋 직후 HSI16 16MHz 그대로 사용하므로
 * 특별한 클럭 설정 불필요. 사용자 코드에서 재정의 가능.
 */
  .section .text.SystemInit,"ax",%progbits
  .weak SystemInit
  .type SystemInit, %function
SystemInit:
  bx lr
  .size SystemInit, .-SystemInit

/**
 * @brief  Default interrupt handler: infinite loop.
 */
  .section .text.Default_Handler,"ax",%progbits
Default_Handler:
Infinite_Loop:
  b Infinite_Loop
  .size Default_Handler, .-Default_Handler

/******************************************************************************
* STM32G071xx Vector Table (Cortex-M0+)
* - MemManage/BusFault/UsageFault/DebugMon 슬롯은 예약(0)
* - IRQ 0-30 (STM32G071 기준)
******************************************************************************/
  .section .isr_vector,"a",%progbits
  .type g_pfnVectors, %object

g_pfnVectors:
  .word _estack
  .word Reset_Handler
  .word NMI_Handler
  .word HardFault_Handler
  .word 0
  .word 0
  .word 0
  .word 0
  .word 0
  .word 0
  .word 0
  .word SVC_Handler
  .word 0
  .word 0
  .word PendSV_Handler
  .word SysTick_Handler

  /* External interrupts (IRQ 0..30) */
  .word WWDG_IRQHandler                       /* 0  Window Watchdog                       */
  .word PVD_VDDIO2_IRQHandler                 /* 1  PVD / VDDIO2                          */
  .word RTC_TAMP_IRQHandler                   /* 2  RTC / TAMP                            */
  .word FLASH_IRQHandler                      /* 3  Flash                                 */
  .word RCC_IRQHandler                        /* 4  RCC                                   */
  .word EXTI0_1_IRQHandler                    /* 5  EXTI Line 0, 1                        */
  .word EXTI2_3_IRQHandler                    /* 6  EXTI Line 2, 3                        */
  .word EXTI4_15_IRQHandler                   /* 7  EXTI Line 4..15                       */
  .word UCPD1_2_USB_IRQHandler                /* 8  UCPD1, UCPD2, USB                     */
  .word DMA1_Channel1_IRQHandler              /* 9  DMA1 Ch1                              */
  .word DMA1_Channel2_3_IRQHandler            /* 10 DMA1 Ch2..3                           */
  .word DMA1_Ch4_7_DMA2_Ch1_5_DMAMUX1_OVR_IRQHandler /* 11                                */
  .word ADC1_COMP_IRQHandler                  /* 12 ADC1 / COMP                           */
  .word TIM1_BRK_UP_TRG_COM_IRQHandler        /* 13 TIM1 Brk/Up/Trg/Com                   */
  .word TIM1_CC_IRQHandler                    /* 14 TIM1 CC                               */
  .word TIM2_IRQHandler                       /* 15 TIM2                                  */
  .word TIM3_TIM4_IRQHandler                  /* 16 TIM3, TIM4                            */
  .word TIM6_DAC_LPTIM1_IRQHandler            /* 17 TIM6 / DAC / LPTIM1                   */
  .word TIM7_LPTIM2_IRQHandler                /* 18 TIM7 / LPTIM2                         */
  .word TIM14_IRQHandler                      /* 19 TIM14                                 */
  .word TIM15_IRQHandler                      /* 20 TIM15                                 */
  .word TIM16_FDCAN_IT0_IRQHandler            /* 21 TIM16 / FDCAN IT0                     */
  .word TIM17_FDCAN_IT1_IRQHandler            /* 22 TIM17 / FDCAN IT1                     */
  .word I2C1_IRQHandler                       /* 23 I2C1                                  */
  .word I2C2_3_IRQHandler                     /* 24 I2C2 / I2C3                           */
  .word SPI1_IRQHandler                       /* 25 SPI1                                  */
  .word SPI2_3_IRQHandler                     /* 26 SPI2 / SPI3                           */
  .word USART1_IRQHandler                     /* 27 USART1                                */
  .word USART2_IRQHandler                     /* 28 USART2 / LPUART2                      */
  .word USART3_4_5_6_LPUART1_IRQHandler       /* 29 USART3-6 / LPUART1                    */
  .word CEC_IRQHandler                        /* 30 CEC                                   */
  .size g_pfnVectors, .-g_pfnVectors

/*******************************************************************************
* Weak alias each handler to Default_Handler.
*******************************************************************************/

    .weak NMI_Handler
    .thumb_set NMI_Handler,Default_Handler

    .weak HardFault_Handler
    .thumb_set HardFault_Handler,Default_Handler

    .weak SVC_Handler
    .thumb_set SVC_Handler,Default_Handler

    .weak PendSV_Handler
    .thumb_set PendSV_Handler,Default_Handler

    .weak SysTick_Handler
    .thumb_set SysTick_Handler,Default_Handler

    .weak WWDG_IRQHandler
    .thumb_set WWDG_IRQHandler,Default_Handler

    .weak PVD_VDDIO2_IRQHandler
    .thumb_set PVD_VDDIO2_IRQHandler,Default_Handler

    .weak RTC_TAMP_IRQHandler
    .thumb_set RTC_TAMP_IRQHandler,Default_Handler

    .weak FLASH_IRQHandler
    .thumb_set FLASH_IRQHandler,Default_Handler

    .weak RCC_IRQHandler
    .thumb_set RCC_IRQHandler,Default_Handler

    .weak EXTI0_1_IRQHandler
    .thumb_set EXTI0_1_IRQHandler,Default_Handler

    .weak EXTI2_3_IRQHandler
    .thumb_set EXTI2_3_IRQHandler,Default_Handler

    .weak EXTI4_15_IRQHandler
    .thumb_set EXTI4_15_IRQHandler,Default_Handler

    .weak UCPD1_2_USB_IRQHandler
    .thumb_set UCPD1_2_USB_IRQHandler,Default_Handler

    .weak DMA1_Channel1_IRQHandler
    .thumb_set DMA1_Channel1_IRQHandler,Default_Handler

    .weak DMA1_Channel2_3_IRQHandler
    .thumb_set DMA1_Channel2_3_IRQHandler,Default_Handler

    .weak DMA1_Ch4_7_DMA2_Ch1_5_DMAMUX1_OVR_IRQHandler
    .thumb_set DMA1_Ch4_7_DMA2_Ch1_5_DMAMUX1_OVR_IRQHandler,Default_Handler

    .weak ADC1_COMP_IRQHandler
    .thumb_set ADC1_COMP_IRQHandler,Default_Handler

    .weak TIM1_BRK_UP_TRG_COM_IRQHandler
    .thumb_set TIM1_BRK_UP_TRG_COM_IRQHandler,Default_Handler

    .weak TIM1_CC_IRQHandler
    .thumb_set TIM1_CC_IRQHandler,Default_Handler

    .weak TIM2_IRQHandler
    .thumb_set TIM2_IRQHandler,Default_Handler

    .weak TIM3_TIM4_IRQHandler
    .thumb_set TIM3_TIM4_IRQHandler,Default_Handler

    .weak TIM6_DAC_LPTIM1_IRQHandler
    .thumb_set TIM6_DAC_LPTIM1_IRQHandler,Default_Handler

    .weak TIM7_LPTIM2_IRQHandler
    .thumb_set TIM7_LPTIM2_IRQHandler,Default_Handler

    .weak TIM14_IRQHandler
    .thumb_set TIM14_IRQHandler,Default_Handler

    .weak TIM15_IRQHandler
    .thumb_set TIM15_IRQHandler,Default_Handler

    .weak TIM16_FDCAN_IT0_IRQHandler
    .thumb_set TIM16_FDCAN_IT0_IRQHandler,Default_Handler

    .weak TIM17_FDCAN_IT1_IRQHandler
    .thumb_set TIM17_FDCAN_IT1_IRQHandler,Default_Handler

    .weak I2C1_IRQHandler
    .thumb_set I2C1_IRQHandler,Default_Handler

    .weak I2C2_3_IRQHandler
    .thumb_set I2C2_3_IRQHandler,Default_Handler

    .weak SPI1_IRQHandler
    .thumb_set SPI1_IRQHandler,Default_Handler

    .weak SPI2_3_IRQHandler
    .thumb_set SPI2_3_IRQHandler,Default_Handler

    .weak USART1_IRQHandler
    .thumb_set USART1_IRQHandler,Default_Handler

    .weak USART2_IRQHandler
    .thumb_set USART2_IRQHandler,Default_Handler

    .weak USART3_4_5_6_LPUART1_IRQHandler
    .thumb_set USART3_4_5_6_LPUART1_IRQHandler,Default_Handler

    .weak CEC_IRQHandler
    .thumb_set CEC_IRQHandler,Default_Handler

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
