#ifndef SERIAL_COMMAND_H
#define SERIAL_COMMAND_H

#include <string>

// BOX firmware serial command mapping.
//
// This type only builds command strings. Sending and response parsing remain in
// BoxCore/SerialPort. Invalid motor/test-position/axis values return an empty
// string so they cannot be sent accidentally.
class SerialCommand {
public:
    static std::string Model();

    static std::string SetMotorSpeed(int motor, long speed);
    static std::string ReadMotorSpeed(int motor);
    static std::string MoveMotor(int motor, double position);
    static std::string MoveMotor(int motor, const std::string &position);
    static std::string MoveAll(double x, double y, double z, double u);
    static std::string MoveAll(
        const std::string &x,
        const std::string &y,
        const std::string &z,
        const std::string &u
    );

    static std::string OpenDoor();
    static std::string CloseDoor();
    static std::string PlugIn();
    static std::string PlugOut();
    static std::string ReadPlug();
    static std::string ReadStatus();
    static std::string Homing();
    static std::string Reset();

    static std::string ReadPosition(const std::string &axis);
    static std::string ReadAllPositions();

    static std::string SaveInitHorn();
    static std::string ReadInitHorn();
    static std::string MoveInitHorn();
    static std::string SaveInitT877();
    static std::string ReadInitT877();
    static std::string MoveInitT877();
    static std::string MoveTestT877(int testPosition);
    static std::string MoveTestHorn(int testPosition);
    static std::string FinishTest();
    static std::string SaveTestT877(int testPosition, double x, double y, double z, double u);
    static std::string SaveTestHorn(int testPosition, double x, double y, double z, double u);
    static std::string ReadTestT877(int testPosition);
    static std::string ReadTestHorn(int testPosition);

    static std::string SaveCalibrationPosition();
    static std::string CalibrateHorn();
    static std::string CalibrateT877();
    static std::string CalibrationResult();
    static std::string ReadLaser();
    static std::string ReadAngle();
    static std::string EmergencyStop();
    static std::string MeasureHorn();
    static std::string MeasureT877();
    static std::string MeasureResult();
    static std::string SaveMeasureZT877();
    static std::string ReadMeasureZT877();
    static std::string SaveDefaultDistance();
    static std::string ReadCalibrationPosition();
    static std::string LaserCalibration();
    static std::string ReadOffset();
    static std::string SaveZero();
    static std::string ResetZero();
    static std::string ConfigureZN90();
    static std::string ReadZN90();
    static std::string ConfigureZ90();
    static std::string ReadZ90();

private:
    static bool IsMotorNumberValid(int motor);
    static bool IsHornTestPositionValid(int testPosition);
    static bool IsT877TestPositionValid(int testPosition);
    static bool IsAxisValid(const std::string &axis);
    static std::string FormatNumber(double value);
    static std::string TrimValue(const std::string &value);
};

#endif /* SERIAL_COMMAND_H */
