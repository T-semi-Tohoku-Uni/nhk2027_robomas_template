#include "motor_control.h"
#include <math.h>
#include <stddef.h>

static int16_t clamp_i16(int32_t value, int16_t limit); // 32ビット整数を [-limit, limit] の範囲に収める関数
static float pid_step(PidController *pid, float target, float feedback); // PIDコントローラーのステップ計算を行う関数

void update_total_angle(Motor *m) { // モーターの回転角度を更新する関数
    int16_t diff = (int16_t)(m->feedback.encoder_raw - m->feedback.encoder_raw_previous);
    if (diff > (ENCODER_COUNTS_PER_REV / 2)) {
        diff -= ENCODER_COUNTS_PER_REV;
    }
    if (diff < -(ENCODER_COUNTS_PER_REV / 2)) {
        diff += ENCODER_COUNTS_PER_REV;
    }
    m->feedback.position_count += diff;
    m->feedback.encoder_raw_previous = m->feedback.encoder_raw;
}

void pid_reset(PidController *pid){ // PIDコントローラーをリセットする関数
  pid->integral = 0.0f;
  pid->previous_error = 0.0f;
  pid->derivative_filtered = 0.0f;
}

static float pid_step(PidController *pid, float target, float feedback){ // PIDコントローラーのステップ計算を行う関数
  if (pid == NULL) return 0.0f;

  const float error = target - feedback;
  const float derivative = (error - pid->previous_error) / CONTROL_PERIOD_S;
  float output;

  pid->integral += error * CONTROL_PERIOD_S;
  if (pid->ki != 0.0f) {
    const float integral_limit = pid->output_limit / fabsf(pid->ki);
    if (pid->integral > integral_limit) pid->integral = integral_limit;
    if (pid->integral < -integral_limit) pid->integral = -integral_limit;
  }
  pid->derivative_filtered += (derivative - pid->derivative_filtered) / 8.0f;
  output = pid->kp * error + pid->ki * pid->integral + pid->kd * pid->derivative_filtered;

  if (output > pid->output_limit) output = pid->output_limit;
  if (output < -pid->output_limit) output = -pid->output_limit;
  pid->previous_error = error;
  return output;
}

static int16_t clamp_i16(int32_t value, int16_t limit) // 32ビット整数を [-limit, limit] の範囲に収める関数
{
  if (value > limit) return limit;
  if (value < -limit) return (int16_t)-limit;
  return (int16_t)value;
}

void motor_set_home(Motor *motor){ // 現在位置をゼロにする関数（原点探索は行わない）
  motor->feedback.encoder_raw_previous = motor->feedback.encoder_raw;
  motor->feedback.position_count = 0;
  motor->target.position_count = 0.0f;
  pid_reset(&motor->position_pid);
  pid_reset(&motor->speed_pid);
}

void motor_control_update(Motor *motor, MotorControlMode active_mode){ // モーターの制御を更新する関数
  if (motor == NULL) return;

  float speed_target;

  switch (active_mode) {
    case MOTOR_CONTROL_CURRENT: // モーターの制御モードが電流制御の場合
      motor->current_command = clamp_i16(motor->target.current, motor->current_limit);
      break;
    case MOTOR_CONTROL_SPEED: // モーターの制御モードが速度制御の場合
      motor->current_command = clamp_i16((int32_t)pid_step(&motor->speed_pid,
          (float)motor->target.speed_rpm, (float)motor->feedback.speed_rpm), motor->current_limit);
      break;
    case MOTOR_CONTROL_POSITION: // モーターの制御モードが位置制御の場合
      speed_target = pid_step(&motor->position_pid, motor->target.position_count,
                              (float)motor->feedback.position_count);
      motor->target.speed_rpm = clamp_i16((int32_t)speed_target, motor->speed_limit_rpm);
      motor->current_command = clamp_i16((int32_t)pid_step(&motor->speed_pid,
          (float)motor->target.speed_rpm, (float)motor->feedback.speed_rpm), motor->current_limit);
      break;
    case MOTOR_CONTROL_DISABLED: // モーターの制御モードが無効の場合
    default:
      motor->current_command = 0;
      break;
  }
}

//操作関数
void motor_disable(Motor *motor){  //モーターを停止する関数
  motor->mode = MOTOR_CONTROL_DISABLED;
  motor->target.current = 0;
  motor->current_command = 0;
  pid_reset(&motor->position_pid);
  pid_reset(&motor->speed_pid);
}

void motor_set_current(Motor *motor, int16_t target_current){ //モーターの目標電流を設定する関数
  motor->target.current = clamp_i16(target_current, motor->current_limit);
  motor->mode = MOTOR_CONTROL_CURRENT;
}

void motor_set_speed_rpm(Motor *motor, int16_t target_speed_rpm){ //モーターの目標速度を設定する関数
  motor->target.speed_rpm = clamp_i16(target_speed_rpm, motor->speed_limit_rpm);
  pid_reset(&motor->speed_pid);
  motor->mode = MOTOR_CONTROL_SPEED;
}

void motor_set_position_count(Motor *motor, float target_position_count){ //モーターの目標位置を設定する関数
  motor->target.position_count = target_position_count;
  pid_reset(&motor->position_pid);
  motor->mode = MOTOR_CONTROL_POSITION;
}

void apply_motor_command(Motor *motor, const MotorCommand *command){ //モーターにコマンドを適用する関数
  if (motor == NULL || command == NULL) return;

  switch (command->mode) { 
    case MOTOR_CONTROL_CURRENT: // モーターの制御モードが電流制御の場合
      if (motor->mode != MOTOR_CONTROL_CURRENT) {
        motor_set_current(motor, command->current);
      } else {
        motor->target.current = clamp_i16(command->current, motor->current_limit);
      }
      break;
    case MOTOR_CONTROL_SPEED: // モーターの制御モードが速度制御の場合
      if (motor->mode != MOTOR_CONTROL_SPEED) {
        motor_set_speed_rpm(motor, command->speed_rpm);
      } else {
        motor->target.speed_rpm = clamp_i16(command->speed_rpm, motor->speed_limit_rpm);
      }
      break;
    case MOTOR_CONTROL_POSITION: // モーターの制御モードが位置制御の場合
      if (motor->mode != MOTOR_CONTROL_POSITION) {
        motor_set_position_count(motor, command->position_count);
      } else {
        motor->target.position_count = command->position_count;
      }
      break;
    case MOTOR_CONTROL_DISABLED:
    default:
      if (motor->mode != MOTOR_CONTROL_DISABLED) motor_disable(motor);
      break;
  }
}
