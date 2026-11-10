#include "BoxControlLibrary.h"
#include "BoxControlLibraryC.h"
#include "BoxCore.h"
#include "SerialCommand.h"

#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>

struct BoxControl {
    BoxCore *core;
    BoxControlErrorCode lastErrorCode;
    char lastError[512];
};

namespace {

static_assert(static_cast<int>(BCL_X_AXIS) == static_cast<int>(X_AXIS) &&
    static_cast<int>(BCL_Y_AXIS) == static_cast<int>(Y_AXIS) &&
    static_cast<int>(BCL_Z_AXIS) == static_cast<int>(Z_AXIS) &&
    static_cast<int>(BCL_U_AXIS) == static_cast<int>(U_AXIS), "Axis values must match.");
static_assert(static_cast<int>(BCL_E75Module) == static_cast<int>(E75Module), "Cylinder type values must match.");
static_assert(static_cast<int>(BCL_PlugIn) == static_cast<int>(PlugIn) &&
    static_cast<int>(BCL_PlugOut) == static_cast<int>(PlugOut),
    "Cylinder direction values must match.");
static_assert(static_cast<int>(BCL_TestPoint1_HORN) == static_cast<int>(TestPoint1_HORN) &&
    static_cast<int>(BCL_TestPoint5_HORN) == static_cast<int>(TestPoint5_HORN),
    "HORN test point values must match.");
static_assert(static_cast<int>(BCL_TestPoint1_T877) == static_cast<int>(TestPoint1_T877) &&
    static_cast<int>(BCL_TestPoint7_T877) == static_cast<int>(TestPoint7_T877),
    "T877 test point values must match.");
static_assert(static_cast<int>(BCL_HORN) == static_cast<int>(HORN) &&
    static_cast<int>(BCL_T877) == static_cast<int>(T877), "Calibration model values must match.");

BoxControl *activeBox = nullptr;
BoxControl *customerBox = nullptr;
bool customerCleanupRegistered = false;

void cleanupCustomerBox() {
    if (customerBox == nullptr) return;
    if (activeBox == customerBox) activeBox = nullptr;
    BoxCoreDestroy(customerBox->core);
    delete customerBox;
    customerBox = nullptr;
}

BoxControl *customerHandle() {
    if (customerBox == nullptr) {
        customerBox = new BoxControl();
        customerBox->core = BoxCoreCreate();
        customerBox->lastErrorCode = BoxControlErrorNone;
        customerBox->lastError[0] = '\0';
        if (!customerCleanupRegistered) {
            std::atexit(cleanupCustomerBox);
            customerCleanupRegistered = true;
        }
    }
    return customerBox;
}

void clearLastError(BoxControl *box) {
    if (box != nullptr) {
        box->lastErrorCode = BoxControlErrorNone;
        box->lastError[0] = '\0';
    }
}

struct ApiStatus {
    int value;
    std::string response;
    operator int() const { return value; }
    operator std::string() const { return response; }
};

ApiStatus setLastError(BoxControl *box, BoxControlErrorCode code, const std::string &message) {
    if (box != nullptr) {
        box->lastErrorCode = code;
        std::snprintf(box->lastError, sizeof(box->lastError), "%s", message.c_str());
    }
    return {0, message};
}

ApiStatus invalidHandle(BoxControl *box) {
    return setLastError(box, BoxControlErrorOperationFailed, "BoxControl handle is null.");
}

ApiStatus applyCoreResult(BoxControl *box, int result, const BoxCoreError &error) {
    if (result) {
        clearLastError(box);
        return {1, "ok"};
    }
    BoxControlErrorCode code = error.code == BoxCoreErrorNone
        ? BoxControlErrorOperationFailed
        : static_cast<BoxControlErrorCode>(error.code);
    return setLastError(box, code, error.message);
}

std::string emptySuccess(BoxControl *box) {
    clearLastError(box);
    return "ok";
}

const char *axisMotorName(BoxAxis axis) {
    switch (axis) {
        case X_AXIS: return "MOTOR1";
        case Y_AXIS: return "MOTOR2";
        case Z_AXIS: return "MOTOR3";
        case U_AXIS: return "MOTOR4";
    }
    return nullptr;
}

const char *axisLetter(BoxAxis axis) {
    switch (axis) {
        case X_AXIS: return "X";
        case Y_AXIS: return "Y";
        case Z_AXIS: return "Z";
        case U_AXIS: return "U";
    }
    return nullptr;
}

bool isHornTestPointValid(int value) {
    return value >= static_cast<int>(TestPoint1_HORN) && value <= static_cast<int>(TestPoint5_HORN);
}

bool isT877TestPointValid(int value) {
    return value >= static_cast<int>(TestPoint1_T877) && value <= static_cast<int>(TestPoint7_T877);
}

bool parseDoubleStrict(const char *text, double *value) {
    if (text == nullptr || value == nullptr) return false;
    char *end = nullptr;
    errno = 0;
    double parsed = std::strtod(text, &end);
    if (errno != 0 || end == text) return false;
    while (*end != '\0' && std::isspace(static_cast<unsigned char>(*end))) ++end;
    if (*end != '\0') return false;
    *value = parsed;
    return true;
}

// 콤마로 구분된 측정값 전체를 검증하여 ERR 문자열이나 일부만 유효한 값을 배제합니다.
bool parseNumberList(const char *text, int expectedCount) {
    if (text == nullptr || expectedCount <= 0) return false;
    const char *cursor = text;
    if (*cursor == '(') ++cursor;
    for (int i = 0; i < expectedCount; ++i) {
        char *end = nullptr;
        errno = 0;
        std::strtod(cursor, &end);
        if (errno != 0 || end == cursor) return false;
        cursor = end;
        while (std::isspace(static_cast<unsigned char>(*cursor))) ++cursor;
        if (i + 1 < expectedCount) {
            if (*cursor != ',') return false;
            ++cursor;
        }
    }
    if (*cursor == ')') ++cursor;
    while (std::isspace(static_cast<unsigned char>(*cursor))) ++cursor;
    return *cursor == '\0';
}

bool parsePoint(const char *text, stCoordinatePoint *point) {
    if (text == nullptr || point == nullptr) return false;

    stCoordinatePoint parsed = {0.0, 0.0, 0.0, 0.0};
    int consumed = -1;
    int count = std::sscanf(text, " ( %lf , %lf , %lf , %lf ) %n",
        &parsed.dXPos, &parsed.dYPos, &parsed.dZPos, &parsed.dUPos, &consumed);
    if (count == 4 && consumed >= 0 && text[consumed] == '\0') {
        *point = parsed;
        return true;
    }

    parsed = {0.0, 0.0, 0.0, 0.0};
    consumed = -1;
    count = std::sscanf(text, " %lf , %lf , %lf , %lf %n",
        &parsed.dXPos, &parsed.dYPos, &parsed.dZPos, &parsed.dUPos, &consumed);
    if (count == 4 && consumed >= 0 && text[consumed] == '\0') {
        *point = parsed;
        return true;
    }

    // BOX 펌웨어가 좌표 두 개만 반환하는 경우에는 X, Y를 채우고 Z, U는 0으로 둡니다.
    parsed = {0.0, 0.0, 0.0, 0.0};
    consumed = -1;
    count = std::sscanf(text, " ( %lf , %lf ) %n",
        &parsed.dXPos, &parsed.dYPos, &consumed);
    if (count != 2 || consumed < 0 || text[consumed] != '\0') {
        parsed = {0.0, 0.0, 0.0, 0.0};
        consumed = -1;
        count = std::sscanf(text, " %lf , %lf %n",
            &parsed.dXPos, &parsed.dYPos, &consumed);
    }
    if (count != 2 || consumed < 0 || text[consumed] != '\0') return false;

    *point = parsed;
    return true;
}

std::string sendActionCommand(BoxControl *box, const std::string &command) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box).response;
    BoxCoreError error;
    return applyCoreResult(box,
        BoxCoreSendRawCommand(box->core, command.c_str(), nullptr, 0, &error), error).response;
}

std::string readValueCommand(BoxControl *box, const std::string &command, int valueCount) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box).response;
    char response[256] = {0};
    BoxCoreError error;
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) {
        return applyCoreResult(box, 0, error).response;
    }
    if (!parseNumberList(response, valueCount)) {
        return setLastError(box, BoxControlErrorInvalidResponse, response).response;
    }
    clearLastError(box);
    return response;
}

std::string moveTestPointCommand(BoxControl *box, int testPoint, bool valid,
    double testDistance, const std::string &command, const char *rangeMessage) {
    // 고객사 API 호환성을 위해 이동 거리 인자를 받지만 BOX 명령에는 사용하지 않습니다.
    (void)testDistance;
    if (box == nullptr || box->core == nullptr) return invalidHandle(box).response;
    (void)testPoint;
    if (!valid) {
        return setLastError(box, BoxControlErrorOperationFailed, rangeMessage).response;
    }
    return sendActionCommand(box, command);
}

std::string saveTestPointCommand(BoxControl *box, int commandNumber,
    bool valid, stCoordinatePoint savePoint, const std::string &command, const char *rangeMessage) {
    // 고객사가 전달한 X, Y, Z, U 좌표를 테스트 포인트 번호와 함께 BOX로 전송합니다.
    (void)savePoint;
    if (box == nullptr || box->core == nullptr) return invalidHandle(box).response;
    (void)commandNumber;
    if (!valid) {
        return setLastError(box, BoxControlErrorOperationFailed, rangeMessage).response;
    }
    return sendActionCommand(box, command);
}

std::string readTestPointCommand(BoxControl *box, int commandNumber,
    bool valid, stCoordinatePoint &point, const std::string &command, const char *rangeMessage) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box).response;
    (void)commandNumber;
    if (!valid) {
        return setLastError(box, BoxControlErrorOperationFailed, rangeMessage).response;
    }
    char response[256] = {0};
    BoxCoreError error;
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) {
        return applyCoreResult(box, 0, error).response;
    }
    stCoordinatePoint parsed = {0.0, 0.0, 0.0, 0.0};
    if (!parsePoint(response, &parsed)) {
        return setLastError(box, BoxControlErrorInvalidResponse, response).response;
    }
    point = parsed;
    return emptySuccess(box);
}

const char *bridgeResponse(const std::string &response) {
    static thread_local std::string value;
    value = response;
    return value.c_str();
}

BoxControl *bridgeBox(BCLHandle handle) {
    return static_cast<BoxControl *>(handle);
}

} // namespace

std::string GetVersion(void) {
    if (activeBox == nullptr || activeBox->core == nullptr) {
        return setLastError(customerHandle(), BoxControlErrorNotConnected, "Serial port is not connected.").response;
    }
    char response[512] = {0};
    BoxCoreError error;
    const std::string command = SerialCommand::Model();
    if (!BoxCoreSendRawCommand(activeBox->core, command.c_str(), response, sizeof(response), &error)) {
        applyCoreResult(activeBox, 0, error);
        return error.message;
    }
    clearLastError(activeBox);
    return response;
}

std::string ConnectMcu(BoxControl *box, const char *serialName, int rate, int timeOut) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    BoxCoreError error;
    int result = BoxCoreConnect(box->core, serialName, rate, timeOut, &error);
    if (result) activeBox = box;
    return applyCoreResult(box, result, error);
}

std::string ConnectMcuWithIP(BoxControl *box, std::string strIP, unsigned int iPort,
    unsigned int iConnectTout, unsigned int iSendTout, unsigned int iRecvTout) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)strIP; (void)iPort; (void)iConnectTout; (void)iSendTout; (void)iRecvTout;
    return emptySuccess(box);
}

void CloseConnect(BoxControl *box) {
    if (box == nullptr || box->core == nullptr) return;
    BoxCoreDisconnect(box->core);
    if (activeBox == box) activeBox = nullptr;
    clearLastError(box);
}

std::string SetSpeed(BoxControl *box, BoxAxis axis, int speed) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    const char *motor = axisMotorName(axis);
    if (motor == nullptr) return setLastError(box, BoxControlErrorUnsupportedCommand, "Unsupported BoxAxis value.");
    BoxCoreError error;
    return applyCoreResult(box, BoxCoreSetSpeed(box->core, motor, speed, &error), error);
}

std::string QuerySpeed(BoxControl *box, BoxAxis axis, int &speed) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    const char *motor = axisMotorName(axis);
    if (motor == nullptr) return setLastError(box, BoxControlErrorUnsupportedCommand, "Unsupported BoxAxis value.");
    long coreSpeed = 0;
    BoxCoreError error;
    if (!BoxCoreQuerySpeed(box->core, motor, &coreSpeed, &error)) return applyCoreResult(box, 0, error);
    if (coreSpeed < std::numeric_limits<int>::min() || coreSpeed > std::numeric_limits<int>::max()) {
        return setLastError(box, BoxControlErrorInvalidResponse, "The speed response is outside the int range.");
    }
    speed = static_cast<int>(coreSpeed);
    return emptySuccess(box);
}

std::string MoveToCoordiante(BoxControl *box, BoxAxis axis, double value, bool absoluteMove) {
    (void)absoluteMove;
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    const char *motor = axisMotorName(axis);
    if (motor == nullptr) return setLastError(box, BoxControlErrorUnsupportedCommand, "Unsupported BoxAxis value.");
    BoxCoreError error;
    return applyCoreResult(box, BoxCoreMoveAxis(box->core, motor, value, &error), error);
}

std::string CylinderAction(BoxControl *box, BoxCylinderType type, BoxCylinderDirection direction) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    if (type != E75Module) return setLastError(box, BoxControlErrorUnsupportedCommand, "Unsupported BoxCylinderType value.");
    std::string command;
    if (direction == PlugIn) command = SerialCommand::PlugIn();
    else if (direction == PlugOut) command = SerialCommand::PlugOut();
    else return setLastError(box, BoxControlErrorUnsupportedCommand, "Unsupported BoxCylinderDirection value.");
    BoxCoreError error;
    return applyCoreResult(box, BoxCoreSendRawCommand(box->core, command.c_str(), nullptr, 0, &error), error);
}

std::string GetSensorStateus(BoxControl *box, BoxSensor sensor, BoxSensorStatus &status) {
    // 고객사 API 호환성을 위해 센서 인자를 받지만 READ:PLUG 명령에는 사용하지 않습니다.
    (void)sensor;
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);

    const std::string command = SerialCommand::ReadPlug();
    char response[256] = {0};
    BoxCoreError error;
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) {
        return applyCoreResult(box, 0, error).response;
    }

    if (std::strcmp(response, "IN") == 0 || std::strcmp(response, "INWARD") == 0) {
        status = HighLevel;
        return emptySuccess(box);
    }
    if (std::strcmp(response, "OUT") == 0 || std::strcmp(response, "OUTWARD") == 0) {
        status = LowLevel;
        return emptySuccess(box);
    }
    return setLastError(box, BoxControlErrorInvalidResponse, response);
}

std::string GoHome(BoxControl *box, int timeout) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    BoxCoreError error;
    return applyCoreResult(box, BoxCoreGoHome(box->core, timeout, &error), error);
}

std::string FixtureReset(BoxControl *box, int timeout) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    BoxCoreError error;
    return applyCoreResult(box, BoxCoreReset(box->core, timeout, &error), error);
}

std::string RFBoxControl(BoxControl *box, BoxRFBoxControl action) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    BoxCoreError error;
    if (action == OpenDoor) return applyCoreResult(box, BoxCoreOpenBox(box->core, &error), error);
    if (action == CloseDoor) return applyCoreResult(box, BoxCoreCloseBox(box->core, &error), error);
    return setLastError(box, BoxControlErrorUnsupportedCommand, "Door status values are not control actions.");
}

std::string GetAngle(BoxControl *box, double &xDegree, double &yDegree) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    xDegree = 0.0;
    yDegree = 0.0;
    return emptySuccess(box);
}

std::string GetAngle(BoxControl *box) {
    // 새 장비는 U축 각도 하나를 READ:ANGLE로 반환합니다.
    return readValueCommand(box, SerialCommand::ReadAngle(), 1);
}

std::string SetMachine0Degree(BoxControl *box, bool relative0) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)relative0;
    return emptySuccess(box);
}

std::string CameraCalibration(BoxControl *box, CalPosition position, int timeout) {
    // 고객사 헤더 호환용 빈 함수입니다.
    (void)position; (void)timeout;
    return emptySuccess(box);
}

std::string LaserCalibration(BoxControl *box, CalModel iCalModel) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    // 모델 인자는 고객사 API 호환용이며 펌웨어 명령에는 포함되지 않습니다.
    (void)iCalModel;
    BoxCoreError error;
    const std::string command = SerialCommand::LaserCalibration();
    return applyCoreResult(box, BoxCoreLaserCalibration(box->core, command.c_str(), &error), error);
}

std::string CalResult(BoxControl *box,
    double &calibrationValue1, double &calibrationValue2, double &calibrationValue3) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    BoxCoreError error;
    return applyCoreResult(box,
        BoxCoreCalResult(box->core,
            &calibrationValue1, &calibrationValue2, &calibrationValue3, &error), error);
}

std::string GetAxisPosition(BoxControl *box, BoxAxis axis, double &position) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    const char *letter = axisLetter(axis);
    if (letter == nullptr) return setLastError(box, BoxControlErrorUnsupportedCommand, "Unsupported BoxAxis value.");
    const std::string command = SerialCommand::ReadPosition(letter);
    char response[256] = {0};
    BoxCoreError error;
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) return applyCoreResult(box, 0, error);
    double parsed = 0.0;
    if (!parseDoubleStrict(response, &parsed)) return setLastError(box, BoxControlErrorInvalidResponse, response);
    position = parsed;
    return emptySuccess(box);
}

std::string GetAllAxisPosition(BoxControl *box) {
    return readValueCommand(box, SerialCommand::ReadAllPositions(), 4);
}

std::string EmergencyStop(BoxControl *box) {
    return sendActionCommand(box, SerialCommand::EmergencyStop());
}

std::string CheckDoorStatus(BoxControl *box, BoxRFBoxControl &doorStatus) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    BoxCoreDoorStatus status = BoxCoreDoorUnknown;
    BoxCoreError error;
    if (!BoxCoreGetDoorStatus(box->core, &status, &error)) return applyCoreResult(box, 0, error);
    if (status == BoxCoreDoorOpen) doorStatus = DoorIsOpen;
    else if (status == BoxCoreDoorClosed) doorStatus = DoorIsClose;
    else if (status == BoxCoreDoorUnknown) doorStatus = DoorIsInit;
    else return setLastError(box, BoxControlErrorInvalidResponse, "Unknown door status.");
    return emptySuccess(box);
}

std::string InitialTest_SaveHORN(BoxControl *box) {
    return sendActionCommand(box, SerialCommand::SaveInitHorn());
}

std::string InitialTest_ReadHORN(BoxControl *box, stCoordinatePoint &point) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    std::string command = SerialCommand::ReadInitHorn();
    char response[256] = {0};
    BoxCoreError error;
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) {
        return applyCoreResult(box, 0, error);
    }
    stCoordinatePoint parsed = {0.0, 0.0, 0.0, 0.0};
    if (!parsePoint(response, &parsed)) return setLastError(box, BoxControlErrorInvalidResponse, response);
    point = parsed;
    return emptySuccess(box);
}

std::string InitialTest_HORN(BoxControl *box) {
    return sendActionCommand(box, SerialCommand::MoveInitHorn());
}

std::string InitialTest_SaveT877(BoxControl *box) {
    return sendActionCommand(box, SerialCommand::SaveInitT877());
}

std::string InitialTest_ReadT877(BoxControl *box, stCoordinatePoint &point) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    std::string command = SerialCommand::ReadInitT877();
    char response[256] = {0};
    BoxCoreError error;
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) {
        return applyCoreResult(box, 0, error);
    }
    stCoordinatePoint parsed = {0.0, 0.0, 0.0, 0.0};
    if (!parsePoint(response, &parsed)) return setLastError(box, BoxControlErrorInvalidResponse, response);
    point = parsed;
    return emptySuccess(box);
}

std::string InitialTest_T877(BoxControl *box) {
    return sendActionCommand(box, SerialCommand::MoveInitT877());
}

std::string MoveTestPoint_T877(BoxControl *box, PointName_T877 testPoint, double testDistance) {
    int value = static_cast<int>(testPoint);
    return moveTestPointCommand(box, value, isT877TestPointValid(value), testDistance,
        SerialCommand::MoveTestT877(value), "T877 test point must be between 0 and 6.");
}

std::string MoveTestPoint_HORN(BoxControl *box, PointName_HORN testPoint, double testDistance) {
    int value = static_cast<int>(testPoint);
    return moveTestPointCommand(box, value, isHornTestPointValid(value), testDistance,
        SerialCommand::MoveTestHorn(value), "HORN test point must be between 0 and 4.");
}

std::string FinishTest(BoxControl *box) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    std::string command = SerialCommand::FinishTest();
    BoxCoreError error;
    return applyCoreResult(box, BoxCoreSendRawCommand(box->core, command.c_str(), nullptr, 0, &error), error);
}

std::string CheckUniformly(BoxControl *box, double errorValue) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)errorValue;
    return emptySuccess(box);
}

std::string SaveStartPosToConfig(BoxControl *box) {
    // 캘리브레이션 전 현재 위치를 장비에 저장합니다.
    return sendActionCommand(box, SerialCommand::SaveCalibrationPosition());
}

std::string GetStartPosToConfig(BoxControl *box, stCoordinatePoint &point) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box).response;
    char response[256] = {0};
    BoxCoreError error;
    const std::string command = SerialCommand::ReadCalibrationPosition();
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) {
        return applyCoreResult(box, 0, error).response;
    }
    stCoordinatePoint parsed = {0.0, 0.0, 0.0, 0.0};
    // 명령표의 단일 x 응답과 4축 좌표 응답을 모두 허용합니다.
    if (!parsePoint(response, &parsed) && !parseDoubleStrict(response, &parsed.dXPos)) {
        return setLastError(box, BoxControlErrorInvalidResponse, response).response;
    }
    point = parsed;
    return emptySuccess(box);
}

std::string SavePosToMCU_T877(BoxControl *box, int commandNumber, stCoordinatePoint savePoint) {
    return saveTestPointCommand(box, commandNumber, isT877TestPointValid(commandNumber), savePoint,
        SerialCommand::SaveTestT877(commandNumber, savePoint.dXPos, savePoint.dYPos,
            savePoint.dZPos, savePoint.dUPos), "T877 save command must be between 0 and 6.");
}

std::string SavePosToMCU_HORN(BoxControl *box, int commandNumber, stCoordinatePoint savePoint) {
    return saveTestPointCommand(box, commandNumber, isHornTestPointValid(commandNumber), savePoint,
        SerialCommand::SaveTestHorn(commandNumber, savePoint.dXPos, savePoint.dYPos,
            savePoint.dZPos, savePoint.dUPos), "HORN save command must be between 0 and 4.");
}

std::string GetPosFromMCU_T877(BoxControl *box, int commandNumber, stCoordinatePoint &point) {
    return readTestPointCommand(box, commandNumber, isT877TestPointValid(commandNumber), point,
        SerialCommand::ReadTestT877(commandNumber), "T877 read command must be between 0 and 6.");
}

std::string GetPosFromMCU_HORN(BoxControl *box, int commandNumber, stCoordinatePoint &point) {
    return readTestPointCommand(box, commandNumber, isHornTestPointValid(commandNumber), point,
        SerialCommand::ReadTestHorn(commandNumber), "HORN read command must be between 0 and 4.");
}

std::string QueryMcuIP(BoxControl *box, std::string &ip) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    ip.clear();
    return emptySuccess(box);
}

std::string SetMcuIP(BoxControl *box, std::string ip) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)ip;
    return emptySuccess(box);
}

std::string SetMotorOn(BoxControl *box, BoxAxis axis) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis;
    return emptySuccess(box);
}

std::string SetMotorOff(BoxControl *box, BoxAxis axis) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis;
    return emptySuccess(box);
}

std::string MoveWithCoordinate(BoxControl *box, stCoordinatePoint targetPos) {
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    // 시리얼 좌표 순서는 항상 X, Y, Z, U입니다.
    std::string command = SerialCommand::MoveAll(
        targetPos.dXPos, targetPos.dYPos, targetPos.dZPos, targetPos.dUPos);
    BoxCoreError error;
    return applyCoreResult(box, BoxCoreSendRawCommand(box->core, command.c_str(), nullptr, 0, &error), error);
}

std::string StartAutoMovePointModel(BoxControl *box) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    return emptySuccess(box);
}

std::string WriteSN(BoxControl *box, std::string serialNumber) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)serialNumber;
    return emptySuccess(box);
}

std::string ReadSN(BoxControl *box, std::string &serialNumber) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    serialNumber.clear();
    return emptySuccess(box);
}

std::string SetAcc(BoxControl *box, BoxAxis axis, int value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis; (void)value;
    return emptySuccess(box);
}

std::string GetAcc(BoxControl *box, BoxAxis axis, int &value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis;
    value = 0;
    return emptySuccess(box);
}

std::string SetDec(BoxControl *box, BoxAxis axis, int value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis; (void)value;
    return emptySuccess(box);
}

std::string GetDec(BoxControl *box, BoxAxis axis, int &value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis;
    value = 0;
    return emptySuccess(box);
}

std::string SetPositiveLimit(BoxControl *box, BoxAxis axis, double value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis; (void)value;
    return emptySuccess(box);
}

std::string GetPositiveLimit(BoxControl *box, BoxAxis axis, double &value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis;
    value = 0.0;
    return emptySuccess(box);
}

std::string SetNegativeLimit(BoxControl *box, BoxAxis axis, double value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis; (void)value;
    return emptySuccess(box);
}

std::string GetNegativeLimit(BoxControl *box, BoxAxis axis, double &value) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)axis;
    value = 0.0;
    return emptySuccess(box);
}

std::string SetBurnPort(BoxControl *box, bool burn, std::string &portName, std::string burnLogName) {
    // 고객사 API 호환성을 위한 빈 함수입니다.
    (void)burn; (void)portName; (void)burnLogName;
    return emptySuccess(box);
}

std::string MeasureDistance(BoxControl *box, double &distance, int iLaserID) {
    // 고객사 API 호환성을 위해 레이저 ID를 받지만 READ:LASOR 명령에는 사용하지 않습니다.
    (void)iLaserID;
    if (box == nullptr || box->core == nullptr) return invalidHandle(box);
    std::string command = SerialCommand::ReadLaser();
    char response[256] = {0};
    BoxCoreError error;
    if (!BoxCoreSendRawCommand(box->core, command.c_str(), response, sizeof(response), &error)) return applyCoreResult(box, 0, error);
    double parsed = 0.0;
    if (!parseDoubleStrict(response, &parsed)) return setLastError(box, BoxControlErrorInvalidResponse, response);
    distance = parsed;
    return emptySuccess(box);
}

std::string SaveDefaultDistance(BoxControl *box) { return sendActionCommand(box, SerialCommand::SaveDefaultDistance()); }
std::string MeasThreePoint_HORN(BoxControl *box) { return sendActionCommand(box, SerialCommand::MeasureHorn()); }
std::string MeasThreePoint_T877(BoxControl *box) { return sendActionCommand(box, SerialCommand::MeasureT877()); }
std::string GetThreePointMeas(BoxControl *box) {
    // 세 측정점의 거리를 받은 순서 그대로 호출자에게 전달합니다.
    return readValueCommand(box, SerialCommand::MeasureResult(), 3);
}
std::string SaveMeasZ_T877(BoxControl *box) { return sendActionCommand(box, SerialCommand::SaveMeasureZT877()); }
std::string ReadMeasZ_T877(BoxControl *box) { return readValueCommand(box, SerialCommand::ReadMeasureZT877(), 1); }
std::string GetCalOffSet(BoxControl *box) { return readValueCommand(box, SerialCommand::ReadOffset(), 4); }

// 영점과 Z축 한계값 변경은 현재 장비 위치를 기준으로 저장하는 ENG 명령입니다.
std::string SaveZAixZero(BoxControl *box) { return sendActionCommand(box, SerialCommand::SaveZero()); }
std::string ResetZAixZero(BoxControl *box) { return sendActionCommand(box, SerialCommand::ResetZero()); }
std::string ConfZAxisN90(BoxControl *box) { return sendActionCommand(box, SerialCommand::ConfigureZN90()); }
std::string ReadZAxisN90(BoxControl *box) { return readValueCommand(box, SerialCommand::ReadZN90(), 1); }
std::string ConfZAxis90(BoxControl *box) { return sendActionCommand(box, SerialCommand::ConfigureZ90()); }
std::string ReadZAxis90(BoxControl *box) { return readValueCommand(box, SerialCommand::ReadZ90(), 1); }

BoxControl *BoxControlCreate(void) {
    BoxControl *box = new BoxControl();
    box->core = BoxCoreCreate();
    clearLastError(box);
    return box;
}

BoxControlErrorCode BoxControlGetLastErrorCode(BoxControl *box) {
    return box == nullptr ? BoxControlErrorOperationFailed : box->lastErrorCode;
}

const char *BoxControlGetLastError(BoxControl *box) {
    return box == nullptr ? "BoxControl handle is null." : box->lastError;
}

void BoxControlDestroy(BoxControl *box) {
    if (box == nullptr) return;
    if (activeBox == box) activeBox = nullptr;
    BoxCoreDestroy(box->core);
    delete box;
}

// 고객용 C++ API는 ConnectMcu에서 생성한 내부 인스턴스를 모든 호출에서 공유합니다.
std::string ConnectMcu(const char *serialName, int rate, int timeOut) {
    return ConnectMcu(customerHandle(), serialName, rate, timeOut);
}

std::string ConnectMcuWithIP(std::string strIP, unsigned int iPort,
    unsigned int iConnectTout, unsigned int iSendTout, unsigned int iRecvTout) {
    return ConnectMcuWithIP(customerHandle(), strIP, iPort, iConnectTout, iSendTout, iRecvTout);
}

void CloseConnect(void) {
    if (customerBox != nullptr) CloseConnect(customerBox);
}

std::string SetSpeed(BoxAxis axis, int speed) { return SetSpeed(customerHandle(), axis, speed); }
std::string QuerySpeed(BoxAxis axis, int &speed) { return QuerySpeed(customerHandle(), axis, speed); }
std::string MoveToCoordiante(BoxAxis axis, double value, bool absoluteMove) { return MoveToCoordiante(customerHandle(), axis, value, absoluteMove); }
std::string CylinderAction(BoxCylinderType type, BoxCylinderDirection direction) { return CylinderAction(customerHandle(), type, direction); }
std::string GetSensorStateus(BoxSensor sensor, BoxSensorStatus &status) { return GetSensorStateus(customerHandle(), sensor, status); }
std::string GoHome(int timeout) { return GoHome(customerHandle(), timeout); }
std::string FixtureReset(int timeout) { return FixtureReset(customerHandle(), timeout); }
std::string RFBoxControl(BoxRFBoxControl action) { return RFBoxControl(customerHandle(), action); }
std::string GetAngle(double &xDegree, double &yDegree) { return GetAngle(customerHandle(), xDegree, yDegree); }
std::string GetAngle(void) { return GetAngle(customerHandle()); }
std::string SetMachine0Degree(bool relative0) { return SetMachine0Degree(customerHandle(), relative0); }
std::string CameraCalibration(CalPosition position, int timeout) { return CameraCalibration(customerHandle(), position, timeout); }
std::string LaserCalibration(CalModel iCalModel) { return LaserCalibration(customerHandle(), iCalModel); }
std::string CalResult(
    double &calibrationValue1, double &calibrationValue2, double &calibrationValue3) {
    return CalResult(customerHandle(), calibrationValue1, calibrationValue2, calibrationValue3);
}
std::string GetAxisPosition(BoxAxis axis, double &position) { return GetAxisPosition(customerHandle(), axis, position); }
std::string GetAllAxisPosition(void) { return GetAllAxisPosition(customerHandle()); }
std::string EmergencyStop(void) { return EmergencyStop(customerHandle()); }
std::string CheckDoorStatus(BoxRFBoxControl &doorStatus) { return CheckDoorStatus(customerHandle(), doorStatus); }
std::string InitialTest_SaveHORN(void) { return InitialTest_SaveHORN(customerHandle()); }
std::string InitialTest_ReadHORN(stCoordinatePoint &point) { return InitialTest_ReadHORN(customerHandle(), point); }
std::string InitialTest_HORN(void) { return InitialTest_HORN(customerHandle()); }
std::string InitialTest_SaveT877(void) { return InitialTest_SaveT877(customerHandle()); }
std::string InitialTest_ReadT877(stCoordinatePoint &point) { return InitialTest_ReadT877(customerHandle(), point); }
std::string InitialTest_T877(void) { return InitialTest_T877(customerHandle()); }
std::string MoveTestPoint_HORN(PointName_HORN testPoint, double testDistance) { return MoveTestPoint_HORN(customerHandle(), testPoint, testDistance); }
std::string MoveTestPoint_T877(PointName_T877 testPoint, double testDistance) { return MoveTestPoint_T877(customerHandle(), testPoint, testDistance); }
std::string FinishTest(void) { return FinishTest(customerHandle()); }
std::string CheckUniformly(double errorValue) { return CheckUniformly(customerHandle(), errorValue); }
std::string SaveStartPosToConfig(void) { return SaveStartPosToConfig(customerHandle()); }
std::string GetStartPosToConfig(stCoordinatePoint &point) { return GetStartPosToConfig(customerHandle(), point); }
std::string SavePosToMCU_HORN(int command, stCoordinatePoint savePoint) { return SavePosToMCU_HORN(customerHandle(), command, savePoint); }
std::string SavePosToMCU_T877(int command, stCoordinatePoint savePoint) { return SavePosToMCU_T877(customerHandle(), command, savePoint); }
std::string GetPosFromMCU_HORN(int command, stCoordinatePoint &point) { return GetPosFromMCU_HORN(customerHandle(), command, point); }
std::string GetPosFromMCU_T877(int command, stCoordinatePoint &point) { return GetPosFromMCU_T877(customerHandle(), command, point); }
std::string QueryMcuIP(std::string &ip) { return QueryMcuIP(customerHandle(), ip); }
std::string SetMcuIP(std::string ip) { return SetMcuIP(customerHandle(), ip); }
std::string SetMotorOn(BoxAxis axis) { return SetMotorOn(customerHandle(), axis); }
std::string SetMotorOff(BoxAxis axis) { return SetMotorOff(customerHandle(), axis); }
std::string MoveWithCoordinate(stCoordinatePoint targetPos) { return MoveWithCoordinate(customerHandle(), targetPos); }
std::string StartAutoMovePointModel(void) { return StartAutoMovePointModel(customerHandle()); }
std::string WriteSN(std::string serialNumber) { return WriteSN(customerHandle(), serialNumber); }
std::string ReadSN(std::string &serialNumber) { return ReadSN(customerHandle(), serialNumber); }
std::string SetAcc(BoxAxis axis, int value) { return SetAcc(customerHandle(), axis, value); }
std::string GetAcc(BoxAxis axis, int &value) { return GetAcc(customerHandle(), axis, value); }
std::string SetDec(BoxAxis axis, int value) { return SetDec(customerHandle(), axis, value); }
std::string GetDec(BoxAxis axis, int &value) { return GetDec(customerHandle(), axis, value); }
std::string SetPositiveLimit(BoxAxis axis, double value) { return SetPositiveLimit(customerHandle(), axis, value); }
std::string GetPositiveLimit(BoxAxis axis, double &value) { return GetPositiveLimit(customerHandle(), axis, value); }
std::string SetNegativeLimit(BoxAxis axis, double value) { return SetNegativeLimit(customerHandle(), axis, value); }
std::string GetNegativeLimit(BoxAxis axis, double &value) { return GetNegativeLimit(customerHandle(), axis, value); }
std::string SetBurnPort(bool burn, std::string &portName, std::string burnLogName) { return SetBurnPort(customerHandle(), burn, portName, burnLogName); }
std::string MeasureDistance(double &distance, int iLaserID) { return MeasureDistance(customerHandle(), distance, iLaserID); }
std::string SaveDefaultDistance(void) { return SaveDefaultDistance(customerHandle()); }
std::string MeasThreePoint_HORN(void) { return MeasThreePoint_HORN(customerHandle()); }
std::string MeasThreePoint_T877(void) { return MeasThreePoint_T877(customerHandle()); }
std::string GetThreePointMeas(void) { return GetThreePointMeas(customerHandle()); }
std::string SaveMeasZ_T877(void) { return SaveMeasZ_T877(customerHandle()); }
std::string ReadMeasZ_T877(void) { return ReadMeasZ_T877(customerHandle()); }
std::string GetCalOffSet(void) { return GetCalOffSet(customerHandle()); }
std::string SaveZAixZero(void) { return SaveZAixZero(customerHandle()); }
std::string ResetZAixZero(void) { return ResetZAixZero(customerHandle()); }
std::string ConfZAxisN90(void) { return ConfZAxisN90(customerHandle()); }
std::string ReadZAxisN90(void) { return ReadZAxisN90(customerHandle()); }
std::string ConfZAxis90(void) { return ConfZAxis90(customerHandle()); }
std::string ReadZAxis90(void) { return ReadZAxis90(customerHandle()); }
BoxControlErrorCode BoxControlGetLastErrorCode(void) { return BoxControlGetLastErrorCode(customerHandle()); }
const char *BoxControlGetLastError(void) { return BoxControlGetLastError(customerHandle()); }

extern "C" {

BCLHandle BCL_Create(void) { return BoxControlCreate(); }
void BCL_Destroy(BCLHandle h) { BoxControlDestroy(bridgeBox(h)); }
const char *BCL_GetVersion(void) { return bridgeResponse(GetVersion()); }
const char *BCL_ConnectMcu(BCLHandle h, const char *n, int r, int t) { return bridgeResponse(ConnectMcu(bridgeBox(h), n, r, t)); }
const char *BCL_ConnectMcuWithIP(BCLHandle h, const char *ip, unsigned int p,
    unsigned int connectTimeout, unsigned int sendTimeout, unsigned int receiveTimeout) {
    return bridgeResponse(ConnectMcuWithIP(bridgeBox(h), ip == nullptr ? "" : ip, p,
        connectTimeout, sendTimeout, receiveTimeout));
}
const char *BCL_CloseConnect(BCLHandle h) {
    BoxControl *box = bridgeBox(h);
    if (box == nullptr || box->core == nullptr) {
        return bridgeResponse(invalidHandle(box).response);
    }
    CloseConnect(box);
    return bridgeResponse("ok");
}
const char *BCL_SetSpeed(BCLHandle h, BCLAxis a, int v) { return bridgeResponse(SetSpeed(bridgeBox(h), static_cast<BoxAxis>(a), v)); }
const char *BCL_QuerySpeed(BCLHandle h, BCLAxis a, int *v) {
    if (v == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The speed output pointer is null.").response);
    return bridgeResponse(QuerySpeed(bridgeBox(h), static_cast<BoxAxis>(a), *v));
}
const char *BCL_MoveToCoordiante(BCLHandle h, BCLAxis a, double v, int absolute) { return bridgeResponse(MoveToCoordiante(bridgeBox(h), static_cast<BoxAxis>(a), v, absolute != 0)); }
const char *BCL_CylinderAction(BCLHandle h, BCLCylinderType t, BCLCylinderDirection d) { return bridgeResponse(CylinderAction(bridgeBox(h), static_cast<BoxCylinderType>(t), static_cast<BoxCylinderDirection>(d))); }
const char *BCL_GetSensorStateus(BCLHandle h, BCLSensor s, BCLSensorStatus *out) {
    if (out == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The sensor status output pointer is null.").response);
    BoxSensorStatus status = InitLevel;
    std::string result = GetSensorStateus(bridgeBox(h), static_cast<BoxSensor>(s), status);
    if (result == "ok") *out = static_cast<BCLSensorStatus>(status);
    return bridgeResponse(result);
}
const char *BCL_GoHome(BCLHandle h, int t) { return bridgeResponse(GoHome(bridgeBox(h), t)); }
const char *BCL_FixtureReset(BCLHandle h, int t) { return bridgeResponse(FixtureReset(bridgeBox(h), t)); }
const char *BCL_RFBoxControl(BCLHandle h, BCLRFBoxControl a) { return bridgeResponse(RFBoxControl(bridgeBox(h), static_cast<BoxRFBoxControl>(a))); }
const char *BCL_GetAngle(BCLHandle h, double x, double *y) {
    double yValue = 0.0;
    std::string result = GetAngle(bridgeBox(h), x, yValue);
    if (y != nullptr && result == "ok") *y = yValue;
    return bridgeResponse(result);
}
const char *BCL_GetUAngle(BCLHandle h) { return bridgeResponse(GetAngle(bridgeBox(h))); }
const char *BCL_SetMachine0Degree(BCLHandle h, int relative) { return bridgeResponse(SetMachine0Degree(bridgeBox(h), relative != 0)); }
const char *BCL_CameraCalibration(BCLHandle h, int position, int timeout) {
    return bridgeResponse(CameraCalibration(bridgeBox(h), static_cast<CalPosition>(position), timeout));
}
const char *BCL_LaserCalibration(BCLHandle h, BCLCalModel model) {
    return bridgeResponse(LaserCalibration(bridgeBox(h), static_cast<CalModel>(model)));
}
const char *BCL_CalResult(BCLHandle h,
    double *calibrationValue1, double *calibrationValue2, double *calibrationValue3) {
    if (calibrationValue1 == nullptr || calibrationValue2 == nullptr || calibrationValue3 == nullptr) {
        return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed,
            "A calibration output pointer is null.").response);
    }
    return bridgeResponse(CalResult(bridgeBox(h),
        *calibrationValue1, *calibrationValue2, *calibrationValue3));
}
const char *BCL_GetAxisPosition(BCLHandle h, BCLAxis a, double *p) {
    if (p == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The position output pointer is null.").response);
    return bridgeResponse(GetAxisPosition(bridgeBox(h), static_cast<BoxAxis>(a), *p));
}
const char *BCL_GetAllAxisPosition(BCLHandle h) { return bridgeResponse(GetAllAxisPosition(bridgeBox(h))); }
const char *BCL_EmergencyStop(BCLHandle h) { return bridgeResponse(EmergencyStop(bridgeBox(h))); }
const char *BCL_CheckDoorStatus(BCLHandle h, BCLRFBoxControl *out) {
    if (out == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The doorStatus output pointer is null.").response);
    BoxRFBoxControl value = DoorIsOpen;
    std::string result = CheckDoorStatus(bridgeBox(h), value);
    if (result == "ok") *out = static_cast<BCLRFBoxControl>(value);
    return bridgeResponse(result);
}
const char *BCL_InitialTest_SaveHORN(BCLHandle h) { return bridgeResponse(InitialTest_SaveHORN(bridgeBox(h))); }
const char *BCL_InitialTest_ReadHORN(BCLHandle h, BCLCoordinatePoint *out) {
    if (out == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The point output pointer is null.").response);
    stCoordinatePoint value = {0.0, 0.0, 0.0, 0.0};
    std::string result = InitialTest_ReadHORN(bridgeBox(h), value);
    if (result == "ok") *out = {value.dXPos, value.dYPos, value.dZPos, value.dUPos};
    return bridgeResponse(result);
}
const char *BCL_InitialTest_HORN(BCLHandle h) { return bridgeResponse(InitialTest_HORN(bridgeBox(h))); }
const char *BCL_InitialTest_SaveT877(BCLHandle h) { return bridgeResponse(InitialTest_SaveT877(bridgeBox(h))); }
const char *BCL_InitialTest_ReadT877(BCLHandle h, BCLCoordinatePoint *out) {
    if (out == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The point output pointer is null.").response);
    stCoordinatePoint value = {0.0, 0.0, 0.0, 0.0};
    std::string result = InitialTest_ReadT877(bridgeBox(h), value);
    if (result == "ok") *out = {value.dXPos, value.dYPos, value.dZPos, value.dUPos};
    return bridgeResponse(result);
}
const char *BCL_InitialTest_T877(BCLHandle h) { return bridgeResponse(InitialTest_T877(bridgeBox(h))); }
const char *BCL_MoveTestPoint_HORN(BCLHandle h, BCLPointName_HORN p, double distance) {
    return bridgeResponse(MoveTestPoint_HORN(bridgeBox(h), static_cast<PointName_HORN>(p), distance));
}
const char *BCL_MoveTestPoint_T877(BCLHandle h, BCLPointName_T877 p, double distance) {
    return bridgeResponse(MoveTestPoint_T877(bridgeBox(h), static_cast<PointName_T877>(p), distance));
}
const char *BCL_FinishTest(BCLHandle h) { return bridgeResponse(FinishTest(bridgeBox(h))); }
const char *BCL_CheckUniformly(BCLHandle h, double e) { return bridgeResponse(CheckUniformly(bridgeBox(h), e)); }
const char *BCL_SaveStartPosToConfig(BCLHandle h) { return bridgeResponse(SaveStartPosToConfig(bridgeBox(h))); }
const char *BCL_GetStartPosToConfig(BCLHandle h, BCLCoordinatePoint *out) {
    if (out == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The point output pointer is null.").response);
    stCoordinatePoint value = {0.0, 0.0, 0.0, 0.0};
    std::string result = GetStartPosToConfig(bridgeBox(h), value);
    if (result == "ok") *out = {value.dXPos, value.dYPos, value.dZPos, value.dUPos};
    return bridgeResponse(result);
}
const char *BCL_SavePosToMCU_T877(BCLHandle h, int c, BCLCoordinatePoint p) {
    stCoordinatePoint value = {p.dXPos, p.dYPos, p.dZPos, p.dUPos};
    return bridgeResponse(SavePosToMCU_T877(bridgeBox(h), c, value));
}
const char *BCL_SavePosToMCU_HORN(BCLHandle h, int c, BCLCoordinatePoint p) {
    stCoordinatePoint value = {p.dXPos, p.dYPos, p.dZPos, p.dUPos};
    return bridgeResponse(SavePosToMCU_HORN(bridgeBox(h), c, value));
}
const char *BCL_GetPosFromMCU_T877(BCLHandle h, int c, BCLCoordinatePoint *out) {
    if (out == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The point output pointer is null.").response);
    stCoordinatePoint value = {0.0, 0.0, 0.0, 0.0};
    std::string result = GetPosFromMCU_T877(bridgeBox(h), c, value);
    if (result == "ok") *out = {value.dXPos, value.dYPos, value.dZPos, value.dUPos};
    return bridgeResponse(result);
}
const char *BCL_GetPosFromMCU_HORN(BCLHandle h, int c, BCLCoordinatePoint *out) {
    if (out == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The point output pointer is null.").response);
    stCoordinatePoint value = {0.0, 0.0, 0.0, 0.0};
    std::string result = GetPosFromMCU_HORN(bridgeBox(h), c, value);
    if (result == "ok") *out = {value.dXPos, value.dYPos, value.dZPos, value.dUPos};
    return bridgeResponse(result);
}
const char *BCL_QueryMcuIP(BCLHandle h, char *ip, size_t n) {
    std::string value;
    std::string result = QueryMcuIP(bridgeBox(h), value);
    if (ip != nullptr && n > 0) std::snprintf(ip, n, "%s", value.c_str());
    return bridgeResponse(result);
}
const char *BCL_SetMcuIP(BCLHandle h, const char *ip) { return bridgeResponse(SetMcuIP(bridgeBox(h), ip == nullptr ? "" : ip)); }
const char *BCL_SetMotorOn(BCLHandle h, BCLAxis a) { return bridgeResponse(SetMotorOn(bridgeBox(h), static_cast<BoxAxis>(a))); }
const char *BCL_SetMotorOff(BCLHandle h, BCLAxis a) { return bridgeResponse(SetMotorOff(bridgeBox(h), static_cast<BoxAxis>(a))); }
const char *BCL_MoveWithCoordinate(BCLHandle h, BCLCoordinatePoint p) {
    return bridgeResponse(MoveWithCoordinate(bridgeBox(h), {p.dXPos, p.dYPos, p.dZPos, p.dUPos}));
}
const char *BCL_StartAutoMovePointModel(BCLHandle h) { return bridgeResponse(StartAutoMovePointModel(bridgeBox(h))); }
const char *BCL_WriteSN(BCLHandle h, const char *s) { return bridgeResponse(WriteSN(bridgeBox(h), s == nullptr ? "" : s)); }
const char *BCL_ReadSN(BCLHandle h, char *s, size_t n) {
    std::string value;
    std::string result = ReadSN(bridgeBox(h), value);
    if (s != nullptr && n > 0) std::snprintf(s, n, "%s", value.c_str());
    return bridgeResponse(result);
}
const char *BCL_SetAcc(BCLHandle h, BCLAxis a, int v) { return bridgeResponse(SetAcc(bridgeBox(h), static_cast<BoxAxis>(a), v)); }
const char *BCL_GetAcc(BCLHandle h, BCLAxis a, int *v) {
    int value = 0;
    std::string result = GetAcc(bridgeBox(h), static_cast<BoxAxis>(a), value);
    if (v != nullptr && result == "ok") *v = value;
    return bridgeResponse(result);
}
const char *BCL_SetDec(BCLHandle h, BCLAxis a, int v) { return bridgeResponse(SetDec(bridgeBox(h), static_cast<BoxAxis>(a), v)); }
const char *BCL_GetDec(BCLHandle h, BCLAxis a, int *v) {
    int value = 0;
    std::string result = GetDec(bridgeBox(h), static_cast<BoxAxis>(a), value);
    if (v != nullptr && result == "ok") *v = value;
    return bridgeResponse(result);
}
const char *BCL_SetPositiveLimit(BCLHandle h, BCLAxis a, double v) { return bridgeResponse(SetPositiveLimit(bridgeBox(h), static_cast<BoxAxis>(a), v)); }
const char *BCL_GetPositiveLimit(BCLHandle h, BCLAxis a, double *v) {
    double value = 0.0;
    std::string result = GetPositiveLimit(bridgeBox(h), static_cast<BoxAxis>(a), value);
    if (v != nullptr && result == "ok") *v = value;
    return bridgeResponse(result);
}
const char *BCL_SetNegativeLimit(BCLHandle h, BCLAxis a, double v) { return bridgeResponse(SetNegativeLimit(bridgeBox(h), static_cast<BoxAxis>(a), v)); }
const char *BCL_GetNegativeLimit(BCLHandle h, BCLAxis a, double *v) {
    double value = 0.0;
    std::string result = GetNegativeLimit(bridgeBox(h), static_cast<BoxAxis>(a), value);
    if (v != nullptr && result == "ok") *v = value;
    return bridgeResponse(result);
}
const char *BCL_SetBurnPort(BCLHandle h, int b, const char *p, const char *l) {
    std::string portName = p == nullptr ? "" : p;
    return bridgeResponse(SetBurnPort(bridgeBox(h), b != 0, portName, l == nullptr ? "" : l));
}
const char *BCL_MeasureDistance(BCLHandle h, double *d, int laserID) {
    if (d == nullptr) return bridgeResponse(setLastError(bridgeBox(h), BoxControlErrorOperationFailed, "The distance output pointer is null.").response);
    return bridgeResponse(MeasureDistance(bridgeBox(h), *d, laserID));
}
// 문자열 조회 API는 C 호출자에게도 검증된 BOX 값을 그대로 전달합니다.
const char *BCL_SaveDefaultDistance(BCLHandle h) { return bridgeResponse(SaveDefaultDistance(bridgeBox(h))); }
const char *BCL_MeasThreePoint_HORN(BCLHandle h) { return bridgeResponse(MeasThreePoint_HORN(bridgeBox(h))); }
const char *BCL_MeasThreePoint_T877(BCLHandle h) { return bridgeResponse(MeasThreePoint_T877(bridgeBox(h))); }
const char *BCL_GetThreePointMeas(BCLHandle h) { return bridgeResponse(GetThreePointMeas(bridgeBox(h))); }
const char *BCL_SaveMeasZ_T877(BCLHandle h) { return bridgeResponse(SaveMeasZ_T877(bridgeBox(h))); }
const char *BCL_ReadMeasZ_T877(BCLHandle h) { return bridgeResponse(ReadMeasZ_T877(bridgeBox(h))); }
const char *BCL_GetCalOffSet(BCLHandle h) { return bridgeResponse(GetCalOffSet(bridgeBox(h))); }
const char *BCL_SaveZAixZero(BCLHandle h) { return bridgeResponse(SaveZAixZero(bridgeBox(h))); }
const char *BCL_ResetZAixZero(BCLHandle h) { return bridgeResponse(ResetZAixZero(bridgeBox(h))); }
const char *BCL_ConfZAxisN90(BCLHandle h) { return bridgeResponse(ConfZAxisN90(bridgeBox(h))); }
const char *BCL_ReadZAxisN90(BCLHandle h) { return bridgeResponse(ReadZAxisN90(bridgeBox(h))); }
const char *BCL_ConfZAxis90(BCLHandle h) { return bridgeResponse(ConfZAxis90(bridgeBox(h))); }
const char *BCL_ReadZAxis90(BCLHandle h) { return bridgeResponse(ReadZAxis90(bridgeBox(h))); }
BCLControlErrorCode BCL_GetLastErrorCode(BCLHandle h) { return static_cast<BCLControlErrorCode>(BoxControlGetLastErrorCode(bridgeBox(h))); }
const char *BCL_GetLastError(BCLHandle h) { return BoxControlGetLastError(bridgeBox(h)); }

} // extern "C"
