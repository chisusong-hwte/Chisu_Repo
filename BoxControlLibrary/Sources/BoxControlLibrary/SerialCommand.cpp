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

std::string SerialCommand::SaveInitHorn() { return "SAVE:INIT:HORN"; }
std::string SerialCommand::ReadInitHorn() { return "READ:INIT:HORN"; }
std::string SerialCommand::MoveInitHorn() { return "MOVE:INIT:HORN"; }
std::string SerialCommand::SaveInitT877() { return "SAVE:INIT:T877"; }
std::string SerialCommand::ReadInitT877() { return "READ:INIT:T877"; }
std::string SerialCommand::MoveInitT877() { return "MOVE:INIT:T877"; }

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
