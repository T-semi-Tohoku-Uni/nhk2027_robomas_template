#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#define APP_INPUT_CAN  0
#define APP_INPUT_TEST 1

/* Change only this setting, then use the usual VS Code Build button. */
#ifndef APP_INPUT_MODE
#define APP_INPUT_MODE APP_INPUT_CAN
#endif

#if (APP_INPUT_MODE != APP_INPUT_CAN) && (APP_INPUT_MODE != APP_INPUT_TEST)
#error "APP_INPUT_MODE must be APP_INPUT_CAN or APP_INPUT_TEST"
#endif

#endif
