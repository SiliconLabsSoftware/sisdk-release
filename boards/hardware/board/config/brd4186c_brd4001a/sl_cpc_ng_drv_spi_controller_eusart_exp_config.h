/***************************************************************************/ /**
 * @file
 * @brief CPC SPI Controller EUSART driver configuration file.
 *******************************************************************************
 * # License
 * <b>Copyright 2020 Silicon Laboratories Inc. www.silabs.com</b>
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

#ifndef SL_CPC_NG_DRV_SPI_CONTROLLER_EUSART_EXP_CONFIG_H
#define SL_CPC_NG_DRV_SPI_CONTROLLER_EUSART_EXP_CONFIG_H

#include "sl_cpc_config.h"

// <<< Use Configuration Wizard in Context Menu >>>

// <h> CPC-Primary SPI Driver Configuration

// <o SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_RX_QUEUE_SIZE> Number of frame that can be queued in the driver receive queue
// <i> A greater number decreases the chances of retransmission due to dropped frames at the cost of memory footprint
// <i> Default : 10
// <d> 10
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_RX_QUEUE_SIZE 10

// <o SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_TX_QUEUE_SIZE> Number of frame that can be queued in the driver transmit queue
// <i> A greater number increases the transmission responsiveness at the cost of memory footprint
// <i> Default : 10
// <d> 10
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_TX_QUEUE_SIZE 10
// </h>

// <h> Frame pool configuration

// <o SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_RX_FRAME_POOL_COUNT> RX frame pool size
// <i> Default: 20
// <i> Number of CPC RX frames that can be allocated for this SPI instance
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_RX_FRAME_POOL_COUNT 20

// <o SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_TX_FRAME_POOL_COUNT> TX frame pool size
// <i> Default: 20
// <i> Number of CPC TX frames that can be allocated for this SPI instance
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_TX_FRAME_POOL_COUNT 20
// </h>

// <h> SPI bus configuration

// <o SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_MAX_BITRATE> SPI maximum bitrate
// <i> Default: 0
// <i> Optional upper limit on the negotiated SPI bitrate.
// <i> Set to 0 for no maximum bitrate limit.
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_MAX_BITRATE 0
// </h>

// </h>
// <<< end of configuration section >>>

// <<< sl:start pin_tool >>>
// <gpio> SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_IRQ
// $[GPIO_SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_IRQ]
// EXP Header 9
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_IRQ_PORT SL_GPIO_PORT_D
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_IRQ_PIN 2
// [GPIO_SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_IRQ]$

// <eusart signal=COPI,CIPO,SCLK,(CS)> SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP
// $[EUSART_SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP]
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_PERIPHERAL EUSART1
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_PERIPHERAL_NO 1

// EXP Header 4
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_COPI_PORT SL_GPIO_PORT_C
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_COPI_PIN 1

// EXP Header 6
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_CIPO_PORT SL_GPIO_PORT_C
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_CIPO_PIN 2

// EXP Header 8
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_SCLK_PORT SL_GPIO_PORT_C
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_SCLK_PIN 3

// EXP Header 10
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_CS_PORT SL_GPIO_PORT_C
#define SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP_CS_PIN 0
// [EUSART_SL_CPC_DRV_SPI_CONTROLLER_EUSART_EXP]$
// <<< sl:end pin_tool >>>

#endif /* SL_CPC_NG_DRV_SPI_CONTROLLER_EUSART_EXP_CONFIG_H */
