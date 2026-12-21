# OpenThread BLE Channel Sounding DMP – SoC FreeRTOS

This multiprotocol application supports running OpenThread and Bluetooth Low Energy (BLE) Channel Sounding simultaneously on a single EFR device. The OpenThread stack runs as a Full Thread Device (FTD) and BLE runs as a Channel Sounding RREQ Initiator under FreeRTOS and the multiprotocol RAIL library. It extends the `mp-ot-ble-soc` sample with CS initiator components and provides a shared VCOM CLI for OpenThread and Bluetooth.

The application scans for a stock CS reflector advertising the name `CS RFLCT` (for example `bt_cs_soc_rrsp_reflector`), supports up to 4 reflector connections, and runs one-shot CS ranging per connection (burst / host `-S` style: `max_procedure_count = 1`). Pairing uses BTN0 / BTN1. Distance results are printed on VCOM, and on the WSTK LCD when the board supports the display.

Refer to [Multiprotocol Solution for Thread and Bluetooth on Silicon Labs Devices](https://www.silabs.com/wireless/thread/solutions/multiprotocol) for more information on running Thread and BLE concurrently.
