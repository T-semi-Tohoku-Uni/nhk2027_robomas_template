#ifndef COMMAND_SOURCE_H
#define COMMAND_SOURCE_H

#include <stdint.h>
#include <stddef.h>
#include "app_config.h"
#include "motor_control.h"

typedef struct {
  MotorControlMode mode;
  float position_count;
  int16_t speed_rpm;
  int16_t current;
} MotorCommand;

void command_source_init(void);
void command_source_update(MotorCommand commands[], uint32_t count);
void command_source_set_can_position(uint32_t index, float position_count);
void command_source_set_can_speed(uint32_t index, int16_t speed_rpm);
void command_source_set_can_current(uint32_t index, int16_t current);
void command_source_set_can_mode(uint32_t index, MotorControlMode mode);

#endif
