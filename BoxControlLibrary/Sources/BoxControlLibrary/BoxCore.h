/*
Internal declarations for BoxControlLibrary.
[Responsibilities]
1. Declare the internal core type.
2. Declare internal error codes.
3. Declare serial communication and command-handling functions.
4. Provide the internal functions called by BoxControlLibrary.cpp.
*/

#ifndef BOX_CORE_H
#define BOX_CORE_H

#include <stddef.h>

#if defined(__GNUC__) || defined(__clang__)
#define BOXCONTROL_INTERNAL_API __attribute__((visibility("hidden")))
#else
#define BOXCONTROL_INTERNAL_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BoxCore BoxCore;

typedef enum BoxCoreErrorCode {
    BoxCoreErrorNone = 0,
    BoxCoreErrorNotConnected = 1,
    BoxCoreErrorInvalidPort = 2,
    BoxCoreErrorInvalidBaudRate = 3,
    BoxCoreErrorUnsupportedCommand = 4,
    BoxCoreErrorInvalidResponse = 5,
    BoxCoreErrorOperationFailed = 6
} BoxCoreErrorCode;

typedef enum BoxCoreDoorStatus {
    BoxCoreDoorUnknown = 0,
    BoxCoreDoorOpen = 1,
    BoxCoreDoorClosed = 2
} BoxCoreDoorStatus;

typedef struct BoxCoreError {
    BoxCoreErrorCode code;
    char message[512];
} BoxCoreError;

typedef struct BoxCorePoint {
    double x;
    double y;
    double z;
    double u;

} BoxCorePoint;

BOXCONTROL_INTERNAL_API BoxCore *BoxCoreCreate(void);
BOXCONTROL_INTERNAL_API void BoxCoreDestroy(BoxCore *core);

BOXCONTROL_INTERNAL_API const char *BoxCoreGetVersion(void);

BOXCONTROL_INTERNAL_API int BoxCoreConnect(BoxCore *core, const char *serialPort, long baudRate, long timeoutMs, BoxCoreError *error);
BOXCONTROL_INTERNAL_API void BoxCoreDisconnect(BoxCore *core);

BOXCONTROL_INTERNAL_API int BoxCoreSendRawCommand(BoxCore *core, const char *command, char *response, size_t responseSize, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreSetSpeed(BoxCore *core, const char *axis, long speed, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreQuerySpeed(BoxCore *core, const char *axis, long *speed, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreMoveAxis(BoxCore *core, const char *axis, double position,BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreGoHome(BoxCore *core, long timeoutMs, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreReset(BoxCore *core, long timeoutMs, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreGetAngle(BoxCore *core, double *angle, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreSetZeroDegree(BoxCore *core, int relative, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreOpenBox(BoxCore *core, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreCloseBox(BoxCore *core, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreGetDoorStatus(BoxCore *core, BoxCoreDoorStatus *status, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreGetSensorStatus(BoxCore *core, const char *sensor, int *status, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreCylinderAction(BoxCore *core, const char *direction, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreLaserCalibration(BoxCore *core, const char *command, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreCalResult(BoxCore *core,
    double *calibrationValue1, double *calibrationValue2, double *calibrationValue3, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreMoveAll(BoxCore *core, BoxCorePoint point, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreSavePosition(BoxCore *core, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreGetPosition(BoxCore *core, BoxCorePoint *point, BoxCoreError *error);
BOXCONTROL_INTERNAL_API int BoxCoreUnsupported(const char *functionName, BoxCoreError *error);

#ifdef __cplusplus
}
#endif

#endif /* BOX_CORE_H */
