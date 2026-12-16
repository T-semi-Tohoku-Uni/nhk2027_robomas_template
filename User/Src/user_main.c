#include "user_main.h"
#include "byte_convert.h"
#include "can_comms.h"
#include "motor_control.h"
#include "command_source.h"

#include <stdio.h>
#include <math.h>

#include "main.h"
#include "fdcan.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Application configuration and state. */
#define CAN_ID_MACRO_kaetekudasai 0x7FEU // example CAN ID macro for testing
#define MAIN_CANID 0xFE
#define responce_CANID    0x211
#define MOTOR_POWER_LOST_CANID 0x520     //モーターの電源がきれたことをcanで送信する時のid

#define MOTOR_TIMEOUT_MS 500U
#define HOMING_SPEED_RPM 500
#define MOTOR_CURRENT_LIMIT 16384   //電流値上限
#define MOTOR_SPEED_LIMIT_RPM 5200  //速度上限

static volatile uint8_t homing_done_201 = 0;   
static volatile uint8_t homing_done_202 = 0;   

static Motor motors[4]; // PID制御対象のモーター(ID 0x201~0x204想定)
static MotorCommand commands[4];

static void check_motor_communication(uint32_t now);
static void update_homing(void);
static void update_motor_controls(uint32_t now);
static void send_motor_feedback(void); // モーターのフィードバックを送信する関数

/* Called after CubeMX has initialized the clock and peripherals. */
void app_main(void)
{
  setup();
  while (1) {
    loop();
  }
}

/* One-time initialization. Start control interrupts only after state is ready. */
void setup(void)
{
  setbuf(stdout, NULL);
  command_source_init();

  for (int i = 0; i < 4; i++) {
    motors[i].can_id = 0x201 + i;
    motors[i].mode = MOTOR_CONTROL_DISABLED;
    motors[i].speed_limit_rpm = MOTOR_SPEED_LIMIT_RPM;
    motors[i].current_limit = MOTOR_CURRENT_LIMIT;
    motors[i].position_pid = (PidController){.kp = 1.2f, .output_limit = MOTOR_SPEED_LIMIT_RPM};
    motors[i].speed_pid = (PidController){.kp = 5.0f, .ki = 1.0f, .kd = 0.0f,
                                           .output_limit = MOTOR_CURRENT_LIMIT};
  }

  //FDCANの初期化・通信開始
  if (HAL_OK != interboard_comms_CAN_RxTxSettings_init(&TxHeader)) Error_Handler();

  __HAL_RCC_CLEAR_RESET_FLAGS();
  if (HAL_OK != motor_can_init()) Error_Handler();

  printf("start!\r\n");
  printf("Waiting for motor data to set HOME position...\r\n");

  // --- 1. まずモーターからの通信が来るのを待つ ---
  // これがないと、初期位置(last_raw_ecd)が0のまま計算が始まり、
  // 起動直後に巨大な角度変化として誤検知されて暴走する。
  while (1) {
    int ready_count = 0;
    for (int i = 0; i < 4; i++) {
      if (motors[i].feedback.received) {
        ready_count++;
      }
    }
    // とりあえず1個でも通信できたら次へ（全モーター繋いでいるなら == 4 にする）
    if (ready_count >= 1) {
      HAL_Delay(100); // データ安定待ち
      break;
    }
    HAL_Delay(10);
  }

  printf("Motor data received. Setting current position as ZERO.\r\n");

  for (int i = 0; i < 4; i++) {
    motor_set_home(&motors[i]);
  }

#if APP_INPUT_MODE == APP_INPUT_TEST
  printf("Command input: TEST (test_command.c)\r\n");
#else
  printf("Command input: CAN\r\n");
#endif

  // タイマー割り込みを有効化する前に割り込みフラグをクリアする。
  __HAL_TIM_CLEAR_IT(&htim6, TIM_IT_UPDATE);
  if (HAL_OK != HAL_TIM_Base_Start_IT(&htim6)) Error_Handler();
}

/* Background processing. Motor control continues in the TIM6 interrupt. */
void loop(void)
{
  /* Add non-interrupt application work here. */
}

/* HAL callback definitions are kept together in this file. */
/**
 * @brief FDCAN1の受信割り込みコールバック関数
 * @param hfdcan FDCANハンドル
 * @param RxFifo1ITs 受信FIFO1の割り込みステータス
 */
void HAL_FDCAN_RxFifo1Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo1ITs) //FDCAN1の受信割り込み
{
  if ((hfdcan->Instance == FDCAN1) && (RESET != (RxFifo1ITs & FDCAN_IT_RX_FIFO1_NEW_MESSAGE)))
  {
    /* Retrieve all pending Rx messages from RX FIFO1 */
    while (HAL_FDCAN_GetRxFifoFillLevel(hfdcan, FDCAN_RX_FIFO1) > 0U)
    {
      uint8_t RxData[64] = {0};
      FDCAN_RxHeaderTypeDef RxHeader = {0};
      if (HAL_OK != HAL_FDCAN_GetRxMessage(hfdcan, FDCAN_RX_FIFO1, &RxHeader, RxData))
      {
        can_rx_error_count++;
        Error_Handler();
      }

#if APP_INPUT_MODE == APP_INPUT_TEST
      /* Drain upper-board CAN, but never accept its drive commands in TEST. */
      continue;
#endif
      uint32_t byte_len = fdcan_dlc_to_bytes(RxHeader.DataLength);
      (void)byte_len; // suppress unused variable warning until used
      // データ長0 RxData Payloadが空なリモートフレーム
      if (RxHeader.RxFrameType == FDCAN_REMOTE_FRAME)
      {
        /* Remote frame handling (RxData payload is empty for remote frames) */
        switch (RxHeader.Identifier)
        {
          case CAN_ID_MACRO_kaetekudasai: // change this value for testing. Recommend to use an ID with privateDefined macro
            /* code for remote frame */
            break;
          default:
            break;
        }
      }
      else /* FDCAN_DATA_FRAME */ // 通常のデータフレーム
      {
        switch (RxHeader.Identifier)
        {
          case 0x230:  // 角度目標(度数)を受信
            // int32_tが2個必要なので8バイト
            if (byte_len != 8U) break; // int32_tが2個必要なので8バイト

            int32_t rxdata_i[2];
            u8_to_int(RxData, rxdata_i, 2U);   
            command_source_set_can_position(1U,
                (float)rxdata_i[0] * 8192.0f / 360.0f * 36.0f);
            command_source_set_can_position(0U,
                (float)rxdata_i[1] * 8192.0f / 360.0f * 36.0f);
          break;
          default:
            // printf("unknown CAN ID received: 0x%03lX\r\n", RxHeader.Identifier); // printf should not be used within ISR Callback
            break;
        }
      }
    }
  }
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim){ // タイマー割り込みのコールバック関数
  if (htim != &htim6) return;
  const uint32_t now = HAL_GetTick();
  check_motor_communication(now);
  update_homing();
  update_motor_controls(now);
  /* Failed transmissions are counted by CAN_SEND(). */
  (void)motor_can_send_all(motors, 4U);
  send_motor_feedback();
}

static void check_motor_communication(uint32_t now)
{
  for (int h = 0; h < 2; h++) {  
    if (motors[h].feedback.received) {
      if (1199U > (now - motors[h].feedback.last_feedback_ms) &&
          (now - motors[h].feedback.last_feedback_ms) > MOTOR_TIMEOUT_MS) {
        // 電源断が続いている間、0.5から1.2秒の間は毎回送信
        int32_t power_status = 1;     
        uint8_t pwr_data[8] = {0};
        int_to_u8(&power_status, pwr_data, 1);

        FDCAN_TxHeaderTypeDef TxHeader_pwr = TxHeader;  
        CAN_SEND(MOTOR_POWER_LOST_CANID, 8U, pwr_data, &hfdcan1, &TxHeader_pwr);
      }
    }
  }

  // モーター0が一度でも通信できていて、かつ最後の通信から1200ms以上経過したら電源が切れたと判断
  if (motors[0].feedback.received && (now - motors[0].feedback.last_feedback_ms) > 1200U) {
    NVIC_SystemReset(); // マイコン自身を強制的に再起動（初期化）する
  }

}

static void update_homing(void)
{
    static int init_flag_201 = 0;
    static int init_flag_202 = 0;
    
    /*初期状態でリミットスイッチを押しているか判定*/
    if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_1) == GPIO_PIN_SET &&
        init_flag_201 == 0 && motors[0].feedback.received)
    {
      motor_set_home(&motors[0]);
      homing_done_201 = 1;
      init_flag_201 = 1;
    }
    if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_0) == GPIO_PIN_RESET &&
        init_flag_202 == 0 && motors[1].feedback.received)
    {
      motor_set_home(&motors[1]);
      homing_done_202 = 1;
      init_flag_202 = 1;
    }
   
}

// モーター制御の更新。割り込み内で呼び出される。
static void update_motor_controls(uint32_t now) 
{
    /* Snapshot the CAN command array without a CAN ISR interrupting the copy. */
#if APP_INPUT_MODE == APP_INPUT_CAN
    uint32_t command_primask = __get_PRIMASK();
    __disable_irq();
#endif

    command_source_update(commands, 4U);

#if APP_INPUT_MODE == APP_INPUT_CAN
    __set_PRIMASK(command_primask);
#endif

    for (int h = 0; h < 4; h++) {
      apply_motor_command(&motors[h], &commands[h]);

      uint8_t need_homing  = 0;
      uint8_t homing_ready = 1;   // ホーミング不要なモーターは常に「完了扱い」

      if (motors[h].can_id == 0x201) {
        need_homing  = 1;
        homing_ready = homing_done_201;
      } else if (motors[h].can_id == 0x202) {
        need_homing  = 1;
        homing_ready = homing_done_202;
      }

      MotorControlMode active_mode = motors[h].mode;
      if (motors[h].mode == MOTOR_CONTROL_DISABLED) {
        active_mode = MOTOR_CONTROL_DISABLED;
      } else if (need_homing && !homing_ready) {
        active_mode = MOTOR_CONTROL_SPEED;
        motors[h].target.speed_rpm = HOMING_SPEED_RPM;
      }

      update_total_angle(&motors[h]);
      if (!motors[h].feedback.received ||
          (now - motors[h].feedback.last_feedback_ms) > MOTOR_TIMEOUT_MS) {
        active_mode = MOTOR_CONTROL_DISABLED;
      }
      motor_control_update(&motors[h], active_mode);

    }
}

static void send_motor_feedback(void)
{
    static int send_counter = 0;
    send_counter++;
    if(send_counter >= 10){
      send_counter = 0;
      float robomas_angle = motors[0].feedback.position_count /
                             (float)ENCODER_COUNTS_PER_REV * 2.0f * M_PI;
      float motor_angle[1] = {robomas_angle};

      uint8_t tx_angle[4];
      float_to_u8(motor_angle,tx_angle,1);

      FDCAN_TxHeaderTypeDef TxHeader_angle = TxHeader;
      CAN_SEND(responce_CANID, 4U, tx_angle, &hfdcan1, &TxHeader_angle);

    }
}

int _write(int file, char *ptr, int len)
{
  (void)file;
  HAL_UART_Transmit(&huart2, (uint8_t*)ptr, len, 10);
  return len;
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == GPIO_PIN_0) //0x202用リミットスイッチ
  {
    motor_set_home(&motors[1]);

    // ホーミング完了フラグは最初の1回だけ
    if (!homing_done_202)
    {
      homing_done_202 = 1;
    }
  }
  else if (GPIO_Pin == GPIO_PIN_1) //0x201用リミットスイッチ
  {

    // ホーミング完了フラグは最初の1回だけ
    if (!homing_done_201)
    {
      motor_set_home(&motors[0]);
      homing_done_201 = 1;
    }
  }
}

void HAL_FDCAN_RxFifo0Callback(FDCAN_HandleTypeDef *hfdcan, uint32_t RxFifo0ITs) { //FDCAN3の受信割り込み

  uint8_t RxData[8] = {0};
  FDCAN_RxHeaderTypeDef RxHeader;

  if ((RxFifo0ITs & FDCAN_IT_RX_FIFO0_NEW_MESSAGE) != RESET) {
    if (HAL_OK != HAL_FDCAN_GetRxMessage(&hfdcan3, FDCAN_RX_FIFO0, &RxHeader, RxData)) {
      can_rx_error_count++;
      Error_Handler();
    }
    
    if (FDCAN_STANDARD_ID == RxHeader.IdType){
      // モーター情報の更新 (Input 2のロジックを採用)
      for (int i = 0; i < 4; i++) {
        if (RxHeader.Identifier == motors[i].can_id) {
          motors[i].feedback.encoder_raw = (uint16_t)((RxData[0] << 8) | RxData[1]);
          motors[i].feedback.speed_rpm = (int16_t)((RxData[2] << 8) | RxData[3]);
          motors[i].feedback.current_raw = (int16_t)((RxData[4] << 8) | RxData[5]);
          motors[i].feedback.received = 1U;
          motors[i].feedback.last_feedback_ms = HAL_GetTick();
        }
      }
    }
  }
}
