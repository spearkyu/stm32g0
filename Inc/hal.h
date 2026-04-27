// ============================================================
// hal.h — STM32G071RB 하드웨어 추상화 레이어 (NUCLEO-G071RB)
// 클럭: HSI16 16MHz (기본값, PLL 미사용)
// ============================================================
#pragma once
#include <stdint.h>
#include <stdbool.h>

// ---- Arduino 호환 매크로 ----
#define HIGH 1
#define LOW  0
#define constrain(v, lo, hi) ((__typeof__(v))((int)(v) < (int)(lo) ? (lo) : ((int)(v) > (int)(hi) ? (hi) : (v))))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))

#define SYSCLK_HZ 16000000UL

// ---- 시스템 ----
void     hal_init(void);
uint32_t millis(void);
uint32_t micros(void);
void     delay_ms(uint32_t ms);

// ---- GPIO ----
// port: PA=0, PB=1, PC=2, PD=3, PF=5  /  pin: 0-15
void    gpio_output(uint8_t port, uint8_t pin);
void    gpio_input_pullup(uint8_t port, uint8_t pin);
void    gpio_write(uint8_t port, uint8_t pin, uint8_t val);
uint8_t gpio_read(uint8_t port, uint8_t pin);

// ---- UART (printf → USART2, ST-Link VCP) ----
void uart_init(void);
int  uart_available(void);
char uart_getchar(void);

// ---- BLDC PWM: TIM1_CH1 = PA8, 20kHz 인버팅 ----
void bldc_pwm_init(void);
void bldc_pwm_set(uint8_t percent);  // 0=off, 100=full

// ---- 서보 PWM: TIM3_CH1 = PA6, 50Hz ----
void servo_pwm_init(void);
void servo_pwm_attach(void);           // PA6 → AF 모드, CCR 복원
void servo_pwm_detach(void);           // PA6 → GPIO LOW
bool servo_pwm_is_attached(void);
void servo_pwm_set_us(uint16_t us);    // 544..2400
void servo_pwm_set_angle(int angle);   // 0..180 → us 변환

// ---- RPM 인터럽트: PA0 (아두이노 A0), EXTI0 rising ----
void rpm_irq_init(void (*handler)(void));

// ---- 인터럽트 제어 ----
#define noInterrupts() __asm volatile ("cpsid i" ::: "memory")
#define interrupts()   __asm volatile ("cpsie i" ::: "memory")
