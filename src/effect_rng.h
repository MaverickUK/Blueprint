/* Fixed positive ranges in the fire and blast loops. This is the gameplay
 * generator with its original multiplier, increment and high-word extraction.
 * A function call sequences each advance, including in particle arguments. */
#ifndef EFFECT_RNG_H
#define EFFECT_RNG_H
#define EFFECT_MULT 1103515245u
#define EFFECT_ADD  12345u
extern unsigned int rnd_state;
static __inline unsigned effect_word(void)
{
    rnd_state = rnd_state * EFFECT_MULT + EFFECT_ADD;
    return rnd_state >> 16;
}
#define EFFECT_RND(n) ((int)(effect_word() % (unsigned)(n)))
#define EFFECT_PM(n) (EFFECT_RND(2*(n)+1) - (n))
#endif
