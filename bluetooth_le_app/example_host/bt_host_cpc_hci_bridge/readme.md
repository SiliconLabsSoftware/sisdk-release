# CPC HCI Bridge

## Features

- Creates a bridge between the CPC daemon and the Bluetooth stack of the host.

## Requirements

- CPC daemon
- Target device with Bluetooth - RCP example loaded
- Linux OS as host platform with BlueZ stack
- Package dependencies
    - bluetooth
    - bluez
    - bluez-tools
    - rfkill
    - libbluetooth-dev

## Limitations

Since CPCd only runs on Linux, this application can only built and run on that platform.

## Usage

- Install the packages
- Build and install CPCd. This is a standard cmake procedure
- Generate and build the Bluetooth - CPC HCI bridge application
- Start CPCd
- Start the Bluetooth - CPC HCI bridge application

Running cpc-hci-bridge connects to CPCd using the standard instance name cpcd_0.

### Example invocation

```bash
bt_host_cpc_hci_bridge
```

opens a CPC endpoint to the BLE RCP running on
the EFR, and creates a numbered virtual serial device on the host, for example /dev/
pts/2. The actual number may vary.

Next, you should attach the Bluetooth stack of the host to the bridge.

```bash
sudo hciattach <device> any
```

After attaching the Bluetooth stack, you can start the Bluetooth CLI utility.

```
sudo bluetoothctl
```

## Resources

[Multiprotocol Co-Processor](https://docs.silabs.com/multiprotocol/latest/multiprotocol-solution-linux/)

[Using the CPC daemon](https://docs.silabs.com/zigbee/latest/using-co-processor-communication-daemon/)

[CPC daemon repository](https://github.com/SiliconLabsSoftware/cpc-daemon)

[Developing with Silicon Labs Bluetooth Low Energy (LE)](https://docs.silabs.com/bluetooth/latest/)

[Bluetooth Developer Journey](https://www.silabs.com/wireless/bluetooth/bluetooth-developer-journey/)

For Simplicity Studio 6 development, check the [Simplicity Studio 6 Overview](https://docs.silabs.com/ssv6ug/latest/ssv6ug-overview/) and the [Simplicity Studio Extension for VS Code](https://docs.silabs.com/ss-vscode/latest/ss-vscode-start/).

To learn the Bluetooth technology basics, see [Bluetooth LE Fundamentals](https://docs.silabs.com/bluetooth/latest/bluetooth-le-fundamentals/).

## Report Bugs & Get Support

You are always encouraged and welcome to report any issues you found to us via [Silicon Labs Community](https://www.silabs.com/community).
