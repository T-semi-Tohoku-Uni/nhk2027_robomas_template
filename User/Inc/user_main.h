#ifndef USER_MAIN_H
#define USER_MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* app_main() does not return; call it once after MX_*_Init(). */
void app_main(void);
void setup(void);
void loop(void);

#ifdef __cplusplus
}
#endif

#endif
