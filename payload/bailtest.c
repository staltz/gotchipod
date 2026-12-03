#include "runtime.h"
#include "soc.h"
#include "lcd.h"
#include "i2c.h"

extern void payload_bail(void);

int main(void) {
    if (i2c_init()) {
        pmu_write(PMU_REG_LEDCTL, 0xDF);
    }
    delay_ms(1500);

    payload_bail();

    for (;;) delay_ms(1000);
}
