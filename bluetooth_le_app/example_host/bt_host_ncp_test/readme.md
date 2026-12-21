# Host NCP test

## Features

- Demonstrates the usage of user NCP commands, and
- demonstrates how to implement a simple application to test NCP
  performance using the default user commands.

## Requirements

- NCP target EFR device

## Usage

```bash
bt_host_ncp_test -u <serial_port> -c <command_id>
```

Replace <serial_port> with your actual serial port device, and supply a valid command
id as <command_id>.

Valid commands are
- 1: Periodic Async
- 3: Get Board Name
- 5: Periodic Sync

For a complete list of command line options, use the `-h` option.

## Resources

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
