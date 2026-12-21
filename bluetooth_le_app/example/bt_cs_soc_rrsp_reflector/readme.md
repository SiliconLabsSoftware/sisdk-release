# SoC - CS RRSP Reflector

The Bluetooth SoC CS RRSP Reflector example can be used to test the Channel Sounding (CS) feature. In the provided CS setup, the reflector measures the phase (in PBR mode) or round-trip time (RTT) of the received signal and makes ranging data available to a peer using the Ranging Service (RAS). The Reflector includes the RAS Server (via the CS RRSP component), which can operate in real-time or on-demand mode, which is selected on the RREQ peer. Distance estimation is performed by the CS RREQ Initiator side (estimated values are not available on this RRSP Reflector).

Bluetooth SoC CS RRSP Reflector example can be used with one of the following example configurations:
- Bluetooth SoC CS RREQ Initiator
- Bluetooth CS NCP ACP + Bluetooth CS Host ACP

Bluetooth SoC CS RRSP Reflector example is also compatible with the legacy applications: 
- Bluetooth SoC CS Initiator (legacy)
- Bluetooth CS NCP + Bluetooth CS Host (legacy)

> Note: this example does not include Device Firmware Update (DFU) functionality by default. For details see the [Device Firmware Update](#device-firmware-update) section.

## Roles

Bluetooth GAP, CS, and Ranging Profile (RAP) roles are decoupled in the included middleware components. This application is configured with the following roles (see the [Bluetooth Core Specification 6.1](https://www.bluetooth.com/specifications/specs/core-specification-6-1/) and the [Ranging Profile (RAP)](https://www.bluetooth.com/specifications/specs/ranging-profile-1-0/)):

- **GAP role**: Peripheral
- **CS role**: Reflector
- **RAP role**: RRSP (Ranging Responder)

These role dimensions are independent. The CS middleware can be used in other GAP / CS / RAP combinations; this example demonstrates the configuration above.

## Architecture

This example uses the following Channel Sounding middleware components:
- **CS RRSP** (`cs_rrsp`): Implements the RAP Ranging Responder role and includes the **CS RAS Server** and GATT database needed to expose ranging data to an RREQ peer.
- **CS Manager** (`cs_manager` with `cs_manager_feature_reflector`): Creates and deletes per-connection CS Manager instances for the Reflector CS role, applies local CS default settings and tracks instance capacity. The CS Manager config and procedure-control features are not included in this project, thus, CS configuration and CS procedures are controlled by the peer. 
- **CS Antenna** (`cs_antenna`): Applies Channel Sounding antenna offset compensation (wireless or wired offset).

Distance estimation (**Algo** / `cs_algo`) and the **CS Configurator** are running on the peer (CS RREQ Initiator example).

## Getting Started

On startup the device advertises the name "CS RFLCT" and the Ranging Service (RAS). After connection, pairing/bonding, capability handling, and peer-driven CS configuration and procedures, ranging data is collected and distance is estimated on the RREQ peer.

By default the reflector accepts one connection at a time (`SL_BT_CONFIG_MAX_CONNECTIONS`, `CS_MANAGER_CONFIG_MAX_INSTANCES`, and `SL_BT_CONFIG_MAX_CS_PROCEDURES` = 1). To raise the limit, increase those settings and `SL_BT_CONFIG_BUFFER_SIZE`; see [Resource optimization](#resource-optimization).

Local defaults used by this example include CS Manager instance settings in `cs_manager_config.h` (for example max instances, TX power, CS sync antenna) and RAS Server settings in `cs_ras_server_config.h`. CS measurement mode (PBR/RTT) and procedure parameters are configured on the peer.

## Usage

- Generate the project
- Configure values if needed
- Build and flash the sample application

## Resource optimization

- Flash usage can be reduced by
  - turning off some of the "Supported features" in the "CS Ranging Service Server" component (`CS_RAS_SERVER_CONFIG_SUPPORT_FEATURE_*`). Note that "Real-Time Ranging Data" is used by default on the RREQ peer,
  - turning off logging in the "CS Manager" component (`CS_MANAGER_CONFIG_LOG_ENABLE`) or in "Application" - "Utility" - "Log",
- RAM usage can be reduced by
  - decreasing the "Max number of connections reserved for user" / `SL_BT_CONFIG_MAX_CONNECTIONS` and related peer-manager / `CS_MANAGER_CONFIG_MAX_INSTANCES` / `SL_BT_CONFIG_MAX_CS_PROCEDURES` settings to the required amount,
  - decreasing "Procedure maximum length" (`CS_PROCEDURE_MAX_LEN`) or "Procedure per connection" (`CS_RAS_PROCEDURE_PER_CONNECTION`) in the "CS Ranging Service Server" component configuration. Note that reducing "Procedure maximum length" also affects the maximum number of procedures that can be stored in the buffer in case of RAS On-Demand mode.
- If more than one connection is required, increase `SL_BT_CONFIG_MAX_CONNECTIONS`, `SL_BT_PEER_MANAGER_COMMON_MAX_ALLOWED_CONN_COUNT`, `CS_MANAGER_CONFIG_MAX_INSTANCES`, and `SL_BT_CONFIG_MAX_CS_PROCEDURES` together, and raise `SL_BT_CONFIG_BUFFER_SIZE` accordingly.

### Calculating the size of "Procedure maximum length"

The optimal value of "Procedure maximum length" (`CS_PROCEDURE_MAX_LEN`) depends on several configuration values, and can be calculated by the following equation:

proc_max_len = 4 + (subevents * 8) + (subevents * mode0_steps * mode0_size) + channels * ( ( 1 + ( antenna_paths + 1 ) * 4) + 1 )

where
- subevents is the number of CS subevents per procedure (range: 1..32), determined by the
controller based on the subevent length settings on the peer (for example `CS_MANAGER_DEFAULT_MIN_SUBEVENT_LEN` and `CS_MANAGER_DEFAULT_MAX_SUBEVENT_LEN` on the peer).
Shorter subevent lengths allow more subevents per procedure.
- mode0_size is
  - 4 for Reflector and
  - 6 for Initiator,
- mode0_steps value is the configuration "Mode 0 steps" (configured on the peer),
- channels value means the number of channels from the channel mask that can be derived from the peer's "Channel map preset" settings:
  - "High"   - 72 (default),
  - "Medium" - 37,
  - "Custom" - Number of 1s in channel mask,
- antenna_paths value is controlled by the "Antenna configuration", and limited by number of antennas presented on each board (capabilities). Maximum can be calculated using the product of used Initiator and Reflector antennas. The default maximum value for antenna_paths is 4.

These settings were selected by assuming that the controller creates the maximum number of subevents (32), and the measuring mode is PBR. In RTT mode, far less data is created.

If you use submode, you should add the following to the sum:

(1 + mode1_size) * channels / main_mode_steps

where
- mode1_size is 6
- main_mode_steps is the peer's minimum main-mode steps (for example `CS_MANAGER_DEFAULT_MIN_MAIN_MODE_STEPS`, default ranging from 2).

The default is calculated by using the constants and settings above using the worst case scenario, which gives 2672 bytes.
RAM consumption can be reduced by changing the affected settings and reducing "Procedure maximum length" accordingly.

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

## Troubleshooting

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
