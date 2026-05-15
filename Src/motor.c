// ============================================================
// motor.c — BLDC 모터 제어 구현 (Arduino motor.cpp → STM32)
// ============================================================
#include "motor.h"

#if USE_BLDC

#include <stdio.h>
#include <math.h>
#include "hal.h"
#if USE_SERVO
#include "servo_ctrl.h"
#endif

// ---- 상태 변수 ----
static volatile uint32_t pulseCount    = 0;
static volatile uint32_t angleCount    = 0;
static volatile uint32_t lastPulseTime = 0;

static uint32_t lastRpmTime  = 0;
static float    currentRpm   = 0.0f;
static bool     motorRunning = false;

static uint8_t  currentDuty  = 0;
static uint8_t  targetDuty   = 0;
static bool     currentDir   = false;
static uint32_t lastRampTime = 0;

#if USE_STALL
static bool     stallDetected    = false;
static bool     stallTimerActive = false;
static uint32_t stallStartTime   = 0;
#endif

static bool     angleModeActive  = false;
static uint32_t anglePulseTarget = 0;

#if USE_REPEAT
static bool     repeatModeActive = false;
static uint8_t  repeatCount      = 0;
static bool     repeatPhase      = false;
#endif

#if USE_TIMED
static bool     timedModeActive = false;
static uint32_t timedStartTime  = 0;
#endif

static bool     pausedState      = false;
static uint8_t  pausedTargetDuty = 0;
static bool     pendingServoAfterGf = false;

// ---- RPM ISR ----
static void onRpmPulse(void) {
    uint32_t now = micros();
    if (now - lastPulseTime < MIN_PULSE_INTERVAL_US) return;
    lastPulseTime = now;
    pulseCount++;
    if (angleModeActive) angleCount++;
}

// ---- PWM / 방향 ----
static void setDuty(uint8_t percent) {
    percent = (uint8_t)constrain(percent, 0, 100);
    bldc_pwm_set(percent);
    motorRunning = (percent > 0);
}

static void setDirection(bool forward) {
    gpio_write(PIN_DIR_PORT, PIN_DIR, forward ? HIGH : LOW);
    currentDir = forward;
}

// ---- 정지 ----
void stopMotor(void) {
    angleModeActive     = false;
#if USE_REPEAT
    repeatModeActive    = false;
#endif
#if USE_TIMED
    timedModeActive     = false;
#endif
    pausedState         = false;
    pendingServoAfterGf = false;
    targetDuty          = 0;
    currentDuty         = 0;
    setDuty(0);
}

// ---- RPM 계산 ----
static void calcRpm(void) {
    uint32_t now     = millis();
    uint32_t elapsed = now - lastRpmTime;
    if (elapsed < 1000U) return;

    noInterrupts();
    uint32_t count = pulseCount;
    pulseCount = 0;
    interrupts();

    currentRpm = (count / (float)PULSES_PER_REV)
                 * (60000.0f / (float)elapsed)
                 / REDUCTION_RATIO;
    lastRpmTime = now;
}

// ---- 램프 ----
static void updateRamp(void) {
    uint32_t now = millis();
    if (now - lastRampTime < RAMP_STEP_MS) return;
    lastRampTime = now;
    if (currentDuty == targetDuty) return;

    if (currentDuty < targetDuty)
        currentDuty = (uint8_t)min((int)currentDuty + RAMP_STEP_PCT, (int)targetDuty);
    else
        currentDuty = (uint8_t)max((int)currentDuty - RAMP_STEP_PCT, (int)targetDuty);

    setDuty(currentDuty);
}

// ---- 스톨 감지 ----
#if USE_STALL
static void checkStall(void) {
    if (!motorRunning) { stallTimerActive = false; return; }

    // 가속 램프업 중(currentDuty < targetDuty)엔 판정 보류
    // → 기동 초기 RPM=0 구간에서 오감지 방지
    if (currentDuty < targetDuty) { stallTimerActive = false; return; }

    if (currentRpm < STALL_RPM_THRESHOLD) {
        if (!stallTimerActive) {
            stallStartTime   = millis();
            stallTimerActive = true;
        } else if (millis() - stallStartTime >= STALL_TIMEOUT_MS) {
            stopMotor();
            stallDetected    = true;
            stallTimerActive = false;
            printf("[경고] 스톨 감지 (RPM: %.1f) 모터 정지됨.\r\n", currentRpm);
            printf("       'c' 입력 후 재기동하세요.\r\n");
        }
    } else {
        stallTimerActive = false;  // RPM 회복 시 타이머 리셋
    }
}
bool isStallDetected(void) { return stallDetected; }
void clearStall(void)      { stallDetected = false; }
#endif

// ---- 각도 이동 ----
void startAngleMove(bool forward) {
#if USE_TIMED
    timedModeActive = false;
#endif
    if (forward != currentDir) {
        setDuty(0);
        currentDuty = 0;
        targetDuty  = 0;
        delay_ms(200);
        setDirection(forward);
    }

    float angle = forward ? TARGET_ANGLE_FWD : TARGET_ANGLE_REV;
    anglePulseTarget = (uint32_t)(angle / 360.0f
                                  * (float)PULSES_PER_REV
                                  * REDUCTION_RATIO);

    noInterrupts();
    angleCount = 0;
    interrupts();

    angleModeActive = true;
    currentDuty     = 0;
    targetDuty      = ANGLE_SPEED;

    printf("각도 이동: %.1f -> 목표 %lu pulses\r\n", angle, (unsigned long)anglePulseTarget);
}

static void checkAngleMode(void) {
    if (!angleModeActive) return;

    noInterrupts();
    uint32_t count = angleCount;
    interrupts();

    uint32_t remaining = (count < anglePulseTarget) ? anglePulseTarget - count : 0;
    if (remaining <= DECEL_PULSES && targetDuty > 0) targetDuty = 0;

    if (count >= anglePulseTarget) {
#if USE_REPEAT
        bool    savedRepeat = repeatModeActive;
        bool    savedPhase  = repeatPhase;
        uint8_t savedCnt    = repeatCount;
#endif
#if USE_SERVO
        bool savedServo = pendingServoAfterGf;
#endif

        stopMotor();

#if USE_REPEAT
        if (savedRepeat) {
            printf("[반복 %u/%u %s] 완료 (%lu pulses)\r\n",
                   savedCnt + 1, REPEAT_TOTAL,
                   savedPhase ? "역방향" : "정방향",
                   (unsigned long)count);
        } else
#endif
        {
            printf("이동 완료: %.1f -> (%lu pulses)\r\n",
#if USE_REPEAT
                   savedPhase ? TARGET_ANGLE_REV : TARGET_ANGLE_FWD,
#else
                   TARGET_ANGLE_FWD,
#endif
                   (unsigned long)count);
        }

#if USE_SERVO
        bool inRepeat = false;
#if USE_REPEAT
        inRepeat = savedRepeat;
#endif
        if (!inRepeat && savedServo) {
            servoMoveRelative(-SERVO_GF_DELTA);
        }
#endif

#if USE_REPEAT
        if (savedRepeat) {
            if (!savedPhase) {
                repeatModeActive = true;
                repeatPhase      = true;
                repeatCount      = savedCnt;
                startAngleMove(false);
            } else {
                uint8_t nc = savedCnt + 1;
                if (nc < REPEAT_TOTAL) {
                    repeatModeActive = true;
                    repeatPhase      = false;
                    repeatCount      = nc;
                    startAngleMove(true);
                } else {
                    printf("반복 테스트 완료: %u회 왕복 종료.\r\n", REPEAT_TOTAL);
                }
            }
        }
#endif
    }
}

// ---- 반복 ----
#if USE_REPEAT
void startRepeat(void) {
    repeatCount      = 0;
    repeatPhase      = false;
    repeatModeActive = true;
    printf("반복 테스트 시작: 정<->역 %u회 왕복\r\n", REPEAT_TOTAL);
    startAngleMove(true);
}
#endif

// ---- 타임드 ----
#if USE_TIMED
void startTimed(bool forward) {
    angleModeActive = false;
    if (forward != currentDir) {
        setDuty(0);
        currentDuty = 0;
        targetDuty  = 0;
        delay_ms(200);
        setDirection(forward);
    }
    targetDuty      = TIMED_SPEED;
    timedStartTime  = millis();
    timedModeActive = true;
    printf("%s %lu초\r\n",
           forward ? "타임드 정방향" : "타임드 역방향",
           (unsigned long)(TIMED_DURATION_MS / 1000));
}

static void checkTimedMode(void) {
    if (!timedModeActive) return;
    if (millis() - timedStartTime >= TIMED_DURATION_MS) {
        stopMotor();
        printf("타임드 종료\r\n");
    }
}
#endif

// ---- 수동 듀티 ----
void setManualDuty(bool forward, uint8_t duty) {
    angleModeActive = false;
#if USE_TIMED
    timedModeActive = false;
#endif
    if (forward != currentDir) {
        setDuty(0);
        currentDuty = 0;
        targetDuty  = 0;
        delay_ms(200);
        setDirection(forward);
    }
    targetDuty = duty;
    printf("%s %u%%\r\n", forward ? "정방향" : "역방향", duty);
}

// ---- 일시정지 ----
void pauseMotor(void) {
    if (pausedState || !motorRunning) return;
    pausedTargetDuty = targetDuty;
    targetDuty       = 0;
    pausedState      = true;
    printf("[일시정지]\r\n");
}

void resumeMotor(void) {
    if (!pausedState) return;
    targetDuty  = pausedTargetDuty;
    pausedState = false;
    printf("[재개]\r\n");
}

// ---- 전류 센서 (ACS712, PA1=ADC_IN1) ----
#if USE_CURRENT_SENSOR
// 런타임 영점 — 부팅 시 calibrateCurrentZero()에서 실측값으로 덮어씀
// config의 ACS712_ZERO_VOLTAGE는 fallback / 초기값
static float currentZeroVoltage = ACS712_ZERO_VOLTAGE;

static float readCurrent(void) {
    // 노이즈 줄이기 위해 10회 평균
    uint32_t sum = 0;
    for (int i = 0; i < 10; i++) {
        sum += adc_read(ADC_CURRENT_CHANNEL);
        delay_us_busy(100);
    }
    float raw     = (float)sum / 10.0f;
    float voltage = raw * (ADC_VREF_V / ADC_FULLSCALE);
    float current = (voltage - currentZeroVoltage) / ACS712_SENSITIVITY;
    return current;   // 부호 유지 (방향 구분)
}

// 부팅 시 자동 영점 보정: 모터 정지 상태에서 500회 평균을 영점으로 사용
// 매 부팅마다 호출됨. 모듈 개체차 / 온도 드리프트 자동 보정.
static void calibrateCurrentZero(void) {
    delay_ms(50);   // ADC/전원 안정화 대기

    uint32_t sum = 0;
    const int N = 500;
    for (int i = 0; i < N; i++) {
        sum += adc_read(ADC_CURRENT_CHANNEL);
        delay_us_busy(1000);   // 1ms 간격 → 총 ~500ms
    }
    float avg_raw = (float)sum / (float)N;
    currentZeroVoltage = avg_raw * (ADC_VREF_V / ADC_FULLSCALE);

    printf("[전류] 영점 자동 보정: raw 평균 %.1f -> ZERO %.3f V\r\n",
           avg_raw, currentZeroVoltage);
}

static void checkCurrentOverload(void) {
    if (!motorRunning) return;

    static uint32_t overloadStart  = 0;
    static bool     overloadActive = false;

    // 과부하 판정은 절댓값으로 (양/음 모두 큰 전류면 정지)
    float current = fabsf(readCurrent());

    if (current > CURRENT_THRESHOLD) {
        if (!overloadActive) {
            overloadStart  = millis();
            overloadActive = true;
        } else if (millis() - overloadStart >= CURRENT_OVERLOAD_MS) {
            stopMotor();
            overloadActive = false;
            printf("[과부하] 전류 초과 (%.3f A > %.1f A) -> 모터 정지\r\n",
                   current, (float)CURRENT_THRESHOLD);
        }
    } else {
        overloadActive = false;   // 임계값 이하 복귀 시 타이머 리셋
    }
}

// 주기적 전류 모니터 — motorUpdate에서 호출됨
static void printCurrent(void) {
    static uint32_t lastPrint = 0;
    if (millis() - lastPrint < CURRENT_PRINT_MS) return;
    lastPrint = millis();

    float current = readCurrent();
    uint16_t raw = adc_read(ADC_CURRENT_CHANNEL);
    printf("[전류] %.3f A  (raw: %u)\r\n", current, raw);
}

#endif

// ---- 상태 출력 ----
static void printStatus(void) {
    static uint32_t lastPrint = 0;
    if (millis() - lastPrint < 500U) return;
    lastPrint = millis();
    if (!motorRunning && targetDuty == 0) return;

    if (angleModeActive) {
        noInterrupts();
        uint32_t cnt = angleCount;
        interrupts();
#if USE_REPEAT
        if (repeatModeActive)
            printf("[반복 %u/%u %s] %lu / %lu pulses  RPM: %.1f"
#if USE_CURRENT_SENSOR
                   "  전류: %.3f A"
#endif
                   "\r\n",
                   repeatCount + 1, REPEAT_TOTAL,
                   repeatPhase ? "역방향" : "정방향",
                   (unsigned long)cnt, (unsigned long)anglePulseTarget,
                   currentRpm
#if USE_CURRENT_SENSOR
                   , readCurrent()
#endif
                   );
        else
#endif
            printf("각도이동 %lu / %lu pulses  RPM: %.1f"
#if USE_CURRENT_SENSOR
                   "  전류: %.3f A"
#endif
                   "\r\n",
                   (unsigned long)cnt, (unsigned long)anglePulseTarget,
                   currentRpm
#if USE_CURRENT_SENSOR
                   , readCurrent()
#endif
                   );
    } else {
        printf("RPM: %.1f  Duty: %u%% -> %u%%"
#if USE_CURRENT_SENSOR
               "  전류: %.3f A"
#endif
               "\r\n",
               currentRpm, currentDuty, targetDuty
#if USE_CURRENT_SENSOR
               , readCurrent()
#endif
               );
    }
}

// ---- 조회 ----
bool isPaused(void)           { return pausedState; }
bool isAngleModeActive(void)  { return angleModeActive; }
bool isMotorRunning(void)     { return motorRunning; }
bool isDirectionForward(void) { return currentDir; }
void setPendingServoAfterGf(bool v) { pendingServoAfterGf = v; }

// ---- init / update ----
void motorInit(void) {
    gpio_output(PIN_DIR_PORT, PIN_DIR);
    setDirection(false);
    bldc_pwm_init();
    rpm_irq_init(onRpmPulse);
#if USE_CURRENT_SENSOR
    adc_init();
    calibrateCurrentZero();   // 부팅 시 자동 영점 보정 (모터 정지 상태 가정)
#endif
    lastRpmTime  = millis();
    lastRampTime = millis();
}

void motorUpdate(void) {
    calcRpm();
    updateRamp();
    checkAngleMode();
#if USE_STALL
    checkStall();
#endif
#if USE_TIMED
    checkTimedMode();
#endif
    printStatus();
#if USE_CURRENT_SENSOR
    checkCurrentOverload();
    printCurrent();
#endif
}

#endif // USE_BLDC
