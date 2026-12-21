# CS host (ACP)

Host application for the Channel Sounding (CS) NCP target **Bluetooth - NCP for CS with ACP** (`bt_cs_ncp_acp`).

The Bluetooth stack runs on the NCP. This host opens the connections over BGAPI and controls the Channel Sounding components on the target over ACP (Application Co-Processor): the Ranging Requester (RREQ) and the RTL distance estimation. The target sends algorithm results, intermediate progress, and errors back over ACP, and the host prints them.

In two-way CS, both sides collect IQ samples. The initiator starts and orchestrates the procedure. The reflector responds and returns its measurement data. When the data for a procedure is complete, the RTL on the NCP estimates the distance and the host displays it.

> **Note:** This example is experimental.

## Features

- The host can create one or more CS Manager instances, each can have either initiator or reflector role
- Each CS Manager instance ties to one opened connection
- Up to 4 connections in total
- Scan or advertise for CS devices through the BLE Peer Manager
- Filter reflectors by advertised name and an optional address allow-list
- Discover the Ranging Service after the link is secured, then create the CS Manager instance(s), RREQ and ALGO instances on the remote NCP
- Configure CS main mode and submode, channel map, connection PHY, object tracking, antenna use, and procedure scheduling using the command line input
- Optimize the connection and procedure intervals for the number of instances selected with `-I` and `-R`
- Print measurement results: filtered and raw distance, likeliness, RSSI distance, and, when the mode provides them, velocity or bit error rate
- Optional RTT trace of BGAPI traffic and the RTL log

## Requirements

- A target device flashed with **Bluetooth - NCP for CS with ACP** (`bt_cs_ncp_acp`). This host does not talk to `bt_cs_ncp`.
- A host toolchain: GCC or LLVM and `make`
- Simplicity Studio, or the SLC CLI, to generate the host project
- A serial port or a TCP connection to the NCP (USB CDC or an Ethernet tunnel on a development kit)

The reflector name, the measurement-header interval, and capability logging are in `config/app_config.h`. Mode, scheduling, and interval defaults that the command line does not override come from the CS Configurator and CS Manager components.

ACP commands sent to the target are:
* RREQ (create/enable complete, error),
* ALGO (results,error)
* Enable/disable trace

The message types are defined in `cs_acp_common.h`. CS configuration and procedure control use BGAPI.

## Building

The project can be built using Studio v6, and also using the command line.

Generate the project, then build it with the generated makefile.

From this directory:

```bash
slc generate bt_cs_host_acp.slcp --with macos -d out -np
make -C out -f bt_cs_host_acp.Makefile -j16
```

Replace `macos` with one of the host architecture names below:
* macos
* linux
* win32

The executable is `out/build/debug/bt_cs_host_acp` (`bt_cs_host_acp.exe` on Windows).

Clean the build products with:

```bash
make -C out -f bt_cs_host_acp.Makefile clean
```

When the project is created in Simplicity Studio, the makefile is in the generated project directory:

```bash
make -f bt_cs_host_acp.Makefile
```

That build writes the executable to `build/debug/`.

Build and flash `bt_cs_ncp_acp` on the target before starting the host.

## Running

Replace the serial device with the tty or COM port of the NCP (example):

```bash
./out/build/debug/bt_cs_host_acp -u /dev/tty.usbmodem0004402717881 -I1 -R0
```

`-h` prints the full option list, including the NCP connection options (`-u`, `-t`, `-b`, `-f`) and the log-level options.

With no `-I` or `-R`, the host creates two CS Manager instances, one with initiator, and the other with reflector role. It logs the active configuration and the NCP address. Press Ctrl+C to stop. On exit the host removes the CS Manager, RREQ, and algorithm instances it created and closes the connections.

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
| `-w` | Accepted for compatibility. Antenna offset is the target build option `CS_ANTENNA_CONFIG_DEFAULT_ANTENNA_OFFSET`. The flag does not change it | target build option |
| `-s <mode>` | Procedure scheduling. `0` frequency, `1` energy, `2` custom. Initiator only | `0` |
| `-S` | Do only one procedure (`max_procedure_count = 1`).  |
| `-F <address>` | Allow-list entry for reflector addresses, `AA:BB:CC:DD:EE:FF` or `aabbccddeeff`. Repeat for more addresses. Initiator only | no address filter |
| `-d <name>` | Advertised name used as the scan filter and as the reflector advertising name | `CS RFLCT` |
| `-T` | Enable RTT trace, including BGAPI messages and the RTL log. The target blocks if no RTT client is connected | off |

`-I` and `-R` each accept `0`..`4`. The sum must be at least 1 and at most 4 (`CS_MANAGER_CONFIG_MAX_INSTANCES`). Passing both as `0` is rejected.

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

Measure less often. Pass `-s 2` and raise the connection interval and the procedure interval. Set `CS_MANAGER_CONFIG_DEFAULT_MIN_CONNECTION_INTERVAL`, `CS_MANAGER_CONFIG_DEFAULT_MAX_CONNECTION_INTERVAL`, `CS_MANAGER_DEFAULT_MIN_PROCEDURE_INTERVAL`, and `CS_MANAGER_DEFAULT_MAX_PROCEDURE_INTERVAL`. Those macros take effect only when `CS_CONFIGURATOR_CONFIG_DEFAULT_PROCEDURE_SCHEDULING` is `CS_PROCEDURE_SCHEDULING_CUSTOM` (the same choice as `-s 2`).

`connection_interval = 24` (30 ms) and `procedure_interval = 120` is a safe starting point. The procedure period is `24 * 1.25 * 120` = 3600 ms. See [Multiconnection](#multiconnection) for the period formula and for several connections.

## Operation

On boot the host sets the system TX power, installs the peer-manager filters, and derives default connection parameters for the configured number of instances (`-I` + `-R`).

**Initiator.** The host scans for advertisements whose complete local name matches `-d` (default `CS RFLCT`). If `-F` was given, the peer address must also be on the allow-list. Only one initiator connection is set up at a time. For each accepted connection the host:

1. Reserves a slot, up to `-I` reflector connections.
2. Increases security if the link is still in mode 1 level 1. Pairing is handled by the Bluetooth Peer Security component. A user message from the target confirms or denies a passkey when one is required. The pairing/bonding parameters can be edited in the Peer Security config file (sl_bt_peer_security_config.h from the bluetooth_peer_security component).
3. Discovers the Ranging Service and stores its GATT handles.
4. Reads the remote CS capabilities and checks that the requested role, CS SYNC PHY, channel-selection algorithm, and RTT type are supported. An unsupported CS SYNC PHY falls back to 1M. An unsupported role, algorithm, or RTT type closes the connection. With `CS_CAPABILITIES_LOG` enabled, the comparison is written to the debug log.
5. Optimizes the connection interval and procedure interval for the configured instance count. Custom scheduling (`-s 2`) keeps the CS Manager intervals. The application optimizes these values for multiple connection.
6. Creates a CS Manager instance. When that completes, it creates and enables the RREQ over ACP, creates the CS configuration, creates the RTL algorithm instance over ACP, and starts the procedure. Scanning restarts when the procedure has started and fewer than `-I` connections are open.

**Reflector** The host advertises and, for each connection up to `-R`, creates a CS Manager instance in the reflector role. The remote initiator should creates the CS configuration and starts the procedure. The host does not create an RREQ or an algorithm instance for that connection. Advertising restarts while fewer than `-R` initiator connections are open and the CS Manager still has a free instance. A reflector-only host (`-I 0`) logs that most parameters are configured by the initiator.

**Results** Algorithm result events are printed per connection: filtered distance, raw distance, and likeliness for the main mode, and the same three fields for the submode when a submode is enabled. RSSI distance is always printed. Velocity is printed for latency-optimized tracking in PBR mode with a high or medium channel map. Bit error rate is printed for RTT main mode. A column header is repeated every `CS_HOST_HEADER_LOG` results (5). In stationary tracking, intermediate events print the estimation progress.

**Teardown** When a connection closes, the host removes the CS Manager instance. For an initiator role, the RREQ and algorithm instances are also removed. Scanning or advertising restarts if a free slot remains. Ctrl+C closes all connections, and quits the program.

## Limitations

- At most 4 connections. `-I 4 -R 4` is rejected because the sum exceeds 4.
- PBR with an RTT submode is the only main-mode and submode pair. RTT with an RTT submode is rejected.
- RTT main mode requires the high channel map.
- Latency-optimized tracking is not available with RTT main mode.
- `-w` does not select the antenna offset. Set `CS_ANTENNA_CONFIG_DEFAULT_ANTENNA_OFFSET` on the NCP target.
- `-T` enables target RTT output and blocks the target until an RTT client connects. See [RTT trace](#rtt-trace).
- The host sets up one initiator connection at a time. The next scan starts after the CS procedure of the current connection has started.

## Multiconnection

Frequency-optimized scheduling is the default. Before scanning, and again after the remote capabilities are read, the host calls `cs_configurator_optimize()` with the sum of `-I` and `-R`. That selects connection and procedure intervals for that many connections. Energy-optimized scheduling (`-s 1`) uses the same path with the energy preset.

Custom scheduling (`-s 2`) leaves the intervals unchanged. Set them with `CS_MANAGER_CONFIG_DEFAULT_MIN_CONNECTION_INTERVAL`, `CS_MANAGER_CONFIG_DEFAULT_MAX_CONNECTION_INTERVAL`, `CS_MANAGER_DEFAULT_MIN_PROCEDURE_INTERVAL`, and `CS_MANAGER_DEFAULT_MAX_PROCEDURE_INTERVAL`. Those macros are applied only when `CS_CONFIGURATOR_CONFIG_DEFAULT_PROCEDURE_SCHEDULING` is `CS_PROCEDURE_SCHEDULING_CUSTOM` (the same choice as `-s 2`).

For 1-to-N initiator connections, the procedure period is:

`procedure_time [ms] = connection_interval_steps * 1.25 * procedure_interval`

Connection interval is in 1.25 ms steps. Scale that period by the number of initiator connections when checking that the procedures do not overlap.

When a high update rate is not required, `procedure_interval = 120` and `connection_interval = 24` (30 ms) is a safe custom setting for the maximum of 4 connections.

## Resources

[Bluetooth Channel Sounding development guide](https://docs.silabs.com/rtl-lib/latest/rtl-lib-channel-sounding-dev-guide/04-sample-applications)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
