#include "test_command.h"
#include "main.h"

void test_command_update(MotorCommand commands[], uint32_t count)
{
  if (commands == NULL) return;

  /* Unspecified motors are stopped. Edit the examples below to test a motor. */
  for (uint32_t i = 0U; i < count; ++i) {
    commands[i] = (MotorCommand){.mode = MOTOR_CONTROL_DISABLED};
  }

  /* Example: enable ONE of these commands for 0x203 (index 2).
  if (count > 2U) {
    commands[2] = (MotorCommand){.mode = MOTOR_CONTROL_CURRENT, .current = 100};
    // Or: {.mode = MOTOR_CONTROL_SPEED, .speed_rpm = 300}
    // Or: {.mode = MOTOR_CONTROL_POSITION, .position_count = 1024.0f}
  }
  */
}
