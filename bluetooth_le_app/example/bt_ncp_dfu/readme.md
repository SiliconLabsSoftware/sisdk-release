# NCP DFU

This is a Network  Co-Processor (NCP) target application with Device Firmware Update (DFU). It runs the Bluetooth stack and provides access to it by exposing the Bluetooth API (BGAPI) via UART connection. NCP mode makes it possible to run your application on a host controller or PC.

In addition to being an NCP example application, this application allows the user to reset the device in bootloader mode. The bootloader accepts special BGAPI commands that enable the host application to update the NCP firmware on the device. This feature can be tested with the *Bluetooth - Host UART DFU* example project.

 > Note: this example expects a specific Gecko Bootloader to be present on your device. For details, see the [Troubleshooting](#troubleshooting) section.

## Getting Started

To get started with Silicon Labs Bluetooth and Simplicity Studio, see [Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/) and [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/).

In the NCP context, the application runs on a host MCU or PC, which is called the NCP Host, while the Bluetooth stack runs on an EFR32, which is called the NCP Target.

The NCP Host and Target communicate via a serial interface (UART), which can be tunneled either via USB or via Ethernet if you use a development kit. The communication between the NCP Host and Target is defined in the Silicon Labs proprietary protocol called BGAPI. BGLib is the C reference implementation of the BGAPI protocol, which is to be used on the NCP Host side.

[Using the Bluetooth Stack in Network Co-Processor Mode](https://docs.silabs.com/bluetooth/latest/bluetooth-network-coprocessor-mode/) provides a detailed description how NCP works and how to configure it for your custom hardware.

The following figures show the system view of NCP mode.

![System View](image/readme_img1.png)
![System Block Diagram](image/readme_img2.png)

## Device Firmware Update

To run the DFU, you need this NCP target application and the *Bluetooth - Host UART DFU* NCP host application. Follow the steps below.

1. Build the example solution and flash the combined bootloader + application binary to your device. See the [Troubleshooting](#troubleshooting) section.
1. Modify the code so you can differentiate between the old and new firmware (e.g., add a custom NCP command or modify an existing one in `ncp_user_cmd.c`).
1. Optionally, you can modify the *create_gbl* step in the *Post-Build Editor (PBE)*. You can learn more about generating GBL files using the *Post-Build Editor* in [Simplicity Studio 6 User's Guide: Post-Build Editor (PBE)](https://docs.silabs.com/ssv6ug/latest/studio-post-build-editor/).
1. Build the project again, but do not flash.
1. Observe that a GBL (Gecko Bootloader) file is generated automatically along with the build artifacts. The filename will be similar to *bt_ncp_dfu.gbl* but may vary based on the project variant.
1. Build the *Bluetooth - Host UART DFU* project for your host environment (Windows, Linux, or macOS).
1. Flash the GBL file to the NCP target device using the NCP host application. See the README of the host application for usage details.
1. Verify that the new firmware is running by checking the code modification.

## Troubleshooting

### Bootloader Issues

This example solution includes 2 projects: the application example and a compatible bootloader.
When flashing this solution to the device, make sure to select the combined binary from the `artifact` folder.
This combined binary is named after the example solution, e.g. `bt_ncp_dfu_btl.s37`.

Flashing only the application binary (e.g., `bt_ncp_dfu.s37`) will work only if a compatible bootloader is already present on the device.

### Programming the Radio Board

Before programming the radio board mounted on the mainboard, make sure the power supply switch is in the AEM position (right side) as shown below.

![Radio board power supply switch](image/readme_img0.png)

## Resources

[Using the Bluetooth Stack in Network Co-Processor Mode](https://docs.silabs.com/bluetooth/latest/bluetooth-network-coprocessor-mode/)

[Using the Gecko Bootloader with Silicon Labs Bluetooth Applications](https://docs.silabs.com/mcu-bootloader/latest/using-gecko-bootloader-with-bluetooth-apps/)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
