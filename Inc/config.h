// ============================================================
// config.h — 기능 플래그 / 핀 / 파라미터  (NUCLEO-G071RB)
// ============================================================
#pragma once

// ---- 기능 on/off 플래그 (1=활성, 0=비활성) ----
#define USE_BLDC     1
#define USE_SERVO    0
#define USE_BUTTONS  1
#define USE_STALL    1
#define USE_REPEAT   1
#define USE_TIMED    1

#if !USE_BLDC
  #undef  USE_STALL
  #undef  USE_REPEAT
  #undef  USE_TIMED
  #define USE_STALL  0
  #define USE_REPEAT 0
  #define USE_TIMED  0
#endif

#if !USE_BLDC && !USE_SERVO
  #error "USE_BLDC와 USE_SERVO가 모두 0 입니다. 최소 하나는 1 이어야 합니다."
#endif

// ============================================================
// 포트 ID (hal.c GPIO 함수에서 사용)
// PA=0, PB=1, PC=2, PD=3, PF=5  (G0은 PE 없음)
// ============================================================
#define PA 0
#define PB 1
#define PC 2
#define PD 3
#define PF 5

// ============================================================
// BLDC 모터  →  NUCLEO-G0B1RE 아두이노 헤더 핀 맵
// PA8  = TIM1_CH1 (20kHz PWM, AF2)   [아두이노 D7]
// PC4  = 방향 출력                    [아두이노 D1]
// PA0  = RPM 입력 (EXTI0)            [아두이노 A0]
// ============================================================
#define PIN_PWM_PORT  PA
#define PIN_PWM       8   // D7, TIM1_CH1 (AF2)
#define PIN_DIR_PORT  PC
#define PIN_DIR       4   // D1
#define PIN_RPM_PORT  PA
#define PIN_RPM       0   // A0, EXTI0

#define PULSES_PER_REV   9
#define REDUCTION_RATIO  1000.0f

#define RAMP_STEP_MS   20
#define RAMP_STEP_PCT   2

// 스톨 감지
#define STALL_TIMEOUT_MS     1000   // 이 시간(ms) 동안 저RPM 지속 시 스톨 판정
#define STALL_RPM_THRESHOLD  1.5f   // 이 RPM 이하면 스톨 판정 시작 (0이 아니어도 감지)

// 각도 이동
#define TARGET_ANGLE_FWD  150.0f    // 정방향 목표 각도
#define TARGET_ANGLE_REV  157.4f    // 역방향 목표 각도 (중력 보상)
#define ANGLE_SPEED       100       // 각도 이동 최대 듀티 (%)
#define DECEL_PULSES      300       // 남은 펄스 <= 이 값이면 감속 시작

#define MIN_PULSE_INTERVAL_US  500

#define REPEAT_TOTAL  20

#define TIMED_DURATION_MS  30000
#define TIMED_SPEED        100

// ============================================================
// 버튼  →  NUCLEO-G0B1RE 아두이노 헤더
// PB0  [D10]  FWD
// PB1  [A3]   REV
// PA10 [D2]   STOP
// PB3  [D3]   PAUSE
// ============================================================
#define PIN_BTN_FWD_PORT    PB
#define PIN_BTN_FWD         0   // D10
#define PIN_BTN_REV_PORT    PB
#define PIN_BTN_REV         1   // A3
#define PIN_BTN_STOP_PORT   PA
#define PIN_BTN_STOP        10  // D2
#define PIN_BTN_PAUSE_PORT  PB
#define PIN_BTN_PAUSE       3   // D3
#define BTN_DEBOUNCE_MS     30

// ============================================================
// 서보  →  NUCLEO-G0B1RE 아두이노 D12 (PA6, TIM3_CH1, AF1)
// ============================================================
#define PIN_SERVO_PORT      PA
#define PIN_SERVO           6   // D12, TIM3_CH1
#define SERVO_MIN_ANGLE     0
#define SERVO_MAX_ANGLE     180
#define SERVO_INIT_ANGLE    110
#define SERVO_MIN_US        544
#define SERVO_MAX_US        2400
#define SERVO_STEP_DELAY_MS 15
#define SERVO_GF_DELTA      60
#define SERVO_GR_DELTA      60

// ============================================================
// 엔드스탑  →  NUCLEO-G0B1RE 아두이노 헤더
// PB5 [D4] FWD
// PB4 [D5] REV
// ============================================================
#define USE_ENDSTOP           1
#define PIN_ENDSTOP_FWD_PORT  PB
#define PIN_ENDSTOP_FWD       5   // D4
#define PIN_ENDSTOP_REV_PORT  PB
#define PIN_ENDSTOP_REV       4   // D5
#define ENDSTOP_DEBOUNCE_MS   10

#define USE_SERVO_DETACH       1
#define SERVO_DETACH_DELAY_MS  150

// ============================================================
// 전류 센서 (ACS712-5A) → NUCLEO-G0B1RE 아두이노 A1 (PA1, ADC_IN1)
// 배선 (B안: 3.3V 공급 + 직결, 분압 없음):
//   ACS712 VCC → NUCLEO +3V3 (CN6 4번)
//   ACS712 GND → NUCLEO GND
//   ACS712 OUT → NUCLEO PA1 (CN8 2번, A1)
//   Mesure 단자: 모터 12V+ 라인을 끊어 직렬 연결
// ※ Vcc=3.3V는 ACS712 데이터시트 권장(4.5~5.5V) 범위 밖이지만 동작은 함
//   영점/감도는 Vcc에 비례하여 자동 스케일됨
// ============================================================
#define USE_CURRENT_SENSOR     1
#define PIN_CURRENT_PORT       PA
#define PIN_CURRENT            1       // A1
#define ADC_CURRENT_CHANNEL    1       // ADC_IN1 (PA1)

#define ADC_VREF_V             3.3f    // STM32 VDDA
#define ADC_FULLSCALE          4095.0f // 12-bit

// 모듈 내부 LDO 추정 → 칩은 5V로 동작, 영점은 관찰된 raw 평균으로 보정
// 영점:  raw_no_load × 3.3 / 4095
// 감도:  데이터시트 5A버전 = 0.185 V/A
#define ACS712_ZERO_VOLTAGE    2.523f  // raw 3130 기준 (실측값으로 조정)
#define ACS712_SENSITIVITY     0.185f  // V/A (5A 모듈)

#define CURRENT_PRINT_MS       500     // 시리얼 출력 주기 (ms)
#define CURRENT_THRESHOLD      10.0f    // 이 전류(A) 초과 시 과부하 판정
#define CURRENT_OVERLOAD_MS    200     // 임계값 초과 지속 시간 (ms)
