#ifndef BINDINGS_SOUND_LAYER_H
#define BINDINGS_SOUND_LAYER_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

PS2_UNCONFIRMED void* Obj0000_Set_Field_80_372C68(void* arg0);
PS2_UNCONFIRMED void func_00372C80(void* a0, int a1);
PS2_UNCONFIRMED void func_00372CB0(void* self);
PS2_UNCONFIRMED int func_00373118(void* object, int value, void* source, int enabled);
PS2_UNCONFIRMED int SetSequenceEntry_373158(void* a0, int a1);
PS2_UNCONFIRMED int UpdateSequenceEntry_373298(void* a0, int a1);
PS2_UNCONFIRMED void ResetNodeData_3733C8(void* a0);
PS2_UNCONFIRMED void UpdateSequenceNode_373430(void* a0);
PS2_UNCONFIRMED void UpdateSequenceNodeSetFlag_373488(void* a0);
PS2_UNCONFIRMED void UpdateStateAndClearFlag_3734F0(void* a0);
PS2_UNCONFIRMED void UpdateSequenceNodeWeighted_373560(void* a0, int a1, float f);
PS2_UNCONFIRMED void func_003735E0(void* self, int a1, float f, float g);
PS2_UNCONFIRMED int GetSequenceResult_373770(void* a0);
PS2_UNCONFIRMED int IsSequenceFlagSet_3737C8(void* a0, int a1);
PS2_UNCONFIRMED void SetSequenceFlags_373810(void* a0, int a1);
PS2_UNCONFIRMED void ClearFlagBits_373858(void* a0, unsigned int a1);
PS2_UNCONFIRMED void func_003738A0(void* p, int idx, float val);
PS2_UNCONFIRMED float GetSequenceBlendWeight_373938(void* a0, int a1);
PS2_UNCONFIRMED void SetSequenceBlendWeight_3739A0(void* a0, int a1, float f);
PS2_UNCONFIRMED void SetSequenceParam_373A18(void* a0, int a1);
int func_00373A50(void* node);
PS2_UNCONFIRMED int func_00373A58(void* a0);
PS2_UNCONFIRMED int func_00373A78(void* self);
PS2_UNCONFIRMED int func_00373B30(void* a0);

PS2_END_DECLS

#endif
