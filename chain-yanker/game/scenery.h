/* What takes the place of the parts of models and scenery that make packets for the PS2's vector unit. */
#ifndef GAME_SCENERY_H
#define GAME_SCENERY_H

#include "godhand/cModel.h"

int func_00155248(cModelNode* node);
int func_00155138(cModelNode* node);
void func_00155AE8(void* node, int program, int frame);
void func_00155BE8(void* model, int program, int frame);
int func_00148BD8(cModelNode* node, int priority, int pass, int mode);
void cModel_queuePacket(cModel* self, short priority);

#endif
