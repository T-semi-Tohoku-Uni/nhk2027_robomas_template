#ifndef USER_CAN_COMMS_H
#define USER_CAN_COMMS_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include "fdcan.h"

extern FDCAN_TxHeaderTypeDef TxHeader;
extern volatile uint32_t can_tx_error_count;
extern volatile uint32_t can_rx_error_count;

uint32_t fdcan_dlc_to_bytes(uint32_t dlc);
HAL_StatusTypeDef bytes_to_fdcan_dlc(uint32_t byte_len, uint32_t *dlc);
void interboard_comms_CAN_filter_init(FDCAN_FilterTypeDef *Hfdcan_Filter_Settings);
void interboard_comms_CAN_txheader_init(FDCAN_TxHeaderTypeDef *Htxheader);
HAL_StatusTypeDef interboard_comms_CAN_RxTxSettings_init(FDCAN_TxHeaderTypeDef *Htxheader);

HAL_StatusTypeDef CAN_SEND(uint32_t CANID, uint32_t byte_len, const uint8_t *txdata, FDCAN_HandleTypeDef *hfdcan, const FDCAN_TxHeaderTypeDef *htxheader);

#ifdef __cplusplus
}
#endif

#endif /* USER_CAN_COMMS_H */