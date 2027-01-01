// What the program does at each picture that the game shows. Only for C++ code.
#ifndef BINDINGS_PICTURES_H
#define BINDINGS_PICTURES_H

// Sets what Draw_ShowPicture calls each time, on the thread that the game's main loop runs on. The loop never returns,
// so this is where the program can handle its window, or end.
void Draw_OnPicture(void (*function)());

#endif
