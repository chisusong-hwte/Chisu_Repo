#ifndef BOX_CONTROL_LIBRARY_C_H
#define BOX_CONTROL_LIBRARY_C_H

#include <stddef.h>
#if defined(_WIN32)
#if defined(BOXCONTROL_LIBRARY_BUILD)
#define BCL_API __declspec(dllexport)
#else
#define BCL_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define BCL_API __attribute__((visibility("default")))
#else
#define BCL_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef void *BCLHandle;
typedef enum BCLAxis {
    BCL_X_AXIS = 0,
    BCL_Y_AXIS = 1,
    BCL_U_AXIS = 2,
    BCL_Z_AXIS = 3,
} BCLAxis;

typedef enum BCLAxisStatus {
    BCL_Axis_Idle = 0,
    BCL_Axis_Busy = 1,
    BCL_Axis_Init = -1,
} BCLAxisStatus;

typedef enum BCLCylinderType {
    BCL_E75Module = 0,
} BCLCylinderType;

typedef enum BCLCylinderDirection {
    BCL_PlugIn = 3,
    BCL_PlugOut = 4,
} BCLCylinderDirection;

typedef enum BCLSensor {
    BCL_E75ModulePlugInSensor = 0,
} BCLSensor;

typedef enum BCLSensorStatus {
    BCL_LowLevel = 0,
    BCL_HighLevel = 1,
    BCL_InitLevel = -1,
} BCLSensorStatus;

typedef enum BCLRFBoxControl {
    BCL_OpenDoor = 0,
    BCL_CloseDoor = 1,
    BCL_DoorIsOpen = 2,
    BCL_DoorIsClose = 3,
    BCL_DoorIsInit = 4,
} BCLRFBoxControl;

typedef enum BCLPointName_HORN {
    BCL_TestPoint1_HORN = 0,
    BCL_TestPoint2_HORN = 1,
    BCL_TestPoint3_HORN = 2,
    BCL_TestPoint4_HORN = 3,
    BCL_TestPoint5_HORN = 4,
} BCLPointName_HORN;

typedef enum BCLPointName_T877 {
    BCL_TestPoint1_T877 = 0,
    BCL_TestPoint2_T877 = 1,
    BCL_TestPoint3_T877 = 2,
    BCL_TestPoint4_T877 = 3,
    BCL_TestPoint5_T877 = 4,
    BCL_TestPoint6_T877 = 5,
    BCL_TestPoint7_T877 = 6,
} BCLPointName_T877;

typedef enum BCLCalModel {
    BCL_HORN = 0,
    BCL_T877 = 1,
} BCLCalModel;

typedef enum BCLControlErrorCode {
    BCL_ErrorNone = 0,
    BCL_ErrorNotConnected = 1,
    BCL_ErrorInvalidPort = 2,
    BCL_ErrorInvalidBaudRate = 3,
    BCL_ErrorUnsupportedCommand = 4,
    BCL_ErrorInvalidResponse = 5,
    BCL_ErrorOperationFailed = 6,
} BCLControlErrorCode;

typedef struct BCLCoordinatePoint {
    double dXPos;
    double dYPos;
    double dZPos;
    double dUPos;
} BCLCoordinatePoint;

BCL_API BCLHandle BCL_Create(void);
BCL_API void BCL_Destroy(BCLHandle handle);
BCL_API const char *BCL_GetVersion(void);
BCL_API const char *BCL_ConnectMcu(BCLHandle handle, const char *serialName, int rate, int timeOut);
BCL_API const char *BCL_ConnectMcuWithIP(BCLHandle handle, const char *ipAddress, unsigned int port,
    unsigned int connectTimeout, unsigned int sendTimeout, unsigned int receiveTimeout);
BCL_API const char *BCL_CloseConnect(BCLHandle handle);
BCL_API const char *BCL_SetSpeed(BCLHandle handle, BCLAxis axis, int speed);
BCL_API const char *BCL_QuerySpeed(BCLHandle handle, BCLAxis axis, int *speed);
BCL_API const char *BCL_MoveToCoordiante(BCLHandle handle, BCLAxis axis, double value, int absoluteMove);
BCL_API const char *BCL_CylinderAction(BCLHandle handle, BCLCylinderType type, BCLCylinderDirection direction);
BCL_API const char *BCL_GetSensorStateus(BCLHandle handle, BCLSensor sensor, BCLSensorStatus *status);
BCL_API const char *BCL_GoHome(BCLHandle handle, int timeout);
BCL_API const char *BCL_FixtureReset(BCLHandle handle, int timeout);
BCL_API const char *BCL_RFBoxControl(BCLHandle handle, BCLRFBoxControl action);
BCL_API const char *BCL_GetAngle(BCLHandle handle, double xDegree, double *yDegree);
BCL_API const char *BCL_GetUAngle(BCLHandle handle);
BCL_API const char *BCL_SetMachine0Degree(BCLHandle handle, int relative0);
BCL_API const char *BCL_CameraCalibration(BCLHandle handle, int position, int timeout);

/* Sends CAL:HORN or CAL:T877 and returns "ok" after the BOX returns OK. */
BCL_API const char *BCL_LaserCalibration(BCLHandle handle, BCLCalModel calModel);

/* Sends CAL:RESULT and writes the three comma-separated result values in response order. */
BCL_API const char *BCL_CalResult(BCLHandle handle,
    double *calibrationValue1, double *calibrationValue2, double *calibrationValue3);

BCL_API const char *BCL_GetAxisPosition(BCLHandle handle, BCLAxis axis, double *position);
BCL_API const char *BCL_GetAllAxisPosition(BCLHandle handle);
BCL_API const char *BCL_EmergencyStop(BCLHandle handle);
BCL_API const char *BCL_CheckDoorStatus(BCLHandle handle, BCLRFBoxControl *doorStatus);
BCL_API const char *BCL_InitialTest_SaveHORN(BCLHandle handle);
BCL_API const char *BCL_InitialTest_ReadHORN(BCLHandle handle, BCLCoordinatePoint *point);
BCL_API const char *BCL_InitialTest_HORN(BCLHandle handle);
BCL_API const char *BCL_InitialTest_SaveT877(BCLHandle handle);
BCL_API const char *BCL_InitialTest_ReadT877(BCLHandle handle, BCLCoordinatePoint *point);
BCL_API const char *BCL_InitialTest_T877(BCLHandle handle);
BCL_API const char *BCL_MoveTestPoint_HORN(BCLHandle handle, BCLPointName_HORN testPoint, double testDistance);
BCL_API const char *BCL_MoveTestPoint_T877(BCLHandle handle, BCLPointName_T877 testPoint, double testDistance);
BCL_API const char *BCL_FinishTest(BCLHandle handle);
BCL_API const char *BCL_CheckUniformly(BCLHandle handle, double error);
BCL_API const char *BCL_SaveStartPosToConfig(BCLHandle handle);
BCL_API const char *BCL_GetStartPosToConfig(BCLHandle handle, BCLCoordinatePoint *point);
BCL_API const char *BCL_SavePosToMCU_HORN(BCLHandle handle, int command, BCLCoordinatePoint savePoint);
BCL_API const char *BCL_SavePosToMCU_T877(BCLHandle handle, int command, BCLCoordinatePoint savePoint);
BCL_API const char *BCL_GetPosFromMCU_HORN(BCLHandle handle, int command, BCLCoordinatePoint *point);
BCL_API const char *BCL_GetPosFromMCU_T877(BCLHandle handle, int command, BCLCoordinatePoint *point);
BCL_API const char *BCL_QueryMcuIP(BCLHandle handle, char *ip, size_t ipSize);
BCL_API const char *BCL_SetMcuIP(BCLHandle handle, const char *ip);
BCL_API const char *BCL_SetMotorOn(BCLHandle handle, BCLAxis axis);
BCL_API const char *BCL_SetMotorOff(BCLHandle handle, BCLAxis axis);
BCL_API const char *BCL_MoveWithCoordinate(BCLHandle handle, BCLCoordinatePoint targetPos);
BCL_API const char *BCL_StartAutoMovePointModel(BCLHandle handle);
BCL_API const char *BCL_WriteSN(BCLHandle handle, const char *serialNumber);
BCL_API const char *BCL_ReadSN(BCLHandle handle, char *serialNumber, size_t serialNumberSize);
BCL_API const char *BCL_SetAcc(BCLHandle handle, BCLAxis axis, int value);
BCL_API const char *BCL_GetAcc(BCLHandle handle, BCLAxis axis, int *value);
BCL_API const char *BCL_SetDec(BCLHandle handle, BCLAxis axis, int value);
BCL_API const char *BCL_GetDec(BCLHandle handle, BCLAxis axis, int *value);
BCL_API const char *BCL_SetPositiveLimit(BCLHandle handle, BCLAxis axis, double value);
BCL_API const char *BCL_GetPositiveLimit(BCLHandle handle, BCLAxis axis, double *value);
BCL_API const char *BCL_SetNegativeLimit(BCLHandle handle, BCLAxis axis, double value);
BCL_API const char *BCL_GetNegativeLimit(BCLHandle handle, BCLAxis axis, double *value);
BCL_API const char *BCL_SetBurnPort(BCLHandle handle, int burn, const char *portName, const char *burnLogName);
BCL_API const char *BCL_MeasureDistance(BCLHandle handle, double *distance, int laserID);
BCL_API const char *BCL_SaveDefaultDistance(BCLHandle handle);
BCL_API const char *BCL_MeasThreePoint_HORN(BCLHandle handle);
BCL_API const char *BCL_MeasThreePoint_T877(BCLHandle handle);
BCL_API const char *BCL_GetThreePointMeas(BCLHandle handle);
BCL_API const char *BCL_SaveMeasZ_T877(BCLHandle handle);
BCL_API const char *BCL_ReadMeasZ_T877(BCLHandle handle);
BCL_API const char *BCL_GetCalOffSet(BCLHandle handle);
BCL_API const char *BCL_SaveZAixZero(BCLHandle handle);
BCL_API const char *BCL_ResetZAixZero(BCLHandle handle);
BCL_API const char *BCL_ConfZAxisN90(BCLHandle handle);
BCL_API const char *BCL_ReadZAxisN90(BCLHandle handle);
BCL_API const char *BCL_ConfZAxis90(BCLHandle handle);
BCL_API const char *BCL_ReadZAxis90(BCLHandle handle);
BCL_API BCLControlErrorCode BCL_GetLastErrorCode(BCLHandle handle);
BCL_API const char *BCL_GetLastError(BCLHandle handle);

#ifdef __cplusplus
}
#endif
#endif
