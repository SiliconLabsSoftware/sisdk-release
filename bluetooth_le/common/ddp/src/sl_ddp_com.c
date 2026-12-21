/***************************************************************************//**
 * @file
 * @brief Communication interface for DDP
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

#include <stdlib.h>
#include <string.h>
#include "sl_component_catalog.h"
#include "sl_common.h"
#include "sl_board_control.h"
#include "sl_iostream.h"
#include "sl_sleeptimer.h"
#include "sl_ddp_common.h"
#include "sl_ddp_com.h"

// -----------------------------------------------------------------------------
// Definitions

#if defined(SL_CATALOG_SEGGER_RTT_PRESENT)
#include "SEGGER_RTT_Conf.h"
#define SL_DDP_COM_INPUT_BUF_SIZE   (BUFFER_SIZE_DOWN)
// The RTT ring buffer keeps one byte free, a larger response would be trimmed.
#define SL_DDP_COM_OUTPUT_BUF_SIZE  ((BUFFER_SIZE_UP)-1)
#else // SL_CATALOG_SEGGER_RTT_PRESENT
#define SL_DDP_COM_INPUT_BUF_SIZE   (1200)
#define SL_DDP_COM_OUTPUT_BUF_SIZE  (1200)
#endif // SL_CATALOG_SEGGER_RTT_PRESENT

// An incomplete request is dropped after this much time without new input, so
// that a request aborted by the host does not swallow the next one.
#define SL_DDP_COM_INPUT_TIMEOUT_MS (500)

// -----------------------------------------------------------------------------
// Private variables

// IO Stream handle
static sl_iostream_t *iostream_handle = NULL;
// Output buffer
static uint8_t output_buf[SL_DDP_COM_OUTPUT_BUF_SIZE];
// Input buffer
static uint8_t input_buf[SL_DDP_COM_INPUT_BUF_SIZE];
// Input buffer index
static uint16_t input_buf_idx;
// Remaining amount of an oversized request to be dropped
static size_t input_drop_len;
// Tick count of the last received input data
static uint32_t input_tick;

// -----------------------------------------------------------------------------
// Private functions

/******************************************************************************
 * Remove data from the start of the input buffer.
 *****************************************************************************/
static void consume_input(uint16_t len)
{
  input_buf_idx -= len;
  memmove(input_buf, &input_buf[len], input_buf_idx);
  // The consumed data may contain key material
  memset(&input_buf[input_buf_idx], 0, len);
}

// -----------------------------------------------------------------------------
// Public functions

/******************************************************************************
 * Initialize DPP COM interface.
 *****************************************************************************/
void sl_ddp_com_init(void)
{
  sl_board_enable_vcom();
  iostream_handle = sl_iostream_get_default();
  input_drop_len = 0u;
  consume_input(input_buf_idx);
}

/******************************************************************************
 * Process DPP COM interface.
 *****************************************************************************/
void sl_ddp_com_process_action(void)
{
  size_t input_len = 0;
  sl_status_t status;
  const sl_ddp_com_req_t *req = (const sl_ddp_com_req_t *)input_buf;
  sl_ddp_com_rsp_t *rsp = (sl_ddp_com_rsp_t *)output_buf;
  uint16_t output_len = 0;
  uint32_t tick = sl_sleeptimer_get_tick_count();

  status = sl_iostream_read(iostream_handle,
                            &input_buf[input_buf_idx],
                            SL_DDP_COM_INPUT_BUF_SIZE - input_buf_idx,
                            &input_len);
  if ((status == SL_STATUS_OK) && (input_len > 0)) {
    input_tick = tick;
    input_buf_idx += input_len;
    if (input_drop_len > 0) {
      // Drop the received part of an oversized request
      input_len = SL_MIN(input_drop_len, (size_t)input_buf_idx);
      input_drop_len -= input_len;
      consume_input((uint16_t)input_len);
    }
  } else if (((input_buf_idx > 0) || (input_drop_len > 0))
             && ((tick - input_tick) > sl_sleeptimer_ms_to_tick(SL_DDP_COM_INPUT_TIMEOUT_MS))) {
    // The host stopped sending, drop the incomplete request
    input_drop_len = 0;
    consume_input(input_buf_idx);
  }

  if (input_buf_idx >= sizeof(*req)) {
    // There is enough data for the request header
    input_len = sizeof(*req) + req->data_len;
    if (input_len > SL_DDP_COM_INPUT_BUF_SIZE) {
      // The request does not fit in the input buffer, drop it
      input_drop_len = input_len - input_buf_idx;
      consume_input(input_buf_idx);
      rsp->status = (uint32_t)SL_DDP_ERROR_LENGTH;
      rsp->data_len = 0;
      sl_iostream_write(iostream_handle, rsp, sizeof(*rsp));
    } else if (input_buf_idx >= input_len) {
      // There is enough data for the request body
      // Handle the request
      rsp->status = (uint32_t)sl_ddp_handle_command(req->id,
                                                    req->data,
                                                    req->data_len,
                                                    rsp->data,
                                                    sizeof(output_buf) - sizeof(sl_ddp_com_rsp_t),
                                                    &output_len);
      // Update the response length
      rsp->data_len = output_len;
      // Write the response header and the body, if any, in one go. The host
      // reads the stream while it is being written, so a separate header write
      // could be read without its body.
      sl_iostream_write(iostream_handle,
                        rsp,
                        sizeof(*rsp) + ((rsp->status == 0) ? output_len : 0u));
      // Remove the handled request, keeping any following data
      consume_input((uint16_t)input_len);
      // Handling time does not count as input inactivity
      input_tick = sl_sleeptimer_get_tick_count();
    }
  }
}
