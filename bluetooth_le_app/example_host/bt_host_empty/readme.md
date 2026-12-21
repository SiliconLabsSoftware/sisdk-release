# Host empty

## Features

- Demonstration of the NCP host application
- Starts advertising, and waiting for connection
- Contains a GATT table that can be edited by the GATT editor

## Requirements

- A target device running the Bluetooth - NCP example

## Usage

- Generate and build the example

### Typical invocation and response

```bash
./out/build/debug/bt_host_empty -u /dev/tty.usbmodem0004403482281
```

For complete command line option list, use the -h option.

### Output

If the NCP target is found, the application outputs the following.
This example shows a successful connection opened to a remote device.

```
[I] NCP host initialised.
[I] Press Crtl+C to quit

[I] Rebooting NCP target (0)...
[I] Bluetooth stack booted: v11.0.0+915ab9a7
[I] Bluetooth public device address: 54:DC:E9:1D:3E:5E
[I] Started advertising.
[I] Connection opened.
```

## Resources

[Using the Bluetooth Stack in Network Co-Processor Mode](https://docs.silabs.com/bluetooth/latest/bluetooth-network-coprocessor-mode/)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
