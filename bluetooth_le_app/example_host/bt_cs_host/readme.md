# CS host

Host application for the Channel Sounding (CS) NCP target, **Bluetooth - NCP CS** (`bt_cs_ncp`).

The Bluetooth stack, the initiator and reflector components, and the RTL library run on the NCP. This host configures those instances over ACP (Application Co-Processor) messages, opens and closes the Bluetooth connections, and prints the measurement results. Distance estimation stays on the NCP. Only the results, intermediate progress, extended results, and error events are sent to the host.

In two-way CS, both sides collect IQ samples. The initiator starts and orchestrates the procedure. The reflector responds and returns its measurement data. When the data for a procedure is complete, the initiator estimates the distance and reports it to the host.

## Features

- One host can run initiator instances, reflector instances, or both
- Up to 4 connections in total (initiator and reflector instances combined)
- Scan for reflectors and advertise for initiators through the BLE Peer Manager
- Filter reflectors by advertised name, Ranging Service UUID, and an optional address allow-list
- Configure CS main mode and submode, channel map, connection PHY, object tracking, antenna use, and procedure scheduling from the command line
- Raise security on an initiator connection before the CS procedure starts
- Print measurement results: filtered and raw distance, likeliness, RSSI distance, and, when the mode provides them, velocity or bit error rate
- Optional RTT trace of BGAPI traffic and the RTL log

## Requirements

- A target device flashed with **Bluetooth - NCP CS** (`bt_cs_ncp`)
- A host toolchain: GCC or LLVM and `make`
- Simplicity Studio, or the SLC CLI, to generate the host project
- A serial port or a TCP connection to the NCP (USB CDC or an Ethernet tunnel on a development kit)

Security and the default reflector name are in `config/app_config.h`. Initiator defaults that the command line does not override come from the CS Initiator component (`cs_initiator_config.h`).

The host sends these ACP commands to the target: create initiator, delete initiator, create reflector, delete reflector, configure antenna, get target configuration, and enable or disable trace. The target sends CS results, intermediate results (stationary tracking), extended results (tooling), and error events. The message types are defined in `cs_acp.h`.

## Building

The project can be built using Studio V6 or using the command line.

Generate the project, then build it with the generated makefile.

From this directory:

```bash
slc generate bt_cs_host.slcp --with macos -d out -np
make -C out -f bt_cs_host.Makefile -j16
```
Replace "macos" with your target architecture name.
The executable is `out/build/debug/bt_cs_host` (`bt_cs_host.exe` on Windows).

Clean the build products with:

```bash
make -C out -f bt_cs_host.Makefile clean
```

When the project is created in Simplicity Studio, the makefile is in the generated project directory:

```bash
make -f bt_cs_host.Makefile
```

That build writes the executable to `build/debug/`.

Build and flash `bt_cs_ncp` on the target before starting the host. If more than one initiator instance is used, increase `SL_BT_CONFIG_BUFFER_SIZE` on the NCP. See the NCP example readme.

## Running

Replace the serial device with the tty or COM port of the NCP (example):

```bash
./out/build/debug/bt_cs_host -u /dev/tty.usbmodem0004402717881 -I1 -R0
```

`-h` prints the full option list, including the NCP connection options (`-u`, `-t`, `-b`, `-f`) and the log-level options.

With no `-I` or `-R`, the host creates one initiator instance and one reflector instance. It logs the active configuration, the NCP address, and whether the target is in RAS real-time or RAS on-demand mode. Press Ctrl+C to stop. On exit the host deletes the instances it created and closes the connections.

### Command line options

| Option | Meaning | Default |
| --- | --- | --- |
| `-I <n>` | Maximum initiator instances (connections to reflectors) | 1, if neither `-I` nor `-R` is set |
| `-R <n>` | Maximum reflector instances (connections from initiators) | 1, if neither `-I` nor `-R` is set |
| `-m <mode>` | CS main mode. `1` RTT, `2` PBR. Initiator only | `2` (PBR) |
| `-M <mode>` | CS submode. `1` RTT, `255` disabled. Only PBR main mode with RTT submode is supported. That combination forces the high channel map | disabled |
| `-o <mode>` | Object tracking. `0` accuracy (moving targets), `1` stationary, `2` latency (fast targets). Initiator only. Latency mode is not supported with RTT main mode | `2` |
| `-p <preset>` | Channel map. `1` medium (38 channels), `2` high (72 channels), `3` `CS_CUSTOM_CHANNEL_MAP`. RTT main mode accepts only high. Initiator only | `2` |
| `-P` | Use the 1M connection PHY. Initiator only | 2M |
| `-a <index>` | PBR antenna configuration, `0`..`7`. Ignored in RTT mode. See `-h` for the index list | `7` (dual antennas on both sides) |
| `-q <id>` | Antenna used for CS SYNC packets in RTT mode. `1`..`4` select one antenna ID, `0xFE` switches per channel. Applied to initiator and reflector instances. Ignored in PBR mode | `0xFE` |
| `-w` | Use the wired antenna offset | wireless offset |
| `-s <mode>` | Procedure scheduling. `0` frequency, `1` energy, `2` custom. Initiator only | `0` |
| `-S` | Synchronized procedure execution (`max_procedure_count = 1`) | free running |
| `-F <address>` | Allow-list entry for reflector addresses, `AA:BB:CC:DD:EE:FF` or `aabbccddeeff`. Repeat for more addresses. Initiator only | no address filter |
| `-d <name>` | Advertised name used as the scan filter and as the reflector advertising name | `CS RFLCT` |
| `-T` | Enable RTT trace, including BGAPI messages and the RTL log. The target blocks if no RTT client is connected | off |

`-I` and `-R` each accept `0`..`4`. The sum must be at least 1 and at most 4. Passing both as `0` is rejected.

## RTT trace

`-T` asks the NCP to write BGAPI commands, responses, and events, and the RTL log, to SEGGER RTT. This host does not read that stream. Capture it on the PC with J-Link, on the kit debug probe. The host keeps using `-u` or `-t` for BGAPI.

The NCP writes the trace to RTT up-buffer 4, named `sl_bgapi_trace`, in blocking mode. Start the reader before the host. Until a client reads the buffer, the target waits inside the RTT write.

Install the [J-Link Software and Documentation Pack](https://www.segger.com/downloads/jlink/). The SDK installs the on-target BGAPI Trace component and the `.xapi` files. Install BGAPI trace from [here](https://github.com/SiliconLabsSoftware/bluetooth_stack_features/tree/main/tools/bgapi_trace). Record buffer 4 with `JLinkRTTLogger`. Use the J-Link serial number and the device name of the radio board. Replace `EFR32MG24B210F1536IM48` with the actual device type. For a kit reached over Ethernet, pass `-IP <address>` in place of `-USB`.

```bash
JLinkRTTLogger -USB <j-link serial> -Device EFR32MG24B210F1536IM48 -If SWD -Speed 4000 -RTTChannel 4 bgapi_trace.bin
```

Start the host with `-T` after the logger is connected. Stop the logger with a key press when the capture is done. Decode the file with `sl_bt.xapi` and `sli_bgapi_debug.xapi` from the Bluetooth host stack (`api/` in the `bluetooth_le_host` package, or `protocol/bluetooth/api/` in the Simplicity SDK):

```bash
bgapi_trace -f bgapi_trace.bin -a /path/to/sl_bt.xapi -a /path/to/sli_bgapi_debug.xapi
```

`bgapi_trace` can read the live RTT stream on its own J-Link connection:

```bash
bgapi_trace -a /path/to/sl_bt.xapi -a /path/to/sli_bgapi_debug.xapi -j <j-link serial> -d EFR32MG24B210F1536IM48
```

> **Warning:** RTT trace adds a lot of traffic. Every BGAPI message and every RTL log line is copied out over RTT, and a full buffer stalls the target. Those stalls stretch or skip Channel Sounding procedures. The default frequency-optimized schedule (`-s 0`) runs too fast under that load.

Measure less often. Pass `-s 2` and raise the connection interval and the procedure interval in the CS Initiator component. Set `CS_INITIATOR_DEFAULT_MIN_CONNECTION_INTERVAL`, `CS_INITIATOR_DEFAULT_MAX_CONNECTION_INTERVAL`, `CS_INITIATOR_DEFAULT_MIN_PROCEDURE_INTERVAL`, and `CS_INITIATOR_DEFAULT_MAX_PROCEDURE_INTERVAL`. Those macros take effect only when `CS_INITIATOR_DEFAULT_PROCEDURE_SCHEDULING` is `CS_PROCEDURE_SCHEDULING_CUSTOM` (the same choice as `-s 2`). In free-running mode the host replaces them with the optimized single-connection values.

`connection_interval = 24` (30 ms) and `procedure_interval = 120` is a safe starting point. For one connection the procedure period is `30 * 120` = 3600 ms. See [Multiconnection](#multiconnection) for the period formula and for several connections.

## Operation

On boot the host sets the system TX power, installs the peer-manager filters, applies the antenna configuration, and asks the NCP for its RAS mode when an initiator instance is enabled.

**Initiator.** The host scans for advertisements whose complete local name matches `-d` (default `CS RFLCT`) and that include the Ranging Service UUID `0x185B`. If `-F` was given, the peer address must also be on the allow-list. For each accepted connection the host:

1. Stores the connection, up to `-I` reflector connections.
2. Increases security. Bonding, passkey, and debug-key behavior come from `config/app_config.h`. Bonding is off by default, so the link is encrypted for the procedure and the bond is not kept.
3. Reads the remote CS capabilities and checks that the requested role, CS SYNC PHY, channel-selection algorithm, and RTT type are supported. An unsupported CS SYNC PHY falls back to 1M. An unsupported role, algorithm, or RTT type stops the host.
4. Selects the antenna configuration. If the requested PBR or RTT antenna use is not supported, the closest supported configuration is used and the host continues.
5. In free-running mode, replaces the connection interval and procedure interval with the single-connection values from `cs_initiator_get_multiple_intervals()`. Custom scheduling (`-s 2`) keeps the configured intervals. Synchronized mode (`-S`) skips this step.
6. Creates the initiator instance on the NCP, including the RTL configuration, and restarts scanning while fewer than `-I` reflector connections are open.

**Reflector.** The host advertises and, for each connection up to `-R`, creates a reflector instance. The remote initiator chooses the CS mode and procedure parameters. The host restarts advertising while fewer than `-R` initiator connections are open. A reflector-only host (`-I 0`) logs that most parameters are configured by the initiator.

**Results.** ACP result events are printed per connection: filtered distance, raw distance, and likeliness for the main mode, and the same three fields for the submode when a submode is enabled. RSSI distance is always printed. Velocity is printed for latency-optimized tracking in PBR mode with a high or medium channel map. Bit error rate is printed for RTT main mode. A column header is repeated every `CS_HOST_HEADER_LOG` results (5). In stationary tracking, intermediate events print the estimation progress. Extended-result fragments are reassembled for tooling, and the distance result they carry is printed the same way.

**Teardown.** When a connection closes, the host deletes the matching initiator or reflector instance and restarts scanning or advertising if a free slot remains. Ctrl+C does the same for every open instance.

## Limitations

- At most 4 connections. `-I 4 -R 4` is rejected because the sum exceeds that limit.
- PBR with an RTT submode is the only main-mode and submode pair. RTT with an RTT submode is rejected.
- RTT main mode requires the high channel map.
- Latency-optimized tracking is not available with RTT main mode.
- The built-in interval optimization in free-running mode is calculated for one connection. Use custom scheduling for several initiator connections. See [Multiconnection](#multiconnection).
- `-T` enables target RTT output and blocks the target until an RTT client connects. See [RTT trace](#rtt-trace).

## Multiconnection

The default scheduling is optimized for one initiator connection. For more than one initiator connection, set `-s 2` and set the connection and procedure intervals in the CS Initiator component. `CS_INITIATOR_DEFAULT_MIN_CONNECTION_INTERVAL`, `CS_INITIATOR_DEFAULT_MAX_CONNECTION_INTERVAL`, `CS_INITIATOR_DEFAULT_MIN_PROCEDURE_INTERVAL`, and `CS_INITIATOR_DEFAULT_MAX_PROCEDURE_INTERVAL` are applied only when `CS_INITIATOR_DEFAULT_PROCEDURE_SCHEDULING` is `CS_PROCEDURE_SCHEDULING_CUSTOM` (the same choice as `-s 2`). Otherwise the host replaces them with the optimized single-connection values.

For 1-to-N initiator connections:

`procedure_time_1_N [ms] = connection_interval [ms] * procedure_interval * N`

Connection interval is in 1.25 ms steps in the component configuration. The product above uses the interval in milliseconds (`steps * 1.25`).

When a high update rate is not required, `procedure_interval = 120` and `connection_interval = 24` (30 ms) is a safe custom setting for the maximum of 4 connections. On the NCP, raise `SL_BT_CONFIG_BUFFER_SIZE` when creating more than one initiator instance. A value of 22000 is a safe starting point for 4 instances.

## Resources

[Bluetooth Channel Sounding development guide](https://docs.silabs.com/rtl-lib/latest/rtl-lib-channel-sounding-dev-guide/04-sample-applications)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
