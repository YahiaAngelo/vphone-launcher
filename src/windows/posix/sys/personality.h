#pragma once
#define ADDR_NO_RANDOMIZE 0x40000
static inline int personality(unsigned long) { return ADDR_NO_RANDOMIZE; }   // iosrun is linked to one address
