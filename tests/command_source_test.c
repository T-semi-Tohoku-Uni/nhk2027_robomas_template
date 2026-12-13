#include <assert.h>
#include "command_source.h"

int main(void)
{
  MotorCommand output[5] = {0};
  output[4].current = 1234;
  command_source_init();
  command_source_update(output, 5U);
  for (unsigned i = 0; i < 4; ++i) assert(output[i].mode == MOTOR_CONTROL_DISABLED);
  assert(output[4].current == 1234); /* count must be capped */

  command_source_set_can_current(2, 100);
  command_source_set_can_speed(1, -300);
  command_source_set_can_position(0, 1024.0f);
  command_source_set_can_current(99, 999);
  command_source_update(output, 4);
#if APP_INPUT_MODE == APP_INPUT_CAN
  assert(output[2].mode == MOTOR_CONTROL_CURRENT && output[2].current == 100);
  assert(output[1].mode == MOTOR_CONTROL_SPEED && output[1].speed_rpm == -300);
  assert(output[0].mode == MOTOR_CONTROL_POSITION && output[0].position_count == 1024.0f);
  command_source_set_can_mode(2, MOTOR_CONTROL_DISABLED);
  command_source_update(output, 4);
  assert(output[2].mode == MOTOR_CONTROL_DISABLED);
#else
  /* Upper-board CAN cannot override the default stopped test program. */
  for (unsigned i = 0; i < 4; ++i) assert(output[i].mode == MOTOR_CONTROL_DISABLED);
#endif
  command_source_init();
  command_source_update(output, 4);
  for (unsigned i = 0; i < 4; ++i) assert(output[i].mode == MOTOR_CONTROL_DISABLED);
  command_source_update(NULL, 4);
  command_source_update(output, 0);
  return 0;
}
