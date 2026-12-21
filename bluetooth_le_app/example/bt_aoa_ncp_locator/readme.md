# NCP - AoA Locator

This is an NCP (Network Co-Processor) target example to be used together with the **aoa_locator** NCP host example. The **NCP - AoA Locator** NCP target and the **aoa_locator** NCP host examples together demonstrate a locator that can receive CTEs  (Constant Tone Extensions) from asset tags and estimate their directions (AoA - Angle of Arrival).

Use this example together with **SoC - AoA Asset Tag**, which can transmit CTE signals.

> Note: This example does not include Device Firmware Update (DFU) functionality by default. For details see the [Device Firmware Update](#device-firmware-update) section.

## Getting Started

To get started with Silicon Labs Bluetooth and Simplicity Studio, see [Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/) and [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/).

To learn how an NCP (Network Co-Processor) setup works, see [Using the Bluetooth Stack in Network Co-Processor Mode](https://docs.silabs.com/bluetooth/latest/bluetooth-network-coprocessor-mode/). You should also test the **NCP - Empty** example first.

To learn the basics of Bluetooth direction finding technology, see [Bluetooth Direction Finding Fundamentals](https://docs.silabs.com/rtl-lib/latest/bluetooth-direction-finding-fundamentals/).

To get started with Silicon Labs' Direction Finding Solution, see [Silicon Labs Direction Finding Solution Quick-Start Guide](https://docs.silabs.com/rtl-lib/latest/direction-finding-solution-guide/).

In an AoA direction finding use case, the tag acts as a transmitter and the locator acts as a receiver. The locator determines the direction of the tag by sampling the signal of the tag on different antennas of an antenna array and measuring phase differences.

![Locators determine the direction of the tag by sampling different antennas](image/readme_img1.png)

To estimate the direction of the incoming signal, the AoA Locator needs to receive a special Bluetooth packet, which has a Constant Tone Extension (CTE). CTEs can be transmitted in the following ways:

* Via a Bluetooth connections (connection oriented mode)
* In periodic advertisements (connectionless mode)
* Attached to extended advertisements, which is not part of the Bluetooth standard, but is a Silicon Labs proprietary solution (Silicon Labs mode).

This example provides support for the following:

* Requesting and receiving CTEs on connections
* Receiving CTEs from periodic advertisements and Silicon Labs proprietary extended advertisements
* Taking IQ samples on the received CTEs.

This way, the NCP host example can locate the asset tag by estimating the Angle of Arrival from the received IQ samples.

**NCP - AoA Locator** target can be run on antenna array boards only. **aoa_locator** host is typically run on PC or Raspberry Pi.

The whole setup looks like this:

![AoA measurement setup](image/readme_img2.png)

## Testing the NCP - AoA Locator Application

After programming your antenna array board with the **NCP - AoA Locator** target example, program another board with an **SoC - AoA Asset Tag** example, and then start the **AoA Analyzer** tool as described in [Silicon Labs Direction Finding Solution Quick-Start Guide](https://docs.silabs.com/rtl-lib/latest/direction-finding-solution-guide/).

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

Before programming the radio board mounted on the mainboard, make sure the power supply switch is in the AEM position (right side) as shown below.

![Radio board power supply switch](image/readme_img0.png)

## Resources

[Bluetooth Direction Finding Fundamentals](https://docs.silabs.com/rtl-lib/latest/bluetooth-direction-finding-fundamentals/)

[Silicon Labs Direction Finding Solution Quick-Start Guide](https://docs.silabs.com/rtl-lib/latest/direction-finding-solution-guide/)

[Application Development with Silicon Labs' RTL Library](https://docs.silabs.com/rtl-lib/latest/rtl-lib-app-development/)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
