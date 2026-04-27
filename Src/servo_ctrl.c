// ============================================================
// servo_ctrl.c — 서보 1도 단위 부드러운 이동 구현
// Servo 라이브러리 → TIM3_CH1 (PA6) 직접 제어
// ============================================================
#include "servo_ctrl.h"

#if USE_SERVO

#include <stdio.h>
#include "hal.h"

static int servoAngle = SERVO_INIT_ANGLE;

// attach 상태 확인 후 없으면 재연결
static void ensureAttached(void) {
    if (!servo_pwm_is_attached()) {
        servo_pwm_attach();
        servo_pwm_set_angle(servoAngle);  // 마지막 위치 즉시 복원
    }
}

// 이동 완료 후 신호 차단 (디지털 서보 진동 제거)
static void releaseIfNeeded(void) {
#if USE_SERVO_DETACH
    delay_ms(SERVO_DETACH_DELAY_MS);
    servo_pwm_detach();
#endif
}

void servoInit(void) {
    servo_pwm_init();
    servo_pwm_attach();
    servo_pwm_set_angle(SERVO_INIT_ANGLE);
    servoAngle = SERVO_INIT_ANGLE;
    delay_ms(SERVO_DETACH_DELAY_MS);
#if USE_SERVO_DETACH
    servo_pwm_detach();
#endif
}

void servoMoveTo(int target) {
    target = constrain(target, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
    if (target == servoAngle) return;
    ensureAttached();

    printf("[서보] %d -> %d\r\n", servoAngle, target);

    int step = (target > servoAngle) ? 1 : -1;
    while (servoAngle != target) {
        servoAngle += step;
        servo_pwm_set_angle(servoAngle);
        delay_ms(SERVO_STEP_DELAY_MS);
    }
    releaseIfNeeded();
}

void servoMoveRelative(int delta) {
    servoMoveTo(servoAngle + delta);
}

int servoGetAngle(void) { return servoAngle; }

#endif // USE_SERVO
