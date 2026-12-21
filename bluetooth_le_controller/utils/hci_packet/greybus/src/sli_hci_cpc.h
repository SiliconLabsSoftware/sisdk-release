#ifndef SLI_HCI_CPC_H
#define SLI_HCI_CPC_H

#include <stdbool.h>
#include <stdint.h>

#include "sl_status.h"

sl_status_t sli_hci_cpc_init(void);
int sli_hci_cpc_read(uint8_t **read_buf);
void sli_hci_cpc_free(void *buf);
sl_status_t sli_hci_cpc_write(uint8_t *data, uint16_t len);
int sli_hci_cpc_new_data(void);
bool sli_hci_cpc_is_connected(void);
void sli_hci_cpc_reconnect(void);
void sli_hci_cpc_on_link_down(void);

#endif // SLI_HCI_CPC_H
