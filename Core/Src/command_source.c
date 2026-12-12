#include "command_source.h"
#include <string.h>

#define COMMAND_SOURCE_MOTOR_COUNT 4U

static MotorCommand can_commands[COMMAND_SOURCE_MOTOR_COUNT];
static MotorCommand test_commands[COMMAND_SOURCE_MOTOR_COUNT];

void command_source_init(void)
{
  for (uint32_t i = 0U; i < COMMAND_SOURCE_MOTOR_COUNT; ++i) {
    can_commands[i].mode = MOTOR_CONTROL_DISABLED;
    test_commands[i].mode = MOTOR_CONTROL_DISABLED;
  }
}

void command_source_update(MotorCommand commands[], uint32_t count)
{
  const MotorCommand *source =
      (COMMAND_SOURCE_BUILD == COMMAND_SOURCE_TEST) ? test_commands : can_commands;
  if (commands == NULL) return;
  if (count > COMMAND_SOURCE_MOTOR_COUNT) count = COMMAND_SOURCE_MOTOR_COUNT;
  memcpy(commands, source, sizeof(MotorCommand) * count);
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

void command_source_set_test_command(uint32_t index, const MotorCommand *command)
{
  if (index >= COMMAND_SOURCE_MOTOR_COUNT || command == NULL) return;
  test_commands[index] = *command;
}
