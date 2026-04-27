// ============================================================
// motor.h — BLDC 모터 제어 모듈 API
// ============================================================
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config.h"

#if USE_BLDC

void motorInit(void);
void motorUpdate(void);

void startAngleMove(bool forward);
void stopMotor(void);
void pauseMotor(void);
void resumeMotor(void);
void setManualDuty(bool forward, uint8_t duty);

#if USE_REPEAT
void startRepeat(void);
#endif

#if USE_TIMED
void startTimed(bool forward);
#endif

bool isPaused(void);
bool isAngleModeActive(void);
bool isMotorRunning(void);
bool isDirectionForward(void);

#if USE_STALL
bool isStallDetected(void);
void clearStall(void);
#endif

void setPendingServoAfterGf(bool v);

#endif // USE_BLDC
