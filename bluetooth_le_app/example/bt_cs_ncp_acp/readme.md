# NCP - CS with ACP

This is a Network Co-Processor (NCP) target application for Channel Sounding (CS). The corresponding host sample application is `bt_cs_host_acp` under `bluetooth_le_app/example_host/`. 

The NCP target integrates CS Ranging Requester (RREQ) and CS Ranging Responder (RRSP) components, CS Algo (RTL distance estimation), CS Antenna, and a full-featured NCP with Application Co-Processor (ACP) support.

Distance estimation is performed on the NCP target by the CS Algo component using ranging data provided by CS RREQ component. Measurement results are sent to the host over ACP. The same target can also operate as RRSP Reflector role when the host configures that.

Bluetooth CS NCP ACP must be used together with Bluetooth CS Host ACP. That peer can be used with one of the following example configurations on the remote:

- Bluetooth SoC CS RRSP Reflector
- Bluetooth SoC CS RREQ Initiator
- Another Bluetooth CS NCP ACP + Bluetooth CS Host ACP peer

Bluetooth CS NCP ACP + Bluetooth CS Host ACP is also compatible with the legacy applications on the remote:

- Bluetooth SoC CS Reflector
- Bluetooth SoC CS Initiator
- Bluetooth CS NCP + Bluetooth CS Host

Bluetooth GAP, CS, and Ranging Profile (RAP) roles are decoupled in the middleware: distance estimation is an RREQ/Algo responsibility, while CS Initiator/Reflector behavior is selected independently (typically via CS Manager on the host). This NCP example exposes both RREQ and RRSP so the host can choose combinations at runtime.

If the configuration is changed to create more than one CS RREQ / Algo instance, `SL_BT_CONFIG_BUFFER_SIZE` shall be increased. This example defaults to up to four connections and estimators (`CS_RREQ_CONFIG_MAX_CONNECTIONS` / `CS_ALGO_CONFIG_ESTIMATOR_COUNT` = 4).

> Note: This example does not include Device Firmware Update (DFU) functionality by default. For details see the [Device Firmware Update](#device-firmware-update) section.



## Getting Started with NCP

The NCP Host and Target communicate via a serial interface (UART), which can be tunneled either via USB or via Ethernet if you use a development kit. The communication between the NCP Host and Target is defined in the Silicon Labs proprietary protocol called BGAPI. BGLib is the C reference implementation of the BGAPI protocol, which is to be used on the NCP Host side.

[Using the Bluetooth Stack in Network Co-Processor Mode](https://docs.silabs.com/bluetooth/latest/bluetooth-network-coprocessor-mode/) provides a detailed description how NCP works and how to configure it for your custom hardware.

## Roles

This application is configured with the following roles (see the [Bluetooth Core Specification 6.1](https://www.bluetooth.com/specifications/specs/core-specification-6-1/) and the [Ranging Profile (RAP)](https://www.bluetooth.com/specifications/specs/ranging-profile-1-0/)):

- **GAP role**: Central and Peripheral (both connection roles are available; the host selects the combination in use)
- **CS role**: Initiator and/or Reflector selected by the host.
- **RAP role**: RREQ and RRSP. Both components are present in this example, the host selects which one to use for a given connection.

These role dimensions are independent. The CS middleware can be used in other GAP / CS / RAP combinations.

## Architecture

This NCP target uses the following Channel Sounding middleware components:

- **CS RREQ** (`cs_rreq`): RAP Ranging Requester; RAS client that collects ranging data for distance estimation in addition to local data collection.
- **CS RRSP** (`cs_rrsp`): RAP Ranging Responder; includes the CS RAS Server and GATT database used when operating as the ranging responder.
- **CS Algo** (`cs_algo`): Manages RTL distance estimators on the target and reports results to the host over ACP.
- **CS Antenna** (`cs_antenna`): Applies Channel Sounding antenna offset (wired or wireless).
- **CS ACP** (`cs_acp_target`): Application Co-Processor transport over NCP so the host can create/enable/remove RREQ and Algo instances and receive results.

**CS Manager** and **CS configurator** are typically used from the host application (`bt_cs_host_acp`) together with the same public `cs_rreq_`* / `cs_algo_*` APIs. On the host, those APIs hide ACP: calls are marshalled over ACP to this target when `cs_acp_host` is selected.

## Interface

The NCP is extended with application-specific messages referred to as ACP (Application Co-Processor) messages. Command and event IDs are defined in `cs_acp_common.h`. Payload types are defined in `cs_rreq_acp_types.h` and `cs_algo_acp_types.h`.

The following ACP commands are sent from the host to the target device:

- `CS_ACP_CMD_RREQ_CREATE` — create an RREQ instance
- `CS_ACP_CMD_RREQ_ENABLE` — enable or disable ranging on an RREQ instance
- `CS_ACP_CMD_RREQ_REMOVE` — remove an RREQ instance
- `CS_ACP_CMD_ALGO_CREATE` — create a ranging algorithm (estimator) instance
- `CS_ACP_CMD_ALGO_REMOVE` — remove an algorithm instance
- `CS_ACP_CMD_ENABLE_TRACE` — enable or disable target-side trace output

The following ACP events are sent from the target device to the host:

- `CS_ACP_EVT_RREQ_CREATE_COMPLETE` — RREQ instance creation completed
- `CS_ACP_EVT_RREQ_ENABLE_COMPLETE` — RREQ enable/disable completed
- `CS_ACP_EVT_RREQ_ERROR` — RREQ error
- `CS_ACP_EVT_ALGO_ON_RESULT` — final distance/algorithm result
- `CS_ACP_EVT_ALGO_ON_INTERMEDIATE_RESULT` — intermediate result (for example Stationary mode progress)
- `CS_ACP_EVT_ALGO_ON_ERROR` — algorithm error



### Host-side usage

On the host (`bt_cs_host_acp`), use the same public APIs as in SoC applications (`cs_rreq_create` / `cs_rreq_enable` / `cs_rreq_remove`, `cs_algo_create` / `cs_algo_remove`, and related callbacks). With the CS ACP Host component, those calls are transported over ACP automatically; application code does not need to send raw ACP command bytes.

## Usage

Build and flash the application. Use the `bt_cs_host_acp` host sample application to connect to it. If the host was started with Initiator config, it will scan for peers advertising with the "CS RFLCT" device name and Ranging Service. If started with Reflector, it will start advertising. 

When a connection is established and ranging is enabled, the CS Algo component on the NCP target estimates the distance, sends it over ACP and the host displays the results in the terminal.

## Multiconnection

- Connection and procedure timing are set by the host application (`bt_cs_host_acp`). Configure peer count, CS Manager intervals, and CS Configurator scheduling there; this NCP target only provides connection/RREQ/Algo capacity and stack buffer size.
- By default on the host, CS Configurator derives connection and procedure intervals from the configured peer count. When multiconnection is enabled, it picks intervals suited to 1-N peers for the selected non-custom scheduling mode. Custom scheduling is optional and not required for multiconnection.
- To set timing manually on the host, set `CS_CONFIGURATOR_CONFIG_DEFAULT_PROCEDURE_SCHEDULING` to `CS_PROCEDURE_SCHEDULING_CUSTOM`. Then Configurator leaves the intervals unchanged and `CS_MANAGER_CONFIG_DEFAULT_MIN/MAX_CONNECTION_INTERVAL` and `CS_MANAGER_DEFAULT_MIN/MAX_PROCEDURE_INTERVAL` apply. Approximate 1-N procedure period can be calculated as procedure_time_1_N[ms] = connection_interval[ms] × procedure_interval × N. For custom timing that is not latency-critical, procedure_interval = 120 and connection_interval = 24 remain safe up to 4 connections.
- This NCP target defaults to up to four concurrent CS connections (`SL_BT_CONFIG_MAX_CONNECTIONS` / `CS_RREQ_CONFIG_MAX_CONNECTIONS` / `CS_ALGO_CONFIG_ESTIMATOR_COUNT` / `SL_BT_CONFIG_MAX_CS_PROCEDURES` = 4). If you use more than one instances, increase `SL_BT_CONFIG_BUFFER_SIZE` on this target; with four instances it is safe to use 22000. On the host, raise `CS_MANAGER_CONFIG_MAX_INSTANCES` and `SL_BT_PEER_MANAGER_COMMON_MAX_ALLOWED_CONN_COUNT` to match, and keep the host connection count less than or equal to this target's `SL_BT_CONFIG_MAX_CONNECTIONS`.



## Resource optimization

- Flash usage can be reduced by
  - removing the "Bluetooth controller anchor selection" component if no multiple reflector connection is required,
  - turning off some of the "Supported features" in the "CS Ranging Service Server" component (`CS_RAS_SERVER_CONFIG_SUPPORT_FEATURE_*`). Note that "Real-Time Ranging Data" is used by default on the RREQ peer,
  - disabling app_log completely by setting `APP_LOG_ENABLE` false in `app_log_config.h`, or turning off logging in "Application" - "Utility" - "Log".
  - optionally turning off component logging (for example `CS_RREQ_CONFIG_LOG` in "CS RREQ", `CS_ALGO_CONFIG_LOG` in "CS Algo"); those logs go to RTT via BGAPI trace,
- RAM usage can be reduced by
  - decreasing `SL_BT_CONFIG_MAX_CONNECTIONS`, `CS_RREQ_CONFIG_MAX_CONNECTIONS`, `CS_ALGO_CONFIG_ESTIMATOR_COUNT`, and `SL_BT_CONFIG_MAX_CS_PROCEDURES` to the required amount (and matching `CS_MANAGER_CONFIG_MAX_INSTANCES` / peer-manager connection limits on the host),
  - decreasing "Maximum ranging data size" (`CS_RREQ_CONFIG_MAX_RANGING_DATA_SIZE`) in the "CS RREQ" component configuration. Note that this size should be enough to store Ranging Data in the format defined in the RAS specification,
  - decreasing "Procedure maximum length" (`CS_PROCEDURE_MAX_LEN`) or "Procedure per connection" (`CS_RAS_PROCEDURE_PER_CONNECTION`) in the "CS Ranging Service Server" component configuration. Note that reducing "Procedure maximum length" also affects the maximum number of procedures that can be stored in the buffer in case of RAS On-Demand mode,
  - reducing "Buffer memory size for Bluetooth stack" (`SL_BT_CONFIG_BUFFER_SIZE`) in the "Bluetooth Core" component configuration if fewer than four CS RREQ / Algo instances are required.
- Flash and RAM can be reduced by removing unused CS roles from this NCP target: uninstall CS RREQ, CS Algo, and/or CS RRSP when that role is not required. Update the host (`bt_cs_host_acp`) the same way: remove the matching host-side components and any code that uses those roles.

### Calculating the size of "Procedure maximum length" and "Maximum ranging data size"

The optimal value of "Procedure maximum length" / "Maximum ranging data size" depends on several configuration values, and can be calculated by the following equation:

proc_max_len = 4 + (subevents * 8) + (subevents * mode0_steps * mode0_size) + channels * ( ( 1 + ( antenna_paths + 1 ) * 4) + 1 )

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
RAM consumption can be reduced by changing the affected settings and reducing "Procedure maximum length" / "Maximum ranging data size" accordingly.

### Subevents

A CS procedure consists of one or more subevents (range: 1..32), each containing a set of CS steps. Subevent count is based on `CS_MANAGER_DEFAULT_MIN_SUBEVENT_LEN` (default: 1250 us) and `CS_MANAGER_DEFAULT_MAX_SUBEVENT_LEN` (default: 3999999 us), but the controller determines the actual subevent count and scheduling at runtime and it may differ from these configured values based on resource constraints and scheduling feasibility. With the default maximum of ~4 s, all steps fit in a single subevent. Reducing the maximum causes the controller to split steps across multiple shorter subevents. More subevents require a larger RAS buffer and therefore more RAM.

When using multiple subevents:

- Ensure that the effective procedure interval is at least the number of created subevents, plus additional connection events for RAS data transfer.
The effective procedure interval is determined by `CS_CONFIGURATOR_CONFIG_DEFAULT_PROCEDURE_SCHEDULING`, or by `CS_MANAGER_DEFAULT_MAX_PROCEDURE_INTERVAL` when custom scheduling is used.
- The minimum subevent length must fit within the procedure time window: max_procedure_interval * max_connection_interval * 1250 us.
- As each subevent contains Mode 0 steps followed by main mode steps, the subevent length must be large enough to accommodate their combined duration.

The following table shows example scenarios with other configuration parameters left at their defaults.


| Scenario                  | MIN subevent length | MAX subevent length | Subevents (approx.) | Effective procedure interval  |
| ------------------------- | ------------------- | ------------------- | ------------------- | ----------------------------- |
| Single subevent (default) | 1250 us             | 3999999 us          | 1                   | All steps fit in one subevent |
| Few subevents             | 1250 us             | 15000 us            | 3                   | 3 + RAS overhead              |
| Many subevents            | 1250 us             | 4000 us             | 18                  | 18 + RAS overhead             |
| Maximum subevents         | 1250 us             | 2000 us             | 32                  | 32 + RAS overhead             |




## Device Firmware Update

This example project does not include Device Firmware Update (DFU) functionality by default.
To add DFU to an existing project:

- Add the `Bootloader Interface` component to your project using Simplicity Studio’s Software Component browser.
- Add a post-build step to generate the GBL (Gecko Bootloader) file using Simplicity Studio’s Post Build Editor.
- Rebuild the project.
- Flash the `Bootloader - NCP BGAPI UART DFU` bootloader to the device.

See the `Bluetooth - NCP DFU` example solution for reference.

For more information on bootloaders, see [Bootloader Fundamentals](https://docs.silabs.com/mcu-bootloader/latest/bootloader-fundamentals/) and [Silicon Labs Gecko Bootloader User's Guide](https://docs.silabs.com/mcu-bootloader/latest/bootloader-user-guide-gsdk-4/).

## Troubleshooting



### Programming the Radio Board

In case of a WSTK & Radio Board setup, before programming the radio board mounted on the mainboard, make sure the power supply switch is in the AEM position (right side) as shown below.

![](./image/readme_img0.png)

## Resources

[Using the Bluetooth Stack in Network Co-Processor Mode](https://docs.silabs.com/bluetooth/latest/bluetooth-network-coprocessor-mode/)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

[Getting Started with Silicon Labs Bluetooth LE Development](https://docs.silabs.com/bluetooth/latest/bluetooth-getting-started-overview/)

[Bluetooth LE Channel Sounding Developer's Guide](https://docs.silabs.com/rtl-lib/latest/rtl-lib-channel-sounding-dev-guide/)

[Bluetooth Stack API — Channel Sounding](https://docs.silabs.com/bluetooth/latest/bluetooth-stack-api/sl-bt-cs)

[Bluetooth Core Specification 6.1](https://www.bluetooth.com/specifications/specs/core-specification-6-1/)

[Ranging Service (RAS)](https://www.bluetooth.com/specifications/specs/ranging-service-1-0/)

[Ranging Profile (RAP)](https://www.bluetooth.com/specifications/specs/ranging-profile-1-0/)

[Bluetooth Training](https://www.silabs.com/support/training/bluetooth)

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).