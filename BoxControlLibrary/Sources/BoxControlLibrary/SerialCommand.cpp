#include "SerialCommand.h"

#include <iomanip>
#include <sstream>

std::string SerialCommand::Model() {
    return "MODEL?";
}

std::string SerialCommand::SetMotorSpeed(int motor, long speed) {
    if (!IsMotorNumberValid(motor)) {
        return "";
    }

    std::ostringstream command;
    command << "CONF:MOTOR" << motor << ":SPD " << speed;
    return command.str();
}

std::string SerialCommand::ReadMotorSpeed(int motor) {
    if (!IsMotorNumberValid(motor)) {
        return "";
    }

    std::ostringstream command;
    command << "READ:MOTOR" << motor << ":SPD";
    return command.str();
}

std::string SerialCommand::MoveMotor(int motor, double position) {
    return MoveMotor(motor, FormatNumber(position));
}

std::string SerialCommand::MoveMotor(int motor, const std::string &position) {
    const std::string normalizedPosition = TrimValue(position);
    if (!IsMotorNumberValid(motor) || normalizedPosition.empty()) {
        return "";
    }

    std::ostringstream command;
    command << "MOVE:MOTOR" << motor << " " << normalizedPosition;
    return command.str();
}

std::string SerialCommand::MoveAll(double x, double y, double z, double u) {
    return MoveAll(FormatNumber(x), FormatNumber(y), FormatNumber(z), FormatNumber(u));
}

std::string SerialCommand::MoveAll(
    const std::string &x,
    const std::string &y,
    const std::string &z,
    const std::string &u
) {
    const std::string normalizedX = TrimValue(x);
    const std::string normalizedY = TrimValue(y);
    const std::string normalizedZ = TrimValue(z);
    const std::string normalizedU = TrimValue(u);
    if (normalizedX.empty() || normalizedY.empty() || normalizedZ.empty() || normalizedU.empty()) {
        return "";
    }
    return "MOVE:ALL " + normalizedX + "," + normalizedY + "," + normalizedZ + "," + normalizedU;
}

std::string SerialCommand::OpenDoor() {
    return "OPEN";
}

std::string SerialCommand::CloseDoor() {
    return "CLOSE";
}

std::string SerialCommand::PlugIn() {
    return "PLUG IN";
}

std::string SerialCommand::PlugOut() {
    return "PLUG OUT";
}

std::string SerialCommand::ReadPlug() {
    return "READ:PLUG";
}

std::string SerialCommand::ReadStatus() {
    return "READ:STATUS";
}

std::string SerialCommand::Homing() {
    return "MOVE:HOME";
}

std::string SerialCommand::Reset() {
    return "MOVE:RST";
}

std::string SerialCommand::ReadPosition(const std::string &axis) {
    if (!IsAxisValid(axis)) {
        return "";
    }
    return "READ:POS " + axis;
}

std::string SerialCommand::ReadAllPositions() {
    return "READ:POS:ALL";
}

// 최신 BOX 명령표는 모델 이름을 INIT 앞에 둡니다.
std::string SerialCommand::SaveInitHorn() { return "SAVE:HORN:INIT"; }
std::string SerialCommand::ReadInitHorn() { return "READ:HORN:INIT"; }
std::string SerialCommand::MoveInitHorn() { return "MOVE:HORN:INIT"; }
std::string SerialCommand::SaveInitT877() { return "SAVE:T877:INIT"; }
std::string SerialCommand::ReadInitT877() { return "READ:T877:INIT"; }
std::string SerialCommand::MoveInitT877() { return "MOVE:T877:INIT"; }

std::string SerialCommand::MoveTestT877(int testPosition) {
    if (!IsT877TestPositionValid(testPosition)) return "";
    return "MOVE:T877:TEST " + std::to_string(testPosition);
}

std::string SerialCommand::MoveTestHorn(int testPosition) {
    if (!IsHornTestPositionValid(testPosition)) return "";
    return "MOVE:HORN:TEST " + std::to_string(testPosition);
}

std::string SerialCommand::FinishTest() {
    return "FINISH:TEST";
}

std::string SerialCommand::SaveTestT877(int testPosition, double x, double y, double z, double u) {
    if (!IsT877TestPositionValid(testPosition)) return "";
    return "SAVE:T877:TEST " + std::to_string(testPosition) + " " +
        FormatNumber(x) + "," + FormatNumber(y) + "," + FormatNumber(z) + "," + FormatNumber(u);
}

std::string SerialCommand::SaveTestHorn(int testPosition, double x, double y, double z, double u) {
    if (!IsHornTestPositionValid(testPosition)) return "";
    return "SAVE:HORN:TEST " + std::to_string(testPosition) + " " +
        FormatNumber(x) + "," + FormatNumber(y) + "," + FormatNumber(z) + "," + FormatNumber(u);
}

std::string SerialCommand::ReadTestT877(int testPosition) {
    if (!IsT877TestPositionValid(testPosition)) return "";
    return "READ:T877:TEST " + std::to_string(testPosition);
}

std::string SerialCommand::ReadTestHorn(int testPosition) {
    if (!IsHornTestPositionValid(testPosition)) return "";
    return "READ:HORN:TEST " + std::to_string(testPosition);
}

std::string SerialCommand::SaveCalibrationPosition() {
    return "SAVE:CAL:POS";
}

std::string SerialCommand::CalibrateHorn() { return "CAL:HORN"; }
std::string SerialCommand::CalibrateT877() { return "CAL:T877"; }
std::string SerialCommand::CalibrationResult() { return "CAL:RESULT"; }

std::string SerialCommand::ReadLaser() {
    return "READ:LASOR";
}

// 장비 명령표에 없는 인자는 공개 API에서만 호환용으로 보존합니다.
std::string SerialCommand::ReadAngle() { return "READ:ANGLE"; }
std::string SerialCommand::EmergencyStop() { return "STOP"; }
std::string SerialCommand::MeasureHorn() { return "MEASURE:HORN"; }
std::string SerialCommand::MeasureT877() { return "MEASURE:T877"; }
std::string SerialCommand::MeasureResult() { return "MEASURE:RESULT"; }
std::string SerialCommand::SaveMeasureZT877() { return "SAVE:T877:MEASURE"; }
std::string SerialCommand::ReadMeasureZT877() { return "READ:T877:MEAASURE"; }
std::string SerialCommand::SaveDefaultDistance() { return "SAVE:DEFAULT:DIS"; }
std::string SerialCommand::ReadCalibrationPosition() { return "READ:CAL:POS"; }
std::string SerialCommand::LaserCalibration() { return "LASERCALIBRATION"; }
std::string SerialCommand::ReadOffset() { return "READ:OFFSET"; }
std::string SerialCommand::SaveZero() { return "SAVE:ZERO"; }
std::string SerialCommand::ResetZero() { return "ZERO:RESET"; }
std::string SerialCommand::ConfigureZN90() { return "CONF:Z:N90"; }
std::string SerialCommand::ReadZN90() { return "READ:Z:N90"; }
std::string SerialCommand::ConfigureZ90() { return "CONF:Z:90"; }
std::string SerialCommand::ReadZ90() { return "READ:Z:90"; }

bool SerialCommand::IsMotorNumberValid(int motor) {
    return motor >= 1 && motor <= 4;
}

bool SerialCommand::IsHornTestPositionValid(int testPosition) {
    return testPosition >= 0 && testPosition <= 4;
}

bool SerialCommand::IsT877TestPositionValid(int testPosition) {
    return testPosition >= 0 && testPosition <= 6;
}

bool SerialCommand::IsAxisValid(const std::string &axis) {
    return axis == "X" || axis == "Y" || axis == "Z" || axis == "U";
}

std::string SerialCommand::FormatNumber(double value) {
    std::ostringstream stream;
    stream << std::setprecision(15) << value;
    return stream.str();
}

std::string SerialCommand::TrimValue(const std::string &value) {
    const size_t start = value.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) {
        return "";
    }
    const size_t end = value.find_last_not_of(" \t\r\n");
    return value.substr(start, end - start + 1);
}
