/* HX710 24-bit ADC for the MPS20N0040D pressure bridge. */
#ifndef HX710_H
#define HX710_H

#include <stdbool.h>
#include <stdint.h>

#define HX710_RAW_MAX   0x7FFFFFL
#define HX710_RAW_MIN  (-0x800000L)

bool hx710_ready(void);
int32_t hx710_read(void);               /* call only when hx710_ready()      */
bool hx710_saturated(int32_t raw);

#endif
