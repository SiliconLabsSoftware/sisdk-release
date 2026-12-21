/***************************************************************************//**
 * @file app_config.h
 * @brief Throughput measurement app configuration file
 *******************************************************************************
 * # License
 * <b>Copyright 2026 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 * The licensor of this software is Silicon Laboratories Inc.
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 ******************************************************************************/
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

// <<< Use Configuration Wizard in Context Menu >>>

// <h> App settings

// <q THROUGHPUT_DEBUG_LOGS_ENABLED> Enable application debug logs
// <i> Default: 0
#define THROUGHPUT_DEBUG_LOGS_ENABLED      (0)

// </h> End App settings

// <h> Measurement parameters

// <o THROUGHPUT_MEASUREMENT_PERIOD_SEC> Measurement period in seconds
// <i> Default: 5
// <i> Define the measurement window duration in seconds
#define THROUGHPUT_MEASUREMENT_PERIOD_SEC      (5)

// </h> End Measurement parameters

// <h> Connect parameters

// <o THROUGHPUT_CONNECT_PAN_ID> Connect PAN ID shared by all devices
// <i> Default: 0x1234
// <i> Define the connect PAN ID shared by all devices
#define THROUGHPUT_CONNECT_PAN_ID      (0x1234)

// <o THROUGHPUT_CONNECT_TX_ADDRESS> 802.15.4 address of the transmitter device
// <i> Default: 0x0001
// <i> Define the 802.15.4 address of the transmitter device
#define THROUGHPUT_CONNECT_TX_ADDRESS      (0x0001)

// <o THROUGHPUT_CONNECT_RX_ADDRESS> 802.15.4 address of the receiver device
// <i> Default: 0x0002
// <i> Define the 802.15.4 address of the receiver device
#define THROUGHPUT_CONNECT_RX_ADDRESS      (0x0002)

// <o THROUGHPUT_CONNECT_TX_POWER> Transmit power in deci-dBm
// <i> Default: 0
// <i> Define the radio transmit power used
#define THROUGHPUT_CONNECT_TX_POWER      (0)

// <o THROUGHPUT_CONNECT_CHANNEL> Radio channel
// <i> Default: 0
// <i> Define the radio channel used when commissioning
#define THROUGHPUT_CONNECT_CHANNEL      (0)

// <a.16 THROUGHPUT_CONNECT_SECURITY_KEY> Security key <0..255> <f.h>
// <i> Default: 0x000102030405060708090A0B0C0D0E0F
// <i> 16-byte AES key imported at startup
#define THROUGHPUT_CONNECT_SECURITY_KEY { \
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, \
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F  \
}

// </h> End Connect parameters

// <<< end of configuration section >>>

#endif // APP_CONFIG_H
 