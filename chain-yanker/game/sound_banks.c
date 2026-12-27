/* Copies banks of sound effects to the sound driver, in place of the transfers to the PS2's second processor and its
 * sound processor. docs/sound.md describes the files. */
#include "bindings/sound_driver.h"
#include "game/sound.h"

int Forward2D2F78_2D3020(void* queue, int from, int to, int size) {
    (void)queue;
    return SoundDriver_WriteTable(to, (const void*)from, size);
}

int func_002D30E0(void* queue, int from, int to, int size) {
    (void)queue;
    SoundDriver_WriteSamples(to, (const void*)from, size);
    return 1;
}

int BankTable_isKeyFree(void* queue, int id) {
    (void)queue;
    (void)id;
    return 1;
}

/* Goes on with the copies. The original has a queue of them. */
void Ring_stepToAccepted(void* queue) {
    (void)queue;
}
