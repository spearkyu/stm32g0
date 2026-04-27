// ============================================================
// command.c — 시리얼 명령 + 버튼 + 엔드스탑 입력 처리
// ============================================================
#include "command.h"
#include "config.h"
#include "hal.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

#if USE_BLDC
#include "motor.h"
#endif
#if USE_SERVO
#include "servo_ctrl.h"
#endif

// ---- 각도 이동 진입점 ----
static void triggerAngleMove(bool forward) {
#if USE_BLDC
    if (forward) {
  #if USE_SERVO
        setPendingServoAfterGf(true);
  #endif
        startAngleMove(true);
    } else {
  #if USE_SERVO
        servoMoveRelative(-SERVO_GR_DELTA);
  #endif
        startAngleMove(false);
    }
#else
  #if USE_SERVO
    servoMoveRelative(forward ? SERVO_GF_DELTA : -SERVO_GR_DELTA);
  #endif
#endif
}

// ---- 시리얼 라인 버퍼 ----
static char    line_buf[32];
static uint8_t line_len = 0;

// 개행 수신 시 true + line_buf 채움 (논블로킹)
static bool try_readline(void) {
    while (uart_available()) {
        char c = uart_getchar();
        if (c == '\n' || c == '\r') {
            if (line_len > 0) {
                line_buf[line_len] = '\0';
                line_len = 0;
                return true;
            }
        } else if (line_len < 31 && c >= 32) {
            line_buf[line_len++] = c;
        }
    }
    return false;
}

// ---- 시리얼 파서 ----
static void handleSerial(void) {
    if (!try_readline()) return;

    const char *cmd = line_buf;
    char type = (char)tolower((unsigned char)cmd[0]);
    int  raw  = atoi(cmd + 1);

#if USE_BLDC
    uint8_t val = (uint8_t)constrain(raw, 1, 100);

  #if USE_STALL
    if (type == 'c') {
        clearStall();
        printf("스톨 플래그 해제.\r\n");
        return;
    }
    if (isStallDetected()) {
        printf("[차단] 스톨 상태. 'c' 입력 후 재기동.\r\n");
        return;
    }
  #endif

  #if USE_REPEAT
    if (strcmp(cmd, "re") == 0 || strcmp(cmd, "RE") == 0) {
        startRepeat();
        return;
    }
  #endif

    if (type == 'g') {
        char d = (strlen(cmd) > 1) ? (char)tolower((unsigned char)cmd[1]) : 'f';
        triggerAngleMove(d != 'r');
    }
  #if USE_TIMED
    else if (type == 't') { startTimed(true);  }
    else if (type == 'y') { startTimed(false); }
  #endif
    else if (type == 'f' || type == 'r') {
        setManualDuty(type == 'f', val);
    } else if (type == 's') {
        stopMotor();
        printf("정지\r\n");
    } else {
        printf("명령: f/r<1-100>  s  gf/gr"
  #if USE_REPEAT
               "  re"
  #endif
  #if USE_TIMED
               "  t/y"
  #endif
  #if USE_STALL
               "  c"
  #endif
               "\r\n");
    }

#else
  #if USE_SERVO
    if (type == 'f') {
        servoMoveRelative(raw);
    } else if (type == 'r') {
        servoMoveRelative(-raw);
    } else if (type == 'a') {
        servoMoveTo(raw);
    } else if (type == 'c') {
        servoMoveTo(90);
    } else if (type == '?') {
        printf("현재 각도: %d\r\n", servoGetAngle());
    } else {
        printf("명령: f<deg> / r<deg> / a<deg> / c / ?\r\n");
    }
  #endif
#endif
}

// ---- 버튼 ----
#if USE_BUTTONS
static void checkButtons(void) {
    static uint32_t lastChange = 0;
    static uint8_t  lastState  = 0;

    if (millis() - lastChange < BTN_DEBOUNCE_MS) return;

    uint8_t state = 0;
    if (gpio_read(PIN_BTN_FWD_PORT,   PIN_BTN_FWD)   == LOW) state |= 0x01;
    if (gpio_read(PIN_BTN_REV_PORT,   PIN_BTN_REV)   == LOW) state |= 0x02;
    if (gpio_read(PIN_BTN_STOP_PORT,  PIN_BTN_STOP)  == LOW) state |= 0x04;
    if (gpio_read(PIN_BTN_PAUSE_PORT, PIN_BTN_PAUSE) == LOW) state |= 0x08;

    if (state == lastState) return;
    uint8_t pressed = state & ~lastState;
    lastState  = state;
    lastChange = millis();

#if USE_STALL
    if (isStallDetected()) return;
#endif

    if (pressed & 0x01) {
        printf("[버튼] 정방향\r\n");
        triggerAngleMove(true);
    } else if (pressed & 0x02) {
        printf("[버튼] 역방향\r\n");
        triggerAngleMove(false);
    } else if (pressed & 0x04) {
#if USE_BLDC
        stopMotor();
        printf("[버튼] 정지\r\n");
#elif USE_SERVO
        printf("[버튼] 서보 90° 복귀\r\n");
        servoMoveTo(90);
#endif
    } else if (pressed & 0x08) {
#if USE_BLDC
        if (isPaused()) resumeMotor();
        else            pauseMotor();
#elif USE_SERVO
        printf("[버튼] 서보 현재 각도: %d\r\n", servoGetAngle());
#endif
    }
}
#endif

// ---- 엔드스탑 ----
#if USE_ENDSTOP
static void checkEndstops(void) {
    static uint32_t lastFwdTrigger = 0;
    static uint32_t lastRevTrigger = 0;

#if USE_BLDC
    if (!isMotorRunning()) return;
#else
    return;
#endif

    uint32_t now = millis();

    if (gpio_read(PIN_ENDSTOP_FWD_PORT, PIN_ENDSTOP_FWD) == LOW
        && (now - lastFwdTrigger > ENDSTOP_DEBOUNCE_MS)) {
        lastFwdTrigger = now;
#if USE_BLDC
        if (isDirectionForward()) {
            stopMotor();
            printf("[엔드스탑] 정방향 끝 감지 -> 정지\r\n");
        }
#endif
    }

    if (gpio_read(PIN_ENDSTOP_REV_PORT, PIN_ENDSTOP_REV) == LOW
        && (now - lastRevTrigger > ENDSTOP_DEBOUNCE_MS)) {
        lastRevTrigger = now;
#if USE_BLDC
        if (!isDirectionForward()) {
            stopMotor();
            printf("[엔드스탑] 역방향 끝 감지 -> 정지\r\n");
        }
#endif
    }
}
#endif

// ---- init / update ----
void commandInit(void) {
#if USE_BUTTONS
    gpio_input_pullup(PIN_BTN_FWD_PORT,   PIN_BTN_FWD);
    gpio_input_pullup(PIN_BTN_REV_PORT,   PIN_BTN_REV);
    gpio_input_pullup(PIN_BTN_STOP_PORT,  PIN_BTN_STOP);
    gpio_input_pullup(PIN_BTN_PAUSE_PORT, PIN_BTN_PAUSE);
#endif
#if USE_ENDSTOP
    gpio_input_pullup(PIN_ENDSTOP_FWD_PORT, PIN_ENDSTOP_FWD);
    gpio_input_pullup(PIN_ENDSTOP_REV_PORT, PIN_ENDSTOP_REV);
#endif
}

void commandUpdate(void) {
    handleSerial();
#if USE_BUTTONS
    checkButtons();
#endif
#if USE_ENDSTOP
    checkEndstops();
#endif
}
