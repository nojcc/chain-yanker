#ifndef BINDINGS_CRI_H
#define BINDINGS_CRI_H

#include "bindings/stand_in.h"

PS2_BEGIN_DECLS

typedef struct AdxDvdCfg AdxDvdCfg;
typedef struct AdxmInitArg AdxmInitArg;
typedef struct MwsfdHn MwsfdHn;

PS2_UNCONFIRMED int func_00322A68(int a0, int a1, int a2, void* a3);
PS2_UNCONFIRMED int func_00322AF8(int a0, const char* a1, void* a2, void* a3);
PS2_UNCONFIRMED void func_00322F58(void);
PS2_UNCONFIRMED int func_00323000(int a0);
PS2_UNCONFIRMED void* func_00323618(const char* a0, void* a1);
int func_00323918(int a0, int idx);
PS2_UNCONFIRMED void ADXF_Close(void* a0);
PS2_UNCONFIRMED int func_00323E80(void* a0, int a1, void* a2);
void func_00324008(void* heap);
PS2_UNCONFIRMED int func_00324258(void* a0, int a1, int a2);
PS2_UNCONFIRMED int func_003243C8(void* a0);
PS2_UNCONFIRMED int func_003244C8(void* a0);
PS2_UNCONFIRMED void ADXT_Init(void);
PS2_UNCONFIRMED void ADXT_Finish(void);
void ADXM_SetupThrd(AdxmInitArg* arg);
PS2_UNCONFIRMED void ADXM_ShutdownThrd(void);
PS2_UNCONFIRMED int Forward325C98_325DC0(void* a0);
PS2_UNCONFIRMED int Forward33F690_325DD8(int a0);
PS2_UNCONFIRMED void func_00326020(int v);
PS2_UNCONFIRMED void Obj3260_Tramp_00336E88_D148(int a0, int a1);
PS2_UNCONFIRMED void Obj3260_Tramp_00337C00_D1F0(void);
PS2_UNCONFIRMED void Obj3260_Tramp_00337C88_D208(void);
void ADXPS2_SetupDvdFs(AdxDvdCfg* cfg);
PS2_UNCONFIRMED int ADXPS2_LoadFcacheDvd(void* p);
PS2_UNCONFIRMED void Obj3290_SetGlobal_D003D1400(int a0);
PS2_UNCONFIRMED void Obj3290_Tramp_003313F0_9278(int a0);
PS2_UNCONFIRMED int Obj3290_Tramp_003313E0_9298(void);
PS2_UNCONFIRMED void ADX_InitHandlers(void* cfg);
PS2_UNCONFIRMED void ADXT_SetOutputMono(int a0);
PS2_UNCONFIRMED void func_0032BAF0(const char* a0);
PS2_UNCONFIRMED void AIXP_Init(void);
PS2_UNCONFIRMED void AIXP_Finish(void);
PS2_UNCONFIRMED void* Forward3428A0_342870(void* a0, void* a1, int a2);
PS2_UNCONFIRMED int Forward342910_342888(void* a0, int a1, int a2, int a3);
PS2_UNCONFIRMED int mwPlyCalcWorkCprmSfd(void* p);
PS2_UNCONFIRMED void* func_00343E28(void* cp);
PS2_UNCONFIRMED int Forward3443E0_3443C8(void* a0, int a1, int a2, int a3);
PS2_UNCONFIRMED void mwPlySetMallocFn(void* fn1, void* fn2, void* obj);
PS2_UNCONFIRMED int func_003447A8(void* m, void* size, void* inf);
PS2_UNCONFIRMED int mwPlyRelFrm(void* a0, int a1);
PS2_UNCONFIRMED void mwPlyInitSfdFx(void* prm);
PS2_UNCONFIRMED void mwPlyFinishSfdFx(void);
PS2_UNCONFIRMED int func_00345B88(void* a0);
PS2_UNCONFIRMED int Forward345EE0_345EC8(void* a0, int a1, int a2, int a3);
PS2_UNCONFIRMED void func_00345F48(void* mw, int sw);
PS2_UNCONFIRMED void mwPlyStartAfs(void* a0, int a1, int a2);
PS2_UNCONFIRMED int Forward325F20_3466A8(void* a0, int a1, int a2, int a3);
int mwPlyGetStat(MwsfdHn* mw);
PS2_UNCONFIRMED void mwPlySetOutVol(void* a0, int a1);
PS2_UNCONFIRMED void mwPlySetTimerCh(int condition);
PS2_UNCONFIRMED int Forward347218_3471F0(void* a0, int a1, int a2);
PS2_UNCONFIRMED int mwPlyFxSetLumiPrm(void* h, int a, int b, int c);
void mwPlyStartAfsLp(MwsfdHn* mw, int a1, int a2);
PS2_UNCONFIRMED int func_003481D8(void);
PS2_UNCONFIRMED void func_003498E8(void* h, void* a1, void* a2);
PS2_UNCONFIRMED int Forward349988_349960(void* a0, void* a1, void* a2, int a3);

PS2_END_DECLS

#endif
