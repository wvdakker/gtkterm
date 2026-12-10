# GTKTerm serial communications regression tests

## Overview

These tests verify changes intended to improve compatibility with Linux pseudo-terminals (PTYs), including virtual serial interfaces used for equipment simulation and serial-over-Ethernet integration.

The changes address three issues:

- Incorrect validation of the `BOTHER` flag during Linux baud rate configuration.
- Closure of otherwise functional serial ports when modem control signals are unsupported (`ENOTTY`).
- Closure of successfully opened virtual serial ports that are not registered with udev.

The reported results were obtained with additional local Ubuntu 20.04 build compatibility fixes that are excluded from the proposed PR.

An additional test environment was used to investigate whether the build compatibility issues were specific to Ubuntu 20.04:
- Ubuntu 24.04.5 LTS (Docker container)
- GCC 13.3.0
- GLib 2.80.0
- GTK 3.24.41
- Meson 1.3.2
The existing Linux header conflict was reproduced on Ubuntu 24.04 and resolved by replacing linux/termios.h with asm/termbits.h.

Following this change, compilation and automated regression testing completed successfully.


## Automated regression tests

The automated tests in `tests.c` use the GLib testing framework and exercise the production baud rate configuration function using pseudo-terminals created with `openpty()`.

### Build and run

From the repository root:

```bash
meson setup build
meson compile -C build
meson test -C build --print-errorlogs
```

To run the regression test executable directly:

```bash
./build/tests/gtkterm_tests
```

### Results

| Test | Expected result | Observed result |
| --- | --- | --- |
| Standard baud rate: 9600 | Returns 9600 | Pass |
| Standard baud rate: 115200 | Returns 115200 | Pass |
| Non-standard baud rate: 123456 | Returns 123456 | Pass |
| Invalid file descriptor | Returns 0 | Pass |

The non-standard baud rate test is skipped when the Linux `termios2` implementation is not selected.

The original inverted `BOTHER` comparison was temporarily restored to verify that the regression suite detects the defect. The 9600 baud test failed as expected, returning 0 instead of 9600. All four tests passed after restoring the fix.

## Manual integration tests

The following tests exercise the complete GTKTerm application. They are not executed automatically by Meson.

### Test environment

- Ubuntu 20.04, x86-64
- GCC 9.4.0
- GLib 2.64.6
- GTK 3.24.20
- Meson 1.11.2
- `socat` for virtual serial port creation

### Virtual serial port setup

Create a connected pair of pseudo-terminals:

```bash
socat -d -d pty,raw,echo=0 pty,raw,echo=0
```

Leave `socat` running and note the allocated device paths. The examples below use `/dev/pts/3` and `/dev/pts/4`; substitute the actual paths where necessary.

Build and launch GTKTerm in a separate terminal:

```bash
meson compile -C build
./build/src/gtkterm --port /dev/pts/3 --speed 9600
```

In a third terminal, simulate an instrument transmitting temperature readings once per second:

```bash
while true; do
    printf 'TEMP=23.5\r\n' > /dev/pts/4
    sleep 1
done
```

### 1. Unsupported modem control signals

**Objective:** Verify that `lis_sig()` does not close a functional serial connection when `TIOCMGET` fails with `ENOTTY`.

**Procedure:**

1. Temporarily add diagnostic logging to the failed `ioctl()` branch in `lis_sig()`.
2. Launch GTKTerm using the virtual serial port.
3. Confirm that `ENOTTY` is encountered and that serial communication remains operational.
4. Temporarily restore the original condition, which ignores only `EINVAL`.
5. Rebuild and repeat the test.
6. Restore the corrected condition and remove the temporary logging.

**Expected result:** Unsupported modem control signals do not cause the corrected implementation to close the port.

**Observed result:** The original implementation closed the port. With the corrected implementation, the port remained open and data reception and transmission were successful.

**Status:** Pass.

### 2. udev startup compatibility

**Objective:** Verify that an unsuccessful udev lookup does not invalidate an already-open virtual serial port.

**Procedure:**

1. Launch GTKTerm using the virtual serial port and verify data reception.
2. Temporarily restore the original initial device check in `device_monitor_start()`.
3. Rebuild and launch GTKTerm using the same port.
4. Restore the corrected implementation, rebuild and repeat the test.

**Expected result:** A successfully opened virtual serial port remains operational even if it is not registered with udev.

**Observed result:** The original implementation closed the port immediately after successful configuration. With the corrected implementation, the port remained open and data reception resumed.

**Status:** Pass.

### 3. Unexpected disconnection

**Objective:** Verify graceful handling of an unexpected virtual serial port disconnection.

**Procedure:**

1. Establish a connection and start the simulated temperature data stream.
2. Terminate `socat` using Ctrl+C while GTKTerm is receiving data.
3. Observe the application's behaviour.

**Expected result:** GTKTerm detects the disconnection and closes the serial port without crashing.

**Observed result:** The `io_err()` callback detected the failure and closed the serial port.

**Status:** Pass.

### 4. Manual reconnection

**Objective:** Verify that communication can be restored without restarting GTKTerm.

**Procedure:**

1. Stop the simulated data transmission loop following disconnection.
2. Restart `socat` and note the newly allocated device paths.
3. Reopen the appropriate virtual serial port through the GTKTerm GUI.
4. Restart the simulated data transmission using the corresponding peer port.

**Expected result:** Data reception resumes without restarting GTKTerm.

**Observed result:** Data reception resumed successfully.

**Status:** Pass.

### 5. Nonexistent serial port

**Objective:** Verify graceful handling of an invalid device path.

**Procedure:** Launch GTKTerm using a nonexistent serial port:

```bash
./build/src/gtkterm --port /dev/pts/9999 --speed 9600
```

**Expected result:** An appropriate error message is displayed and the application remains responsive.

**Observed result:** An error message was displayed, the application did not crash and the GUI remained responsive.

**Status:** Pass.

### 6. Bidirectional communication

**Objective:** Verify serial data reception (RX) and transmission (TX).

**Procedure:**

1. Establish the virtual serial connection and verify that the simulated temperature readings appear in GTKTerm.
2. Stop the temperature transmission loop.
3. In the simulated device terminal, run:

   ```bash
   cat /dev/pts/4
   ```

4. Type `STATUS` into the GTKTerm GUI.
5. Confirm that the message appears in the terminal running `cat`.

**Expected result:** Data is transferred successfully in both directions.

**Observed result:** Temperature readings were received by GTKTerm and the `STATUS` message was successfully transmitted to the simulated device.

**Status:** Pass.

## Outstanding test coverage and limitations

- Physical serial hardware regression testing.
- Physical device removal and automatic reconnection.
- Suspend/resume behaviour.
- Automatic reconnection of virtual serial ports.
- Independent verification of configured baud rates beyond the production function's return value.

Pseudo-terminals validate software-level serial communication but cannot verify physical baud timing, electrical signalling or modem control lines. Compatibility with specific third-party serial-over-Ethernet products has not been verified.
