/***************************************************************************//**
 * @file
 * @brief app_cli.c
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

// -----------------------------------------------------------------------------
//                                   Includes
// -----------------------------------------------------------------------------
#include <inttypes.h>
#include "ember.h"
#include "app_cli.h"
#include "app_assert.h"
#include "app_process.h"
#include "app_config.h"
#include "app_log.h"

// -----------------------------------------------------------------------------
//                                Static Variables
// -----------------------------------------------------------------------------

// -----------------------------------------------------------------------------
//                          Public Function Definitions
// -----------------------------------------------------------------------------
/******************************************************************************
 * CLI - receiver
 * Select this device as the throughput receiver.
 *****************************************************************************/
void cli_set_receiver(sl_cli_command_arg_t *arguments)
{
  if (!is_device_idle()) {
    app_log_error("Measurement underway, please wait for it to complete\n");
    return;
  }

  EmberNetworkParameters parameters;
  EmberStatus status;

  (void)arguments;
  parameters.panId = THROUGHPUT_CONNECT_PAN_ID;
  parameters.radioTxPower = THROUGHPUT_CONNECT_TX_POWER;
  parameters.radioChannel = THROUGHPUT_CONNECT_CHANNEL;

  emberResetNetworkState();
  status = emberJoinCommissioned(EMBER_MAC_MODE_DEVICE,
                                 THROUGHPUT_CONNECT_RX_ADDRESS,
                                 &parameters);

  app_assert(status == EMBER_SUCCESS, "Receiver commissioning failed, status 0x%02" PRIX8 "\n", status);
  app_log_info("Receiver commissioned, waiting for commands from transmitter...\n");

  app_role = APP_ROLE_RECEIVER;
}

/******************************************************************************
 * CLI - transmitter start_measurement
 * Select this device as the throughput transmitter and start a measurement.
 *****************************************************************************/
void cli_start_measurement(sl_cli_command_arg_t *arguments)
{
  if (!is_device_idle()) {
    app_log_error("Measurement underway, please wait for it to complete\n");
    return;
  }

  EmberNetworkParameters parameters;
  EmberStatus status;
  uint16_t length = sl_cli_get_argument_uint16(arguments, 0);

  parameters.panId = THROUGHPUT_CONNECT_PAN_ID;
  parameters.radioTxPower = THROUGHPUT_CONNECT_TX_POWER;
  parameters.radioChannel = THROUGHPUT_CONNECT_CHANNEL;

  emberResetNetworkState();
  status = emberJoinCommissioned(EMBER_MAC_MODE_DEVICE,
                                 THROUGHPUT_CONNECT_TX_ADDRESS,
                                 &parameters);

  app_assert(status == EMBER_SUCCESS, "Transmitter commissioning failed, status 0x%02" PRIX8 "\n", status);
  app_log_info("Transmitter commissioned\n");

  uint16_t max_payload_length = emberGetMaximumPayloadLength(EMBER_MAC_ADDRESS_MODE_SHORT,
                                                             EMBER_MAC_ADDRESS_MODE_SHORT,
                                                             false,
                                                             mac_params.security);
  app_assert(max_payload_length != 0xFF, "Failed to get maximum payload length\n");

  if (length == 0) {
    frame_length = max_payload_length;
    app_log_info("Frame length set to maximum payload (%" PRIu16 " bytes)\n", max_payload_length);
  } else if (length > max_payload_length) {
    app_log_error("Frame length %" PRIu16 " exceeds maximum payload %" PRIu16 "\n",
                  length,
                  max_payload_length);
    return;
  } else if (length < DATA_PACKET_HEADER_LENGTH) {
    app_log_error("Frame length %" PRIu16 " is less than the data packet header length %" PRIu16 "\n",
                  length,
                  DATA_PACKET_HEADER_LENGTH);
    return;
  } else {
    frame_length = length;
    app_log_info("Frame length set to %" PRIu16 " bytes\n", frame_length);
  }

  app_role = APP_ROLE_TRANSMITTER;
  measurement_started = true;
}

/******************************************************************************
 * CLI - tx security_enable
 * Enable or disable secured frames. 0 disables security.
 *****************************************************************************/
void cli_security_enable(sl_cli_command_arg_t *arguments)
{
  if (!is_device_idle()) {
    app_log_error("Measurement underway, please wait for it to complete\n");
    return;
  }

  uint8_t enable = sl_cli_get_argument_uint8(arguments, 0);

  mac_params.security = (enable != 0);
  if (mac_params.security) {
    app_log_info("Security enabled\n");
  } else {
    app_log_info("Security disabled\n");
  }
}

/******************************************************************************
 * CLI - tx ack_configure
 * Store the ACK timeout. A timeout of 0 disables ACKs.
 *****************************************************************************/
void cli_ack_enable(sl_cli_command_arg_t *arguments)
{
  if (!is_device_idle()) {
    app_log_error("Measurement underway, please wait for it to complete\n");
    return;
  }

  uint8_t enable = sl_cli_get_argument_uint8(arguments, 0);

  mac_params.ack_enable = enable;
  if (mac_params.ack_enable) {
    app_log_info("ACK enabled\n");
  } else {
    app_log_info("ACK disabled\n");
  }
}

/******************************************************************************
 * CLI - tx csma_configure
 * Store the CSMA parameters. max_cca_attempts of 0 disables CSMA.
 *****************************************************************************/
void cli_csma_configure(sl_cli_command_arg_t *arguments)
{
  if (!is_device_idle()) {
    app_log_error("Measurement underway, please wait for it to complete\n");
    return;
  }

  mac_params.config_changed = true;
  mac_params.cca_threshold = sl_cli_get_argument_int8(arguments, 0);
  mac_params.max_cca_attempts = sl_cli_get_argument_uint8(arguments, 1);
  mac_params.min_backoff_exp = sl_cli_get_argument_uint8(arguments, 2);
  mac_params.max_backoff_exp = sl_cli_get_argument_uint8(arguments, 3);
  mac_params.cca_backoff = sl_cli_get_argument_uint16(arguments, 4);
  mac_params.cca_duration = sl_cli_get_argument_uint16(arguments, 5);
  mac_params.max_retries = sl_cli_get_argument_uint8(arguments, 6);
  mac_params.csma_timeout = sl_cli_get_argument_uint32(arguments, 7);

  if (mac_params.max_cca_attempts == 0) {
    app_log_info("CSMA disabled\n");
  } else {
    app_log_info("CSMA enabled\n"
                 "  CCA threshold:             %d\n"
                 "  Max CCA attempts:          %u\n"
                 "  Min CSMA backoff exponent: %u\n"
                 "  Max CSMA backoff exponent: %u\n"
                 "  CCA backoff:               %u\n"
                 "  CCA duration:              %u\n"
                 "  Max retries:               %u\n"
                 "  CSMA timeout:              %lu\n",
                 (int)mac_params.cca_threshold,
                 (unsigned)mac_params.max_cca_attempts,
                 (unsigned)mac_params.min_backoff_exp,
                 (unsigned)mac_params.max_backoff_exp,
                 (unsigned)mac_params.cca_backoff,
                 (unsigned)mac_params.cca_duration,
                 (unsigned)mac_params.max_retries,
                 (unsigned long)mac_params.csma_timeout);
  }
}


