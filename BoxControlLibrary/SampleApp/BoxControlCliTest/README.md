# BoxControl CLI Test

This terminal application uses the current public header and library sources to test a physical BOX device.

See the project-level `README.md` for the complete API, serial response handling, error rules, and BOX commands.

## Build

```bash
cd SampleApp/BoxControlCliTest
make
```

## Run

```bash
make run
```

Default configuration:

```text
port: /dev/cu.usbserial-FTCFD12C
baud: 9600
timeout: 15000 ms (fixed)
```

After starting the application, use the menu to change the port and baud rate. The sample uses a fixed timeout of 15 seconds (15,000 ms) for every API timeout argument.

Menu entries use the exact customer C++ API function names and order from `BoxControlLibrary.h`. Compatibility-only functions are included and marked `[EMPTY]`; selecting one calls the API and displays its `OK` result without sending a serial command. The connection is stored internally after `ConnectMcu()`, so later API calls do not require a handle argument.

Use **GetVersion** after connecting to send `MODEL?` and display the BOX model response. For example, `GetAxisPosition` with `Y_AXIS` sends `READ:POS Y` followed by a carriage return (`\r`).

The `GoHome` menu item sends `MOVE:HOME` with the same fixed 15-second timeout.

The CLI prints `OK` for success and `FAILED [code=...] <response>` for failure. Query values use labels such as `Model:`, `Speed:`, and `Position:`.
