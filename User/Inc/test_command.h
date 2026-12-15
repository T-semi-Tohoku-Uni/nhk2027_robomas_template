#ifndef TEST_COMMAND_H
#define TEST_COMMAND_H

#include "command_source.h"

/* Called at 1 kHz. Do not block, delay, print, or access motors directly. */
void test_command_update(MotorCommand commands[], uint32_t count);

#endif
