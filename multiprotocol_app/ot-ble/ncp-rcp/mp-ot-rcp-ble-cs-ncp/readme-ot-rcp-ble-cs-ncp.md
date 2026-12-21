# OpenThread RCP + BLE CS NCP – UART (DMP)

This multiprotocol application supports running OpenThread and Bluetooth Low Energy (BLE) stacks simultaneously with Linux hosts. The OpenThread stack runs as a Radio Co-Processor (RCP) on the EFR device, while BLE runs as a full Network Co-Processor (NCP) exposing BGAPI with Channel Sounding (CS) support; the OpenThread and Bluetooth host stacks run on the host processor. It leverages Silicon Labs multiprotocol capabilities to enable concurrent operation of Thread and BLE.

Communication with the OpenThread and Bluetooth host applications is enabled using the Co-Processor Communication protocol (CPC), which acts as a protocol multiplexer and serial transport layer. The host applications connect to the CPC daemon, which in turn connects to the EFR via a UART or EUSART link. Channel Sounding uses the CS Application Control Protocol (ACP) with `bt_cs_host_acp` on the host; the GATT database is owned by the host. Use `bt_cs_host_acp` with `host_ncp_cpc` for BLE CS, and an OpenThread host over CPC (for example `ot-cli`). Start the BLE host before OpenThread.

Refer to [Multiprotocol Solution for Thread and Bluetooth on Silicon Labs Devices](https://www.silabs.com/wireless/thread/solutions/multiprotocol) for more information on running Thread and BLE concurrently with a multiprotocol co-processor.
