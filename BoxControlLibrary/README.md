# BoxControlLibrary

BoxControlLibrary is a macOS dynamic library that provides a C++ API for TESCOM BOX control.

## Delivery Package

The customer package contains the following files:

```text
BoxControlLibrary/
├── README.md
├── BoxControlLibrary.h
└── libBoxControlLibrary.dylib
```

- `README.md`: Library usage guide
- `BoxControlLibrary.h`: Public C++ API header
- `libBoxControlLibrary.dylib`: Universal macOS dynamic library for arm64 and x86_64

## Requirements

- macOS 12.3 or later
- A valid Serial Device Path such as `/dev/cu.usbserial-FTCFD12C`
- Supported Baud Rate, normally `9600`
- Timeout values are specified in milliseconds

## Library Integration

Include `BoxControlLibrary.h` in the application and link `libBoxControlLibrary.dylib`.

```cpp
#include "BoxControlLibrary.h"
```

Connect to the BOX before calling APIs that require Serial communication.

Example:

```cpp
#include "BoxControlLibrary.h"
#include <iostream>

int main()
{
    std::string result = ConnectMcu(
        "/dev/cu.usbserial-FTCFD12C",
        9600,
        15000
    );

    if (result != "ok")
    {
        std::cerr << BoxControlGetLastErrorCode() << ": "
                  << BoxControlGetLastError() << std::endl;
        return 1;
    }

    double position = 0.0;
    result = GetAxisPosition(X_AXIS, position);

    if (result == "ok")
    {
        std::cout << "Position: " << position << std::endl;
    }

    CloseConnect();
    return 0;
}
```

`ConnectMcu()` stores the connection internally. Subsequent API calls do not require a separate handle.

`CloseConnect()` closes the current Serial connection and returns `void`.

## Return Values and Errors

Most APIs return the string `"ok"` when the operation is successful.

Existing query APIs return `"ok"` and write the requested value to the provided output parameter. New string queries such as `GetThreePointMeas()` return the validated BOX value directly. Use `BoxControlGetLastErrorCode()` to distinguish a value from an error string.

If an API returns a value other than `"ok"`, use the Error APIs to obtain additional information.

```cpp
std::string result = RFBoxControl(OpenDoor);

if (result != "ok")
{
    BoxControlErrorCode code = BoxControlGetLastErrorCode();
    const char *message = BoxControlGetLastError();
}
```

BOX error responses such as `ERR10` are returned as the API result and are also available through the Error APIs.

| Value | Enum | Description |
|---:|---|---|
| 0 | `BoxControlErrorNone` | No error |
| 1 | `BoxControlErrorNotConnected` | No active Serial connection |
| 2 | `BoxControlErrorInvalidPort` | Invalid Serial Device Path |
| 3 | `BoxControlErrorInvalidBaudRate` | Unsupported Baud Rate |
| 4 | `BoxControlErrorUnsupportedCommand` | Unsupported Enum or Parameter value |
| 5 | `BoxControlErrorInvalidResponse` | Invalid response or communication timeout |
| 6 | `BoxControlErrorOperationFailed` | BOX operation failed |

## Main API Reference

| API | Input | Output on Success |
|---|---|---|
| `GetVersion` | None | Model and Version string |
| `ConnectMcu` | Serial Path, Baud Rate, Timeout(ms) | `ok` |
| `CloseConnect` | None | No return value |
| `SetSpeed` | Axis, Speed | `ok` |
| `QuerySpeed` | Axis, Speed Output Reference | `ok`, Speed written to output |
| `MoveToCoordiante` | Axis, Coordinate, Absolute Move compatibility argument | `ok` |
| `MoveWithCoordinate` | `stCoordinatePoint` | `ok` |
| `CylinderAction` | Cylinder Type, Direction | `ok` |
| `GetSensorStateus` | Sensor, Status Output Reference | `ok`, `HighLevel` or `LowLevel` |
| `GoHome` | Timeout(ms) | `ok` |
| `FixtureReset` | Timeout(ms) | `ok` |
| `RFBoxControl` | `OpenDoor` or `CloseDoor` | `ok` |
| `GetAxisPosition` | Axis, Position Output Reference | `ok`, Position written to output |
| `CheckDoorStatus` | Door Status Output Reference | `ok`, `DoorIsOpen`, `DoorIsClose`, or `DoorIsInit` |
| `LaserCalibration` | Compatibility model argument (not sent) | `ok` after `LASERCALIBRATION` returns `OK` |
| `CalResult` | Three Calibration Value Output References | `ok`, three `CAL:RESULT` values written to outputs |
| `MeasureDistance` | Distance Output Reference, Laser ID | `ok`, Distance written to output |
| `FinishTest` | None | `ok` |
| `GetAngle`, `GetAllAxisPosition` | None | U angle or X,Y,Z,U string |
| `EmergencyStop` | None | `ok` after `STOP` |
| `MeasThreePoint_HORN`, `MeasThreePoint_T877` | None | `ok` after measurement |
| `GetThreePointMeas` | None | Three laser distances as `x.xxx,x.xxx,x.xxx` |
| `SaveMeasZ_T877`, `ReadMeasZ_T877` | None | `ok` or stored Z height |
| `SaveDefaultDistance` | None | `ok` after `SAVE:DEFAULT:DIS` |
| `SaveStartPosToConfig`, `GetStartPosToConfig` | None / Point Output Reference | `ok`, position written to output for read |
| `GetCalOffSet` | None | X,Y,Z,U offset string |
| `SaveZAixZero`, `ResetZAixZero` | None | `ok` after zero change |
| `ConfZAxisN90`, `ConfZAxis90`, `ReadZAxisN90`, `ReadZAxis90` | None | `ok` for configuration or Z limit string for read |

## Axis Values

| Axis | Enum Value |
|---|---:|
| X | `X_AXIS = 0` |
| Y | `Y_AXIS = 1` |
| U | `U_AXIS = 2` |
| Z | `Z_AXIS = 3` |

Coordinate structures use the following field order:

`X, Y, Z, U`

Example:

```cpp
stCoordinatePoint point = {
    100.0,
    200.0,
    300.0,
    400.0
};
```

## Door Control

Open the Door:

```cpp
std::string result = RFBoxControl(OpenDoor);
```

Close the Door:

```cpp
std::string result = RFBoxControl(CloseDoor);
```

Read the current Door Status:

```cpp
BoxRFBoxControl doorStatus;
std::string result = CheckDoorStatus(doorStatus);

if (result == "ok")
{
    if (doorStatus == DoorIsOpen)
    {
        // Door Open
    }
    else if (doorStatus == DoorIsClose)
    {
        // Door Close
    }
    else if (doorStatus == DoorIsInit)
    {
        // Door Initial Status
    }
}
```

Possible Door Status values:

| Value | Status |
|---:|---|
| 2 | `DoorIsOpen` |
| 3 | `DoorIsClose` |
| 4 | `DoorIsInit` |

## Motor Control

### Move a Single Axis

```cpp
std::string result = MoveToCoordiante(
    X_AXIS,
    100.0,
    true
);
```

### Move X, Y, Z, U Coordinates

```cpp
stCoordinatePoint target = {
    100.0,
    200.0,
    300.0,
    400.0
};

std::string result = MoveWithCoordinate(target);
```

### Read Current Axis Position

```cpp
double position = 0.0;

std::string result = GetAxisPosition(
    X_AXIS,
    position
);
```

## Cylinder Control

The currently supported Cylinder Type is `E75Module`.

Plug In:

```cpp
std::string result = CylinderAction(
    E75Module,
    PlugIn
);
```

Plug Out:

```cpp
std::string result = CylinderAction(
    E75Module,
    PlugOut
);
```

## Sensor Status

The E75 Module Plug Status can be read using `GetSensorStateus()`.

```cpp
BoxSensorStatus status;

std::string result = GetSensorStateus(
    E75ModulePlugInSensor,
    status
);
```

Status values:

- `HighLevel`: Plug In
- `LowLevel`: Plug Out
- `InitLevel`: Initial Status

## Test Point APIs

HORN provides five Test Points:

```cpp
TestPoint1_HORN  // 0
TestPoint2_HORN  // 1
TestPoint3_HORN  // 2
TestPoint4_HORN  // 3
TestPoint5_HORN  // 4
```

T877 provides seven Test Points:

```cpp
TestPoint1_T877  // 0
TestPoint2_T877  // 1
TestPoint3_T877  // 2
TestPoint4_T877  // 3
TestPoint5_T877  // 4
TestPoint6_T877  // 5
TestPoint7_T877  // 6
```

### Save and Read a HORN Test Point

```cpp
stCoordinatePoint savePoint = {
    100.0,
    200.0,
    300.0,
    400.0
};

std::string result = SavePosToMCU_HORN(
    0,
    savePoint
);

stCoordinatePoint readPoint = {};

result = GetPosFromMCU_HORN(
    0,
    readPoint
);
```

### Save and Read a T877 Test Point

```cpp
stCoordinatePoint savePoint = {
    100.0,
    200.0,
    300.0,
    400.0
};

std::string result = SavePosToMCU_T877(
    0,
    savePoint
);

stCoordinatePoint readPoint = {};

result = GetPosFromMCU_T877(
    0,
    readPoint
);
```

### Move to a Test Point

```cpp
MoveTestPoint_HORN(TestPoint1_HORN);
MoveTestPoint_T877(TestPoint1_T877);
```

The optional Distance argument is retained for API compatibility and is currently not used.

## Initial Position APIs

HORN:

```cpp
InitialTest_SaveHORN();

stCoordinatePoint hornInitialPoint = {};
InitialTest_ReadHORN(hornInitialPoint);

InitialTest_HORN();
```

T877:

```cpp
InitialTest_SaveT877();

stCoordinatePoint t877InitialPoint = {};
InitialTest_ReadT877(t877InitialPoint);

InitialTest_T877();
```

## Calibration APIs

`LaserCalibration()` keeps the model argument for customer compatibility, sends `LASERCALIBRATION`, and returns `"ok"` after the BOX returns `OK`.

```cpp
std::string result = LaserCalibration(HORN);
```

`CalResult()` sends `CAL:RESULT`. A response such as `4.9090,8.0909,9.557` is written to the three Output References in response order.

```cpp
double calibrationValue1 = 0.0;
double calibrationValue2 = 0.0;
double calibrationValue3 = 0.0;

result = CalResult(
    calibrationValue1,
    calibrationValue2,
    calibrationValue3
);

if (result == "ok")
{
    std::cout << calibrationValue1 << ","
              << calibrationValue2 << ","
              << calibrationValue3 << std::endl;
}
```

Swift uses the corresponding C APIs from `BoxControlLibraryC.h`:

```swift
let handle = BCL_Create()
defer { BCL_Destroy(handle) }

if let response = BCL_LaserCalibration(handle, BCL_HORN) {
    print(String(cString: response))
}

var calibrationValue1 = 0.0
var calibrationValue2 = 0.0
var calibrationValue3 = 0.0

if let response = BCL_CalResult(
    handle,
    &calibrationValue1,
    &calibrationValue2,
    &calibrationValue3
) {
    print(String(cString: response))
}
```

## Compatibility-Only APIs

The following APIs are retained for compatibility with the customer API interface.

They currently perform no BOX device operation and return `"ok"`.

| API | Output |
|---|---|
| `ConnectMcuWithIP` | None |
| `GetAngle` | Output values initialized to `0` |
| `SetMachine0Degree` | None |
| `CheckUniformly` | None |
| `CameraCalibration` | None |
| `QueryMcuIP` | Output String cleared |
| `SetMcuIP` | None |
| `SetMotorOn` | None |
| `SetMotorOff` | None |
| `StartAutoMovePointModel` | None |
| `WriteSN` | None |
| `ReadSN` | Output String cleared |
| `SetAcc` | None |
| `GetAcc` | Output initialized to `0` |
| `SetDec` | None |
| `GetDec` | Output initialized to `0` |
| `SetPositiveLimit` | None |
| `GetPositiveLimit` | Output initialized to `0` |
| `SetNegativeLimit` | None |
| `GetNegativeLimit` | Output initialized to `0` |
| `SetBurnPort` | None |

## Library Files

Keep the following files together when integrating the library:

```text
BoxControlLibrary/
├── README.md
├── BoxControlLibrary.h
└── libBoxControlLibrary.dylib
```

Use `BoxControlLibrary.h` as the public API interface and link `libBoxControlLibrary.dylib` to the target macOS application.
