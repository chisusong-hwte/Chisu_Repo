#include "BoxControlLibrary.h"

#include <cstdlib>
#include <cstring>
#include <glob.h>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {

// Serial connection settings used by the CLI.
// The sample uses a fixed 15-second timeout for every API timeout argument.
const int kSampleTimeoutMs = 15000; // 15 seconds

struct Config {
    std::string port;
    int baudRate;
};

// Displays a prompt and returns one line of user input.
std::string readLine(const std::string &prompt) {
    std::cout << prompt;
    std::string value;
    std::getline(std::cin, value);
    return value;
}
 
// Reads an integer and returns defaultValue when the input is empty.
int readInt(const std::string &prompt, int defaultValue) {
    std::string value = readLine(prompt);
    if (value.empty()) {
        return defaultValue;
    }
    return static_cast<int>(std::strtol(value.c_str(), 0, 10));
}

// Reads a floating-point value for menus such as coordinate input.
double readDouble(const std::string &prompt, double defaultValue) {
    std::string value = readLine(prompt);
    if (value.empty()) {
        return defaultValue;
    }
    return std::strtod(value.c_str(), 0);
}

// Reads an X, Y, Z, U coordinate point from the user.
stCoordinatePoint readCoordinatePoint() {
    stCoordinatePoint point = {};
    point.dXPos = readDouble("X: ", 0.0);
    point.dYPos = readDouble("Y: ", 0.0);
    point.dZPos = readDouble("Z: ", 0.0);
    point.dUPos = readDouble("U: ", 0.0);
    return point;
}

// Prompts for the axis used by movement and speed operations.
// Maps the selected number to the public BoxAxis enum.
BoxAxis readAxis() {
    std::cout << "\nAxis\n";
    std::cout << "  0. X_AXIS\n";
    std::cout << "  1. Y_AXIS\n";
    std::cout << "  2. U_AXIS\n";
    std::cout << "  3. Z_AXIS\n";
    int value = readInt("Select axis [0]: ", 0);
    switch (value) {
        case 1: return Y_AXIS;
        case 2: return U_AXIS;
        case 3: return Z_AXIS;
        case 0:
        default: return X_AXIS;
    }
}

// Converts a BoxRFBoxControl value to display text.
const char *doorStatusName(BoxRFBoxControl status) {
    switch (status) {
        case OpenDoor: return "OpenDoor";
        case CloseDoor: return "CloseDoor";
        case DoorIsOpen: return "DoorIsOpen";
        case DoorIsClose: return "DoorIsClose";
        case DoorIsInit: return "DoorIsInit";
    }
    return "UNKNOWN";
}

// Converts the plug sensor status returned through the output reference.
const char *plugSensorStatusName(BoxSensorStatus status) {
    switch (status) {
        case HighLevel: return "HighLevel (IN)";
        case LowLevel: return "LowLevel (OUT)";
        case InitLevel: return "InitLevel";
    }
    return "UNKNOWN";
}

// Prompts for the plug cylinder direction.
// PlugIn maps to PLUG IN and PlugOut maps to PLUG OUT.
BoxCylinderDirection readCylinderDirection() {
    std::cout << "\nCylinder direction\n";
    std::cout << "  1. PLUG IN\n";
    std::cout << "  2. PLUG OUT\n";

    int value = readInt("Select direction [1]: ", 1);

    switch (value)
    {
        case 2:
            return PlugOut;

        case 1:
        default:
            return PlugIn;
    }
}

// Prompts for the calibration model used by CAL:HORN and CAL:T877.
CalModel readCalModel() {
    std::cout << "\nCalibration model\n";
    std::cout << "  0. HORN\n";
    std::cout << "  1. T877\n";
    return readInt("Select model [0]: ", 0) == 1 ? T877 : HORN;
}

// Prints success and failure results consistently.
void printResult(const std::string &result) {
    if (result == "ok") {
        std::cout << "OK\n";
        return;
    }
    std::cout << "FAILED [code=" << BoxControlGetLastErrorCode() << "] ";
    std::cout << result << "\n";
}

// Prints the current CLI settings and connection state.
void printConfig(const Config &config, bool connected) {
    std::cout << "\nConfig\n";
    std::cout << "  Port      : " << config.port << "\n";
    std::cout << "  Baud rate : " << config.baudRate << "\n";
    std::cout << "  Timeout   : " << kSampleTimeoutMs << " ms (fixed)\n";
    std::cout << "  Connected : " << (connected ? "YES" : "NO") << "\n";
}

// Lists macOS serial device files matching /dev/cu.* and /dev/tty.*.
void listSerialPorts() {
    const char *patterns[] = {
        "/dev/cu.*",
        "/dev/tty.*"
    };

    std::vector<std::string> ports;
    for (size_t i = 0; i < sizeof(patterns) / sizeof(patterns[0]); ++i) {
        glob_t matches;
        std::memset(&matches, 0, sizeof(matches));
        if (glob(patterns[i], 0, 0, &matches) == 0) {
            for (size_t j = 0; j < matches.gl_pathc; ++j) {
                ports.push_back(matches.gl_pathv[j]);
            }
        }
        globfree(&matches);
    }

    std::cout << "\nSerial ports\n";
    if (ports.empty()) {
        std::cout << "  No /dev/cu.* or /dev/tty.* ports found.\n";
        return;
    }

    for (size_t i = 0; i < ports.size(); ++i) {
        std::cout << "  " << ports[i] << "\n";
    }
}

// Displays the testable APIs. Each number maps to a call in the main switch.
void printMenu(const Config &config, bool connected) {
    std::cout << "\n========================================\n";
    std::cout << "BoxControl CLI Test\n";
    std::cout << "Port=" << config.port << " Baud=" << config.baudRate << " Connected=" << (connected ? "YES" : "NO") << "\n";
    std::cout << "----------------------------------------\n";
    std::cout << "  1. [Utility] Show config\n";
    std::cout << "  2. [Utility] Set serial port\n";
    std::cout << "  3. [Utility] Set baud rate\n";
    std::cout << "  4. [Utility] List serial ports\n";
    std::cout << "  5. GetVersion\n";
    std::cout << "  6. ConnectMcu\n";
    std::cout << "  7. ConnectMcuWithIP [EMPTY]\n";
    std::cout << "  8. CloseConnect\n";
    std::cout << "  9. SetSpeed\n";
    std::cout << " 10. QuerySpeed\n";
    std::cout << " 11. MoveToCoordiante\n";
    std::cout << " 12. CylinderAction\n";
    std::cout << " 13. GetSensorStateus\n";
    std::cout << " 14. GoHome\n";
    std::cout << " 15. FixtureReset\n";
    std::cout << " 16. RFBoxControl\n";
    std::cout << " 17. GetAngle [EMPTY]\n";
    std::cout << " 18. SetMachine0Degree [EMPTY]\n";
    std::cout << " 19. LaserCalibration\n";
    std::cout << " 20. CalResult\n";
    std::cout << " 21. GetAxisPosition\n";
    std::cout << " 22. CheckDoorStatus\n";
    std::cout << " 23. InitialTest_SaveHORN\n";
    std::cout << " 24. InitialTest_ReadHORN\n";
    std::cout << " 25. InitialTest_HORN\n";
    std::cout << " 26. InitialTest_SaveT877\n";
    std::cout << " 27. InitialTest_ReadT877\n";
    std::cout << " 28. InitialTest_T877\n";
    std::cout << " 29. MoveTestPoint_HORN\n";
    std::cout << " 30. MoveTestPoint_T877\n";
    std::cout << " 31. FinishTest\n";
    std::cout << " 32. CheckUniformly [EMPTY]\n";
    std::cout << " 33. SaveStartPosToConfig [EMPTY]\n";
    std::cout << " 34. GetStartPosToConfig [EMPTY]\n";
    std::cout << " 35. SavePosToMCU_HORN\n";
    std::cout << " 36. SavePosToMCU_T877\n";
    std::cout << " 37. GetPosFromMCU_HORN\n";
    std::cout << " 38. GetPosFromMCU_T877\n";
    std::cout << " 39. QueryMcuIP [EMPTY]\n";
    std::cout << " 40. SetMcuIP [EMPTY]\n";
    std::cout << " 41. SetMotorOn [EMPTY]\n";
    std::cout << " 42. SetMotorOff [EMPTY]\n";
    std::cout << " 43. MoveWithCoordinate\n";
    std::cout << " 44. StartAutoMovePointModel [EMPTY]\n";
    std::cout << " 45. WriteSN [EMPTY]\n";
    std::cout << " 46. ReadSN [EMPTY]\n";
    std::cout << " 47. SetAcc [EMPTY]\n";
    std::cout << " 48. GetAcc [EMPTY]\n";
    std::cout << " 49. SetDec [EMPTY]\n";
    std::cout << " 50. GetDec [EMPTY]\n";
    std::cout << " 51. SetPositiveLimit [EMPTY]\n";
    std::cout << " 52. GetPositiveLimit [EMPTY]\n";
    std::cout << " 53. SetNegativeLimit [EMPTY]\n";
    std::cout << " 54. GetNegativeLimit [EMPTY]\n";
    std::cout << " 55. SetBurnPort [EMPTY]\n";
    std::cout << " 56. MeasureDistance\n";
    std::cout << " 57. BoxControlGetLastErrorCode\n";
    std::cout << " 58. BoxControlGetLastError\n";
    std::cout << "  0. Quit\n";
}

} // namespace

int main() {
    // Default connection settings. Use menu item 2 when the device port differs.
    Config config;
    config.port = "/dev/cu.usbserial-FTCFD12C";
    config.baudRate = 9600;

    bool connected = false;
    bool running = true;

    while (running) {
        // Displays the menu and reads the selected number.
        printMenu(config, connected);
        int choice = readInt("Select: ", -1);
        std::cout << "\n";

        switch (choice) {
            case 1:
                // Displays the port, baud rate, fixed timeout, and connection state.
                printConfig(config, connected);
                break;

            case 2: {
                // Changes the serial port path, for example /dev/cu.usbserial-XXXX.
                std::string port = readLine("Serial port [" + config.port + "]: ");
                if (!port.empty()) {
                    config.port = port;
                }
                break;
            }

            case 3:
                // Changes the serial baud rate.
                config.baudRate = readInt("Baud rate [9600]: ", config.baudRate);
                break;

            case 4:
                // Lists serial ports visible on this Mac.
                listSerialPorts();
                break;

            case 5: {
                std::string model = GetVersion();
                if (BoxControlGetLastErrorCode() == BoxControlErrorNone) std::cout << "Model: " << model << "\n";
                else printResult(model);
                break;
            }
            case 6:
                printResult(ConnectMcu(config.port.c_str(), config.baudRate, kSampleTimeoutMs));
                connected = BoxControlGetLastErrorCode() == BoxControlErrorNone;
                break;
            case 7:
                printResult(ConnectMcuWithIP("", 0,
                    kSampleTimeoutMs, kSampleTimeoutMs, kSampleTimeoutMs));
                break;
            case 8:
                CloseConnect();
                connected = false;
                std::cout << "OK\n";
                break;
            case 9: {
                BoxAxis axis = readAxis();
                int speed = readInt("Speed: ", 5);
                printResult(SetSpeed(axis, speed));
                break;
            }
            case 10: {
                BoxAxis axis = readAxis();
                int speed = 0;
                std::string result = QuerySpeed(axis, speed);
                printResult(result);
                if (result == "ok") std::cout << "Speed: " << speed << "\n";
                break;
            }
            case 11: {
                BoxAxis axis = readAxis();
                double value = readDouble("Target coordinate: ", 0.0);
                printResult(MoveToCoordiante(axis, value));
                break;
            }
            case 12:
                printResult(CylinderAction(E75Module, readCylinderDirection()));
                break;
            case 13: {
                BoxSensorStatus status = InitLevel;
                std::string result = GetSensorStateus(E75ModulePlugInSensor, status);
                printResult(result);
                if (result == "ok") std::cout << "Sensor status: " << plugSensorStatusName(status) << "\n";
                break;
            }
            case 14: {
                printResult(GoHome(kSampleTimeoutMs));
                break;
            }
            case 15:
                printResult(FixtureReset(kSampleTimeoutMs));
                break;
            case 16: {
                int action = readInt("Action (0=OpenDoor, 1=CloseDoor): ", 0);
                printResult(RFBoxControl(action == 1 ? CloseDoor : OpenDoor));
                break;
            }
            case 17: {
                double xDegree = 0.0;
                double yDegree = 0.0;
                printResult(GetAngle(xDegree, yDegree));
                break;
            }
            case 18:
                printResult(SetMachine0Degree());
                break;
            case 19: {
                CalModel model = readCalModel();
                std::cout << "Command: " << (model == T877 ? "CAL:T877" : "CAL:HORN") << "\r\n";
                printResult(LaserCalibration(model));
                break;
            }
            case 20: {
                double calibrationValue1 = 0.0;
                double calibrationValue2 = 0.0;
                double calibrationValue3 = 0.0;
                std::cout << "Command: CAL:RESULT\r\n";
                std::string result = CalResult(
                    calibrationValue1, calibrationValue2, calibrationValue3);
                if (result == "ok") {
                    std::cout << "OK, " << calibrationValue1 << ","
                              << calibrationValue2 << "," << calibrationValue3 << "\n";
                } else {
                    printResult(result);
                }
                break;
            }
            case 21: {
                BoxAxis axis = readAxis();
                double position = 0.0;
                std::string result = GetAxisPosition(axis, position);
                printResult(result);
                if (result == "ok") std::cout << "Position: " << position << "\n";
                break;
            }
            case 22: {
                BoxRFBoxControl status = DoorIsOpen;
                std::string result = CheckDoorStatus(status);
                printResult(result);
                if (result == "ok") std::cout << "Door status: " << doorStatusName(status) << "\n";
                break;
            }
            case 23:
                printResult(InitialTest_SaveHORN());
                break;
            case 24: {
                stCoordinatePoint point = {};
                std::string result = InitialTest_ReadHORN(point);
                if (result == "ok") {
                    std::cout << "OK, " << point.dXPos << "," << point.dYPos << ","
                              << point.dZPos << "," << point.dUPos << "\n";
                } else {
                    printResult(result);
                }
                break;
            }
            case 25:
                printResult(InitialTest_HORN());
                break;
            case 26:
                printResult(InitialTest_SaveT877());
                break;
            case 27: {
                stCoordinatePoint point = {};
                std::string result = InitialTest_ReadT877(point);
                if (result == "ok") {
                    std::cout << "OK, " << point.dXPos << "," << point.dYPos << ","
                              << point.dZPos << "," << point.dUPos << "\n";
                } else {
                    printResult(result);
                }
                break;
            }
            case 28:
                printResult(InitialTest_T877());
                break;
            case 29: {
                int slot = readInt("Test point [0-4]: ", 0);
                std::cout << "Command: MOVE:HORN:TEST " << slot << "\r\n";
                printResult(MoveTestPoint_HORN(static_cast<PointName_HORN>(slot), 0.0));
                break;
            }
            case 30: {
                int slot = readInt("Test point [0-6]: ", 0);
                std::cout << "Command: MOVE:T877:TEST " << slot << "\r\n";
                printResult(MoveTestPoint_T877(static_cast<PointName_T877>(slot), 0.0));
                break;
            }
            case 31:
                printResult(FinishTest());
                break;
            case 32:
                printResult(CheckUniformly(0.0));
                break;
            case 33:
                printResult(SaveStartPosToConfig());
                break;
            case 34: {
                stCoordinatePoint point = {};
                printResult(GetStartPosToConfig(point));
                break;
            }
            case 35: {
                int slot = readInt("Test position slot [0-4]: ", 0);
                stCoordinatePoint point = readCoordinatePoint();
                std::cout << "Command: SAVE:HORN:TEST " << slot << " "
                          << point.dXPos << "," << point.dYPos << ","
                          << point.dZPos << "," << point.dUPos << "\r\n";
                printResult(SavePosToMCU_HORN(slot, point));
                break;
            }
            case 36: {
                int slot = readInt("Test position slot [0-6]: ", 0);
                stCoordinatePoint point = readCoordinatePoint();
                std::cout << "Command: SAVE:T877:TEST " << slot << " "
                          << point.dXPos << "," << point.dYPos << ","
                          << point.dZPos << "," << point.dUPos << "\r\n";
                printResult(SavePosToMCU_T877(slot, point));
                break;
            }
            case 37: {
                int slot = readInt("Test position slot [0-4]: ", 0);
                stCoordinatePoint point = {};
                std::cout << "Command: READ:HORN:TEST " << slot << "\r\n";
                std::string result = GetPosFromMCU_HORN(slot, point);
                if (result == "ok") {
                    std::cout << "OK, " << point.dXPos << "," << point.dYPos << ","
                              << point.dZPos << "," << point.dUPos << "\n";
                } else {
                    printResult(result);
                }
                break;
            }
            case 38: {
                int slot = readInt("Test position slot [0-6]: ", 0);
                stCoordinatePoint point = {};
                std::cout << "Command: READ:T877:TEST " << slot << "\r\n";
                std::string result = GetPosFromMCU_T877(slot, point);
                if (result == "ok") {
                    std::cout << "OK, " << point.dXPos << "," << point.dYPos << ","
                              << point.dZPos << "," << point.dUPos << "\n";
                } else {
                    printResult(result);
                }
                break;
            }
            case 39: {
                std::string ip;
                printResult(QueryMcuIP(ip));
                break;
            }
            case 40:
                printResult(SetMcuIP(std::string()));
                break;
            case 41:
                printResult(SetMotorOn(X_AXIS));
                break;
            case 42:
                printResult(SetMotorOff(X_AXIS));
                break;
            case 43: {
                stCoordinatePoint point = readCoordinatePoint();
                printResult(MoveWithCoordinate(point));
                break;
            }
            case 44:
                printResult(StartAutoMovePointModel());
                break;
            case 45:
                printResult(WriteSN(std::string()));
                break;
            case 46: {
                std::string serialNumber;
                printResult(ReadSN(serialNumber));
                break;
            }
            case 47:
                printResult(SetAcc(X_AXIS, 0));
                break;
            case 48: {
                int value = 0;
                printResult(GetAcc(X_AXIS, value));
                break;
            }
            case 49:
                printResult(SetDec(X_AXIS, 0));
                break;
            case 50: {
                int value = 0;
                printResult(GetDec(X_AXIS, value));
                break;
            }
            case 51:
                printResult(SetPositiveLimit(X_AXIS, 0.0));
                break;
            case 52: {
                double value = 0.0;
                printResult(GetPositiveLimit(X_AXIS, value));
                break;
            }
            case 53:
                printResult(SetNegativeLimit(X_AXIS, 0.0));
                break;
            case 54: {
                double value = 0.0;
                printResult(GetNegativeLimit(X_AXIS, value));
                break;
            }
            case 55: {
                std::string portName;
                printResult(SetBurnPort(false, portName, ""));
                break;
            }
            case 56: {
                double distance = 0.0;
                std::cout << "Command: READ:LASOR\r\n";
                std::string result = MeasureDistance(distance);
                printResult(result);
                if (result == "ok") std::cout << "Distance: " << distance << "\n";
                break;
            }
            case 57:
                std::cout << "Last error code: " << BoxControlGetLastErrorCode() << "\n";
                break;
            case 58:
                std::cout << "Last error: " << BoxControlGetLastError() << "\n";
                break;

            case 0:
                // Leaves the main loop and exits the application.
                running = false;
                break;

            default:
                // Handles an unknown menu number.
                std::cout << "Unknown menu number.\n";
                break;
        }

    }

    // Closes the internally stored customer connection before exit.
    CloseConnect();
    return 0;
}
