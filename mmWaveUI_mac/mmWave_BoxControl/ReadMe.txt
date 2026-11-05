# mmWave Box Control UI

## 1. Overview
**mmWave Box Control UI** is a macOS application used to control and check the functions of the TESCOM mmWave Box.

Main functions:
- Serial connection
- Door Open / Close
- Door Status check
- E75 Module Plug In / Plug Out
- Go Home
- X / Y / Z / U Axis movement
- Current Axis Position check
- Laser Distance measurement
- API Response check

The application can be used by running the provided `.app` file.

## 2. Application Start
1. Run the provided `.app` file.
2. Connect the Box to the Mac through Serial.
3. Configure the Serial settings in **BOX CONNECT**, then click **Connect**.

## 3. BOX CONNECT

### Serial Path
Select the Serial Port connected to the Box.

If the Serial Port is not displayed in the list, click **Refresh**.

### Baud Rate
Select the Baud Rate used for Serial communication.

Default value: `9600`

### Timeout
Set the Serial communication Timeout value.

Default value: `15000 ms`

### Connect / Disconnect
Click **Connect** to establish the Serial connection with the Box.

When the connection is successful, the status is displayed as `Connected`.

Click **Disconnect** to close the Serial connection.

## 4. STATE

### Door Status
Click **Check** to read the current Door status.

The status is displayed as follows:
- `DoorIsOpen` : Door Open status
- `DoorIsClose` : Door Close status
- `DoorIsInit` : Door Initial status

Example: `Door Status: DoorIsOpen`

## 5. DOOR CONTROL

### Open
Click **Open** to execute the Door Open command.

### Close
Click **Close** to execute the Door Close command.

The result is displayed in **Last Response**.

## 6. CYLINDER CONTROL

### Plug In
Click **Plug In** to execute the E75 Module Plug In command.

### Plug Out
Click **Plug Out** to execute the E75 Module Plug Out command.

The result is displayed in **Last Response**.

## 7. GO HOME
Click **Go Home** to execute the Go Home command.

The Timeout value configured in **BOX CONNECT** is used for this operation.

The result is displayed in **Last Response**.

## 8. MOTOR MOVE
The X / Y / Z / U Axes can be moved individually.

- Motor 1 : X Axis
- Motor 2 : Y Axis
- Motor 3 : Z Axis
- Motor 4 : U Axis

Enter the target Position value and click **Move**.

The `<<` button decreases the entered value by `1`, and the `>>` button increases the entered value by `1`, then moves the selected Axis to the updated Position.

Example: `100 → >> → 101`

## 9. CURRENT POSITION
The current Position of each Axis can be checked.

Click **Read** for the desired Axis to read its current Position.

Click **Read All** to read the X / Y / Z / U Positions sequentially.

## 10. LASER DISTANCE
Click **Measure** to read the Laser Distance value.

The measured value is displayed in the **Distance** field.

## 11. LAST RESPONSE
Displays the result of the most recently executed API command.

Example: `[10:25:31] Door Status: DoorIsOpen`

If a command fails, the related response is also displayed in this area.

## 12. Basic Checks
If the application does not operate as expected, check the following:
- Serial Path
- Baud Rate
- Timeout
- Serial connection status
- Last Response message

If the Serial device is reconnected, click **Refresh** to update the Serial Port list.
