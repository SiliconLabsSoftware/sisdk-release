# SoC - CS RREQ Initiator

The Bluetooth SoC CS RREQ Initiator example can be used to test the Channel Sounding (CS) feature. In the provided CS setup, the application establishes a connection to an RRSP reflector peer (NCP + Host or SoC), runs phase-based ranging (PBR) or round-trip time (RTT) CS measurements, and estimates the distance using the ranging data collected from the local and remote controller. Remote ranging data is obtained using the Ranging Service (RAS). RAS Real-Time mode enables real-time data reception from the RAS Server while in on-demand mode (`CS_RREQ_CONFIG_RAS_ON_DEMAND_SUPPORT`), the RAS Client in the RREQ component asks for the ranging data after reception is finished. 

Different algorithm modes like Tracking accuracy optimized, Tracking latency optimized, and Stationary are supported for the distance estimation process. In Tracking accuracy optimized and Tracking latency optimized modes, distance is calculated for every CS procedure, while in Stationary mode the calculation requires data from multiple CS procedures. Tracking accuracy optimized (suitable for moving targets) uses medium filtering, medium response, and medium CPU cost. Tracking latency optimized (suitable for fast moving targets) uses low filtering, low CPU and RAM cost, and provides basic accuracy. In Stationary (suitable for stationary targets) mode, during measurement the progress percentage is reported. Once all required CS procedure data is received, the estimated result is displayed. To switch to Stationary algorithm mode, press BTN1 during device RESET Defaults can be found and modified in the CS Algo component configuration (`cs_algo_config.h`). Main CS mode (PBR/RTT) defaults come from `CS_MANAGER_DEFAULT_MAIN_MODE_TYPE`.

Bluetooth SoC CS RREQ Initiator example can be used with one of the following example configurations on the peer:
- Bluetooth SoC CS RRSP Reflector
- Bluetooth CS NCP ACP + Bluetooth CS Host ACP

Bluetooth SoC CS RREQ Initiator example is also compatible with the legacy applications on the peer:
- Bluetooth SoC CS Reflector (legacy)
- Bluetooth CS NCP + Bluetooth CS Host (legacy)


If the configuration is changed to create more than one RREQ / CS Manager instance, `SL_BT_CONFIG_BUFFER_SIZE` shall be increased.

> Note: this example does not include Device Firmware Update (DFU) functionality by default. For details see the [Device Firmware Update](#device-firmware-update) section.

## Roles

Bluetooth GAP, CS, and Ranging Profile (RAP) roles are decoupled in the middleware components: This application is configured with the following roles (see the [Bluetooth Core Specification 6.1](https://www.bluetooth.com/specifications/specs/core-specification-6-1/) and the [Ranging Profile (RAP)](https://www.bluetooth.com/specifications/specs/ranging-profile-1-0/)):

- **GAP role**: Central
- **CS role**: Initiator
- **RAP role**: RREQ (Ranging Requester)

These role dimensions are independent. The CS middleware can be used in other GAP / CS / RAP combinations; this example demonstrates the configuration above.

## Architecture

This example uses the following Channel Sounding middleware components:

- **CS RREQ** (`cs_rreq`): Implements the RAP Ranging Requester role, collects local ranging data and uses RAS client to collect remote ranging data for estimation.
- **CS Algo** (`cs_algo`): Manages RTL distance estimators and produces ranging results from RAS data collected by RREQ.
- **CS Manager** (`cs_manager` with `cs_manager_feature_initiator`, `cs_manager_feature_config`, and `cs_manager_feature_control`): Creates per-connection CS Manager instances for the initiator CS role, creates CS configurations, and starts/stops CS procedures (including procedure timing and related defaults).
- **CS configurator** (`cs_configurator`): Validates and optimizes CS Manager and RREQ parameters (for example procedure scheduling and channel map presets).
- **CS Antenna** (`cs_antenna`): Applies Channel Sounding antenna offset compensation (wired or wireless).
- **CS RREQ Display** (`cs_rreq_display`): LCD presentation of ranging progress and results when a display is available.

## Usage

- Build and flash the sample application.

- The default object tracking mode is Tracking latency optimized (suitable for fast moving targets) (`CS_ALGO_CONFIG_DEFAULT_ALGO_MODE`). Pressing BTN1 while resetting the device selects Stationary (suitable for stationary targets) algorithm mode.

- After startup the application will scan for a device advertising the "CS RFLCT" name (`REFLECTOR_DEVICE_NAME` in `config/app_config.h`) as well as the advertised Ranging Service (RAS) UUID.

- When found, it will establish a connection to the CS RRSP reflector device, create CS Manager / RREQ / Algo instances, and start the ranging process. By default this example is configured for one connection (`CS_RREQ_CONFIG_MAX_CONNECTIONS` / `CS_MANAGER_CONFIG_MAX_INSTANCES` = 1). For a multiconnection setup, see [Multiconnection](#multiconnection).

- RREQ collects RAS ranging data and Algo estimates the distance. Results are displayed on the LCD (if the device has an LCD) and sent via UART to the console. Note: in Stationary mode, multiple CS ranging data sets are required. Until the distance measurement completes, the progress percentage is displayed on the LCD (if present) and logged to the console.

![](./image/cs_lcd.png)

## Multiconnection

- By default, CS Configurator derives connection and procedure intervals using the number of peers this application is built for (`CS_MANAGER_CONFIG_MAX_INSTANCES`). When multiconnection is enabled, CS Configurator picks intervals suited to 1-N peers for the selected non-custom scheduling mode.
- To set timing manually, set `CS_CONFIGURATOR_CONFIG_DEFAULT_PROCEDURE_SCHEDULING` to `CS_PROCEDURE_SCHEDULING_CUSTOM`. Then Configurator leaves the intervals unchanged and `CS_MANAGER_CONFIG_DEFAULT_MIN/MAX_CONNECTION_INTERVAL` and `CS_MANAGER_DEFAULT_MIN/MAX_PROCEDURE_INTERVAL` apply. Approximate 1-N procedure period can be calculated as procedure_time_1_N[ms] = connection_interval[ms] × procedure_interval × N. For custom timing that is not latency-critical, procedure_interval = 120 and connection_interval = 24 remain safe up to 4 connections.
- If more than one RREQ / CS Manager instance is created, increase `SL_BT_CONFIG_BUFFER_SIZE`, and raise `CS_RREQ_CONFIG_MAX_CONNECTIONS`, `CS_MANAGER_CONFIG_MAX_INSTANCES`, `CS_ALGO_CONFIG_ESTIMATOR_COUNT`, and `SL_BT_CONFIG_MAX_CS_PROCEDURES` accordingly. Also raise `SL_BT_CONFIG_MAX_CONNECTIONS` and `SL_BT_PEER_MANAGER_COMMON_MAX_ALLOWED_CONN_COUNT` in the "Bluetooth Peer Manager Common" component to the same connection count (`SL_BT_PEER_MANAGER_COMMON_MAX_ALLOWED_CONN_COUNT` must be less than or equal to `SL_BT_CONFIG_MAX_CONNECTIONS`). With the maximum number of instances (4) it is safe to use 22000 for the Bluetooth buffer size.

## Resource optimization

- Flash usage can be reduced by
  - removing the "Bluetooth controller anchor selection" component if no multiple reflector connection is required,
  - turning off UART logging with `CS_INITIATOR_UART_LOG` in application config (`app_config.h`), or application logging in "Application" - "Utility" - "Log",
  - optionally turning off component logging (for example `CS_RREQ_CONFIG_LOG` in "CS RREQ", and similar options in other CS components); those logs go to RTT only.
  - disabling app_log completely by setting `APP_LOG_ENABLE` false in `app_log_config.h`.
- RAM usage can be reduced by
  - decreasing `SL_BT_CONFIG_MAX_CONNECTIONS` / `CS_RREQ_CONFIG_MAX_CONNECTIONS` / `CS_MANAGER_CONFIG_MAX_INSTANCES` / `CS_ALGO_CONFIG_ESTIMATOR_COUNT` / `SL_BT_CONFIG_MAX_CS_PROCEDURES` / `SL_BT_PEER_MANAGER_COMMON_MAX_ALLOWED_CONN_COUNT` to the required amount,
  - decreasing "Maximum ranging data size" (`CS_RREQ_CONFIG_MAX_RANGING_DATA_SIZE`) in the "CS RREQ" component configuration. Note that this size should be enough to store Ranging Data in the format defined in the RAS specification,
  - reducing "Buffer memory size for Bluetooth stack" (`SL_BT_CONFIG_BUFFER_SIZE`) in the "Bluetooth Core" component configuration if fewer than the maximum concurrent CS connections are required.

### Calculating the size of "Maximum ranging data size"

The optimal value of "Maximum ranging data size" (`CS_RREQ_CONFIG_MAX_RANGING_DATA_SIZE`) depends on several configuration values, and can be calculated by the following equation:

ranging_max_size = 4 + (subevents * 8) + (subevents * mode0_steps * mode0_size) + channels * ( ( 1 + ( antenna_paths + 1 ) * 4) + 1 )

where
- subevents is the number of CS subevents per procedure (range: 1..32), determined by the
controller based on `CS_MANAGER_DEFAULT_MIN_SUBEVENT_LEN` and `CS_MANAGER_DEFAULT_MAX_SUBEVENT_LEN`.
Shorter subevent lengths allow more subevents per procedure.
- mode0_size is
  - 4 for Reflector and
  - 6 for Initiator,
- mode0_steps value is the configuration "Mode 0 steps",
- channels value means the number of channels from the channel mask that can be derived from the "Channel map preset" settings (`CS_CONFIGURATOR_CONFIG_DEFAULT_CHANNEL_MAP_PRESET`):
  - "High"   - 72 (default),
  - "Medium" - 37,
  - "Custom" - Number of 1s in channel mask,
- antenna_paths value is controlled by the "Antenna configuration", and limited by number of antennas presented on each board (capabilities). Maximum can be calculated using the product of used Initiator and Reflector antennae. The default maximum value for antenna_paths is 4.

These settings were selected by assuming that the controller creates the maximum number of subevents (32), and the measuring mode is PBR. In RTT mode, far less data is created.

If you use submode, you should add the following to the sum:

(1 + mode1_size) * channels / main_mode_steps

where
- mode1_size is 6
- main_mode_steps is the value of `CS_MANAGER_DEFAULT_MIN_MAIN_MODE_STEPS` (default ranging from 2).

The default is calculated by using the constants and settings above using the worst case scenario, which gives 2672 bytes.
RAM consumption can be reduced by changing the affected settings and reducing "Maximum ranging data size" accordingly.

### Subevents

A CS procedure consists of one or more subevents (range: 1..32), each containing a set of CS steps. Subevent count is based on `CS_MANAGER_DEFAULT_MIN_SUBEVENT_LEN` (default: 1250 us) and `CS_MANAGER_DEFAULT_MAX_SUBEVENT_LEN` (default: 3999999 us), but the controller determines the actual subevent count and scheduling at runtime and it may differ from these configured values based on resource constraints and scheduling feasibility. With the default maximum of ~4 s, all steps fit in a single subevent. Reducing the maximum causes the controller to split steps across multiple shorter subevents. More subevents require a larger RAS buffer and therefore more RAM.

When using multiple subevents:
- Ensure that the effective procedure interval is at least the number of created subevents, plus additional connection events for RAS data transfer.
  The effective procedure interval is determined by `CS_CONFIGURATOR_CONFIG_DEFAULT_PROCEDURE_SCHEDULING`, or by `CS_MANAGER_DEFAULT_MAX_PROCEDURE_INTERVAL` when custom scheduling is used.
- The minimum subevent length must fit within the procedure time window: max_procedure_interval * max_connection_interval * 1250 us.
- As each subevent contains Mode 0 steps followed by main mode steps, the subevent length must be large enough to accommodate their combined duration.

The following table shows example scenarios with other configuration parameters left at their defaults.

| Scenario | MIN subevent length | MAX subevent length | Subevents (approx.)| Effective procedure interval |
|---|---|---|---|---|
| Single subevent (default) | 1250 us | 3999999 us | 1 | All steps fit in one subevent |
| Few subevents | 1250 us | 15000 us | 3 | 3 + RAS overhead |
| Many subevents | 1250 us | 4000 us | 18 | 18 + RAS overhead |
| Maximum subevents | 1250 us | 2000 us | 32 | 32 + RAS overhead |

## Known issues and limitations

* When RTT mode is used with Stationary algorithm mode (`CS_ALGO_MODE_STATIONARY`), the behavior is the same as RTT with Tracking accuracy optimized or Tracking latency optimized mode.
* CS main mode RTT and CS algo mode Tracking latency optimized (`CS_ALGO_MODE_TRACKING_LATENCY_OPTIMIZED`) combination is not supported.

## Device Firmware Update

This example project does not include Device Firmware Update (DFU) functionality by default, but it can be added easily.
SoC applications can use one of Silicon Labs' Over-the-Air (OTA) DFU implementations. The table below summarizes the options:

|                           | In-place OTA DFU                 | Application OTA DFU                 |
|---------------------------|----------------------------------|-------------------------------------|
| **Component to add**      | In-place OTA DFU                 | Application OTA DFU                 |
| **Compatible bootloader** | Bluetooth Apploader OTA DFU      | Bootloader - SoC Internal Storage (Series 2) <br> Bootloader - SoC Storage (Series 3) |
| **Reference solution**    | Bluetooth - SoC In-Place OTA DFU | Bluetooth - SoC Application OTA DFU |
| **Supported devices**     | Supports Series 2 devices only and requires a smaller flash size | Supports Series 2 and Series 3 devices with enough flash to store firmware images in 2 instances |

To add DFU to an existing project:
- Add the appropriate DFU component to your project using Simplicity Studio’s Software Component browser.
- Add a post-build step to generate the GBL (Gecko Bootloader) file using Simplicity Studio’s Post Build Editor.
- Rebuild the project.
- Flash a compatible bootloader to the device.

For more information on bootloaders, see [Bootloader Fundamentals](https://docs.silabs.com/mcu-bootloader/latest/bootloader-fundamentals/) and [Silicon Labs Gecko Bootloader User's Guide](https://docs.silabs.com/mcu-bootloader/latest/bootloader-user-guide-gsdk-4/).

## Resources

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

[Getting Started with Silicon Labs Bluetooth LE Development](https://docs.silabs.com/bluetooth/latest/bluetooth-getting-started-overview/)

[Silicon Labs Bluetooth C Application Developer's Guide for SDK v10.x](https://docs.silabs.com/bluetooth/latest/bluetooth-c-soc-dev-guide-sdk-v9x/)

[Bluetooth LE Channel Sounding Developer's Guide](https://docs.silabs.com/rtl-lib/latest/rtl-lib-channel-sounding-dev-guide/)

[Bluetooth Stack API — Channel Sounding](https://docs.silabs.com/bluetooth/latest/bluetooth-stack-api/sl-bt-cs)

[Bluetooth Core Specification 6.1](https://www.bluetooth.com/specifications/specs/core-specification-6-1/)

[Ranging Service (RAS)](https://www.bluetooth.com/specifications/specs/ranging-service-1-0/)

[Ranging Profile (RAP)](https://www.bluetooth.com/specifications/specs/ranging-profile-1-0/)

[Bluetooth Training](https://www.silabs.com/support/training/bluetooth)

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).

