#include "command_source.h"
#include "test_command.h"
#include <string.h>

#define COMMAND_SOURCE_MOTOR_COUNT 4U

static MotorCommand can_commands[COMMAND_SOURCE_MOTOR_COUNT];

// コマンドソースを初期化。これは起動時に1回呼び出す必要がある
void command_source_init(void)
{
  memset(can_commands, 0, sizeof(can_commands));
}

// 選択したソース（CANまたはテスト）から取得した最新のコマンドで、commands配列を更新
void command_source_update(MotorCommand commands[], uint32_t count)
{
  if (commands == NULL) return;
  if (count > COMMAND_SOURCE_MOTOR_COUNT) count = COMMAND_SOURCE_MOTOR_COUNT;
  //以下、テストモードの場合は、テスト用のコマンドを生成する。CANモードの場合は、CANで受信したコマンドをコピーする。
#if APP_INPUT_MODE == APP_INPUT_TEST
  test_command_update(commands, count);
#else
  memcpy(commands, can_commands, sizeof(MotorCommand) * count);
#endif
}

void command_source_set_can_position(uint32_t index, float position_count)
{
  if (index >= COMMAND_SOURCE_MOTOR_COUNT) return;
  can_commands[index].position_count = position_count;
  can_commands[index].mode = MOTOR_CONTROL_POSITION;
}

void command_source_set_can_speed(uint32_t index, int16_t speed_rpm)
{
  if (index >= COMMAND_SOURCE_MOTOR_COUNT) return;
  can_commands[index].speed_rpm = speed_rpm;
  can_commands[index].mode = MOTOR_CONTROL_SPEED;
}

void command_source_set_can_current(uint32_t index, int16_t current)
{
  if (index >= COMMAND_SOURCE_MOTOR_COUNT) return;
  can_commands[index].current = current;
  can_commands[index].mode = MOTOR_CONTROL_CURRENT;
}

void command_source_set_can_mode(uint32_t index, MotorControlMode mode)
{
  if (index >= COMMAND_SOURCE_MOTOR_COUNT) return;
  can_commands[index].mode = mode;
}
