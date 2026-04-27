// ============================================================
// servo_ctrl.h — 서보 제어 모듈 API
// ============================================================
#pragma once
#include "config.h"

#if USE_SERVO
void servoInit(void);
void servoMoveTo(int target);
void servoMoveRelative(int delta);
int  servoGetAngle(void);
#endif
