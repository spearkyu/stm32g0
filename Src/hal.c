// ============================================================
// hal.c — STM32G071RB 하드웨어 드라이버 구현 (NUCLEO-G071RB)
// 클럭: HSI16 16MHz (리셋 직후 기본값, PLL 미사용)
// ============================================================
#include "hal.h"
#include <stdio.h>

// ============================================================
// 레지스터 정의 (STM32G0)
// ============================================================

// ---- RCC (0x40021000) ----
#define RCC_IOPENR  (*(volatile uint32_t*)0x40021034)  // GPIO 클럭
#define RCC_APBENR1 (*(volatile uint32_t*)0x4002103C)  // TIM3, USART2, ...
#define RCC_APBENR2 (*(volatile uint32_t*)0x40021040)  // SYSCFG, TIM1, USART1, ...

// ---- GPIO (A=0x50000000, step 0x400) ----
// MODER:   2bit/핀  00=In, 01=Out, 10=AF, 11=Analog
// OTYPER:  1bit/핀  0=PP, 1=OD
// OSPEEDR: 2bit/핀  11=Very high
// PUPDR:   2bit/핀  00=None, 01=PU, 10=PD
// AFRL/AFRH: 4bit/핀
#define GPIO_BASE(p)   (0x50000000UL + (uint32_t)(p) * 0x400UL)
#define GPIO_MODER(p)  (*(volatile uint32_t*)(GPIO_BASE(p) + 0x00))
#define GPIO_OTYPER(p) (*(volatile uint32_t*)(GPIO_BASE(p) + 0x04))
#define GPIO_OSPEEDR(p)(*(volatile uint32_t*)(GPIO_BASE(p) + 0x08))
#define GPIO_PUPDR(p)  (*(volatile uint32_t*)(GPIO_BASE(p) + 0x0C))
#define GPIO_IDR(p)    (*(volatile uint32_t*)(GPIO_BASE(p) + 0x10))
#define GPIO_ODR(p)    (*(volatile uint32_t*)(GPIO_BASE(p) + 0x14))
#define GPIO_BSRR(p)   (*(volatile uint32_t*)(GPIO_BASE(p) + 0x18))
#define GPIO_AFRL(p)   (*(volatile uint32_t*)(GPIO_BASE(p) + 0x20))
#define GPIO_AFRH(p)   (*(volatile uint32_t*)(GPIO_BASE(p) + 0x24))
#define GPIO_BRR(p)    (*(volatile uint32_t*)(GPIO_BASE(p) + 0x28))

// ---- TIM1 (PA8, BLDC 20kHz) ----
#define TIM1_CR1   (*(volatile uint32_t*)0x40012C00)
#define TIM1_CCMR1 (*(volatile uint32_t*)0x40012C18)
#define TIM1_CCER  (*(volatile uint32_t*)0x40012C20)
#define TIM1_PSC   (*(volatile uint32_t*)0x40012C28)
#define TIM1_ARR   (*(volatile uint32_t*)0x40012C2C)
#define TIM1_CCR1  (*(volatile uint32_t*)0x40012C34)
#define TIM1_BDTR  (*(volatile uint32_t*)0x40012C44)

// 16MHz / 800 = 20kHz  →  ARR = 799
#define TIM1_ARR_VAL 799U

// ---- TIM3 (PA6, 서보 50Hz) ----
#define TIM3_CR1   (*(volatile uint32_t*)0x40000400)
#define TIM3_CCMR1 (*(volatile uint32_t*)0x40000418)
#define TIM3_CCER  (*(volatile uint32_t*)0x40000420)
#define TIM3_PSC   (*(volatile uint32_t*)0x40000428)
#define TIM3_ARR   (*(volatile uint32_t*)0x4000042C)
#define TIM3_CCR1  (*(volatile uint32_t*)0x40000434)

// ---- USART2 (PA2=TX, PA3=RX  ← ST-Link VCP) ----
// G0 USART 레지스터 맵은 F1과 완전히 다름
//   CR1 [0]=UE  [2]=RE  [3]=TE  [5]=RXNEIE
//   ISR [5]=RXNE  [7]=TXE
#define USART2_CR1 (*(volatile uint32_t*)0x40004400)
#define USART2_CR2 (*(volatile uint32_t*)0x40004404)
#define USART2_CR3 (*(volatile uint32_t*)0x40004408)
#define USART2_BRR (*(volatile uint32_t*)0x4000440C)
#define USART2_ISR (*(volatile uint32_t*)0x4000441C)
#define USART2_ICR (*(volatile uint32_t*)0x40004420)
#define USART2_RDR (*(volatile uint32_t*)0x40004424)
#define USART2_TDR (*(volatile uint32_t*)0x40004428)

// ---- EXTI (0x40021800) ----
// G0: EXTICR가 EXTI 내부로 이동 (F1의 AFIO_EXTICR에서 변경)
#define EXTI_RTSR1   (*(volatile uint32_t*)0x40021800)
#define EXTI_FTSR1   (*(volatile uint32_t*)0x40021804)
#define EXTI_RPR1    (*(volatile uint32_t*)0x4002180C)  // 상승 펜딩 (W1C)
#define EXTI_FPR1    (*(volatile uint32_t*)0x40021810)
#define EXTI_EXTICR1 (*(volatile uint32_t*)0x40021860)  // 라인 0-3
#define EXTI_IMR1    (*(volatile uint32_t*)0x40021880)

// ---- ADC1 (0x40012400) ----
// G0 ADC1: ISR[0]=ADRDY, ISR[2]=EOC, ISR[13]=CCRDY
//          CR[0]=ADEN, CR[2]=ADSTART, CR[28]=ADVREGEN, CR[31]=ADCAL
#define ADC_ISR_R     (*(volatile uint32_t*)0x40012400)
#define ADC_CR_R      (*(volatile uint32_t*)0x40012408)
#define ADC_CFGR1_R   (*(volatile uint32_t*)0x4001240C)
#define ADC_SMPR_R    (*(volatile uint32_t*)0x40012414)
#define ADC_CHSELR_R  (*(volatile uint32_t*)0x40012428)
#define ADC_DR_R      (*(volatile uint32_t*)0x40012440)

// ---- NVIC (Cortex-M0+, 단일 32비트 ISER) ----
#define NVIC_ISER (*(volatile uint32_t*)0xE000E100)

// ---- SysTick ----
#define SYSTICK_CTRL (*(volatile uint32_t*)0xE000E010)
#define SYSTICK_LOAD (*(volatile uint32_t*)0xE000E014)
#define SYSTICK_VAL  (*(volatile uint32_t*)0xE000E018)

// ============================================================
// GPIO 헬퍼
// ============================================================

// MODER 2bit 필드 세팅
static void gpio_moder(uint8_t port, uint8_t pin, uint8_t mode) {
    uint8_t s = (uint8_t)(pin * 2U);
    GPIO_MODER(port) = (GPIO_MODER(port) & ~(0x3UL << s)) | ((uint32_t)mode << s);
}

static void gpio_pupdr(uint8_t port, uint8_t pin, uint8_t pupd) {
    uint8_t s = (uint8_t)(pin * 2U);
    GPIO_PUPDR(port) = (GPIO_PUPDR(port) & ~(0x3UL << s)) | ((uint32_t)pupd << s);
}

static void gpio_ospeedr_vhigh(uint8_t port, uint8_t pin) {
    uint8_t s = (uint8_t)(pin * 2U);
    GPIO_OSPEEDR(port) |= (0x3UL << s);
}

static void gpio_otyper_pp(uint8_t port, uint8_t pin) {
    GPIO_OTYPER(port) &= ~(1UL << pin);
}

// AFRL(pin<8) / AFRH(pin>=8) 에 AF번호 기록
static void gpio_set_af(uint8_t port, uint8_t pin, uint8_t af) {
    if (pin < 8) {
        uint8_t s = (uint8_t)(pin * 4U);
        GPIO_AFRL(port) = (GPIO_AFRL(port) & ~(0xFUL << s)) | ((uint32_t)af << s);
    } else {
        uint8_t s = (uint8_t)((pin - 8U) * 4U);
        GPIO_AFRH(port) = (GPIO_AFRH(port) & ~(0xFUL << s)) | ((uint32_t)af << s);
    }
}

// 포트 클럭 활성화 (IOPENR bit: 0=A, 1=B, 2=C, 3=D, 5=F)
static void gpio_clk_en(uint8_t port) {
    RCC_IOPENR |= (1UL << port);
}

// ============================================================
// SysTick — millis / micros / delay
// ============================================================
static volatile uint32_t ms_tick = 0;

void SysTick_Handler(void) {
    ms_tick++;
}

uint32_t millis(void) {
    return ms_tick;
}

uint32_t micros(void) {
    uint32_t ms, val;
    do {
        ms  = ms_tick;
        val = SYSTICK_VAL;
    } while (ms != ms_tick);
    uint32_t elapsed = (SYSCLK_HZ / 1000U) - 1U - val;
    return ms * 1000U + elapsed / (SYSCLK_HZ / 1000000U);
}

void delay_ms(uint32_t ms) {
    uint32_t start = ms_tick;
    while ((ms_tick - start) < ms);
}

void delay_us_busy(uint32_t us) {
    uint32_t start = micros();
    while ((micros() - start) < us);
}

static void systick_init(void) {
    SYSTICK_LOAD = (SYSCLK_HZ / 1000U) - 1U;  // 1ms @ 16MHz = 15999
    SYSTICK_VAL  = 0;
    SYSTICK_CTRL = 0x7U;  // 프로세서 클럭, 인터럽트 ON, 타이머 시작
}

// ============================================================
// GPIO public API
// ============================================================

void gpio_output(uint8_t port, uint8_t pin) {
    gpio_clk_en(port);
    gpio_otyper_pp(port, pin);
    gpio_ospeedr_vhigh(port, pin);
    gpio_pupdr(port, pin, 0x0);   // No pull
    gpio_moder(port, pin, 0x1);   // Output
}

void gpio_input_pullup(uint8_t port, uint8_t pin) {
    gpio_clk_en(port);
    gpio_pupdr(port, pin, 0x1);   // Pull-up
    gpio_moder(port, pin, 0x0);   // Input
}

static void gpio_af_pp(uint8_t port, uint8_t pin, uint8_t af) {
    gpio_clk_en(port);
    gpio_otyper_pp(port, pin);
    gpio_ospeedr_vhigh(port, pin);
    gpio_pupdr(port, pin, 0x0);
    gpio_set_af(port, pin, af);
    gpio_moder(port, pin, 0x2);   // AF
}

void gpio_write(uint8_t port, uint8_t pin, uint8_t val) {
    if (val) GPIO_BSRR(port) = (1UL << pin);
    else     GPIO_BRR(port)  = (1UL << pin);
}

uint8_t gpio_read(uint8_t port, uint8_t pin) {
    return (uint8_t)((GPIO_IDR(port) >> pin) & 1U);
}

// ============================================================
// USART2 — PA2=TX, PA3=RX, 115200 baud  (ST-Link VCP)
// ============================================================
#define UART_RX_BUF 64
static volatile char     rx_buf[UART_RX_BUF];
static volatile uint8_t  rx_head = 0;
static volatile uint8_t  rx_tail = 0;

void USART2_IRQHandler(void) {
    if (USART2_ISR & (1U << 5)) {  // RXNE
        char c = (char)(USART2_RDR & 0xFF);  // RDR 읽으면 RXNE 자동 클리어
        uint8_t next = (uint8_t)((rx_head + 1U) % UART_RX_BUF);
        if (next != rx_tail) {
            rx_buf[rx_head] = c;
            rx_head = next;
        }
    }
}

int uart_available(void) {
    return rx_head != rx_tail;
}

char uart_getchar(void) {
    if (!uart_available()) return 0;
    char c = rx_buf[rx_tail];
    rx_tail = (uint8_t)((rx_tail + 1U) % UART_RX_BUF);
    return c;
}

// printf → USART2 리다이렉트
int __io_putchar(int ch) {
    while (!(USART2_ISR & (1U << 7)));  // TXE/TXFNF 대기
    USART2_TDR = (uint8_t)ch;
    return ch;
}

void uart_init(void) {
    // 클럭: USART2 (APBENR1 bit17), GPIOA (IOPENR bit0)
    RCC_APBENR1 |= (1UL << 17);
    gpio_clk_en(0);

    // PA2=USART2_TX (AF1), PA3=USART2_RX (AF1)
    gpio_af_pp(0, 2, 1);
    gpio_af_pp(0, 3, 1);

    // BRR: 16MHz / 115200 ≈ 138.9 → 139 (0x8B)
    USART2_CR1 = 0;  // disable first (BRR 변경 요구사항)
    USART2_BRR = 139U;

    // UE(0) | RE(2) | TE(3) | RXNEIE(5)
    USART2_CR1 = (1U<<0) | (1U<<2) | (1U<<3) | (1U<<5);

    NVIC_ISER |= (1UL << 28);  // USART2_LPUART2_IRQn = 28
}

// ============================================================
// BLDC PWM — TIM1_CH1 = PA8, 20kHz 인버팅 (AF2)
// CC1P=1(active-low): duty=0 → 항상 HIGH(모터 off)
//                     duty=100 → 거의 LOW(모터 full)
// ============================================================
void bldc_pwm_init(void) {
    RCC_APBENR2 |= (1UL << 11);   // TIM1EN
    gpio_af_pp(0, 8, 2);          // PA8 = TIM1_CH1 (AF2)

    TIM1_PSC   = 0;
    TIM1_ARR   = TIM1_ARR_VAL;
    TIM1_CCR1  = 0;
    TIM1_CCMR1 = (0x6U << 4) | (1U << 3);   // OC1M=110(PWM1), OC1PE=1
    TIM1_CCER  = (1U << 1) | (1U << 0);     // CC1P=1 (active low), CC1E=1
    TIM1_BDTR  = (1U << 15);                // MOE: 고급 타이머 출력 활성화
    TIM1_CR1   = (1U << 7) | (1U << 0);     // ARPE, CEN
}

void bldc_pwm_set(uint8_t percent) {
    percent = (uint8_t)constrain(percent, 0, 100);
    TIM1_CCR1 = (uint32_t)TIM1_ARR_VAL * percent / 100U;
}

// ============================================================
// 서보 PWM — TIM3_CH1 = PA6, 50Hz (PSC=15 → 1MHz 타이머)
// 1 tick = 1µs, ARR=19999 (20ms)
// ============================================================
static bool servo_attached = false;
static uint16_t servo_last_us = 1472;  // 90° 초기값

void servo_pwm_init(void) {
    RCC_APBENR1 |= (1UL << 1);   // TIM3EN
    gpio_clk_en(0);               // GPIOAEN

    TIM3_PSC   = 15U;     // 16MHz / 16 = 1MHz
    TIM3_ARR   = 19999U;  // 50Hz
    TIM3_CCR1  = servo_last_us;
    TIM3_CCMR1 = (0x6U << 4) | (1U << 3);   // OC1M=110, OC1PE=1
    TIM3_CCER  = 0;                          // 초기엔 비활성 (detached)
    TIM3_CR1   = (1U << 7) | (1U << 0);     // ARPE, CEN

    // PA6: GPIO 출력 LOW (detached 초기 상태)
    gpio_output(0, 6);
    gpio_write(0, 6, LOW);
    servo_attached = false;
}

void servo_pwm_attach(void) {
    if (servo_attached) return;
    gpio_af_pp(0, 6, 1);          // PA6 → TIM3_CH1 (AF1)
    TIM3_CCR1 = servo_last_us;
    TIM3_CCER |= (1U << 0);       // CC1E
    servo_attached = true;
}

void servo_pwm_detach(void) {
    if (!servo_attached) return;
    TIM3_CCER &= ~(1U << 0);
    gpio_output(0, 6);
    gpio_write(0, 6, LOW);
    servo_attached = false;
}

bool servo_pwm_is_attached(void) {
    return servo_attached;
}

void servo_pwm_set_us(uint16_t us) {
    servo_last_us = us;
    TIM3_CCR1 = us;
}

void servo_pwm_set_angle(int angle) {
    angle = constrain(angle, 0, 180);
    // 0° → 544µs, 180° → 2400µs
    uint16_t us = (uint16_t)(544U + (uint32_t)(uint8_t)angle * 1856U / 180U);
    servo_pwm_set_us(us);
}

// ============================================================
// RPM 인터럽트 — PA0 (아두이노 A0), EXTI0 rising edge
// G0: EXTI_EXTICR1[7:0] = 0 (PA 선택, 리셋 기본값)
// EXTI0_1_IRQn = 5
// ============================================================
static void (*rpm_handler_cb)(void) = 0;

void EXTI0_1_IRQHandler(void) {
    if (EXTI_RPR1 & (1U << 0)) {
        EXTI_RPR1 = (1U << 0);   // W1C
        if (rpm_handler_cb) rpm_handler_cb();
    }
}

void rpm_irq_init(void (*handler)(void)) {
    rpm_handler_cb = handler;

    gpio_clk_en(0);                             // GPIOAEN
    gpio_pupdr(0, 0, 0x0);                      // PA0 no pull (외부 풀업/풀다운 가정)
    gpio_moder(0, 0, 0x0);                      // 입력

    // EXTI0 소스 = PA (0)  →  EXTICR1 bits [7:0]
    EXTI_EXTICR1 = (EXTI_EXTICR1 & ~(0xFFUL << 0)) | (0x00UL << 0);

    EXTI_RTSR1 |= (1U << 0);   // 상승 에지
    EXTI_IMR1  |= (1U << 0);   // 언마스크

    NVIC_ISER |= (1UL << 5);   // EXTI0_1_IRQn = 5
}

// ============================================================
// ADC — 12-bit, VDDA 기준, 소프트웨어 트리거, 단일 채널 변환
// ACS712 전류센서: PA1 (채널 1) 사용
// ============================================================
void adc_init(void) {
    // 1) PA1을 아날로그 모드로 설정 (MODER=11, PUPDR=00)
    RCC_IOPENR |= (1UL << 0);          // GPIOAEN (이미 켜져있을 수 있음)
    gpio_moder(0, 1, 0x3);             // PA1 analog
    gpio_pupdr(0, 1, 0x0);             // PA1 no pull

    // 2) ADC 클럭 활성화 (APBENR2 bit 20)
    RCC_APBENR2 |= (1UL << 20);

    // 3) 내부 전압 레귤레이터 인에이블 (ADVREGEN, 약 20us 안정화)
    ADC_CR_R |= (1UL << 28);
    for (volatile int i = 0; i < 2000; i++) { /* delay */ }

    // 4) 캘리브레이션 (ADCAL, 셀프 클리어)
    ADC_CR_R |= (1UL << 31);
    while (ADC_CR_R & (1UL << 31)) { /* wait */ }

    // 5) ADC 활성화 (ADRDY 클리어 후 ADEN, ADRDY 대기)
    ADC_ISR_R = (1UL << 0);            // clear ADRDY (W1C)
    ADC_CR_R |= (1UL << 0);            // ADEN
    while (!(ADC_ISR_R & (1UL << 0))) { /* wait ADRDY */ }

    // 6) 샘플링 시간: SMP1=110 (79.5 ADC clk) — 분압 저항 임피던스 고려
    ADC_SMPR_R = (ADC_SMPR_R & ~0x7UL) | 0x6UL;
}

uint16_t adc_read(uint8_t channel) {
    // 채널 선택 (단일 채널: CHSELR에 비트 하나만 세트)
    ADC_CHSELR_R = (1UL << channel);
    // CCRDY 대기 (채널 변경 적용 완료)
    while (!(ADC_ISR_R & (1UL << 13))) { /* wait */ }
    ADC_ISR_R = (1UL << 13);           // clear CCRDY

    // 변환 시작
    ADC_CR_R |= (1UL << 2);            // ADSTART

    // EOC 대기 (DR 읽으면 자동 클리어)
    while (!(ADC_ISR_R & (1UL << 2))) { /* wait */ }

    return (uint16_t)(ADC_DR_R & 0xFFFFU);
}

// ============================================================
// hal_init
// ============================================================
void hal_init(void) {
    // GPIOA/B/C 클럭 한꺼번에 활성화 (IOPENR bit 0/1/2)
    RCC_IOPENR |= (1UL << 0) | (1UL << 1) | (1UL << 2);
    systick_init();
    uart_init();
}
