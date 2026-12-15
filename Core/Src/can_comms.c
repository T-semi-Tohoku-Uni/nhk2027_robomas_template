#include "can_comms.h"
#include <stdio.h>

FDCAN_TxHeaderTypeDef TxHeader;
volatile uint32_t can_tx_error_count = 0;
volatile uint32_t can_rx_error_count = 0;

static FDCAN_TxHeaderTypeDef TxHeader_motor;
static void motor_CAN_filter_init(FDCAN_FilterTypeDef *filter);
static void motor_CAN_txheader_init(FDCAN_TxHeaderTypeDef *header);

uint32_t fdcan_dlc_to_bytes(uint32_t dlc)
{
  switch (dlc)
  {
    case FDCAN_DLC_BYTES_0:  return 0U;
    case FDCAN_DLC_BYTES_1:  return 1U;
    case FDCAN_DLC_BYTES_2:  return 2U;
    case FDCAN_DLC_BYTES_3:  return 3U;
    case FDCAN_DLC_BYTES_4:  return 4U;
    case FDCAN_DLC_BYTES_5:  return 5U;
    case FDCAN_DLC_BYTES_6:  return 6U;
    case FDCAN_DLC_BYTES_7:  return 7U;
    case FDCAN_DLC_BYTES_8:  return 8U;
    case FDCAN_DLC_BYTES_12: return 12U;
    case FDCAN_DLC_BYTES_16: return 16U;
    case FDCAN_DLC_BYTES_20: return 20U;
    case FDCAN_DLC_BYTES_24: return 24U;
    case FDCAN_DLC_BYTES_32: return 32U;
    case FDCAN_DLC_BYTES_48: return 48U;
    case FDCAN_DLC_BYTES_64: return 64U;
    default:                 return 0U;
  }
}

HAL_StatusTypeDef bytes_to_fdcan_dlc(uint32_t byte_len, uint32_t *dlc)
{
  if (dlc == NULL)
  {
    return HAL_ERROR;
  }

  switch (byte_len)
  {
    case 0U:  *dlc = FDCAN_DLC_BYTES_0;  return HAL_OK;
    case 1U:  *dlc = FDCAN_DLC_BYTES_1;  return HAL_OK;
    case 2U:  *dlc = FDCAN_DLC_BYTES_2;  return HAL_OK;
    case 3U:  *dlc = FDCAN_DLC_BYTES_3;  return HAL_OK;
    case 4U:  *dlc = FDCAN_DLC_BYTES_4;  return HAL_OK;
    case 5U:  *dlc = FDCAN_DLC_BYTES_5;  return HAL_OK;
    case 6U:  *dlc = FDCAN_DLC_BYTES_6;  return HAL_OK;
    case 7U:  *dlc = FDCAN_DLC_BYTES_7;  return HAL_OK;
    case 8U:  *dlc = FDCAN_DLC_BYTES_8;  return HAL_OK;
    case 12U: *dlc = FDCAN_DLC_BYTES_12; return HAL_OK;
    case 16U: *dlc = FDCAN_DLC_BYTES_16; return HAL_OK;
    case 20U: *dlc = FDCAN_DLC_BYTES_20; return HAL_OK;
    case 24U: *dlc = FDCAN_DLC_BYTES_24; return HAL_OK;
    case 32U: *dlc = FDCAN_DLC_BYTES_32; return HAL_OK;
    case 48U: *dlc = FDCAN_DLC_BYTES_48; return HAL_OK;
    case 64U: *dlc = FDCAN_DLC_BYTES_64; return HAL_OK;
    default:  return HAL_ERROR; // Unsupported CAN FD payload byte length
  }
}

static void interboard_comms_CAN_filter_init(FDCAN_FilterTypeDef *Hfdcan_Filter_Settings)
{
  Hfdcan_Filter_Settings->IdType = FDCAN_STANDARD_ID;
  Hfdcan_Filter_Settings->FilterIndex = 0;
  Hfdcan_Filter_Settings->FilterType = FDCAN_FILTER_RANGE;
  Hfdcan_Filter_Settings->FilterConfig = FDCAN_FILTER_TO_RXFIFO1;
  // NOTE: Currently accepts all Standard IDs (0x000 - 0x7FF) for testing.
  // Narrow FilterID1 / FilterID2 on actual robots to reduce unnecessary RX interrupt load.
  Hfdcan_Filter_Settings->FilterID1 = 0x000U;
  Hfdcan_Filter_Settings->FilterID2 = 0x7FFU;
}

static void interboard_comms_CAN_txheader_init(FDCAN_TxHeaderTypeDef *Htxheader)
{
  Htxheader->Identifier = 0x00U;
  Htxheader->IdType = FDCAN_STANDARD_ID;
  Htxheader->TxFrameType = FDCAN_DATA_FRAME;
  Htxheader->DataLength = FDCAN_DLC_BYTES_8;
  Htxheader->ErrorStateIndicator = FDCAN_ESI_ACTIVE;
  Htxheader->FDFormat = FDCAN_FD_CAN;
  Htxheader->BitRateSwitch = FDCAN_BRS_ON;
  Htxheader->TxEventFifoControl = FDCAN_NO_TX_EVENTS;
  Htxheader->MessageMarker = 0U;
}

HAL_StatusTypeDef interboard_comms_CAN_RxTxSettings_init(FDCAN_TxHeaderTypeDef *Htxheader)
{
  FDCAN_FilterTypeDef FDCAN_Filter_settings = {0};
  interboard_comms_CAN_filter_init(&FDCAN_Filter_settings);
  interboard_comms_CAN_txheader_init(Htxheader);
  if (HAL_OK != HAL_FDCAN_ConfigFilter(&hfdcan1, &FDCAN_Filter_settings))
  {
    printf("fdcan_configfilter is error\r\n");
    return HAL_ERROR;
  }
  // CANIDフィルター 範囲外のものは受信しないようにする。リモートフレームはフィルタ通過させコールバック内で判別する。
  if (HAL_OK != HAL_FDCAN_ConfigGlobalFilter(&hfdcan1, FDCAN_REJECT, FDCAN_REJECT, FDCAN_FILTER_REMOTE, FDCAN_FILTER_REMOTE))
  {
    printf("fdcan_configglobalfilter is error\r\n");
    return HAL_ERROR;
  }
  if (HAL_OK != HAL_FDCAN_Start(&hfdcan1))
  {
    printf("fdcan_start is error\r\n");
    return HAL_ERROR;
  }
  if (HAL_OK != HAL_FDCAN_ActivateNotification(&hfdcan1, FDCAN_IT_RX_FIFO1_NEW_MESSAGE, 0))
  {
    printf("fdcan_activatenotification is error\r\n");
    return HAL_ERROR;
  }

  return HAL_OK;
}

// CAN_SEND(0x7FEU, 8U, TxData, &hfdcan1, &TxHeader); // example usage (byte_len: 0..8, 12, 16, 20, 24, 32, 48, 64)
HAL_StatusTypeDef CAN_SEND(uint32_t CANID, uint32_t byte_len, const uint8_t *txdata, FDCAN_HandleTypeDef *hfdcan, const FDCAN_TxHeaderTypeDef *htxheader)
{
  if ((hfdcan == NULL) || (htxheader == NULL) || ((byte_len > 0U) && (txdata == NULL)))
  {
    printf("addmessage error\r\n");
    can_tx_error_count++;
    return HAL_ERROR;
  }

  uint32_t dlc = 0U;
  if (HAL_OK != bytes_to_fdcan_dlc(byte_len, &dlc))
  {
    can_tx_error_count++;
    return HAL_ERROR;
  }

  /* Copy TxHeader locally so CAN_SEND is safe to call from both main loop and ISRs */
  FDCAN_TxHeaderTypeDef local_txheader = *htxheader;
  local_txheader.DataLength = dlc;
  local_txheader.Identifier = CANID;

  uint8_t dummy = 0U;
  const uint8_t *payload = (byte_len > 0U) ? txdata : &dummy;

  if (HAL_OK != HAL_FDCAN_AddMessageToTxFifoQ(hfdcan, &local_txheader, payload))
  {
    can_tx_error_count++;
    return HAL_ERROR;
  }
  return HAL_OK;
}
static void motor_CAN_filter_init(FDCAN_FilterTypeDef *Hfdcan_Filter_Settings)
{
  Hfdcan_Filter_Settings->IdType = FDCAN_STANDARD_ID;
  Hfdcan_Filter_Settings->FilterIndex = 0;
  Hfdcan_Filter_Settings->FilterType = FDCAN_FILTER_RANGE;
  Hfdcan_Filter_Settings->FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
  Hfdcan_Filter_Settings->FilterID1 = 0x200;
  Hfdcan_Filter_Settings->FilterID2 = 0x410;
}

static void motor_CAN_txheader_init(FDCAN_TxHeaderTypeDef *Htxheader)
{
  Htxheader->Identifier = 0x200;
  Htxheader->IdType = FDCAN_STANDARD_ID;
  Htxheader->TxFrameType = FDCAN_DATA_FRAME;
  Htxheader->DataLength = FDCAN_DLC_BYTES_8;
  Htxheader->ErrorStateIndicator = FDCAN_ESI_ACTIVE;
  Htxheader->FDFormat = FDCAN_CLASSIC_CAN;
  Htxheader->BitRateSwitch = FDCAN_BRS_OFF;
  Htxheader->TxEventFifoControl = FDCAN_NO_TX_EVENTS;
  Htxheader->MessageMarker = 0;
}

HAL_StatusTypeDef motor_can_init(void)
{
  FDCAN_FilterTypeDef FDCAN_Filter_settings = {0};
  motor_CAN_filter_init(&FDCAN_Filter_settings);
  motor_CAN_txheader_init(&TxHeader_motor);
  if (HAL_OK != HAL_FDCAN_ConfigFilter(&hfdcan3, &FDCAN_Filter_settings))
  {
    printf("fdcan_configfilter is error\r\n");
    return HAL_ERROR;
  }
  if (HAL_OK != HAL_FDCAN_ConfigGlobalFilter(&hfdcan3, FDCAN_REJECT, FDCAN_REJECT, FDCAN_FILTER_REMOTE, FDCAN_FILTER_REMOTE))
  {
    printf("fdcan_configglobalfilter is error\r\n");
    return HAL_ERROR;
  }
  if (HAL_OK != HAL_FDCAN_Start(&hfdcan3))
  {
    printf("fdcan_start is error\r\n");
    return HAL_ERROR;
  }
  if (HAL_OK != HAL_FDCAN_ActivateNotification(&hfdcan3, FDCAN_IT_RX_FIFO0_NEW_MESSAGE, 0))
  {
    printf("fdcan_activatenotification is error\r\n");
    return HAL_ERROR;
  }

  return HAL_OK;
}


/* Group the four 16-bit current commands by the ESC command CAN ID. */
HAL_StatusTypeDef motor_can_send_all(const Motor motors[], uint32_t count)
{
  uint8_t data_200[8] = {0};
  uint8_t data_1ff[8] = {0};
  uint8_t send_200 = 0U;
  uint8_t send_1ff = 0U;
  HAL_StatusTypeDef result = HAL_OK;
  if (motors == NULL) return HAL_ERROR;

  for (uint32_t i = 0U; i < count; ++i) {
    uint8_t *payload;
    uint32_t slot;
    if (motors[i].can_id >= 0x201U && motors[i].can_id <= 0x204U) {
      payload = data_200;
      slot = motors[i].can_id - 0x201U;
      send_200 = 1U;
    } else if (motors[i].can_id >= 0x205U && motors[i].can_id <= 0x208U) {
      payload = data_1ff;
      slot = motors[i].can_id - 0x205U;
      send_1ff = 1U;
    } else {
      continue;
    }
    const uint16_t current = (uint16_t)motors[i].current_command;
    payload[slot * 2U] = (uint8_t)(current >> 8);
    payload[slot * 2U + 1U] = (uint8_t)current;
  }

  if (send_200 && CAN_SEND(0x200U, 8U, data_200, &hfdcan3, &TxHeader_motor) != HAL_OK)
    result = HAL_ERROR;
  if (send_1ff && CAN_SEND(0x1FFU, 8U, data_1ff, &hfdcan3, &TxHeader_motor) != HAL_OK)
    result = HAL_ERROR;
  return result;
}
