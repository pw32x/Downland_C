#include "dl_rand.h"

dl_u32 rng_state = 1;

void dl_srand(dl_u32 seed)
{
    rng_state = seed;
}

dl_u8 dl_rand(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;

    return (dl_u8)(rng_state >> 24); // the high byte. xorshift's low bits are its worst
}
