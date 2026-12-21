/***************************************************************************//**
 * @file
 * @brief app_process.c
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
#include <string.h>
#include "app_framework_common.h"
#include "app_assert.h"
#include "app_config.h"
#include "app_log.h"
#include "app_process.h"
#include "sl_sleeptimer.h"
#include "sl_memory_manager.h"
// -----------------------------------------------------------------------------
//                              Macros and Typedefs
// -----------------------------------------------------------------------------

/// Extra RX measurement window so the receiver outlives the transmitter
#define THROUGHPUT_MEASUREMENT_RX_EXTRA_MS 300U
/// Bytes before the transmitter EUI64 in a start-measurement command
#define START_MEASUREMENT_HEADER_LENGTH 2U
/// Timeout for the measurement report in milliseconds
#define THROUGHPUT_MEASUREMENT_REPORT_TIMEOUT_MS 500U
typedef enum {
  TX_STATE_IDLE,
  TX_STATE_START_MEASUREMENT,
  TX_STATE_MEASUREMENT_INIT,
  TX_STATE_MEASUREMENT_IN_PROGRESS,
  TX_STATE_SENDING_COMMAND,
  TX_STATE_WAITING_FOR_REPORT,
  TX_STATE_TEARDOWN,
} transmitter_state_t;

typedef enum {
  RX_STATE_IDLE,
  RX_STATE_MEASUREMENT_IN_PROGRESS,
  RX_STATE_SENDING_REPORT,
  RX_STATE_TEARDOWN,
} receiver_state_t;

// -----------------------------------------------------------------------------
//                          Static Function Declarations
// -----------------------------------------------------------------------------
static void transmitter_state_machine(void);
static void transmitter_incoming_message_callback(EmberIncomingMacMessage *message);
static transmitter_state_t transmitter_next_state(uint8_t last_sent_command_id);
static void allocate_tx_buffer(void);
static void fill_pn9_sequence(uint8_t *buffer, uint16_t length);
static EmberStatus send_start_measurement_command(void);
static EmberStatus send_data_frame(void);
static uint32_t calculate_goodput(uint16_t n_packets);

static void receiver_state_machine(void);
static void receiver_incoming_message_callback(EmberIncomingMacMessage *message);
static EmberStatus send_report_command(uint16_t packets_received);

static bool validate_command(EmberIncomingMacMessage *message, uint8_t command_id);
static void map_transmitter_address(EmberIncomingMacMessage *message);
static bool validate_data_frame(EmberIncomingMacMessage *message);
static sl_status_t start_measurement_timer(uint16_t extra_ms);
static sl_status_t stop_measurement_timer(void);
static sl_status_t start_report_timeout_timer(void);
static sl_status_t stop_report_timeout_timer(void);
static void measurement_timer_callback(sl_sleeptimer_timer_handle_t *handle, void *data);
static void report_timeout_callback(sl_sleeptimer_timer_handle_t *handle, void *data);
static uint16_t get_stack_protocol_overhead(void);
// -----------------------------------------------------------------------------
//                                Global Variables
// -----------------------------------------------------------------------------
connect_mac_params_t mac_params = { 0 };
app_role_t app_role = APP_ROLE_NONE;
bool measurement_started = false;
uint16_t frame_length = 0;

// -----------------------------------------------------------------------------
//                                Static Variables
// -----------------------------------------------------------------------------
static transmitter_state_t transmitter_state = TX_STATE_IDLE;
static receiver_state_t receiver_state = RX_STATE_IDLE;
static bool message_sent = false;
static bool message_sending_failed = false;
static bool measurement_over = false;
static bool report_received = false;
static bool report_timeout = false;
static uint16_t packets_received = 0;
static uint16_t packets_sent = 0;
static EmberStatus errorStatus = EMBER_SUCCESS;
/// Last sent command ID
static uint8_t last_sent_command_id = 0;
/// Last received frame counter from the transmitter
static uint16_t last_received_frame_counter = 0xFFFF;
/// Contiguous data frame passed to the MAC send API
static uint8_t* tx_buffer = NULL;
/// Sleeptimer used for the measurement window
static sl_sleeptimer_timer_handle_t measurement_timer;
/// Sleeptimer used for the timeout of the measurement report
static sl_sleeptimer_timer_handle_t report_timeout_timer;


// -----------------------------------------------------------------------------
//                          Public Function Definitions
// -----------------------------------------------------------------------------
bool is_device_idle(void)
{
  switch (app_role) {
    case APP_ROLE_TRANSMITTER:
      return transmitter_state == TX_STATE_IDLE;
    case APP_ROLE_RECEIVER:
      return receiver_state == RX_STATE_IDLE;
    default:
      return true;
  }
}

/******************************************************************************
 * Application state machine, called infinitely
 *****************************************************************************/
void emberAfTickCallback(void)
{
  switch (app_role) {
    case APP_ROLE_TRANSMITTER:
      transmitter_state_machine();
    break;

    case APP_ROLE_RECEIVER:
      receiver_state_machine();
    break;

    default:
      break;
  }
  #if THROUGHPUT_DEBUG_LOGS_ENABLED
  if (errorStatus != EMBER_SUCCESS) {
    app_log_error("Error status: 0x%02" PRIX8 "\n", errorStatus);
    errorStatus = EMBER_SUCCESS;
  }
  #endif
}

/**************************************************************************//**
 * This function is called to indicate whether an outgoing message was
 * successfully transmitted or to indicate the reason of failure.
 *****************************************************************************/
void emberAfMacMessageSentCallback(EmberStatus status, EmberOutgoingMacMessage *message) 
{
  (void)message;
  if (status == EMBER_SUCCESS) {
    message_sent = true;
  } else {
    errorStatus = status;
    message_sending_failed = true;
  }
}

/******************************************************************************
 * This function is called if a message is received (MAC mode)
 *****************************************************************************/
void emberAfIncomingMacMessageCallback(EmberIncomingMacMessage *message)
{
  switch (app_role) {
    case APP_ROLE_RECEIVER:
      receiver_incoming_message_callback(message);
      break;
    case APP_ROLE_TRANSMITTER:
      transmitter_incoming_message_callback(message);
      break;
    default:
      break;
  }
}

// -----------------------------------------------------------------------------
//                          Static Function Definitions
// -----------------------------------------------------------------------------
static void receiver_incoming_message_callback(EmberIncomingMacMessage *message)
{
  static uint16_t frame_counter;
  switch (receiver_state) 
  {
    case RX_STATE_IDLE: // -----------------------------------------------------
      if (validate_command(message, CMD_ID_START_MEASUREMENT)) {
        app_log_info("Start measurement command received\n");
        map_transmitter_address(message);
        measurement_started = true;
        start_measurement_timer(THROUGHPUT_MEASUREMENT_RX_EXTRA_MS);
        app_log_info("Measurement in progress...\n");
        receiver_state = RX_STATE_MEASUREMENT_IN_PROGRESS;
      }
      break;

    case RX_STATE_MEASUREMENT_IN_PROGRESS: // ----------------------------------
      // the transmitter did not receive the ack, so it retried
      if (validate_command(message, CMD_ID_START_MEASUREMENT)) {
        app_log_info("Start measurement command received\n");
        measurement_started = true;
        stop_measurement_timer();
        start_measurement_timer(THROUGHPUT_MEASUREMENT_RX_EXTRA_MS);
        receiver_state = RX_STATE_MEASUREMENT_IN_PROGRESS;
      }
      if (validate_data_frame(message)) {
        memcpy(&frame_counter, &message->payload[1], sizeof(frame_counter));
        if (frame_counter != last_received_frame_counter) {
          last_received_frame_counter = frame_counter;
          packets_received++;
        }
      }
      break;

    default:
      break;
  }
}


static void transmitter_incoming_message_callback(EmberIncomingMacMessage *message)
{
  if (transmitter_state == TX_STATE_WAITING_FOR_REPORT) {
    if (validate_command(message, CMD_ID_MEASUREMENT_REPORT)) {
        report_received = true;
        memcpy(&packets_received, &message->payload[2], sizeof(packets_received));
      }
  }
}

/******************************************************************************
 * Transmitter state machine
 *****************************************************************************/
static void transmitter_state_machine(void)
{
  static bool first_transmission = true;
  EmberStatus status = EMBER_SUCCESS;
  
  #if THROUGHPUT_DEBUG_LOGS_ENABLED
  static transmitter_state_t previous_state = TX_STATE_IDLE;
  if (previous_state != transmitter_state) {
    app_log_info("State %d -> %d\n", previous_state, transmitter_state);
    previous_state = transmitter_state;
  }
  #endif

  switch (transmitter_state) 
  {
    case TX_STATE_IDLE: // -----------------------------------------------------
      if (measurement_started) {
        measurement_started = false;
        transmitter_state = TX_STATE_START_MEASUREMENT;
      }
      break;

    case TX_STATE_SENDING_COMMAND: // -----------------------------------------
      if (message_sent) {
        message_sent = false;
        transmitter_state = transmitter_next_state(last_sent_command_id);
      }
      if (message_sending_failed) {
        app_log_error("Message send failed, status 0x%02" PRIX8 "\n", errorStatus);
        transmitter_state = TX_STATE_TEARDOWN;
      }
      break;

    case TX_STATE_START_MEASUREMENT: // ---------------------------------------
      status = send_start_measurement_command();
      if (status != EMBER_SUCCESS) {
        app_log_error("Failed to send start measurement command\n");
        transmitter_state = TX_STATE_TEARDOWN;
      } else {
        last_sent_command_id = CMD_ID_START_MEASUREMENT;
        transmitter_state = TX_STATE_SENDING_COMMAND;
      }
      break;

    case TX_STATE_MEASUREMENT_INIT: // ----------------------------------------
      allocate_tx_buffer();
      tx_buffer[0] = PACKET_TYPE_DATA;
      memcpy(&tx_buffer[1], &packets_sent, sizeof(packets_sent));
      fill_pn9_sequence(&tx_buffer[DATA_PACKET_HEADER_LENGTH],
                        frame_length - DATA_PACKET_HEADER_LENGTH);

      if (mac_params.config_changed) {
        mac_params.config_changed = false;
        status = emberSetMacParams(mac_params.cca_threshold,
                          mac_params.max_cca_attempts,
                          mac_params.min_backoff_exp,
                          mac_params.max_backoff_exp,
                          mac_params.cca_backoff,
                          mac_params.cca_duration,
                          mac_params.max_retries,
                          mac_params.csma_timeout,
                          EMBER_MAC_ACK_TIMEOUT_MS * 1000U);
        if (status != EMBER_SUCCESS) {
          app_log_error("Failed to set MAC parameters, status 0x%02" PRIX8 "\n", status);
          transmitter_state = TX_STATE_TEARDOWN;
          break;
        }
      }
      // set flag to trigger first transmission
      first_transmission = true;
      start_measurement_timer(0U);
      app_log_info("Measurement in progress...\n");
      transmitter_state = TX_STATE_MEASUREMENT_IN_PROGRESS;
      break;

    case TX_STATE_MEASUREMENT_IN_PROGRESS: // --------------------------------
      if (first_transmission) {
        first_transmission = false;
        status = send_data_frame();
        if (status != EMBER_SUCCESS) {
          app_log_error("Failed to send data frame, status 0x%02" PRIX8 "\n", status);
          transmitter_state = TX_STATE_TEARDOWN;
          break;
        }
      }
      bool last_transmission_over = message_sent || message_sending_failed;
      if (last_transmission_over) {
        if (message_sent) {
          packets_sent++;
        }
        if (measurement_over) {
          start_report_timeout_timer();
          transmitter_state = TX_STATE_WAITING_FOR_REPORT;
        } else {
          status = send_data_frame();
          if (status != EMBER_SUCCESS) {
            app_log_error("Failed to send data frame, status 0x%02" PRIX8 "\n", status);
            transmitter_state = TX_STATE_TEARDOWN;
            break;
          }
        }
        message_sent = false;
        message_sending_failed = false;
      }
      break;

    case TX_STATE_WAITING_FOR_REPORT: // -------------------------------------
      if (report_received) {
        report_received = false;
        app_log_info("\n");
        app_log_info("************** MEASUREMENT SUMMARY ******************\n");
        app_log_info("Packets sent: %" PRIu16 "\n", packets_sent);
        app_log_info("Packets received: %" PRIu16 "\n", packets_received);
        // TODO: log ACK retries and CSMA retries
        if (packets_sent > 0U) {
          app_log_info("Packet delivery rate: %" PRIu16 ".%" PRIu16 "%%\n",
                       (packets_received * 100U) / packets_sent,
                       ((packets_received * 10000U) / packets_sent) % 100);
        } else {
          app_log_info("Packet delivery rate: n/a\n");
        }
        uint32_t offered_tx_bps = calculate_goodput(packets_sent);
        uint32_t rx_goodput_bps = calculate_goodput(packets_received);
        uint32_t goodput_loss_bps = (offered_tx_bps > rx_goodput_bps)
                                    ? (offered_tx_bps - rx_goodput_bps) : 0U;
        app_log_info("\n");                                    
        app_log_info("TX goodput: %" PRIu32 ".%" PRIu32 " kbits/s\n",
                     (offered_tx_bps + 50) / 1000U,
                     ((offered_tx_bps + 50) / 100) % 10U);
        app_log_info("RX goodput: %" PRIu32 ".%" PRIu32 " kbits/s\n",
                     (rx_goodput_bps + 50) / 1000U,
                     ((rx_goodput_bps + 50) / 100) % 10U);
        app_log_info("Over-the-air loss: %" PRIu32 ".%" PRIu32 " kbits/s\n",
                     (goodput_loss_bps + 50) / 1000U,
                     ((goodput_loss_bps + 50) / 100) % 10U);

        uint16_t overhead_length = get_stack_protocol_overhead();
        uint16_t total_length = frame_length + overhead_length;
        app_log_info("Protocol overhead: %" PRIu16 ".%" PRIu16 "%%\n",
                    (overhead_length * 100U) / total_length,
                    (overhead_length * 10000U / total_length) % 100U);

        app_log_info("*****************************************************\n");
        transmitter_state = TX_STATE_TEARDOWN;
      }
      if (report_timeout) {
        app_log_error("Measurement report timeout\n");
        transmitter_state = TX_STATE_TEARDOWN;
      }
      break;

    case TX_STATE_TEARDOWN: // ------------------------------------------------
      if (tx_buffer != NULL) {
        sl_free(tx_buffer);
        tx_buffer = NULL;
      }
      message_sent = false;
      message_sending_failed = false;
      errorStatus = EMBER_SUCCESS;
      last_sent_command_id = 0;
      report_received = false;
      packets_received = 0;
      first_transmission = true;
      packets_sent = 0;
      (void)stop_measurement_timer();
      (void)stop_report_timeout_timer();
      transmitter_state = TX_STATE_IDLE;
      break;
  }
}


/******************************************************************************
 * Receiver state machine
 *****************************************************************************/
static void receiver_state_machine(void)
{
  EmberStatus status = EMBER_SUCCESS;
  
  #if THROUGHPUT_DEBUG_LOGS_ENABLED
  static receiver_state_t previous_state = RX_STATE_IDLE;
  if (previous_state != receiver_state) {
    app_log_info("State %d -> %d\n", previous_state, receiver_state);
    previous_state = receiver_state;
  }
  #endif
  
  switch (receiver_state) {
    case RX_STATE_IDLE: // -----------------------------------------------------
      break;

    case RX_STATE_MEASUREMENT_IN_PROGRESS: // --------------------------------
      if (measurement_over) {
        app_log_info("Measurement over\n");
        app_log_info("Packets received: %" PRIu16 "\n", packets_received);
        status = send_report_command(packets_received);
        if (status != EMBER_SUCCESS) {
          app_log_error("Failed to send report command, status 0x%02" PRIX8 "\n", status);
          receiver_state = RX_STATE_TEARDOWN;
          break;
        }
        receiver_state = RX_STATE_SENDING_REPORT;
      }
      break;

    case RX_STATE_SENDING_REPORT: // -----------------------------------------
      if (message_sent || message_sending_failed) {
        receiver_state = RX_STATE_TEARDOWN;
      }
      break;

    case RX_STATE_TEARDOWN: // ------------------------------------------------
      measurement_started = false;
      message_sent = false;
      message_sending_failed = false;
      errorStatus = EMBER_SUCCESS;
      packets_received = 0;
      last_received_frame_counter = 0xFFFF;
      (void)stop_measurement_timer();
      receiver_state = RX_STATE_IDLE;
      break;
  }
}


/******************************************************************************
 * Determine the next state for the transmitter
 *****************************************************************************/
static transmitter_state_t transmitter_next_state(uint8_t last_sent_command_id)
{
  switch (last_sent_command_id) {
    case CMD_ID_START_MEASUREMENT:
      return TX_STATE_MEASUREMENT_INIT;
    default:
      return TX_STATE_IDLE;
  }
}

/******************************************************************************
 * Send a start measurement command to the receiver
 *****************************************************************************/
static EmberStatus send_start_measurement_command(void)
{
  EmberMacFrame macFrame = { 0 };
  EmberMessageOptions options = EMBER_OPTIONS_NONE;
  uint8_t command[START_MEASUREMENT_HEADER_LENGTH + EUI64_SIZE] = {
    PACKET_TYPE_COMMAND,
    CMD_ID_START_MEASUREMENT
  };
  EmberStatus status;

  memcpy(&command[START_MEASUREMENT_HEADER_LENGTH], emberGetEui64(), EUI64_SIZE);

  macFrame.srcAddress.mode = EMBER_MAC_ADDRESS_MODE_SHORT;
  macFrame.srcAddress.addr.shortAddress = THROUGHPUT_CONNECT_TX_ADDRESS;
  macFrame.dstAddress.mode = EMBER_MAC_ADDRESS_MODE_SHORT;
  macFrame.dstAddress.addr.shortAddress = THROUGHPUT_CONNECT_RX_ADDRESS;

  options |= EMBER_OPTIONS_ACK_REQUESTED;

  status = emberMacMessageSend(&macFrame,
                               0,
                               sizeof(command),
                               command,
                               options);

  return status;
}

/******************************************************************************
 * Send a measurement report command to the transmitter
 *****************************************************************************/
static EmberStatus send_report_command(uint16_t packets_received)
{
  EmberMacFrame macFrame = { 0 };
  EmberMessageOptions options = EMBER_OPTIONS_NONE;
  uint8_t command[] = { PACKET_TYPE_COMMAND, CMD_ID_MEASUREMENT_REPORT, 0, 0, 0, 0 };
  memcpy(&command[2], &packets_received, sizeof(packets_received));

  EmberStatus status;

  macFrame.srcAddress.mode = EMBER_MAC_ADDRESS_MODE_SHORT;
  macFrame.srcAddress.addr.shortAddress = THROUGHPUT_CONNECT_RX_ADDRESS;
  macFrame.dstAddress.mode = EMBER_MAC_ADDRESS_MODE_SHORT;
  macFrame.dstAddress.addr.shortAddress = THROUGHPUT_CONNECT_TX_ADDRESS;

  options |= EMBER_OPTIONS_ACK_REQUESTED;

  status = emberMacMessageSend(&macFrame,
                               0,
                               sizeof(command),
                               command,
                               options);

  return status;
}

/******************************************************************************
 * Send a data frame
 *****************************************************************************/
 static EmberStatus send_data_frame(void)
 {
    EmberMacFrame macFrame = { 0 };
    EmberMessageOptions options = EMBER_OPTIONS_NONE;
    EmberStatus status = EMBER_SUCCESS;

    macFrame.srcAddress.mode = EMBER_MAC_ADDRESS_MODE_SHORT;
    macFrame.srcAddress.addr.shortAddress = THROUGHPUT_CONNECT_TX_ADDRESS;
    macFrame.dstAddress.mode = EMBER_MAC_ADDRESS_MODE_SHORT;
    macFrame.dstAddress.addr.shortAddress = THROUGHPUT_CONNECT_RX_ADDRESS;

    options |= (mac_params.ack_enable) ? EMBER_OPTIONS_ACK_REQUESTED : EMBER_OPTIONS_NONE;
    options |= (mac_params.security) ? EMBER_OPTIONS_SECURITY_ENABLED : EMBER_OPTIONS_NONE;

    memcpy(&tx_buffer[1], &packets_sent, sizeof(packets_sent));

    status = emberMacMessageSend(&macFrame, 0, frame_length, tx_buffer, options);
    return status;
 }

/******************************************************************************
 * Allocate the tx buffer passed to the MAC send API
 *****************************************************************************/
static void allocate_tx_buffer(void)
{
  // argument check is done in the CLI
  if (tx_buffer != NULL) {
    sl_free(tx_buffer);
  }
  tx_buffer = (uint8_t *)sl_malloc(frame_length);
  app_assert(tx_buffer != NULL, "Failed to allocate tx buffer\n");
}

/******************************************************************************
 * Fill a buffer with an ITU-T O.150 PN9 sequence (x^9 + x^5 + 1, seed 0x1FF)
 *****************************************************************************/
static void fill_pn9_sequence(uint8_t *buffer, uint16_t length)
{
  uint16_t lfsr = 0x01FFU;

  for (uint16_t i = 0U; i < length; i++) {
    uint8_t byte = 0U;
    for (uint8_t bit = 0U; bit < 8U; bit++) {
      uint8_t out_bit = (uint8_t)(lfsr & 0x01U);
      byte |= (uint8_t)(out_bit << bit);
      uint16_t feedback = (uint16_t)((lfsr ^ (lfsr >> 5)) & 0x01U);
      lfsr = (uint16_t)((lfsr >> 1) | (feedback << 8));
    }
    buffer[i] = byte;
  }
}

/******************************************************************************
 * Map the transmitter short address to the EUI64 carried by start measurement
 *****************************************************************************/
static void map_transmitter_address(EmberIncomingMacMessage *message)
{
  EmberEUI64 txLongAddress;
  EmberStatus status;

  if (message->length < (START_MEASUREMENT_HEADER_LENGTH + EUI64_SIZE)) {
    app_log_error("Start measurement command is missing the transmitter EUI64\n");
    return;
  }

  memcpy(txLongAddress,
         &message->payload[START_MEASUREMENT_HEADER_LENGTH],
         EUI64_SIZE);
  status = emberMacAddShortToLongAddressMapping(THROUGHPUT_CONNECT_TX_ADDRESS,
                                                 txLongAddress);
  if (status != EMBER_SUCCESS) {
    app_log_error("Transmitter security mapping failed, status 0x%02" PRIX8 "\n", status);
  }
}

/******************************************************************************
 * Validate a command
 *****************************************************************************/
static bool validate_command(EmberIncomingMacMessage *message, uint8_t command_id)
{
  if (message->payload[0] != PACKET_TYPE_COMMAND) {
    return false;
  }
  if ((message->length >= 2) && (message->payload[1] == command_id)) {
    return true;
  }
  return false;
}

/******************************************************************************
 * Validate a data frame
 *****************************************************************************/
static bool validate_data_frame(EmberIncomingMacMessage *message)
{
  if (message->payload[0] == PACKET_TYPE_DATA) {
    return true;
  }
  return false;
}

/******************************************************************************
 * Start the measurement window timer
 *****************************************************************************/
 static sl_status_t start_measurement_timer(uint16_t extra_ms)
 {
   measurement_over = false;
   return sl_sleeptimer_start_timer_ms(&measurement_timer,
                                       (uint16_t)(THROUGHPUT_MEASUREMENT_PERIOD_SEC * 1000U
                                                  + extra_ms),
                                       measurement_timer_callback,
                                       NULL,
                                       0U,
                                       0U);
 }

 /******************************************************************************
 * Stop the measurement window timer
 *****************************************************************************/
static sl_status_t stop_measurement_timer(void)
{
  measurement_over = false;
  return sl_sleeptimer_stop_timer(&measurement_timer);
}

/******************************************************************************
 * Start the measurement report timeout timer
 *****************************************************************************/
static sl_status_t start_report_timeout_timer(void)
{
  return sl_sleeptimer_start_timer_ms(&report_timeout_timer,
                                       THROUGHPUT_MEASUREMENT_REPORT_TIMEOUT_MS,
                                       report_timeout_callback,
                                       NULL, 0U, 0U);
}

/******************************************************************************
 * Stop the measurement report timeout timer
 *****************************************************************************/
static sl_status_t stop_report_timeout_timer(void)
{
  report_timeout = false;
  return sl_sleeptimer_stop_timer(&report_timeout_timer);
}

 /******************************************************************************
 * Measurement period elapsed callback
 *****************************************************************************/
SL_CODE_RAM static void measurement_timer_callback(sl_sleeptimer_timer_handle_t *handle,
                                                   void *data)
{
  (void)handle;
  (void)data;

  measurement_over = true;
}

/******************************************************************************
 * Measurement report timeout callback
 *****************************************************************************/
SL_CODE_RAM static void report_timeout_callback(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  (void)handle;
  (void)data;
  report_timeout = true;
}

/******************************************************************************
 * Calculate the goodput
 *****************************************************************************/
static uint32_t calculate_goodput(uint16_t n_packets)
{
  uint32_t payload_bits;
  uint16_t period_sec = THROUGHPUT_MEASUREMENT_PERIOD_SEC;

  payload_bits = n_packets * frame_length * 8U;

  if (period_sec == 0U) {
    return 0U;
  }

  return (payload_bits / period_sec);
}


/******************************************************************************
 * Calculate the stack protocol overhead in bytes
 *****************************************************************************/
static uint16_t get_stack_protocol_overhead(void)
{
  // frame control (2)
  // seqn (1)
  // dest PAN ID (2)
  // dest short address (2) 
  // src short address (2)
  uint16_t overhead_length = 9U;

  if (mac_params.security) {
    // aux header (5) + MIC (4)
    overhead_length += 9U;
  }

  return overhead_length;
}


bool emberAfCommonOkToEnterLowPowerCallback(bool enter_em2,
                                            uint32_t duration_ms)
{
  (void)enter_em2;
  (void)duration_ms;

  return false;
}
