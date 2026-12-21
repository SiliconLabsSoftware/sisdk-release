/***************************************************************************//**
 * @file
 * @brief UART Driver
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

#include "sl_log_helper.h"
#include "sl_common.h"
#include "sl_core.h"
#include "sl_device_peripheral.h"
#include "sl_device_peripheral_types.h"
#include "sl_dma_manager.h"
#include "sl_dma_channel.h"
#include "sl_dma_channel_device.h"
#include "sl_sleeptimer.h"
#include "sl_slist.h"
#include "sl_status.h"
#include "sl_uart.h"

#include "sli_uart.h"
#include "sli_uart_async.h"
#include "sli_uart_async_types.h"
#include "sli_uart_transfer_pool.h"

// Destination for RX discard transfers, can be shared by all handles, as bytes are discarded.
static uint8_t rx_discard_byte;

/*******************************************************************************
 ***************************   LOCAL FUNCTIONS   *******************************
 ******************************************************************************/

/***************************************************************************//**
 * Enable TX.
 *
 * @return Whether the UART changed state.
 ******************************************************************************/
static inline bool uart_async_enable_tx(sl_uart_handle_t *uart_handle)
{
  if (uart_handle->async_tx_state == SL_UART_HANDLE_STATE_ACTIVE) {
    return false;
  }

  uart_handle->async_tx_state = SL_UART_HANDLE_STATE_ACTIVE;

  return true;
}

/***************************************************************************//**
 * Disable TX.
 *
 * @return Whether the UART changed state.
 ******************************************************************************/
static inline bool uart_async_disable_tx(sl_uart_handle_t *uart_handle)
{
  if (uart_handle->async_tx_state == SL_UART_HANDLE_STATE_IDLE) {
    return false;
  }

  uart_handle->async_tx_state = SL_UART_HANDLE_STATE_IDLE;

  return true;
}

/***************************************************************************//**
 * Enables the RX timeout mechanism.
 ******************************************************************************/
static inline void uart_async_rx_timeout_enable(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  uint32_t rxto_irq = uart_handle->ops->irq_rx_timeout_flag;
  uint32_t timeout_us = uart_handle->async_rx_timeout_us;

  // Timeout mechanism works by using a HW & SW timer hybrid:
  // - For timeouts that are smaller than the maximum HW timeout, arm the UART peripheral to
  //   trigger when an RX timeout is detected.
  // - For timeout that are larger than the maximum HW timeout, arm the UART peripheral to trigger
  //   when an RX timeout is detected, and from the interrupt handler, start a SW timer for the rest
  //   of the configured timeout duration (async_rx_timeout_sw_us).
  // This method optimizes the number of interrupts when user configures large timeouts (hundres of ms)
  // and also avoids having interrupts firing needlessly when data is actively being received.
  uint32_t hw_timeout_us = uart_handle->ops->set_rx_timeout(uart_handle, timeout_us);

  // Keep track of the remaining timeout duration for the SW timer, as it will get started from
  // the HW timeout interrupt.
  uart_handle->async_rx_timeout_sw_us = hw_timeout_us > timeout_us ? 0 : (timeout_us - hw_timeout_us);

  // Enable the RX timeout interrupt to trigger when the HW timeout is reached.
  uart_handle->ops->clear_irq(uart_handle->uart, rxto_irq);
  sli_uart_enable_irq(uart_handle, rxto_irq);
}

/***************************************************************************//**
 * Stops the SW timer and releases the temporary RXRDY interrupt used by the timeout.
 *
 * The async timeout arms RXRDY in hardware only and must not clear
 * @ref sl_uart_handle_t.enabled_irq. That bit tracks whether the caller enabled
 * RXRDY through the interrupt APIs, and it must survive async RX completion.
 ******************************************************************************/
static inline void uart_async_rx_timeout_timer_stop(sl_uart_handle_t *uart_handle)
{
  uint32_t rx_rdy = uart_handle->ops->irq_rx_ready_flag;

  // Ignore the return value, as the timer may not be running.
  (void)sl_sleeptimer_stop_timer(&uart_handle->async_rx_timeout_timer);

  // Disable the temporary RXRDY interrupt used to stop the SW timer on data reception.
  uart_handle->ops->clear_irq(uart_handle->uart, rx_rdy);
  uart_handle->ops->set_enable_irq(uart_handle->uart, (uart_handle->enabled_irq & rx_rdy), rx_rdy);
}

/***************************************************************************//**
 * Disables the RX timeout mechanism.
 ******************************************************************************/
static inline void uart_async_rx_timeout_disable(sl_uart_handle_t *uart_handle)
{
  // Stop the SW timer.
  uart_async_rx_timeout_timer_stop(uart_handle);

  // Disable the HW timeout interrupt.
  if (uart_handle->ops->set_rx_timeout) {
    uart_handle->ops->set_rx_timeout(uart_handle, 0);
  }

  sli_uart_disable_irq(uart_handle, uart_handle->ops->irq_rx_timeout_flag);
}

/***************************************************************************//**
 * Enable RX.
 *
 * @return Whether the UART changed state.
 ******************************************************************************/
static inline bool uart_async_enable_rx(sl_uart_handle_t *uart_handle)
{
  if (uart_handle->async_rx_state == SL_UART_HANDLE_STATE_ACTIVE) {
    return false;
  }

  if (uart_handle->async_rx_timeout_us != 0) {
    uart_async_rx_timeout_enable(uart_handle);
  }

  uart_handle->async_rx_state = SL_UART_HANDLE_STATE_ACTIVE;

  return true;
}

/***************************************************************************//**
 * Disable RX.
 *
 * @return Whether the UART changed state.
 ******************************************************************************/
static inline bool uart_async_disable_rx(sl_uart_handle_t *uart_handle)
{
  if (uart_handle->async_rx_state == SL_UART_HANDLE_STATE_IDLE) {
    return false;
  }

  uart_async_rx_timeout_disable(uart_handle);

  uart_handle->async_rx_state = SL_UART_HANDLE_STATE_IDLE;

  return true;
}

/***************************************************************************//**
 * Get a RX transfer.
 ******************************************************************************/
static inline sli_uart_async_rx_transfer_t *uart_async_get_rx_tfer(sl_uart_handle_t *uart_handle)
{
  return sli_uart_async_rx_transfer_from_node(sl_slist_pop(&uart_handle->async_rx_free_list_head));
}

/***************************************************************************//**
 * Release an RX transfer.
 ******************************************************************************/
static inline void uart_async_release_rx_tfer(sl_uart_handle_t *uart_handle,
                                              sli_uart_async_rx_transfer_t *tfer)
{
  SL_LOG_DEBUG_ASSERT(tfer->base.node.node == NULL);
  sl_slist_push(&uart_handle->async_rx_free_list_head, &tfer->base.node);
}

/***************************************************************************//**
 * Get a TX transfer.
 ******************************************************************************/
static inline sli_uart_async_tx_transfer_t *uart_async_get_tx_tfer(sl_uart_handle_t *uart_handle)
{
  return sli_uart_async_tx_transfer_from_node(sl_slist_pop(&uart_handle->async_tx_free_list_head));
}

/***************************************************************************//**
 * Release a TX transfer.
 ******************************************************************************/
static inline void uart_async_release_tx_tfer(sl_uart_handle_t *uart_handle,
                                              sli_uart_async_tx_transfer_t *tfer)
{
  SL_LOG_DEBUG_ASSERT(tfer->base.node.node == NULL);
  sl_slist_push(&uart_handle->async_tx_free_list_head, &tfer->base.node);
}

/***************************************************************************//**
 * Notify the user of a completed TX transfer.
 ******************************************************************************/
static inline void uart_async_notify_tx(sl_uart_handle_t *uart_handle,
                                        sli_uart_async_tx_transfer_t *tfer,
                                        bool aborted)
{
  SL_LOG_DEBUG_ASSERT(tfer != NULL);

  // Release the tfer before calling the callback so the user can re-submit from it.
  const void *data = tfer->base.data;
  size_t size = tfer->base.bytes_completed;

  uart_async_release_tx_tfer(uart_handle, tfer);

  if (uart_handle->async_tx_complete_cb != NULL) {
    uart_handle->async_tx_complete_cb(uart_handle,
                                      data,
                                      size,
                                      uart_handle->async_tx_complete_cb_user_data,
                                      aborted);
  }
}

/***************************************************************************//**
 * Notify the user of a completed RX transfer. Also releases the transfer if
 * valid.
 ******************************************************************************/
static inline void uart_async_notify_rx(sl_uart_handle_t *uart_handle,
                                        sli_uart_async_rx_transfer_t *tfer,
                                        sl_uart_async_rx_event_t rx_event)
{
  void *data = NULL;
  size_t size = 0;

  if (tfer != NULL) {
    // Release the tfer before calling the callback so the user can re-submit from it.
    data = tfer->base.data;
    size = tfer->base.bytes_completed;

    uart_async_release_rx_tfer(uart_handle, tfer);
  }

  if (uart_handle->async_rx_cb != NULL) {
    uart_handle->async_rx_cb(uart_handle,
                             data,
                             size,
                             uart_handle->async_rx_cb_user_data,
                             rx_event);
  }
}

/***************************************************************************//**
 * Submit the next DMA chunk for a transfer.
 ******************************************************************************/
static inline void uart_async_submit_tx_chunk(sl_uart_handle_t *uart_handle,
                                              sli_uart_async_tx_transfer_t *async_tfer)
{
  size_t chunk_size = SL_MIN(async_tfer->base.size - async_tfer->base.bytes_submitted,
                             SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT);

  // The driver assumes the DMA complete callback will be invoked before the peripheral's TXC
  // interrupt. Disable the TXC interrupt until the DMA has completed the transfer. Clear TXC
  // interrupt to avoid handling a latent interrupt after DMA completes.
  uart_handle->ops->clear_irq(uart_handle->uart, uart_handle->ops->irq_tx_complete_flag);
  uart_handle->ops->set_enable_irq(uart_handle->uart, false, uart_handle->ops->irq_tx_complete_flag);

  sl_status_t status = sl_dma_channel_submit_transfer_m2p(&uart_handle->async_tx_dma_channel,
                                                          (uint8_t *)async_tfer->base.data + async_tfer->base.bytes_submitted,
                                                          uart_handle->ops->get_tx_register(uart_handle->uart),
                                                          chunk_size,
                                                          SL_DMA_CTRL_SIZE_BYTE,
                                                          &async_tfer->dma_desc);

  // DMA Channel submit shall never fail when the descriptor is pre-allocated and the transfer size
  // has been verified to be at most SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT.
  if (status != SL_STATUS_OK) {
    SL_LOG_DEBUG_ASSERT(false);
    return;
  }

  async_tfer->base.bytes_submitted += chunk_size;
}

/***************************************************************************//**
 * Submit the next DMA chunk for a transfer.
 *
 * @return Whether the current transfer has more chunks to go.
 ******************************************************************************/
static inline bool uart_async_submit_rx_chunk(sl_uart_handle_t *uart_handle,
                                              sli_uart_async_rx_transfer_t *async_tfer)
{
  size_t chunk_size = SL_MIN(async_tfer->base.size - async_tfer->base.bytes_submitted,
                             SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT);
  sl_dma_channel_xfer_descriptor_t *desc = &async_tfer->dma_desc[async_tfer->active_desc_index];
  sl_status_t status;

  if (async_tfer->base.data == NULL) {
    // Discard transfer. Point DMA to write to the same address for every byte.
    sl_dma_channel_transfer_t transfer = (sl_dma_channel_transfer_t) {
      .source = uart_handle->ops->get_rx_register(uart_handle->uart),
      .destination = &rx_discard_byte,
      .size = chunk_size,
      .unit_size = SL_DMA_CTRL_SIZE_BYTE,
      .block_size = SL_DMA_CTRL_BLOCK_SIZE_UNIT_1,
      .increment_source = false,
      .increment_destination = false,
      .block_handshake_mode = true,
      .callback_on_complete = true,
      .cacheable = false,
      .descriptor = desc,
      .next = NULL,
    };

    status = sl_dma_channel_submit_transfer_list(&uart_handle->async_rx_dma_channel,
                                                 &transfer);
  } else {
    // Regular transfer, use P2M helper.
    status = sl_dma_channel_submit_transfer_p2m(&uart_handle->async_rx_dma_channel,
                                                uart_handle->ops->get_rx_register(uart_handle->uart),
                                                (uint8_t *)async_tfer->base.data + async_tfer->base.bytes_submitted,
                                                chunk_size,
                                                SL_DMA_CTRL_SIZE_BYTE,
                                                desc);
  }

  // DMA Channel submit should never fail when the descriptor is pre-allocated and the transfer size
  // has been verified to be at most SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT.
  if (status != SL_STATUS_OK) {
    SL_LOG_DEBUG_ASSERT(false);
    return false;
  }

  async_tfer->base.bytes_submitted += chunk_size;
  async_tfer->callback_pending_cnt++;

  // Advance the active descriptor index to the next chunk.
  async_tfer->active_desc_index = (async_tfer->active_desc_index + 1) % SL_ARRAY_SIZE(async_tfer->dma_desc);

  return async_tfer->base.bytes_submitted < async_tfer->base.size;
}

/**
 * @brief Process pending RX transfers.
 *
 * Async RX pipeline DMA chunks through two ping-pong descriptors per
 * transfer. Transfers larger than SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT are split
 * into max-sized chunks; descriptors are reused as chunks complete.
 *
 * Queuing must not leave gaps in the DMA chain, otherwise data may be dropped.
 *
 * A transfer may be submitted to the DMA channel only after the preceding
 * transfer's final chunk has been submitted. Until then, the new transfer is
 * added to the pending list but no descriptors are queued in DMA for it.
 *
 * In other words, the last descriptor queued for the preceding transfer must be
 * that transfer's final chunk (bytes_submitted + chunk_size == size). Only then
 * may the next transfer's chunk(s) be chained.
 *
 * Transfers larger than SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT are split into max-sized chunks;
 * descriptors are reused as chunks complete, preventing data-loss due to gaps in the DMA chain.
 * In other words, the driver ensures that no bytes will be dropped, so long as the DMA interrupt
 * is executed within the time it takes to receive SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT.
 *
 * At 115200 baud Start+8N1: 2048 * (10/115200) = ~177ms
 * At 921600 baud Start+8N1: 2048 * (10/921600) = ~22ms
 *
 * If the system may encounter interrupt latency larger than the above, it is
 * recommended to use HWFC to prevent data-loss.
 */
static inline void uart_async_process_pending_rx_transfers(sl_uart_handle_t *uart_handle)
{
  sl_slist_node_t **active_list_head = &uart_handle->async_rx_transfer_active_list_head;
  sl_slist_node_t **pending_list_head = &uart_handle->async_rx_transfer_pending_list_head;
  sl_slist_node_t *it;

  SL_SLIST_FOR_EACH(*active_list_head, it) {
    // Find the last transfer submitted to the DMA
    if (it->node == NULL) {
      break;
    }
  }

  // Check if the active list's tail's final chunk has been submitted.
  sli_uart_async_transfer_t *tail = sli_uart_async_transfer_from_node(it);
  if (tail != NULL && tail->bytes_submitted < tail->size) {
    // The tail's final chunk has not been submitted yet. Add the tfer to the pending list for
    // processing once the tail's final chunk has been submitted, in the DMA callback.
    return;
  }

  sli_uart_async_rx_transfer_t *tfer;
  while ((tfer = sli_uart_async_rx_transfer_from_node(sl_slist_pop(pending_list_head)))) {
    // Transfer is now considered active in the DMA chain.
    sli_uart_transfer_list_push_back(active_list_head, &tfer->base);
    bool has_more_chunks = true;

    // Send the transfer's chunks
    for (size_t i = 0; i < SL_ARRAY_SIZE(tfer->dma_desc) && has_more_chunks; i++) {
      has_more_chunks = uart_async_submit_rx_chunk(uart_handle, tfer);
    }

    if (has_more_chunks) {
      // Transfer could not be submitted in its entirety. Its following chunks will be submitted once
      // the first chunk's DMA callback is called.
      break;
    }
  }
}

/***************************************************************************//**
 * Return the next UART async transfer in the list.
 ******************************************************************************/
static inline sli_uart_async_transfer_t *uart_async_transfer_next(const sli_uart_async_transfer_t *async_tfer)
{
  if (async_tfer == NULL) {
    return NULL;
  }

  return sli_uart_async_transfer_from_node(async_tfer->node.node);
}

/***************************************************************************//**
 * TX DMA channel callback, only used to abort the transfer in the case of a DMA
 * error.
 ******************************************************************************/
static void tx_dma_channel_callback(sl_dma_channel_handle_t * handle,
                                    void *user_data,
                                    bool error,
                                    bool aborted)
{
  sl_uart_handle_t *uart_handle = (sl_uart_handle_t *)user_data;
  (void)handle;
  (void)aborted;

  if (error) {
    // DMA Channel errors should not never occur.
    sl_status_t status = sl_uart_async_abort_tx(uart_handle);
    SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
    (void)status;
    return;
  }

  // We want to wait until all the bytes have been sent over the bus before notifying the user of
  // the transfer completion. DMA has finished sending the bytes at this point, so we can enable the
  // TXC interrupt to wait for the last byte to be sent over the bus.
  uart_handle->ops->set_enable_irq(uart_handle->uart, true, uart_handle->ops->irq_tx_complete_flag);
}

/***************************************************************************//**
 * Handles the UART peripheral TX complete interrupt for the given UART instance
 * and queues the following transfer.
 *
 * @note User callback is invoked from the UART peripheral callback rather
 *       than the DMA callback, otherwise it would be called while data was still
 *       being transferred over the bus.
 ******************************************************************************/
static inline void on_tx_complete(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  if (!sl_uart_async_is_tx_active(uart_handle)) {
    // This can happen if a user has submitted a non-async transfer.
    return;
  }

  sl_slist_node_t **list_head = &uart_handle->async_tx_transfer_submitted_list_head;
  sli_uart_async_tx_transfer_t *active_tfer = sli_uart_async_tx_transfer_from_node(*list_head);
  SL_LOG_DEBUG_ASSERT(active_tfer != NULL);

  active_tfer->base.bytes_completed = active_tfer->base.bytes_submitted;
  if (active_tfer->base.bytes_completed != active_tfer->base.size) {
    // Transfer still has more chunks to go. Submit the next chunk to DMA and wait for its completion.
    uart_async_submit_tx_chunk(uart_handle, active_tfer);
    return;
  }

  // Successfully sent all of the transfer's chunks. Notify the user, and queue the next transfer.
  sl_slist_remove(list_head, &active_tfer->base.node);

  // Capture the next queued transfer before the callback. Writes from the callback
  // while TX is idle start DMA themselves; only submit a transfer that was already waiting.
  sli_uart_async_tx_transfer_t *next_tfer = sli_uart_async_tx_transfer_from_node(*list_head);
  if (next_tfer == NULL) {
    // All transfers are complete. Disable TX.
    (void)uart_async_disable_tx(uart_handle);
  }

  uart_async_notify_tx(uart_handle, active_tfer, false);

  if (next_tfer == NULL) {
    return;
  }

  // Send the next transfer to DMA.
  uart_async_submit_tx_chunk(uart_handle, next_tfer);
}

/***************************************************************************//**
 * Notify the user that the RX timeout has occurred.
 ******************************************************************************/
static inline void notify_rx_timeout(sl_uart_handle_t *uart_handle)
{
  sli_uart_async_transfer_t *active_tfer = sli_uart_async_transfer_from_node(uart_handle->async_rx_transfer_active_list_head);
  SL_LOG_DEBUG_ASSERT(active_tfer != NULL);

  // Check the number of bytes completed by the DMA.
  sl_dma_channel_status_t dma_status;
  sl_status_t status = sl_dma_channel_get_status(&uart_handle->async_rx_dma_channel, &dma_status);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;

  size_t bytes_completed = active_tfer->bytes_completed + dma_status.bytes_completed;

  // Make sure the status we just fetched is for the active chunk. Check if the DMA has an interrupt
  // pending, indicating that the DMA has moved to another chunk, and that new data was received,
  // in which case we should ignore the timeout.
  sl_peripheral_dma_t dma_peripheral = uart_handle->async_rx_dma_channel.dma_peripheral;
  LDMA_TypeDef *ldma = sl_device_peripheral_ldma_get_base_addr((sl_peripheral_t)dma_peripheral);

  uint32_t ch_mask = 1 << uart_handle->async_rx_dma_channel.channel_number;
  uint32_t irq = sl_hal_ldma_get_enabled_pending_interrupts(ldma);
  if (irq & ch_mask) {
    return;
  }

  // Only notify the user of a timeout if the transfer has some bytes to process.
  if (bytes_completed && uart_handle->async_rx_cb != NULL) {
    // Invoke the user callback without releasing the underlying transfer, as it's still active.
    uart_handle->async_rx_cb(uart_handle,
                             active_tfer->data,
                             bytes_completed,
                             uart_handle->async_rx_cb_user_data,
                             SL_UART_ASYNC_RX_EVENT_TIMEOUT);
  }
}

/***************************************************************************//**
 * Handles the SW timer timeout for the RX timeout.
 ******************************************************************************/
void uart_rx_timeout_sw_handler(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  sl_uart_handle_t *uart_handle = (sl_uart_handle_t *)data;
  (void)handle;

  // Timer has elapsed, disable the RXRDY interrupt to prevent unnecessary interrupts.
  uart_async_rx_timeout_timer_stop(uart_handle);

  // Notify the user of the RX timeout.
  notify_rx_timeout(uart_handle);
}

/***************************************************************************//**
 * Start a SW timer for the rest of the timeout duration.
 ******************************************************************************/
static inline void uart_async_rx_timeout_timer_start(sl_uart_handle_t *uart_handle)
{
  uint32_t timeout = SL_DIV_ROUND_UP(sl_sleeptimer_ms_to_tick(1) * uart_handle->async_rx_timeout_sw_us, 1000);

  sl_status_t status = sl_sleeptimer_restart_timer(&uart_handle->async_rx_timeout_timer,
                                                   timeout,
                                                   uart_rx_timeout_sw_handler,
                                                   uart_handle,
                                                   0,
                                                   0);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;

  // Enable RXRDY in hardware only to stop the timer if new data is received. Do not update
  // enabled_irq: that bit belongs to the interrupt APIs and must remain unchanged across the
  // temporary timeout borrow. The IF is sticky, so clear it before enabling, otherwise we may
  // consider that data was received from an old frame.
  uart_handle->ops->clear_irq(uart_handle->uart, uart_handle->ops->irq_rx_ready_flag);
  uart_handle->ops->set_enable_irq(uart_handle->uart, true, uart_handle->ops->irq_rx_ready_flag);
}

/***************************************************************************//**
 * Handles the UART peripheral RX timeout interrupt for the given UART instance.
 *
 * @note Start a SW timer for the rest of the timeout duration, as indicated
 *       by async_rx_timeout_sw_us.
 ******************************************************************************/
static inline void uart_rx_timeout_hw_handler(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  sl_slist_node_t *active_list_head = uart_handle->async_rx_transfer_active_list_head;
  sli_uart_async_rx_transfer_t *active_tfer = sli_uart_async_rx_transfer_from_node(active_list_head);
  SL_LOG_DEBUG_ASSERT(active_tfer != NULL);
  (void)active_tfer;

  if (uart_handle->async_rx_timeout_sw_us > 0) {
    // Timeout hasn't yet completed. Start a SW timer for the rest of the timeout duration.
    uart_async_rx_timeout_timer_start(uart_handle);

    return;
  }

  // Timeout has occurred. Notify the user of the RX timeout.
  notify_rx_timeout(uart_handle);
}

/***************************************************************************//**
 * Process the abort RX callacks. This function is called after all the
 * DMA callbacks have been processed for the active transfers.
 ******************************************************************************/
static inline void uart_async_abort_rx_transfers(sl_uart_handle_t *uart_handle)
{
  sl_slist_node_t *aborted_list_head = uart_handle->async_rx_transfer_aborted_list_head;
  sl_slist_node_t *pending_list_head = uart_handle->async_rx_transfer_pending_list_head;

  uart_handle->async_rx_transfer_aborted_list_head = NULL;
  uart_handle->async_rx_transfer_pending_list_head = NULL;

  // Abort all transfers that were queued prior to the DMA abort, including any that were still pending
  // getting processed by the DMA.
  sl_slist_join(&aborted_list_head, &pending_list_head);

  while (!sl_slist_is_empty(aborted_list_head)) {
    sli_uart_async_rx_transfer_t *tfer = sli_uart_async_rx_transfer_from_node(sl_slist_pop(&aborted_list_head));
    sl_uart_async_rx_event_t rx_event = SL_UART_ASYNC_RX_EVENT_ABORTED | SL_UART_ASYNC_RX_EVENT_BUF_RELEASED;

    // STOPPED only on the last aborted buffer, and only if the user did not
    // resubmit an RX transfer from an earlier abort callback.
    if (sl_slist_is_empty(aborted_list_head)
        && !sl_uart_async_is_rx_active(uart_handle)) {
      rx_event |= SL_UART_ASYNC_RX_EVENT_STOPPED;
    }

    uart_async_notify_rx(uart_handle, tfer, rx_event);
  }
}

/***************************************************************************//**
 * Call the user provided callback & update the transfer list head.
 *
 * The callback is responsible for queueing any following transfer's chunk to
 * the DMA, until all chunks are submitted, after which the transfer is considered complete
 * and the user is notified.
 ******************************************************************************/
static inline void rx_dma_channel_callback(sl_dma_channel_handle_t * handle,
                                           void *user_data,
                                           bool error,
                                           bool aborted)
{
  sl_uart_handle_t *uart_handle = (sl_uart_handle_t *)user_data;
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  sl_slist_node_t **active_list_head = &uart_handle->async_rx_transfer_active_list_head;
  (void)handle;
  (void)error;

  // Only peek the list, as the transfer may not have completed yet if it
  // was larger than the DMA channel's max transfer unit count.
  sli_uart_async_rx_transfer_t *tfer = sli_uart_async_rx_transfer_from_node(*active_list_head);
  SL_LOG_DEBUG_ASSERT(tfer != NULL);

  tfer->callback_pending_cnt--;

  if (aborted) {
    // Make sure to only call the user callback when the last descriptor's callback has been
    // processed, otherwise the user callback will be called multiple times for the same transfer.
    if (tfer->callback_pending_cnt != 0) {
      // Wait for the last callback to complete before notifying the user.
      return;
    }

    sl_slist_node_t **aborted_list_head = &uart_handle->async_rx_transfer_aborted_list_head;

    if (sl_slist_is_empty(*aborted_list_head)) {
      // Aborting the first transfer, increment its bytes completed to take into account the partially completed
      // transfer.
      tfer->base.bytes_completed += uart_handle->async_rx_aborted_bytes_completed;
      uart_handle->async_rx_aborted_bytes_completed = 0;
    }

    sl_slist_remove(active_list_head, &tfer->base.node);
    sl_slist_push_back(aborted_list_head, &tfer->base.node);

    // Wait for all the active transfers to be aborted before notifying the user. This allows users
    // to submit new transfers from their callback, enabling error recovery. Otherwise, the transfer
    // submitted by the uses would get aborted before it would even start.
    if (!sl_slist_is_empty(*active_list_head)) {
      return;
    }

    sl_status_t status = sl_uart_async_disable_rx(uart_handle);
    SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
    (void)status;

    return;
  }

  // Successful chunk completion, update the number of completed bytes and advance the active descriptor index.
  tfer->base.bytes_completed += SL_MIN(tfer->base.bytes_submitted - tfer->base.bytes_completed,
                                       SL_DMA_CHANNEL_MAX_XFER_UNIT_COUNT);

  // Handle multi-chunk transfers.
  if (tfer->base.bytes_submitted < tfer->base.size) {
    // Transfer's chunks have not yet all been submitted, submit the next chunk to DMA.
    bool has_more_chunks = uart_async_submit_rx_chunk(uart_handle, tfer);

    if (!has_more_chunks) {
      // Final chunk was just submitted to DMA, queue the following transfer in the pending list.
      uart_async_process_pending_rx_transfers(uart_handle);
    }
  }

  if (tfer->base.bytes_completed != tfer->base.size) {
    // Final chunk hasn't yet completed.
    return;
  }

  // Don't notify BUF_RELEASED when completing a discard transfer.
  sl_uart_async_rx_event_t rx_event = (tfer->base.data != NULL) ? SL_UART_ASYNC_RX_EVENT_BUF_RELEASED : 0;

  sl_slist_remove(active_list_head, &tfer->base.node);

  sli_uart_async_rx_transfer_t *next_tfer = sli_uart_async_rx_transfer_from_node(*active_list_head);
  if ((next_tfer != NULL)
      && (uart_async_transfer_next(&next_tfer->base) == NULL)
      && sl_slist_is_empty(uart_handle->async_rx_transfer_pending_list_head)) {
    // Starting the last RX transfer, notify the user to provide more buffers for continuous reception.
    rx_event |= SL_UART_ASYNC_RX_EVENT_BUF_NEEDED;
  } else if ((next_tfer == NULL)
             && sl_slist_is_empty(uart_handle->async_rx_transfer_pending_list_head)) {
    // Last RX transfer completed with nothing left queued.
    rx_event |= SL_UART_ASYNC_RX_EVENT_STOPPED;
  }

  // Disable RX before notifying so sl_uart_async_is_rx_active() returns false
  // when STOPPED is delivered. Reads from the callback while RX is idle start
  // DMA themselves.
  if (sl_slist_is_empty(*active_list_head)) {
    (void)uart_async_disable_rx(uart_handle);
  }

  uart_async_notify_rx(uart_handle, tfer, rx_event);
}

/***************************************************************************//**
 * Deinitialize the DMA channels for the given UART instance.
 ******************************************************************************/
static inline sl_status_t uart_async_deinit_dma(sl_uart_handle_t *uart_handle)
{
  // DMA deinit clears the channel number, save it so we can re-init the channel
  // without having the store the channel number individually.
  uint8_t tx_channel = uart_handle->async_tx_dma_channel.channel_number;
  uint8_t rx_channel = uart_handle->async_rx_dma_channel.channel_number;

  sl_status_t status = sl_dma_channel_deinit(&uart_handle->async_tx_dma_channel);
  if (status != SL_STATUS_OK) {
    return status;
  }

  uart_handle->async_tx_dma_channel.channel_number = tx_channel;

  status = sl_dma_channel_deinit(&uart_handle->async_rx_dma_channel);
  if (status != SL_STATUS_OK) {
    return status;
  }

  uart_handle->async_rx_dma_channel.channel_number = rx_channel;

  return SL_STATUS_OK;
}

/***************************************************************************//**
 * Initialize the DMA channels for the given UART instance.
 ******************************************************************************/
static inline sl_status_t uart_async_init_hw(sl_uart_handle_t *uart_handle)
{
  uint8_t rx_channel = uart_handle->async_rx_dma_channel.channel_number;
  uint8_t tx_channel = uart_handle->async_tx_dma_channel.channel_number;
  sl_peripheral_t uart = uart_handle->uart;
  sl_status_t status, _status;
  sl_dma_signal_t rx_signal, tx_signal;

  status = sl_dma_channel_init(&uart_handle->async_rx_dma_channel,
                               NULL,
                               rx_channel,
                               rx_dma_channel_callback,
                               uart_handle);
  if (status != SL_STATUS_OK) {
    return status;
  }

  status = sl_dma_channel_init(&uart_handle->async_tx_dma_channel,
                               NULL,
                               tx_channel,
                               tx_dma_channel_callback,
                               uart_handle);
  if (status != SL_STATUS_OK) {
    goto deinit;
  }

  rx_signal = sl_device_peripheral_get_serial_dma_signal_rx_trigger(uart);
  status = sl_dma_channel_set_peripheral_signal(&uart_handle->async_rx_dma_channel, rx_signal);
  if (status != SL_STATUS_OK) {
    goto deinit;
  }

  tx_signal = sl_device_peripheral_get_serial_dma_signal_tx_trigger(uart);
  status = sl_dma_channel_set_peripheral_signal(&uart_handle->async_tx_dma_channel, tx_signal);
  if (status != SL_STATUS_OK) {
    goto deinit;
  }

  // Enable TXC in hardware only, as it is used to notify users the transfer has completed. Do not
  // update enabled_irq: that bit tracks whether the caller enabled TXC through the interrupt APIs,
  // and must stay independent of the arm owned by async for the lifetime of the handle.
  // Clear any latent TXC interrupt that could lead to dereferencing stale lists.
  uart_handle->ops->clear_irq(uart, uart_handle->ops->irq_tx_complete_flag);
  uart_handle->ops->set_enable_irq(uart, true, uart_handle->ops->irq_tx_complete_flag);

  return status;

  deinit:
  // uart_async_deinit_dma restores channel numbers after deinit zeroes the handles,
  // so a failed resume (handle stays SUSPENDED) can still free the right channels.
  _status = uart_async_deinit_dma(uart_handle);
  SL_LOG_DEBUG_ASSERT(_status == SL_STATUS_OK);
  (void)_status;

  return status;
}

/*******************************************************************************
**************************   GLOBAL FUNCTIONS   *******************************
*******************************************************************************/

/***************************************************************************//**
 * Registers a TX complete callback.
 ******************************************************************************/
void sl_uart_async_set_tx_complete_callback(sl_uart_handle_t *uart_handle,
                                            sl_uart_async_on_tx_complete_cb_t on_tx_complete,
                                            void *user_data)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(on_tx_complete != NULL);

  CORE_DECLARE_IRQ_STATE;
  CORE_ENTER_ATOMIC();
  uart_handle->async_tx_complete_cb = on_tx_complete;
  uart_handle->async_tx_complete_cb_user_data = user_data;
  CORE_EXIT_ATOMIC();
}

/***************************************************************************//**
 * Registers a RX event callback.
 ******************************************************************************/
void sl_uart_async_set_rx_event_callback(sl_uart_handle_t *uart_handle,
                                         sl_uart_async_on_rx_cb_t on_rx_event,
                                         void *user_data)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(on_rx_event != NULL);

  CORE_DECLARE_IRQ_STATE;
  CORE_ENTER_ATOMIC();
  uart_handle->async_rx_cb = on_rx_event;
  uart_handle->async_rx_cb_user_data = user_data;
  CORE_EXIT_ATOMIC();
}

/***************************************************************************//**
 * Start a TX DMA transfer on the specified UART handle.
 ******************************************************************************/
sl_status_t sl_uart_async_write(sl_uart_handle_t *uart_handle,
                                const void *data,
                                size_t size)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(SLI_UART_CONFIG_IS_VALID(&uart_handle->config));

  sl_status_t status = SL_STATUS_OK;

  CORE_DECLARE_IRQ_STATE;

  if (size == 0) {
    return SL_STATUS_EMPTY;
  }

  if (SLI_UART_HANDLE_IS_SUSPENDED(uart_handle)) {
    return SL_STATUS_INVALID_STATE;
  }

  SL_LOG_DEBUG_ASSERT(data != NULL);

  CORE_ENTER_ATOMIC();

  sli_uart_async_tx_transfer_t *tfer = uart_async_get_tx_tfer(uart_handle);

  if (tfer == NULL) {
    status = SL_STATUS_BUSY;
    goto exit;
  }

  memset(tfer, 0, sizeof(*tfer));
  tfer->base.data = (void*)data;
  tfer->base.size = size;

  sl_slist_push_back(&uart_handle->async_tx_transfer_submitted_list_head, &tfer->base.node);

  // In TX, we can only queue the following transfer once the previous once has been fully sent
  // over the bus, as indicated by the UART peripheral's TX complete interrupt. In other words,
  // there can only be on transfer in the active list at a time.
  if (uart_async_enable_tx(uart_handle)) {
    // Send the transfer's chunk until either all chunks are submitted, or we run out of descriptors.
    uart_async_submit_tx_chunk(uart_handle, tfer);
  } else {
    // The DMA is already running. The transfer will be submitted to DMA when the TX complete
    // interrupt of the previous transfer triggers.
  }

  exit:
  CORE_EXIT_ATOMIC();
  return status;
}

/***************************************************************************//**
 * Aborts TX all the pending TX transfers.
 ******************************************************************************/
sl_status_t sl_uart_async_abort_tx(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(SLI_UART_CONFIG_IS_VALID(&uart_handle->config));

  CORE_DECLARE_IRQ_STATE;
  CORE_ENTER_ATOMIC();

  if (!uart_async_disable_tx(uart_handle)) {
    // Nothing to abort.
    CORE_EXIT_ATOMIC();
    return SL_STATUS_OK;
  }

  /**
   * The DMA channel driver does not provide users with the number of bytes in the transfer callback.
   * However, the number of transferred bytes can be extracted by:
   *   1. Pausing the UART peripheral's operation.
   *   2. Pausing the DMA channel.
   *   2. Pausing the UART peripheral's operation.
   *   3. Checking how many bytes are in the UART peripheral's FIFO.
   *   3. Checking the DMA status, giving us the number of transferred bytes to the FIFO.
   *   4. Updating the number of transferred bytes in the transfer list head to the number of transferred bytes.
   *   5. Aborting the DMA transfer, which will call the user callback for all transfers.
   *   6. Resuming the UART peripheral & DMA for further operation.
   */

  size_t tx_fifo_bytes;
  sli_uart_async_tx_transfer_t *active_tfer;
  sl_peripheral_t uart = uart_handle->uart;
  uart_handle->ops->set_tx_enable(uart, false);

  // Clear any latent TXC interrupt that could lead to dereferencing stale lists.
  uart_handle->ops->clear_irq(uart, uart_handle->ops->irq_tx_complete_flag);

  sl_dma_channel_handle_t *dma_channel = &uart_handle->async_tx_dma_channel;
  sl_status_t status = sl_dma_channel_suspend(dma_channel);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;
  __DMB();

  // Get a snapshot of the transfer list prior to aborting the DMA, so that transfers submitted
  // in the abort callback are not lost.
  sl_slist_node_t *list_head = uart_handle->async_tx_transfer_submitted_list_head;
  uart_handle->async_tx_transfer_submitted_list_head = NULL;

  if (sl_slist_is_empty(list_head)) {
    // Nothing to abort.
    goto resume;
  }

  tx_fifo_bytes = uart_handle->ops->clear_tx_fifo(uart);

  // Clear any latent TXC interrupt that could lead to dereferencing stale lists.
  uart_handle->ops->clear_irq(uart, uart_handle->ops->irq_tx_complete_flag);

  sl_dma_channel_status_t dma_status;
  status = sl_dma_channel_get_status(dma_channel, &dma_status);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;

  // Bytes on the wire = DMA progress into the TX FIFO minus bytes still in the FIFO
  // (completed_bytes = dma_bytes_completed - tx_fifo_bytes).

  // Only peek the list, as the callbacks are responsible for removing the transfer from the
  // list and freeing it.
  active_tfer = sli_uart_async_tx_transfer_from_node(list_head);

  if (sl_dma_manager_get_pending_errors(dma_channel->channel_number)) {
    // DMA channel has encountered an error. It's impossible to reliably know how many bytes were
    // successfully transferred from the previous chunk, assume no bytes were transferred.
  } else if (dma_status.enabled) {
    // When the DMA transfer is done but the FIFO has not drained, status reports zero
    // bytes completed. Use the active transfer size instead.
    SL_LOG_DEBUG_ASSERT(dma_status.bytes_completed >= tx_fifo_bytes);
    active_tfer->base.bytes_completed += dma_status.bytes_completed - tx_fifo_bytes;
  } else {
    // DMA has already completed. Since there is only ever one active transfer at a time in TX,
    // the number of completed bytes corresponds to the number of bytes submitted, minus any
    // bytes still in the FIFO.
    active_tfer->base.bytes_completed = active_tfer->base.bytes_submitted - tx_fifo_bytes;
  }

  // Abort any pending transfers and reset the DMA to its initial state.
  status = sl_dma_channel_abort(dma_channel);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;

  // Abort all remaining transfers in the list.
  while ((active_tfer = sli_uart_async_tx_transfer_from_node(sl_slist_pop(&list_head)))) {
    uart_async_notify_tx(uart_handle, active_tfer, true);
  }

  resume:
  uart_handle->ops->set_tx_enable(uart, true);
  sl_dma_channel_resume(dma_channel);

  CORE_EXIT_ATOMIC();

  return status;
}

/***************************************************************************//**
 * Retrieves TX status.
 ******************************************************************************/
bool sl_uart_async_is_tx_active(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  return uart_handle->async_tx_state == SL_UART_HANDLE_STATE_ACTIVE;
}

/***************************************************************************//**
 * Queue an async RX transfer.
 *
 * @param[in] data Buffer that receives the data. NULL discards @p size bytes.
 ******************************************************************************/
static inline sl_status_t uart_async_queue_rx(sl_uart_handle_t *uart_handle,
                                              void *data,
                                              size_t size)
{
  sl_status_t status = SL_STATUS_OK;

  CORE_DECLARE_IRQ_STATE;

  CORE_ENTER_ATOMIC();
  sli_uart_async_rx_transfer_t *tfer = uart_async_get_rx_tfer(uart_handle);

  if (tfer == NULL) {
    status = SL_STATUS_BUSY;
    goto exit;
  }

  memset(tfer, 0, sizeof(*tfer));
  tfer->base.data = data;
  tfer->base.size = size;

  sl_slist_push_back(&uart_handle->async_rx_transfer_pending_list_head, &tfer->base.node);

  // Notify the user to provide more buffers for continuous reception.
  if (uart_async_enable_rx(uart_handle)) {
    uart_async_notify_rx(uart_handle, NULL, SL_UART_ASYNC_RX_EVENT_BUF_NEEDED);
  }

  // Attempt to submit the transfer's chunks to DMA.
  uart_async_process_pending_rx_transfers(uart_handle);

  exit:
  CORE_EXIT_ATOMIC();
  return status;
}

/***************************************************************************//**
 * Start a RX DMA transfer on the specified UART handle.
 ******************************************************************************/
sl_status_t sl_uart_async_read(sl_uart_handle_t *uart_handle,
                               void *data,
                               size_t size)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(SLI_UART_CONFIG_IS_VALID(&uart_handle->config));

  if (SLI_UART_HANDLE_IS_SUSPENDED(uart_handle)) {
    return SL_STATUS_INVALID_STATE;
  }

  if (size == 0) {
    return SL_STATUS_EMPTY;
  }
  SL_LOG_DEBUG_ASSERT(data != NULL);

  return uart_async_queue_rx(uart_handle, data, size);
}

/***************************************************************************//**
 * Queue a DMA receive that drops @p size bytes.
 ******************************************************************************/
sl_status_t sl_uart_async_rx_discard(sl_uart_handle_t *uart_handle,
                                     size_t size)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(SLI_UART_CONFIG_IS_VALID(&uart_handle->config));

  if (SLI_UART_HANDLE_IS_SUSPENDED(uart_handle)) {
    return SL_STATUS_INVALID_STATE;
  }

  if (size == 0) {
    return SL_STATUS_EMPTY;
  }

  return uart_async_queue_rx(uart_handle, NULL, size);
}

/***************************************************************************//**
 * Aborts all the pending RX transfers.
 ******************************************************************************/
sl_status_t sl_uart_async_disable_rx(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(SLI_UART_CONFIG_IS_VALID(&uart_handle->config));

  CORE_DECLARE_IRQ_STATE;

  sl_dma_channel_handle_t *dma_channel = &uart_handle->async_rx_dma_channel;
  sl_dma_channel_status_t dma_status;
  sl_status_t status;

  CORE_ENTER_ATOMIC();

  if (!uart_async_disable_rx(uart_handle)) {
    // Nothing to abort.
    CORE_EXIT_ATOMIC();
    return SL_STATUS_OK;
  }

  /**
   * The DMA channel driver does not provide users with the number of bytes in the transfer callback.
   * However, the number of transferred bytes can be extracted by:
   *   1. Pausing the DMA channel.
   *   2. Checking the DMA status, giving us the number of transferred bytes to the FIFO.
   *   3. Aborting the DMA transfer, which will call the user callback for all transfers.
   *   4. Resuming the DMA for further operation.
   */

  status = sl_dma_channel_suspend(dma_channel);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;
  __DMB();

  status = sl_dma_channel_get_status(dma_channel, &dma_status);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;

  if (dma_status.enabled) {
    // When the DMA is aborted, the number of bytes completed is lost in the partial transfer are lost.
    // Store the number here, and add it to the bytes completed of the first transfer that gets
    // aborted.
    uart_handle->async_rx_aborted_bytes_completed = dma_status.bytes_completed;
  }

  // Abort all the active transfers that were submitted to the DMA. This will move all the active
  // transfers to the aborted list, and reset the DMA to its initial state, readying it for new transfers.
  status = sl_dma_channel_abort(dma_channel);
  SL_LOG_DEBUG_ASSERT(status == SL_STATUS_OK);
  (void)status;

  uart_async_abort_rx_transfers(uart_handle);

  sl_dma_channel_resume(dma_channel);

  CORE_EXIT_ATOMIC();

  return SL_STATUS_OK;
}

/***************************************************************************//**
 * Retrieves RX status.
 ******************************************************************************/
bool sl_uart_async_is_rx_active(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  return uart_handle->async_rx_state == SL_UART_HANDLE_STATE_ACTIVE;
}

/***************************************************************************//**
 * Sets the RX timeout for the given UART handle.
 ******************************************************************************/
sl_status_t sl_uart_async_read_set_timeout(sl_uart_handle_t *uart_handle,
                                           uint32_t timeout_us)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  SL_LOG_DEBUG_ASSERT(SLI_UART_CONFIG_IS_VALID(&uart_handle->config));
  CORE_DECLARE_IRQ_STATE;

  if (uart_handle->ops->set_rx_timeout == NULL) {
    // UART peripheral does not support RX timeout.
    return SL_STATUS_NOT_SUPPORTED;
  }

  CORE_ENTER_ATOMIC();
  uart_handle->async_rx_timeout_us = timeout_us;

  // Stop any latent timeout.
  uart_async_rx_timeout_disable(uart_handle);

  if (timeout_us == 0) {
    // Wait forever, no need to arm the HW mechanism.
    CORE_EXIT_ATOMIC();
    return SL_STATUS_OK;
  }

  if (sl_uart_async_is_rx_active(uart_handle)) {
    uart_async_rx_timeout_enable(uart_handle);
  }

  CORE_EXIT_ATOMIC();

  return SL_STATUS_OK;
}

/*******************************************************************************
 **************************   INTERNAL FUNCTIONS   *****************************
 ******************************************************************************/

/***************************************************************************//**
 * Initializes async resources for the given UART instance.
 *
 * @param[in]  uart_handle Handle to UART.
 * @param[in]  async_config Async configuration, or NULL for sync.
 ******************************************************************************/
sl_status_t sli_uart_async_init(sl_uart_handle_t *uart_handle,
                                const sl_uart_async_config_t *async_config)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);

  if (async_config == NULL) {
    return SL_STATUS_OK;
  }

  uart_handle->async_config = *async_config;
  uart_handle->async_en = true;

  uint8_t rx_channel = uart_handle->async_config.async_rx_dma_channel_number;
  uint8_t tx_channel = uart_handle->async_config.async_tx_dma_channel_number;
  sl_status_t status;

  status = sli_uart_transfer_pool_init(uart_handle);
  if (status != SL_STATUS_OK) {
    uart_handle->async_en = false;
    return status;
  }

  if (uart_handle->async_config.async_rx_dma_channel_number == SL_UART_ASYNC_DMA_CHANNEL_CONFIG_AUTO) {
    status = sl_dma_manager_allocate_channel(NULL, &rx_channel);
    if (status != SL_STATUS_OK) {
      goto transfer_pool_deinit;
    }
  }

  if (uart_handle->async_config.async_tx_dma_channel_number == SL_UART_ASYNC_DMA_CHANNEL_CONFIG_AUTO) {
    status = sl_dma_manager_allocate_channel(NULL, &tx_channel);
    if (status != SL_STATUS_OK) {
      goto free_rx_channel;
    }
  }

  uart_handle->async_rx_dma_channel.channel_number = rx_channel;
  uart_handle->async_tx_dma_channel.channel_number = tx_channel;

  uart_handle->async_tx_state = SL_UART_HANDLE_STATE_IDLE;
  uart_handle->async_rx_state = SL_UART_HANDLE_STATE_IDLE;

  return status;

  free_rx_channel:
  if (uart_handle->async_config.async_rx_dma_channel_number == SL_UART_ASYNC_DMA_CHANNEL_CONFIG_AUTO) {
    // Only free the channel if it was allocated as part of this function call.
    sl_dma_manager_free_channel(NULL, rx_channel);
  }
  transfer_pool_deinit:
  sli_uart_transfer_pool_deinit(uart_handle);
  uart_handle->async_en = false;

  return status;
}

/***************************************************************************//**
 * Frees the DMA channel and de-initializes the DMA for the given UART instance.
 *
 * @param[in]  uart_handle Handle to UART.
 ******************************************************************************/
sl_status_t sli_uart_async_deinit(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));
  sl_status_t status;

  if (SLI_UART_CONFIG_IS_VALID(&uart_handle->config)) {
    status = sl_uart_async_abort_tx(uart_handle);
    if (status != SL_STATUS_OK) {
      return status;
    }

    status = sl_uart_async_disable_rx(uart_handle);
    if (status != SL_STATUS_OK) {
      return status;
    }
  }

  // DMA Channel Deinit zeroes out the handle structure, save the channel number in order to free them.
  uint8_t rx_channel = uart_handle->async_rx_dma_channel.channel_number;
  uint8_t tx_channel = uart_handle->async_tx_dma_channel.channel_number;

  if (!SLI_UART_HANDLE_IS_SUSPENDED(uart_handle)) {
    // Release the async TXC arm, leaving it enabled if the caller enabled it through the
    // interrupt APIs.
    uint32_t tx_cmp = uart_handle->ops->irq_tx_complete_flag;
    uart_handle->ops->set_enable_irq(uart_handle->uart, (uart_handle->enabled_irq & tx_cmp), tx_cmp);

    status = uart_async_deinit_dma(uart_handle);
    if (status != SL_STATUS_OK) {
      return status;
    }
  }

  if (uart_handle->async_config.async_tx_dma_channel_number == SL_UART_ASYNC_DMA_CHANNEL_CONFIG_AUTO) {
    status = sl_dma_manager_free_channel(NULL, tx_channel);
    if (status != SL_STATUS_OK) {
      return status;
    }
  }

  if (uart_handle->async_config.async_rx_dma_channel_number == SL_UART_ASYNC_DMA_CHANNEL_CONFIG_AUTO) {
    status = sl_dma_manager_free_channel(NULL, rx_channel);
    if (status != SL_STATUS_OK) {
      return status;
    }
  }

  sli_uart_transfer_pool_deinit(uart_handle);

  return SL_STATUS_OK;
}

/***************************************************************************//**
 * Suspends the UART peripheral async hardware (i.e.: DMA channel).
 ******************************************************************************/
sl_status_t sli_uart_async_suspend(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  if (sl_uart_async_is_tx_active(uart_handle)
      || sl_uart_async_is_rx_active(uart_handle)) {
    return SL_STATUS_BUSY;
  }

  return uart_async_deinit_dma(uart_handle);
}

/***************************************************************************//**
 * Resumes the UART peripheral hardware.
 ******************************************************************************/
sl_status_t sli_uart_async_resume(sl_uart_handle_t *uart_handle)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  sl_status_t status;

  status = uart_async_init_hw(uart_handle);
  if (status != SL_STATUS_OK) {
    return status;
  }

  if (SLI_UART_CONFIG_IS_VALID(&uart_handle->config)) {
    sl_uart_async_read_set_timeout(uart_handle, uart_handle->async_rx_timeout_us);
  }

  return SL_STATUS_OK;
}

/***************************************************************************//**
 * Handles the UART peripheral TX complete interrupt for the given UART instance
 * and queues the following transfer.
 *
 * @param[in]  uart_handle Handle to UART.
 *
 * @note This function is called from an ISR context.
 *
 * @note User callback is invoked from the UART peripheral callback rather
 *       than the DMA callback, otherwise it would be called while data was still
 *       being transferred over the bus.
 ******************************************************************************/
void sli_uart_async_tx_handler(sl_uart_handle_t *uart_handle, uint32_t irq)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  if (irq & uart_handle->ops->irq_tx_complete_flag) {
    // Finished sending all the bytes. Re-enable the user TXC interrupt if set.
    if (uart_handle->enabled_irq & uart_handle->ops->irq_tx_complete_flag) {
      uart_handle->ops->set_enable_irq(uart_handle->uart, true, uart_handle->ops->irq_tx_complete_flag);
    }

    on_tx_complete(uart_handle);
  }
}

/***************************************************************************//**
 * Handles the UART peripheral RX interrupt for the given UART instance.
 *
 * @param[in]  uart_handle Handle to UART.
 ******************************************************************************/
void sli_uart_async_rx_handler(sl_uart_handle_t *uart_handle, uint32_t irq)
{
  SLI_UART_ASSERT_VALID_HANDLE(uart_handle);
  SL_LOG_DEBUG_ASSERT(SLI_UART_HANDLE_IS_ASYNC(uart_handle));

  const sli_uart_ops_t *ops = uart_handle->ops;

  uint32_t rx_to = ops->irq_rx_timeout_flag;
  uint32_t rx_rdy = ops->irq_rx_ready_flag;
  uint32_t rx_err = ops->irq_rx_err_flag;
  uint32_t irq_mask = rx_to | rx_rdy | rx_err;

  // Clear the interrupt before handling, as it may be set once more by the handler.
  ops->clear_irq(uart_handle->uart, irq & irq_mask);

  if (irq & rx_err) {
    // It's unsafe to handle other interrupts when an error occurs. Disregard other interrupts and
    // disable RX.
    sl_uart_async_disable_rx(uart_handle);
    return;
  }

  if (irq & rx_to) {
    uart_rx_timeout_hw_handler(uart_handle);
  }

  if ((irq & rx_rdy)) {
    // In async, RXRDY is temporarily enabled for detection of new data when pending on a SW timer.
    // When it fires, new data was received so the timeout was not reached. Stop the timer and
    // release the temporary IRQ; uart_async_rx_timeout_timer_stop leaves it armed if the caller
    // enabled RXRDY through the interrupt APIs.
    uart_async_rx_timeout_timer_stop(uart_handle);
  }
}
