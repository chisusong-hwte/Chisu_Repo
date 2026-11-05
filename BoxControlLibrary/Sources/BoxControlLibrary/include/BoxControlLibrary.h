/*
수평 cal / position cal 분리 
[position cal]
position cal의 경우 cal pos point - 1 ~8 개 저장 가능하도록 (_PointName_T877 이게 저장하는 인덱스)
move, offset 저장 , laser cal , distance로 pass, fail, 중간 걸침 등 확인하기 
1. move cal pos
2. laser calibration 진행
3. pass / fail 확인 ------> distance로 확인하여 레이저가 안에 들어왔는지 확인하기/ pass 면 ok
4. fail이면 offset 저장하고 다시 move cal pos 진행

[수평 cal]
1. 몰러 명령어 나오면 알려주겠지 
2.
3.

*/

#ifndef BOX_CONTROL_LIBRARY_H
#define BOX_CONTROL_LIBRARY_H

#include <stddef.h>
#ifdef __cplusplus
#include <string>
#endif

#if defined(_WIN32)
#if defined(BOXCONTROL_LIBRARY_BUILD)
#define BOXCONTROL_API __declspec(dllexport)
#else
#define BOXCONTROL_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define BOXCONTROL_API __attribute__((visibility("default")))
#else
#define BOXCONTROL_API
#endif

typedef enum _BoxAxis {
    X_AXIS = 0,
    Y_AXIS = 1,
    U_AXIS = 2,
    Z_AXIS = 3,
} BoxAxis;

typedef enum _BoxAxisStatus {
    Axis_Idle = 0,
    Axis_Busy = 1,
    Axis_Init = -1,
} BoxAxisStatus;

typedef enum _BoxCylinderType {
    E75Module = 0,
} BoxCylinderType;

typedef enum _BoxCylinderDirection {
    PlugIn = 3,
    PlugOut = 4,
} BoxCylinderDirection;

typedef enum _BoxSensor {
    E75ModulePlugInSensor = 0
} BoxSensor;

typedef enum _BoxSensorStatus {
    LowLevel = 0,
    HighLevel = 1,
    InitLevel = -1,
} BoxSensorStatus;

typedef enum _BoxRFBoxControl {
    OpenDoor = 0,
    CloseDoor = 1,
    DoorIsOpen = 2,
    DoorIsClose = 3,
    DoorIsInit = 4,
} BoxRFBoxControl;

typedef enum _BoxControlErrorCode {
    BoxControlErrorNone = 0,
    BoxControlErrorNotConnected = 1,
    BoxControlErrorInvalidPort = 2,
    BoxControlErrorInvalidBaudRate = 3,
    BoxControlErrorUnsupportedCommand = 4,
    BoxControlErrorInvalidResponse = 5,
    BoxControlErrorOperationFailed = 6,
} BoxControlErrorCode;

typedef struct _stCoordinatePoint {
    double dXPos;
    double dYPos;
    double dZPos;
    double dUPos;
} stCoordinatePoint;

typedef enum _PointName_HORN {
    TestPoint1_HORN = 0,
    TestPoint2_HORN = 1,
    TestPoint3_HORN = 2,
    TestPoint4_HORN = 3,
    TestPoint5_HORN = 4,
} PointName_HORN;

typedef enum _PointName_T877 {
    TestPoint1_T877 = 0,
    TestPoint2_T877 = 1,
    TestPoint3_T877 = 2,
    TestPoint4_T877 = 3,
    TestPoint5_T877 = 4,
    TestPoint6_T877 = 5,
    TestPoint7_T877 = 6,
} PointName_T877;

typedef enum _CalModel {
    HORN = 0,
    T877 = 1,
} CalModel;

#ifdef __cplusplus

/*
 Customer Public API

 - A successful API call returns "ok".
 - Query results are stored in output parameters.
 - A failed call returns an error string other than "ok"; use the Error APIs for details.
 - Serial command strings and communication internals are not exposed in this customer header.
 */

/**************************************************/
/*
Index : 1
Function: GetVersion
parameter : none
return : device model/version information, or an error string on failure
*/
BOXCONTROL_API std::string GetVersion(void);

/**************************************************/
/*
Index : 2
Function: ConnectMcu
parameter : serialName, rate, timeOut
return : "ok" -> pass, others -> fail
note : The timeout is stored in BoxCore and used by later commands unless an API supplies its own timeout.
*/
BOXCONTROL_API std::string ConnectMcu(const char *serialName, int rate, int timeOut);

/**************************************************/
/*
Index : 3
Function: ConnectMcuWithIP
EMPTY FUNCTION: Network connection is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string ConnectMcuWithIP(std::string strIP, unsigned int iPort,
    unsigned int iConnectTout, unsigned int iSendTout, unsigned int iRecvTout);

/**************************************************/
/*
Index : 4
Function: CloseConnect
parameter : none
return : none
*/
BOXCONTROL_API void CloseConnect(void);

/**************************************************/
/*
Index : 5
Function: SetSpeed
parameter : axis, speed
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string SetSpeed(BoxAxis axis, int speed);

/**************************************************/
/*
Index : 6
Function: QuerySpeed
parameter : axis, speed [output]
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string QuerySpeed(BoxAxis axis, int &speed);

/**************************************************/
/*
Index : 7
Function: MoveToCoordiante
parameter : axis, value, absoluteMove
return : "ok" -> pass, others -> fail
note : absoluteMove is retained for customer API compatibility.
*/
BOXCONTROL_API std::string MoveToCoordiante(BoxAxis axis, double value, bool absoluteMove = true);

/**************************************************/
/*
Index : 8
Function: CylinderAction
parameter : type, direction
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string CylinderAction(BoxCylinderType type, BoxCylinderDirection direction);

/**************************************************/
/*
Index : 9
Function: GetSensorStateus
parameter : sensor, status [output]
Queries the cylinder plug state using READ:PLUG. The sensor argument is retained for customer API compatibility and is not included in the command.
return : "ok" -> pass, others -> fail
note : IN/INWARD maps to HighLevel and OUT/OUTWARD maps to LowLevel.
*/
BOXCONTROL_API std::string GetSensorStateus(BoxSensor sensor, BoxSensorStatus &status);

/**************************************************/
/*
Index : 10
Function: GoHome
parameter : timeout
return : "ok" -> pass, others -> fail
note : Sends MOVE:HOME for the complete fixture; no axis selection is required.
*/
BOXCONTROL_API std::string GoHome(int timeout);

/**************************************************/
/*
Index : 11
Function: FixtureReset
parameter : timeout
return : "ok" -> pass, others -> fail
note : Sends MOVE:RST.
*/
BOXCONTROL_API std::string FixtureReset(int timeout);

/**************************************************/
/*
Index : 12
Function: RFBoxControl
parameter : action
return : "ok" -> pass, others -> fail
note : DoorIsOpen and DoorIsClose cannot be used as control actions.
*/
BOXCONTROL_API std::string RFBoxControl(BoxRFBoxControl action);

/**************************************************/
/*
Index : 13
Function: GetAngle
EMPTY FUNCTION: Dedicated angle query is not supported by this product.
Initializes xDegree and yDegree to 0.
return : "ok"
*/
BOXCONTROL_API std::string GetAngle(double &xDegree, double &yDegree);

/**************************************************/
/*
Index : 14
Function: SetMachine0Degree
EMPTY FUNCTION: Machine zero-degree configuration is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetMachine0Degree(bool relative0 = true);

/**************************************************/
/*
Index : 15
Function: LaserCalibration
parameter : iCalModel
return : "ok" -> pass, others -> fail
note : Sends CAL:HORN or CAL:T877 according to iCalModel and waits for the BOX OK response.
*/
BOXCONTROL_API std::string LaserCalibration(CalModel iCalModel);

/**************************************************/
/*
Function: CalResult
parameter : calibrationValue1 [output], calibrationValue2 [output], calibrationValue3 [output]
return : "ok" -> pass, others -> fail
note : Sends CAL:RESULT and returns the three BOX result values in response order.
*/
BOXCONTROL_API std::string CalResult(
    double &calibrationValue1, double &calibrationValue2, double &calibrationValue3);

/**************************************************/
/*
Index : 16
Function: GetAxisPosition
parameter : axis, position [output]
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string GetAxisPosition(BoxAxis axis, double &position);

/**************************************************/
/*
Index : 17
Function: CheckDoorStatus
parameter : doorStatus [output]
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string CheckDoorStatus(BoxRFBoxControl &doorStatus);

/**************************************************/
/*
Function: InitialTest_SaveHORN
parameter : none
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string InitialTest_SaveHORN(void);

/**************************************************/
/*
Function: InitialTest_ReadHORN
parameter : point [output]
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string InitialTest_ReadHORN(stCoordinatePoint &point);

/**************************************************/
/*
Function: InitialTest_HORN
parameter : none
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string InitialTest_HORN(void);

/**************************************************/
/*
Function: InitialTest_SaveT877
parameter : none
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string InitialTest_SaveT877(void);

/**************************************************/
/*
Function: InitialTest_ReadT877
parameter : point [output]
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string InitialTest_ReadT877(stCoordinatePoint &point);

/**************************************************/
/*
Function: InitialTest_T877
parameter : none
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string InitialTest_T877(void);

/**************************************************/
/*
Function: MoveTestPoint_HORN
parameter : testPoint, testDistance
return : "ok" -> pass, others -> fail
note : Sends MOVE:HORN:TEST followed by the selected test-point number. testDistance is retained for customer API compatibility.
*/
BOXCONTROL_API std::string MoveTestPoint_HORN(PointName_HORN testPoint, double testDistance = 0);

/**************************************************/
/*
Function: MoveTestPoint_T877
parameter : testPoint, testDistance
return : "ok" -> pass, others -> fail
note : Sends MOVE:T877:TEST followed by the selected test-point number. testDistance is retained for customer API compatibility.
*/
BOXCONTROL_API std::string MoveTestPoint_T877(PointName_T877 testPoint, double testDistance = 0);

/**************************************************/
/*
Index : 20
Function: FinishTest
parameter : none
return : "ok" -> pass, others -> fail
*/
BOXCONTROL_API std::string FinishTest(void);

/**************************************************/
/*
Index : 21
Function: CheckUniformly
EMPTY FUNCTION: Motor-uniformity check is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string CheckUniformly(double error);

/**************************************************/
/*
Index : 22
Function: SaveStartPosToConfig
EMPTY FUNCTION: Calibration start-position storage is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SaveStartPosToConfig(void);

/**************************************************/
/*
Function: GetStartPosToConfig
EMPTY FUNCTION: Calibration start-position query is not supported by this product.
Initializes point to 0.
return : "ok"
*/
BOXCONTROL_API std::string GetStartPosToConfig(stCoordinatePoint &point);

/**************************************************/
/*
Function: SavePosToMCU_HORN
parameter : command, savePoint
return : "ok" -> pass, others -> fail
note : command must be in the range 0-4; savePoint is sent in X, Y, Z, U order.
*/
BOXCONTROL_API std::string SavePosToMCU_HORN(int command, stCoordinatePoint savePoint);

/**************************************************/
/*
Function: SavePosToMCU_T877
parameter : command, savePoint
return : "ok" -> pass, others -> fail
note : command must be in the range 0-6; savePoint is sent in X, Y, Z, U order.
*/
BOXCONTROL_API std::string SavePosToMCU_T877(int command, stCoordinatePoint savePoint);

/**************************************************/
/*
Function: GetPosFromMCU_HORN
parameter : command, point [output]
return : "ok" -> pass, others -> fail
note : command must be in the range 0-4.
*/
BOXCONTROL_API std::string GetPosFromMCU_HORN(int command, stCoordinatePoint &point);

/**************************************************/
/*
Function: GetPosFromMCU_T877
parameter : command, point [output]
return : "ok" -> pass, others -> fail
note : command must be in the range 0-6.
*/
BOXCONTROL_API std::string GetPosFromMCU_T877(int command, stCoordinatePoint &point);

/**************************************************/
/*
Index : 25
Function: QueryMcuIP
EMPTY FUNCTION: MCU IP query is not supported by this product.
Initializes the IP output string to an empty string.
return : "ok"
*/
BOXCONTROL_API std::string QueryMcuIP(std::string &ip);

/**************************************************/
/*
Index : 26
Function: SetMcuIP
EMPTY FUNCTION: MCU IP configuration is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetMcuIP(std::string ip);

/**************************************************/
/*
Index : 27
Function: SetMotorOn
EMPTY FUNCTION: Individual motor power-on control is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetMotorOn(BoxAxis axis);

/**************************************************/
/*
Index : 28
Function: SetMotorOff
EMPTY FUNCTION: Individual motor power-off control is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetMotorOff(BoxAxis axis);

/**************************************************/
/*
Index : 29
Function: MoveWithCoordinate
parameter : targetPos
return : "ok" -> pass, others -> fail
note : Coordinates are processed in X, Y, Z, U order.
*/
BOXCONTROL_API std::string MoveWithCoordinate(stCoordinatePoint targetPos);

/**************************************************/
/*
Function: StartAutoMovePointModel
EMPTY FUNCTION: Automatic point-move mode is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string StartAutoMovePointModel(void);

/**************************************************/
/*
Index : 30
Function: WriteSN
EMPTY FUNCTION: Serial-number write is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string WriteSN(std::string serialNumber);

/**************************************************/
/*
Index : 31
Function: ReadSN
EMPTY FUNCTION: Serial-number read is not supported by this product.
Initializes the serialNumber output string to an empty string.
return : "ok"
*/
BOXCONTROL_API std::string ReadSN(std::string &serialNumber);

/**************************************************/
/*
Index : 32
Function: SetAcc
EMPTY FUNCTION: Acceleration configuration is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetAcc(BoxAxis axis, int value);

/**************************************************/
/*
Index : 33
Function: GetAcc
EMPTY FUNCTION: Acceleration query is not supported by this product.
Initializes value to 0 when the pointer is valid.
return : "ok"
*/
BOXCONTROL_API std::string GetAcc(BoxAxis axis, int &value);

/**************************************************/
/*
Index : 34
Function: SetDec
EMPTY FUNCTION: Deceleration configuration is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetDec(BoxAxis axis, int value);

/**************************************************/
/*
Index : 35
Function: GetDec
EMPTY FUNCTION: Deceleration query is not supported by this product.
Initializes value to 0 when the pointer is valid.
return : "ok"
*/
BOXCONTROL_API std::string GetDec(BoxAxis axis, int &value);

/**************************************************/
/*
Index : 36
Function: SetPositiveLimit
EMPTY FUNCTION: Positive soft-limit configuration is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetPositiveLimit(BoxAxis axis, double value);

/**************************************************/
/*
Index : 37
Function: GetPositiveLimit
EMPTY FUNCTION: Positive soft-limit query is not supported by this product.
Initializes value to 0 when the pointer is valid.
return : "ok"
*/
BOXCONTROL_API std::string GetPositiveLimit(BoxAxis axis, double &value);

/**************************************************/
/*
Index : 38
Function: SetNegativeLimit
EMPTY FUNCTION: Negative soft-limit configuration is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetNegativeLimit(BoxAxis axis, double value);

/**************************************************/
/*
Index : 39
Function: GetNegativeLimit
EMPTY FUNCTION: Negative soft-limit query is not supported by this product.
Initializes value to 0 when the pointer is valid.
return : "ok"
*/
BOXCONTROL_API std::string GetNegativeLimit(BoxAxis axis, double &value);

/**************************************************/
/*
Index : 40
Function: SetBurnPort
EMPTY FUNCTION: Burn-port control is not supported by this product.
return : "ok"
*/
BOXCONTROL_API std::string SetBurnPort(bool burn, std::string &portName, std::string burnLogName = "");

/**************************************************/
/*
Index : 41
Function: MeasureDistance
parameter : distance [output], laserID
return : "ok" -> pass, others -> fail
note : Sends READ:LASOR with no command argument. laserID is retained for customer API compatibility.
*/
BOXCONTROL_API std::string MeasureDistance(double &distance, int iLaserID = 0);

/**************************************************/
/* Error management helpers for the internally stored customer connection. */
BOXCONTROL_API BoxControlErrorCode BoxControlGetLastErrorCode(void);
BOXCONTROL_API const char *BoxControlGetLastError(void);

#endif
#endif
