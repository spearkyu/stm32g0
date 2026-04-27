// ============================================================
// main.c — MovingScreen STM32F103C8T6
// ============================================================
#include <stdint.h>
#include <stdio.h>
#include "hal.h"
#include "config.h"
#include "motor.h"
#if USE_SERVO
#include "servo_ctrl.h"
#endif
#include "command.h"

int main(void) {
    hal_init();

#if USE_BLDC
    motorInit();
#endif
#if USE_SERVO
    servoInit();
#endif
    commandInit();

    printf("MovingScreen Ready\r\n");
    printf("모듈:");
#if USE_BLDC
    printf(" BLDC");
#endif
#if USE_SERVO
    printf(" + SERVO");
#endif
#if USE_BUTTONS
    printf(" + BUTTONS");
#endif
#if USE_STALL
    printf(" + STALL");
#endif
#if USE_REPEAT
    printf(" + REPEAT");
#endif
#if USE_TIMED
    printf(" + TIMED");
#endif
#if USE_ENDSTOP
    printf(" + ENDSTOP");
#endif
    printf("\r\n");

#if USE_BLDC
    printf("f/r<1-100>: 수동 듀티   s: 정지   gf/gr: 각도 이동\r\n");
#else
    printf("[서보 단독 모드] f<deg> r<deg> a<deg> c ?\r\n");
#endif

    while (1) {
#if USE_BLDC
        motorUpdate();
#endif
        commandUpdate();
    }
}
