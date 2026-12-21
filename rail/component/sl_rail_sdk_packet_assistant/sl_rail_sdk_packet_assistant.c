/***************************************************************************//**
 * @file sl_rail_sdk_packet_assistant.c
 * @brief RAIL SDK - RAIL Packet Assistant Component
 *******************************************************************************
 * # License
 * <b>Copyright 2022 Silicon Laboratories Inc. www.silabs.com</b>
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
#include "sl_rail_sdk_packet_assistant.h"
#include "sl_rail_sdk_packet_assistant_config.h"
#include "sl_component_catalog.h"

#if defined(SL_CATALOG_APP_LOG_PRESENT)
#include "app_log.h"
#endif
#if defined(SL_CATALOG_APP_ASSERT_PRESENT)
#include "app_assert.h"
#endif

// -----------------------------------------------------------------------------
//                              Macros and Typedefs
// -----------------------------------------------------------------------------
typedef uint16_t (*unpack_packet_func_t)(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload);
typedef void (*prepare_packet_func_t)(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length);

/// Longest PHR written ahead of the payload (SUN OFDM / SUN OQPSK).
#define SL_PACKET_ASSISTANT_PHR_BUFFER_SIZE (4U)

/// Internal PHY types resolved from stackInfo (shared by select_phy and get_phr_length).
typedef enum {
  PACKET_ASSISTANT_PHY_UNSUPPORTED = 0,
  PACKET_ASSISTANT_PHY_BASE,
  PACKET_ASSISTANT_PHY_SUN_OQPSK,
  PACKET_ASSISTANT_PHY_SUN_OFDM,
  PACKET_ASSISTANT_PHY_SUN_FSK,
  PACKET_ASSISTANT_PHY_SIDEWALK,
  PACKET_ASSISTANT_PHY_STD_CONNECT,
  PACKET_ASSISTANT_PHY_STD_2_4GHZ,
  PACKET_ASSISTANT_PHY_LONGRANGE,
  PACKET_ASSISTANT_PHY_BPSK,
} phy_type_t;

// -----------------------------------------------------------------------------
//                          Static Function Declarations
// -----------------------------------------------------------------------------
static phy_type_t resolve_phy_type(const uint8_t *stack_info);
static uint16_t unpack_packet_sun_fsk(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload);
static void prepare_packet_sun_fsk(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length);
static uint16_t unpack_packet_sun_ofdm(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload);
static void prepare_packet_sun_ofdm(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length);
static uint16_t unpack_packet_sun_oqpsk(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload);
static void prepare_packet_sun_oqpsk(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length);
static uint16_t unpack_packet_sidewalk(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload);
static void prepare_packet_sidewalk(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length);
static uint16_t unpack_packet_std_1byte_phr(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload);
static void prepare_packet_std_1byte_phr(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length);
static uint16_t unpack_packet_base(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload);
static void prepare_packet_base(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length);
static uint16_t write_phr_and_payload_to_fifo(sl_rail_handle_t rail_handle,
                                              const uint8_t *phr,
                                              uint8_t phr_size,
                                              uint8_t *payload,
                                              uint16_t length);

// -----------------------------------------------------------------------------
//                                Global Variables
// -----------------------------------------------------------------------------
unpack_packet_func_t unpack_packet_fnc = NULL;
prepare_packet_func_t prepare_packet_fnc = NULL;
// -----------------------------------------------------------------------------
//                                Static Variables
// -----------------------------------------------------------------------------
static uint8_t print_packet_info = SL_PACKET_ASSISTANT_PRINT_PACKET_INFO;

static int16_t selected_phy_index = -1;

static uint8_t sun_fsk_fcs = SL_PACKET_ASSISTANT_SUN_FSK_FCS_TYPE;
static uint8_t sun_fsk_whitening = SL_PACKET_ASSISTANT_SUN_FSK_WHITENING;
static uint8_t sun_ofdm_rate = SL_PACKET_ASSISTANT_SUN_OFDM_RATE;
// rate: 5 bits wide, The Rate field (RA4-RA0) specifies the data rate of the payload and is equal to the numerical value of the MCS
// 0x0 BPSK, coding rate 1/2, 4 x frequency repetition
// 0x1 BPSK, coding rate 1/2, 2 x frequency repetition
// 0x2 QPSK, coding rate 1/2, 2 x frequency repetition
// 0x3 QPSK, coding rate 1/2
// 0x4 QPSK, coding rate 3/4
// 0x5 16-QAM, coding rate 1/2
// 0x6 16-QAM, coding rate 3/4
static uint8_t sun_ofdm_scrambler = SL_PACKET_ASSISTANT_SUN_OFDM_SCRAMBLER; // scrambler: 2 bits wide, The Scrambler field (S1-S0) specifies the scrambling seed
static bool sun_oqpsk_spreading_mode = (bool)SL_PACKET_ASSISTANT_SUN_OQPSK_SPREADINGMODE;
static uint8_t sun_oqpsk_rate_mode = SL_PACKET_ASSISTANT_SUN_OQPSK_RATEMODE; // rateMode: 2 bits wide
static uint8_t sidewalk_fcs_type = SL_PACKET_ASSISTANT_SIDEWALK_FSK_FCS_TYPE;
static uint8_t sidewalk_whitening = SL_PACKET_ASSISTANT_SIDEWALK_FSK_WHITENING;

// -----------------------------------------------------------------------------
//                          Public Function Definitions
// -----------------------------------------------------------------------------
sl_status_t sl_packet_assistant_prepare_packet(sl_rail_handle_t rail_handle, uint8_t *payload, uint16_t length)
{
  if (prepare_packet_fnc == NULL) {
#if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_error("sl_packet_assistant_prepare_packet: A PHY has to be selected first\n");
#endif
    return SL_STATUS_INVALID_STATE;
  }
  if (length > SL_PACKET_ASSISTANT_MAX_TX_FRAME_SIZE) {
#if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_error("sl_packet_assistant_prepare_packet: payload length exceeds SL_PACKET_ASSISTANT_MAX_TX_FRAME_SIZE\n");
#endif
    return SL_STATUS_INVALID_PARAMETER;
  }
  prepare_packet_fnc(rail_handle, payload, length);
  return SL_STATUS_OK;
}

sl_status_t sl_packet_assistant_unpack_packet(sl_rail_handle_t rail_handle,
                                           const sl_rail_rx_packet_info_t *packet_information,
                                           uint8_t *rx_buffer,
                                           uint8_t **start_of_payload,
                                           uint16_t *payload_size)
{
  if (unpack_packet_fnc == NULL) {
#if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_error("sl_packet_assistant_unpack_packet: A PHY has to be selected first\n");
#endif
    return SL_STATUS_INVALID_STATE;
  }
  *payload_size = unpack_packet_fnc(rail_handle, rx_buffer, packet_information, start_of_payload);
  return SL_STATUS_OK;
}

sl_status_t sl_packet_assistant_select_phy(uint8_t new_phy_index)
{
  phy_type_t phy_type;

  if ((channelConfigs[new_phy_index] == NULL)
      || (channelConfigs[new_phy_index]->configs == NULL)
      || (channelConfigs[new_phy_index]->configs[0].stackInfo == NULL)) {
#if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_error("sl_packet_assistant_select_phy: PHY is not supported\n");
#endif
    unpack_packet_fnc = NULL;
    prepare_packet_fnc = NULL;
    selected_phy_index = -1;
    return SL_STATUS_NOT_SUPPORTED;
  }

  phy_type = resolve_phy_type(channelConfigs[new_phy_index]->configs[0].stackInfo);

  switch (phy_type) {
    case PACKET_ASSISTANT_PHY_SUN_OQPSK:
      unpack_packet_fnc = &unpack_packet_sun_oqpsk;
      prepare_packet_fnc = &prepare_packet_sun_oqpsk;
      break;
    case PACKET_ASSISTANT_PHY_SUN_OFDM:
      unpack_packet_fnc = &unpack_packet_sun_ofdm;
      prepare_packet_fnc = &prepare_packet_sun_ofdm;
      break;
    case PACKET_ASSISTANT_PHY_SUN_FSK:
      unpack_packet_fnc = &unpack_packet_sun_fsk;
      prepare_packet_fnc = &prepare_packet_sun_fsk;
      break;
    case PACKET_ASSISTANT_PHY_SIDEWALK:
      unpack_packet_fnc = &unpack_packet_sidewalk;
      prepare_packet_fnc = &prepare_packet_sidewalk;
      break;
    case PACKET_ASSISTANT_PHY_STD_CONNECT:
    case PACKET_ASSISTANT_PHY_STD_2_4GHZ:
    case PACKET_ASSISTANT_PHY_LONGRANGE:
    case PACKET_ASSISTANT_PHY_BPSK:
      unpack_packet_fnc = &unpack_packet_std_1byte_phr;
      prepare_packet_fnc = &prepare_packet_std_1byte_phr;
      break;
    case PACKET_ASSISTANT_PHY_BASE:
      unpack_packet_fnc = &unpack_packet_base;
      prepare_packet_fnc = &prepare_packet_base;
      break;
    case PACKET_ASSISTANT_PHY_UNSUPPORTED:
    default:
      unpack_packet_fnc = NULL;
      prepare_packet_fnc = NULL;
      selected_phy_index = -1;
#if defined(SL_CATALOG_APP_LOG_PRESENT)
      app_log_error("sl_packet_assistant_select_phy: PHY is not supported\n");
#endif
      return SL_STATUS_NOT_SUPPORTED;
  }
  selected_phy_index = new_phy_index;

  return SL_STATUS_OK;
}

void sl_packet_assistant_init(void)
{
  sl_status_t status = sl_packet_assistant_select_phy(0);
#if defined(SL_CATALOG_APP_ASSERT_PRESENT)
  app_assert(status == SL_STATUS_OK, "sl_packet_assistant_select_phy failed\n");
#else
  (void)status;
#endif
}

int8_t sl_packet_assistant_get_phr_length(void)
{
  phy_type_t phy_type;

  if (selected_phy_index == -1) {
#if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_error("sl_packet_assistant_get_phr_length: A PHY has to be selected first\n");
#endif
    return -1;
  }

  if ((channelConfigs[selected_phy_index] == NULL)
      || (channelConfigs[selected_phy_index]->configs == NULL)
      || (channelConfigs[selected_phy_index]->configs[0].stackInfo == NULL)) {
    return -1;
  }

  phy_type = resolve_phy_type(channelConfigs[selected_phy_index]->configs[0].stackInfo);

  switch (phy_type) {
    case PACKET_ASSISTANT_PHY_SUN_OQPSK:
    case PACKET_ASSISTANT_PHY_SUN_OFDM:
      return 4;
    case PACKET_ASSISTANT_PHY_SUN_FSK:
    case PACKET_ASSISTANT_PHY_SIDEWALK:
      return 2;
    case PACKET_ASSISTANT_PHY_STD_CONNECT:
    case PACKET_ASSISTANT_PHY_STD_2_4GHZ:
    case PACKET_ASSISTANT_PHY_LONGRANGE:
    case PACKET_ASSISTANT_PHY_BPSK:
      return 1;
    case PACKET_ASSISTANT_PHY_BASE:
      return 0;
    case PACKET_ASSISTANT_PHY_UNSUPPORTED:
    default:
      return -1;
  }
}

uint8_t sl_packet_assistant_get_print_packet_info(void)
{
  return print_packet_info;
}

void sl_packet_assistant_set_print_packet_info(uint8_t new_print_packet_info)
{
  print_packet_info = new_print_packet_info;
}

uint8_t sl_packet_assistant_get_sun_fsk_fcs(void)
{
  return sun_fsk_fcs;
}

uint8_t sl_packet_assistant_set_sun_fsk_fcs(uint8_t new_fcs)
{
  sun_fsk_fcs = (new_fcs == 0) ? 0 : 1;
  return 1;
}

uint8_t sl_packet_assistant_get_sun_fsk_whitening(void)
{
  return sun_fsk_whitening;
}

uint8_t sl_packet_assistant_set_sun_fsk_whitening(uint8_t new_whitening)
{
  sun_fsk_whitening = (new_whitening == 0) ? 0 : 1;
  return 1;
}

uint8_t sl_packet_assistant_get_sun_ofdm_rate(void)
{
  return sun_ofdm_rate;
}

uint8_t sl_packet_assistant_set_sun_ofdm_rate(uint8_t new_rate)
{
  if (new_rate < 0x7) {
    sun_ofdm_rate = new_rate;
    return 1;
  } else {
    return 0;
  }
}

uint8_t sl_packet_assistant_get_sun_ofdm_scrambler(void)
{
  return sun_ofdm_scrambler;
}

uint8_t sl_packet_assistant_set_sun_ofdm_scrambler(uint8_t new_scrambler)
{
  sun_ofdm_scrambler = (new_scrambler & 0x3);
  return 1;
}

uint8_t sl_packet_assistant_get_sun_oqpsk_spreading_mode(void)
{
  return sun_oqpsk_spreading_mode;
}

uint8_t sl_packet_assistant_set_sun_oqpsk_spreading_mode(uint8_t new_spreading_mode)
{
  sun_oqpsk_spreading_mode = (new_spreading_mode == 0) ? false : true;
  return 1;
}

uint8_t sl_packet_assistant_get_sun_oqpsk_rate_mode(void)
{
  return sun_oqpsk_rate_mode;
}

uint8_t sl_packet_assistant_set_sun_oqpsk_rate_mode(uint8_t new_rate_mode)
{
  sun_oqpsk_rate_mode = (new_rate_mode & 0x3);
  return 1;
}

uint8_t sl_packet_assistant_get_sidewalk_fcs_type(void)
{
  return sidewalk_fcs_type;
}

uint8_t sl_packet_assistant_set_sidewalk_fcs_type(uint8_t new_fcs)
{
  sidewalk_fcs_type = (new_fcs == 0) ? 0 : 1;
  return 1;
}

uint8_t sl_packet_assistant_get_sidewalk_whitening(void)
{
  return sidewalk_whitening;
}

uint8_t sl_packet_assistant_set_sidewalk_whitening(uint8_t new_whitening)
{
  sidewalk_whitening = (new_whitening == 0) ? 0 : 1;
  return 1;
}

// -----------------------------------------------------------------------------
//                          Static Function Definitions
// -----------------------------------------------------------------------------
/******************************************************************************
 * Resolve the packet-assistant PHY type from stackInfo protocol/variant bytes.
 *****************************************************************************/
static phy_type_t resolve_phy_type(const uint8_t *stack_info)
{
  switch (stack_info[0]) {
    case CUSTOM_AND_SUN_OQPSK:
      if (stack_info[1] == 0x60 || stack_info[1] == 0x70) {
        return PACKET_ASSISTANT_PHY_SUN_OQPSK;
      }
      return PACKET_ASSISTANT_PHY_BASE;
    case WISUN:
      if (stack_info[1] >= 0x20) {
        return PACKET_ASSISTANT_PHY_SUN_OFDM;
      }
      return PACKET_ASSISTANT_PHY_SUN_FSK;
    case SIDEWALK:
      return PACKET_ASSISTANT_PHY_SIDEWALK;
    case CONNECT:
      if (stack_info[1] >= 0x20) {
        return PACKET_ASSISTANT_PHY_SUN_OFDM;
      } else if (stack_info[1] == 0x01) {
        return PACKET_ASSISTANT_PHY_SUN_FSK;
      }
      return PACKET_ASSISTANT_PHY_STD_CONNECT;
    case ZIGBEE:
      if (stack_info[1] == 0x0e ||
          stack_info[1] == 0x02 ||
          stack_info[1] == 0x01) {
        // Standard 2.4 GHz PHYs
        return PACKET_ASSISTANT_PHY_STD_2_4GHZ;
      } else if (stack_info[1] == 0x85 ||
                 stack_info[1] == 0x86) {
        // UK Metering PHYs - uses the same frame format as SUN-FSK
        // TODO: to be implemented
        return PACKET_ASSISTANT_PHY_UNSUPPORTED;
      }
      return PACKET_ASSISTANT_PHY_UNSUPPORTED;
    case LONGRANGE:
      return PACKET_ASSISTANT_PHY_LONGRANGE;
    case BPSK:
      return PACKET_ASSISTANT_PHY_BPSK;
    default:
      return PACKET_ASSISTANT_PHY_UNSUPPORTED;
  }
}

/******************************************************************************
 * The API helps to unpack the received packet, point to the payload and returns the length.
 *****************************************************************************/
static uint16_t unpack_packet_sun_fsk(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload)
{
  uint16_t payload_size = 0;

  sl_rail_status_t result = sl_rail_copy_rx_packet(rail_handle, rx_buffer, packet_information);
  if (result != SL_RAIL_STATUS_NO_ERROR) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_warning("sl_rail_copy_rx_packet failed with error: 0x%08" PRIX32 "\n", result);
    #endif
  }
  uint8_t fcsType = 0U;
  uint8_t whitening = 0U;
  *start_of_payload
    = sl_rail_sdk_802154_packet_unpack_sunfsk_ppdu(packet_information,
                                                   &fcsType,
                                                   &whitening,
                                                   &payload_size,
                                                   rx_buffer);
  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SUN_FSK Packet is ready, %" PRIu16 " bytes payload read with %" PRIu8 " fcsType and whitening %s\n ",
                  payload_size,
                  fcsType,
                  (whitening > 0) ? "ON" : "OFF");
    #endif
  }
  return payload_size;
}

/******************************************************************************
 * Write the PHR into the RAIL TX FIFO, then append the payload.
 *****************************************************************************/
static uint16_t write_phr_and_payload_to_fifo(sl_rail_handle_t rail_handle,
                                              const uint8_t *phr,
                                              uint8_t phr_size,
                                              uint8_t *payload,
                                              uint16_t length)
{
  uint16_t bytes_written_in_fifo = 0;
  
  bytes_written_in_fifo = sl_rail_write_tx_fifo(rail_handle, phr, phr_size, true);
  bytes_written_in_fifo += sl_rail_write_tx_fifo(rail_handle, payload, length, false);
  #if defined(SL_CATALOG_APP_ASSERT_PRESENT)
  uint16_t expected_bytes = (uint16_t)phr_size + length;
  app_assert(bytes_written_in_fifo == expected_bytes,
             "sl_rail_write_tx_fifo() failed to write in fifo (%" PRIu16 " bytes instead of %" PRIu16 " bytes)\n",
             bytes_written_in_fifo,
             expected_bytes);
  #endif

  return bytes_written_in_fifo;
}

/******************************************************************************
 * The API prepares the packet for sending and load it in the RAIL TX FIFO
 *****************************************************************************/
static void prepare_packet_sun_fsk(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length)
{
  uint8_t phr_buffer[SL_PACKET_ASSISTANT_PHR_BUFFER_SIZE];
  uint8_t phr_size = 0U;
  uint16_t bytes_written_in_fifo = 0;

  if (sl_rail_sdk_802154_packet_pack_sunfsk_phr(sun_fsk_fcs,
                                               sun_fsk_whitening,
                                               length,
                                               phr_buffer,
                                               &phr_size) != SL_RAIL_SDK_802154_PACKET_OK) {
    return;
  }
  bytes_written_in_fifo = write_phr_and_payload_to_fifo(rail_handle,
                                                        phr_buffer,
                                                        phr_size,
                                                        out_data,
                                                        length);

  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SUN_FSK Packet is ready, %" PRIu16 " bytes written with %" PRIu8 " fcsType and whitening %s\n ",
                  bytes_written_in_fifo,
                  sun_fsk_fcs,
                  (sun_fsk_whitening > 0) ? "ON" : "OFF");
    #endif
  }

  #if !defined(SL_CATALOG_APP_LOG_PRESENT)
  // Avoid unused variable warning
  (void)bytes_written_in_fifo;
  #endif
}

/******************************************************************************
 * The API helps to unpack the received packet, point to the payload and returns the length.
 *****************************************************************************/
static uint16_t unpack_packet_sun_ofdm(sl_rail_handle_t rail_handle, uint8_t *rx_buffer,
                                  const sl_rail_rx_packet_info_t *packet_information,
                                  uint8_t **start_of_payload)
{
  uint16_t payload_size = 0U;
  uint8_t rate = 0U;
  uint8_t scrambler = 0U;

  sl_rail_status_t result = sl_rail_copy_rx_packet(rail_handle, rx_buffer, packet_information);
  if (result != SL_RAIL_STATUS_NO_ERROR) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_warning("sl_rail_copy_rx_packet failed with error: 0x%08" PRIX32 "\n", result);
    #endif
  }
  *start_of_payload = sl_rail_sdk_802154_packet_unpack_ofdm_ppdu(packet_information,
                                                                &rate,
                                                                &scrambler,
                                                                &payload_size,
                                                                rx_buffer);
  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SUN_OFDM Packet is ready, %" PRIu16 " bytes payload read with %" PRIu8 " rate and %" PRIu8 " scrambler\n ",
                  payload_size,
                  rate,
                  scrambler);
    #endif
  }
  return payload_size;
}

/******************************************************************************
 * The API prepares the packet for sending and load it in the RAIL TX FIFO
 *****************************************************************************/
static void prepare_packet_sun_ofdm(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length)
{
  uint8_t phr_buffer[SL_PACKET_ASSISTANT_PHR_BUFFER_SIZE];
  uint8_t phr_size = 0U;
  uint16_t bytes_written_in_fifo = 0;

  if (sl_rail_sdk_802154_packet_pack_ofdm_phr(sun_ofdm_rate,
                                             sun_ofdm_scrambler,
                                             length,
                                             phr_buffer,
                                             &phr_size) != SL_RAIL_SDK_802154_PACKET_OK) {
    return;
  }
  bytes_written_in_fifo = write_phr_and_payload_to_fifo(rail_handle,
                                                        phr_buffer,
                                                        phr_size,
                                                        out_data,
                                                        length);

  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SUN_OFDM Packet is ready, %" PRIu16 " bytes written with %" PRIu8 " rate and %" PRIu8 " scrambler\n ",
                  bytes_written_in_fifo,
                  sun_ofdm_rate,
                  sun_ofdm_scrambler);
    #endif
  }

  #if !defined(SL_CATALOG_APP_LOG_PRESENT)
  // Avoid unused variable warning
  (void)bytes_written_in_fifo;
  #endif
}

/******************************************************************************
 * The API helps to unpack the received packet, point to the payload and returns the length.
 *****************************************************************************/
static uint16_t unpack_packet_sun_oqpsk(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload)
{
  uint16_t payload_size = 0U;
  bool spreadingMode = false;
  uint8_t rateMode = 0U;

  sl_rail_status_t result = sl_rail_copy_rx_packet(rail_handle, rx_buffer, packet_information);
  if (result != SL_RAIL_STATUS_NO_ERROR) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_warning("sl_rail_copy_rx_packet failed with error: 0x%08" PRIX32 "\n", result);
    #endif
  }
  *start_of_payload = sl_rail_sdk_802154_packet_unpack_oqpsk_ppdu(packet_information,
                                                                 &spreadingMode,
                                                                 &rateMode,
                                                                 &payload_size,
                                                                 rx_buffer);
  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SUN_OQPSK Packet is ready, %" PRIu16 " bytes payload read with spreading mode %s and %" PRIu8 " rate mode\n ",
                 payload_size,
                 spreadingMode ? "ON" : "OFF",
                 rateMode);
    #endif
  }
  return payload_size;
}

/******************************************************************************
 * The API prepares the packet for sending and load it in the RAIL TX FIFO
 *****************************************************************************/
static void prepare_packet_sun_oqpsk(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length)
{
  uint8_t phr_buffer[SL_PACKET_ASSISTANT_PHR_BUFFER_SIZE];
  uint8_t phr_size = 0U;
  uint16_t bytes_written_in_fifo = 0;

  if (sl_rail_sdk_802154_packet_pack_oqpsk_phr(sun_oqpsk_spreading_mode,
                                              sun_oqpsk_rate_mode,
                                              length,
                                              phr_buffer,
                                              &phr_size) != SL_RAIL_SDK_802154_PACKET_OK) {
    return;
  }
  bytes_written_in_fifo = write_phr_and_payload_to_fifo(rail_handle,
                                                        phr_buffer,
                                                        phr_size,
                                                        out_data,
                                                        length);

  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SUN_OQPSK Packet is ready, %" PRIu16 " bytes written with spreading mode %s and %" PRIu8 " rate mode\n ",
                 bytes_written_in_fifo,
                 sun_oqpsk_spreading_mode ? "ON" : "OFF",
                 sun_oqpsk_rate_mode);
    #endif
  }

  #if !defined(SL_CATALOG_APP_LOG_PRESENT)
  // Avoid unused variable warning
  (void)bytes_written_in_fifo;
  #endif
}

/******************************************************************************
 * The API helps to unpack the received packet, point to the payload and returns the length.
 *****************************************************************************/
static uint16_t unpack_packet_sidewalk(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload)
{
  uint16_t payload_size = 0;

  sl_rail_status_t result = sl_rail_copy_rx_packet(rail_handle, rx_buffer, packet_information);
  if (result != SL_RAIL_STATUS_NO_ERROR) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_warning("sl_rail_copy_rx_packet failed with error: 0x%08" PRIX32 "\n", result);
    #endif
  }
  uint8_t fcsType = 0U;
  uint8_t whitening = 0U;
  *start_of_payload
    = sl_rail_sdk_802154_packet_unpack_sidewalk_ppdu(packet_information,
                                                     &fcsType,
                                                     &whitening,
                                                     &payload_size,
                                                     rx_buffer);
  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SideWalk Packet is ready, %" PRIu16 " bytes payload read with %" PRIu8 " fcsType and whitening %s\n ",
                 payload_size,
                 fcsType,
                 (whitening > 0) ? "ON" : "OFF");
    #endif
  }
  return payload_size;
}

/******************************************************************************
 * The API prepares the packet for sending and load it in the RAIL TX FIFO
 *****************************************************************************/
static void prepare_packet_sidewalk(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length)
{
  uint8_t phr_buffer[SL_PACKET_ASSISTANT_PHR_BUFFER_SIZE];
  uint8_t phr_size = 0U;
  uint16_t bytes_written_in_fifo = 0;

  if (sl_rail_sdk_802154_packet_pack_sidewalk_phr(sidewalk_fcs_type,
                                                 sidewalk_whitening,
                                                 length,
                                                 phr_buffer,
                                                 &phr_size) != SL_RAIL_SDK_802154_PACKET_OK) {
    return;
  }
  bytes_written_in_fifo = write_phr_and_payload_to_fifo(rail_handle,
                                                        phr_buffer,
                                                        phr_size,
                                                        out_data,
                                                        length);

  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("SideWalk Packet is ready, %" PRIu16 " bytes written with %" PRIu8 " fcsType and whitening %s\n ",
                 bytes_written_in_fifo,
                 sidewalk_fcs_type,
                 (sidewalk_whitening > 0) ? "ON" : "OFF"
                 );
    #endif
  }

  #if !defined(SL_CATALOG_APP_LOG_PRESENT)
  // Avoid unused variable warning
  (void)bytes_written_in_fifo;
  #endif
}

/******************************************************************************
 * The API helps to unpack the received packet, point to the payload and returns the length.
 *****************************************************************************/
static uint16_t unpack_packet_std_1byte_phr(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload)
{
  uint16_t payload_size = 0;

  sl_rail_status_t result = sl_rail_copy_rx_packet(rail_handle, rx_buffer, packet_information);
  if (result != SL_RAIL_STATUS_NO_ERROR) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_warning("sl_rail_copy_rx_packet failed with error: 0x%08" PRIX32 "\n", result);
    #endif
  }
  *start_of_payload
    = sl_rail_sdk_802154_packet_unpack_std_1byte_phr_ppdu(packet_information,
                                                          &payload_size,
                                                          rx_buffer);
  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("STD_1BYTE_PHR Packet is ready, %" PRIu16 " bytes payload read\n ", payload_size);
    #endif
  }
  return payload_size;
}

/******************************************************************************
 * The API prepares the packet for sending and load it in the RAIL TX FIFO
 *****************************************************************************/
static void prepare_packet_std_1byte_phr(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length)
{
  uint8_t phr_buffer[SL_PACKET_ASSISTANT_PHR_BUFFER_SIZE];
  uint8_t phr_size = 0U;
  uint16_t bytes_written_in_fifo = 0;

  if (sl_rail_sdk_802154_packet_pack_std_1byte_phr(length,
                                                  phr_buffer,
                                                  &phr_size) != SL_RAIL_SDK_802154_PACKET_OK) {
    return;
  }
  bytes_written_in_fifo = write_phr_and_payload_to_fifo(rail_handle,
                                                        phr_buffer,
                                                        phr_size,
                                                        out_data,
                                                        length);

  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("STD_1BYTE_PHR Packet is ready, %" PRIu16 " bytes written\n ", bytes_written_in_fifo);
    #endif
  }

  #if !defined(SL_CATALOG_APP_LOG_PRESENT)
  // Avoid unused variable warning
  (void)bytes_written_in_fifo;
  #endif
}

/******************************************************************************
 * The API helps to unpack the received packet, point to the payload and returns the length.
 *****************************************************************************/
static uint16_t unpack_packet_base(sl_rail_handle_t rail_handle, uint8_t *rx_buffer, const sl_rail_rx_packet_info_t *packet_information, uint8_t **start_of_payload)
{
  sl_rail_status_t result = sl_rail_copy_rx_packet(rail_handle, rx_buffer, packet_information);
  if (result != SL_RAIL_STATUS_NO_ERROR) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_warning("sl_rail_copy_rx_packet failed with error: 0x%08" PRIX32 "\n", result);
    #endif
  }
  *start_of_payload = rx_buffer;

  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("Packet is ready, %" PRIu16 " bytes read\n", packet_information->packet_bytes);
    #endif
  }

  return packet_information->packet_bytes;
}

/******************************************************************************
 * The API prepares the packet for sending and load it in the RAIL TX FIFO
 *****************************************************************************/
static void prepare_packet_base(sl_rail_handle_t rail_handle, uint8_t *out_data, uint16_t length)
{
  // Check if write fifo has written all bytes
  uint16_t bytes_written_in_fifo = 0;
  bytes_written_in_fifo = sl_rail_write_tx_fifo(rail_handle, out_data, length, true);
  #if defined(SL_CATALOG_APP_ASSERT_PRESENT)
  app_assert(bytes_written_in_fifo == length,
             "sl_rail_write_tx_fifo() failed to write in fifo (%" PRIu16 " bytes instead of %" PRIu16 " bytes)\n",
             bytes_written_in_fifo,
             length);
  #endif

  if (print_packet_info) {
    #if defined(SL_CATALOG_APP_LOG_PRESENT)
    app_log_info("Packet is ready, %" PRIu16 " bytes written\n", bytes_written_in_fifo);
    #endif
  }

  #if !defined(SL_CATALOG_APP_LOG_PRESENT)
  // Avoid unused variable warning
  (void)bytes_written_in_fifo;
  #endif
}

/******************************************************************************
 * The API forwards the received rx packet on CLI
 *****************************************************************************/
void sl_packet_assistant_print_rx_packet(const uint8_t * const rx_buffer, uint16_t length)
{
  #if defined(SL_CATALOG_APP_LOG_PRESENT)
  if (rx_buffer == NULL) {
    app_log_error("rx_buffer pointer is NULL!\n");
  } else if (length == 0) {
    app_log_error("packet length is zero!\n");
  } else {
    app_log_info("Packet has been received: ");
    for (uint16_t i = 0; i < length; i++) {
      // last byte
      if (i == length - 1) {
        app_log_info("0x%02" PRIX8, rx_buffer[i]);
      } else {
        app_log_info("0x%02" PRIX8 ", ", rx_buffer[i]);
      }
    }
    app_log_info("\n");
  }
  #else
  (void)rx_buffer;
  (void)length;
  #endif
}

/*****************************************************************************
* Checks phy setting to avoid errors at packet sending
*****************************************************************************/
void sl_packet_assistant_validation_check(void)
{
  _Static_assert(SL_RAIL_UTIL_INIT_PROTOCOL_INST0_DEFAULT == SL_RAIL_UTIL_PROTOCOL_PROPRIETARY,
                 "Please use the RAIL - Simple TRX Standards sample app instead, which is designed to show the protocol usage.");
}
