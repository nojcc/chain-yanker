/* The vertical blanks that a PS2 game paces itself by. */
#ifndef PLATFORM_CLOCK_H
#define PLATFORM_CLOCK_H

#ifdef __cplusplus
extern "C" {
#endif

/* Waits for the next vertical blank, 60000 / 1001 times a second as in NTSC.
 * Returns how many there were since the last call, which is more than 1 if the
 * program was late. After a long pause, the ones it missed are skipped. */
int Platform_WaitForVblank(void);

/* Makes Platform_WaitForVblank return 1 at once instead of waiting. */
void Platform_SkipVblankWaits(int skip);

#ifdef __cplusplus
}
#endif

#endif
