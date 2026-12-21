/***************************************************************************//**
 * @file
 * @brief app_process.h
 *******************************************************************************
 * # License
 * <b>Copyright 2018 Silicon Laboratories Inc. www.silabs.com</b>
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
#ifndef APP_PROCESS_H
#define APP_PROCESS_H

// -----------------------------------------------------------------------------
//                                   Includes
// -----------------------------------------------------------------------------
#include <stdint.h>
#include "sl_common.h"

// -----------------------------------------------------------------------------
//                              Macros and Typedefs
// -----------------------------------------------------------------------------
typedef struct {
  bool config_changed;
  int8_t cca_threshold;
  uint8_t max_cca_attempts;
  uint8_t min_backoff_exp;
  uint8_t max_backoff_exp;
  uint16_t cca_backoff;
  uint16_t cca_duration;
  uint8_t max_retries;
  uint32_t csma_timeout;
  uint8_t ack_enable;
  bool security;
} connect_mac_params_t;

typedef enum {
  APP_ROLE_NONE = 0,
  APP_ROLE_TRANSMITTER,
  APP_ROLE_RECEIVER
} app_role_t;

typedef enum {
  PACKET_TYPE_COMMAND = 0x00,
  PACKET_TYPE_DATA    = 0x01
} packet_type_t;

/// On-air data frame header: type and frame counter. Payload follows.
#define DATA_PACKET_HEADER_LENGTH 3U

typedef enum {
  CMD_ID_START_MEASUREMENT = 0x01,
  CMD_ID_MEASUREMENT_REPORT = 0x02
} command_id_t;

// -----------------------------------------------------------------------------
//                                Global Variables
// -----------------------------------------------------------------------------
extern connect_mac_params_t mac_params;
extern app_role_t app_role;
extern bool measurement_started;
extern uint16_t frame_length;

// -----------------------------------------------------------------------------
//                          Public Function Declarations
// -----------------------------------------------------------------------------
bool is_device_idle(void);

#endif  // APP_PROCESS_H
