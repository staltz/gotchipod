#ifndef TAMA_OS_H
#define TAMA_OS_H
int os_init(void);
void os_frame(void);
void os_idle_info(unsigned *idle_ms, int *touching, int *awake);
const char *os_screen_state(void);
const char *os_version(void);
#endif
