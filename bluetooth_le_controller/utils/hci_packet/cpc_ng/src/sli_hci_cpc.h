#ifndef SLI_HCI_CPC_H
#define SLI_HCI_CPC_H

#include <stdbool.h>
#include <stdint.h>

#include "sl_cpc_buf.h"
#include "sl_status.h"

#define SLI_HCI_CPC_NG_MAX_H4_PACKET_SIZE 512U

sl_status_t sli_hci_cpc_init(void);
int sli_hci_cpc_read(const uint8_t **payload, sl_cpc_buf_t **rx_buf);
void sli_hci_cpc_free_rx(sl_cpc_buf_t *rx_buf);
sl_status_t sli_hci_cpc_write(uint8_t *data, uint16_t len);
uint16_t sli_hci_cpc_h4_packet_size(const uint8_t *data, uint16_t len);
int sli_hci_cpc_new_data(void);
bool sli_hci_cpc_is_connected(void);
void sli_hci_cpc_reconnect(void);
void sli_hci_cpc_on_link_down(void);

#endif // SLI_HCI_CPC_H
