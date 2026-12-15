#ifndef MOTOR_CONTROL_H
#define MOTOR_CONTROL_H

#include <stdint.h>

#define CONTROL_PERIOD_S 0.001f
#define ENCODER_COUNTS_PER_REV 8192

typedef enum {
  MOTOR_CONTROL_DISABLED,
  MOTOR_CONTROL_CURRENT,
  MOTOR_CONTROL_SPEED,
  MOTOR_CONTROL_POSITION,
} MotorControlMode;

typedef struct {
  MotorControlMode mode;
  float position_count;
  int16_t speed_rpm;
  int16_t current;
} MotorCommand;

typedef struct {
  float kp;
  float ki;
  float kd;
  float integral;
  float previous_error;
  float derivative_filtered;
  float output_limit;
} PidController;

typedef struct {
  volatile uint16_t encoder_raw;
  volatile int16_t speed_rpm;
  volatile int16_t current_raw;
  volatile uint32_t last_feedback_ms;
  volatile uint8_t received;
  uint16_t encoder_raw_previous;
  int32_t position_count;
} MotorFeedback;

typedef struct {
  float position_count;
  int16_t speed_rpm;
  int16_t current;
} MotorTarget;

typedef struct {
  uint16_t can_id;
  MotorControlMode mode;
  int16_t speed_limit_rpm;
  int16_t current_limit;
  MotorFeedback feedback;
  MotorTarget target;
  PidController position_pid;
  PidController speed_pid;
  int16_t current_command;
} Motor;

void motor_set_home(Motor *motor);
void motor_control_update(Motor *motor, MotorControlMode active_mode);
void motor_disable(Motor *motor);
void motor_set_current(Motor *motor, int16_t target_current);
void motor_set_speed_rpm(Motor *motor, int16_t target_speed_rpm);
void motor_set_position_count(Motor *motor, float target_position_count);
void pid_reset(PidController *pid);
void update_total_angle(Motor *motor);
void apply_motor_command(Motor *motor, const MotorCommand *command);

#endif
