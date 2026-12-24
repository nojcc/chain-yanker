# Platform calls

What God Hand (NTSC-U, SLUS-21503) asks the PlayStation 2 for: the library functions it calls, its system calls and hardware register accesses, its VU1 microprograms, and the modules it loads while running. `scripts/platform_calls.py` produces the lists from the boot ELF and the 81 `.rel` modules. They hold only addresses, names, sizes and counts.

<!-- begin summary -->
| Library | Functions the port needs | Not identified | Calls: boot ELF | Calls: modules | Excluded functions |
|---|---:|---:|---:|---:|---:|
| Graphics (libgraph, DMA, GS system calls) | 18 | 6 | 63 | 0 | 0 |
| VU0 math | 26 | 5 | 840 | 6 | 0 |
| Pad | 11 | 1 | 33 | 0 | 0 |
| CD/DVD and files | 11 | 3 | 11 | 1 | 6 |
| Memory card | 17 | 0 | 0 | 19 | 0 |
| IOP RPC (SIF) and IOP modules | 13 | 4 | 23 | 0 | 0 |
| Kernel (threads, semaphores, interrupts, timers, cache) | 19 | 2 | 36 | 0 | 0 |
| IPU/MPEG | 0 | 0 | 0 | 0 | 0 |
| CRI ADX and Sofdec | 56 | 39 | 76 | 0 | 43 |
| `Sde*` sound driver | 22 | 13 | 61 | 0 | 13 |
| Sound layer between ADX and the driver, original name unknown | 24 | 24 | 71 | 0 | 0 |
| **Platform total** | **217** | **97** | **1214** | **26** | **62** |
| SN Systems module loader and runtime | 3 | 1 | 5 | 0 | 0 |
| C and C++ runtime | 38 | 8 | 1129 | 111 | 7 |
<!-- end summary -->

The counts are call sites, not how often a call runs.

- **Boot ELF**: calls from the game's own code in `SLUS_215.03`.
- **Modules**: calls from the game's code in the `.rel` modules.
- **Sound test**: calls from the sound test menu, which the port leaves out.
- **Status**: "excluded" if only the sound test menu calls the function, "needed" otherwise.

The summary counts calls the port needs. [Excluded code](#excluded-code) lists the menu's own functions.

[platform-calls.csv](platform-calls.csv) has every function in these libraries that something calls, including calls between libraries, and the excluded functions.

## How functions were identified

Function addresses come from the decompilation. Each library is one unbroken range of addresses in the ELF, and `progress/unit_sources.json` in the decompilation gives the original source file of many functions, which sets the boundaries.

Names come from three places, in this order:

1. The game's own export table (`.sndata`), which its modules link against. These names are certain.
2. The decompilation's symbol table, if the name isn't a placeholder or a description. These are only as reliable as the decompilation.
3. A comment in the decompilation that gives the original name.

Everything else is marked "not identified". Its library is known from its address, but its name isn't, and the label shown is the decompilation's.

## What this can't see

<!-- begin blind-spots -->
- Calls through a register (function pointers and vtables): 1,342 call sites, 762 of them in game code the port keeps. Their targets aren't known.
- 0 platform functions have their address taken in game code. A function whose address is taken could be called through a pointer.
- 238 platform functions have an address that appears as a word in `.data` or `.rodata`. Some of these words may be unrelated numbers.
- 1,054 game functions use VU0 instructions directly, without calling a library.
<!-- end blind-spots -->
- Data the game builds for the hardware, such as GIF packets and DMA chains, isn't a call or a register access, so it isn't listed.
- The memory card library is linked into `mcport.rel`, not into the boot ELF. Calls to it were counted from the module's own symbol table.

## Excluded code

The port leaves out the sound test menu, a developer menu that is still in the game's code. Nothing in the boot ELF or the modules calls its two entry points, `0x00378610` and `0x00378760`. Nothing outside it calls any other part of it, and the function pointer tables that name its functions are only used by the menu. `chain-yanker/excluded.json` holds the address ranges.

A few helpers at `0x0031C890` to `0x0031CC47` are only used by the menu too, but sit among helpers that the sound code uses, so they aren't excluded.

<!-- begin excluded -->
### 0x00378610 to 0x0037BE97: 51 functions

| Name | Address | Status |
|---|---:|---|
| `func_00378610` | 0x00378610 | **excluded** |
| `func_00378760` | 0x00378760 | **excluded** |
| `func_00378868` | 0x00378868 | **excluded** |
| `func_00378AA8` | 0x00378AA8 | **excluded** |
| `func_00378AE0` | 0x00378AE0 | **excluded** |
| `func_00378B58` | 0x00378B58 | **excluded** |
| `SdeStrTestMove` | 0x00378BF8 | **excluded** |
| `func_00378C48` | 0x00378C48 | **excluded** |
| `func_00378CE0` | 0x00378CE0 | **excluded** |
| `SndSeParam_drawDebugPage` | 0x00378D18 | **excluded** |
| `DebugPage_printRecordRows` | 0x00379190 | **excluded** |
| `func_003794D0` | 0x003794D0 | **excluded** |
| `func_00379838` | 0x00379838 | **excluded** |
| `func_00379910` | 0x00379910 | **excluded** |
| `func_00379BC0` | 0x00379BC0 | **excluded** |
| `IsActorActiveOrReady_379EC0` | 0x00379EC0 | **excluded** |
| `func_00379F00` | 0x00379F00 | **excluded** |
| `func_0037A020` | 0x0037A020 | **excluded** |
| `SdeTblTestBlkNoCheck` | 0x0037A0F0 | **excluded** |
| `func_0037A1F0` | 0x0037A1F0 | **excluded** |
| `func_0037A298` | 0x0037A298 | **excluded** |
| `func_0037A4C8` | 0x0037A4C8 | **excluded** |
| `func_0037A5F0` | 0x0037A5F0 | **excluded** |
| `func_0037A668` | 0x0037A668 | **excluded** |
| `SdeTblTestParaMove` | 0x0037A6A8 | **excluded** |
| `SdeTblTestParaChange` | 0x0037A740 | **excluded** |
| `func_0037A810` | 0x0037A810 | **excluded** |
| `StepNode_updateValue` | 0x0037A818 | **excluded** |
| `func_0037A8F8` | 0x0037A8F8 | **excluded** |
| `func_0037A9C8` | 0x0037A9C8 | **excluded** |
| `func_0037AAB0` | 0x0037AAB0 | **excluded** |
| `func_0037AB00` | 0x0037AB00 | **excluded** |
| `func_0037ABA0` | 0x0037ABA0 | **excluded** |
| `func_0037AC68` | 0x0037AC68 | **excluded** |
| `func_0037ACA0` | 0x0037ACA0 | **excluded** |
| `func_0037AD08` | 0x0037AD08 | **excluded** |
| `func_0037AD88` | 0x0037AD88 | **excluded** |
| `func_0037AEC0` | 0x0037AEC0 | **excluded** |
| `func_0037B0E0` | 0x0037B0E0 | **excluded** |
| `func_0037B338` | 0x0037B338 | **excluded** |
| `func_0037B3F0` | 0x0037B3F0 | **excluded** |
| `func_0037B518` | 0x0037B518 | **excluded** |
| `ResetChannelPairFields_37B5E0` | 0x0037B5E0 | **excluded** |
| `func_0037B620` | 0x0037B620 | **excluded** |
| `func_0037B660` | 0x0037B660 | **excluded** |
| `func_0037B720` | 0x0037B720 | **excluded** |
| `func_0037B768` | 0x0037B768 | **excluded** |
| `func_0037B798` | 0x0037B798 | **excluded** |
| `func_0037B808` | 0x0037B808 | **excluded** |
| `func_0037B918` | 0x0037B918 | **excluded** |
| `func_0037BC90` | 0x0037BC90 | **excluded** |

### 0x0037DA28 to 0x00386D47: 120 functions

| Name | Address | Status |
|---|---:|---|
| `func_0037DA28` | 0x0037DA28 | **excluded** |
| `func_0037DC88` | 0x0037DC88 | **excluded** |
| `func_0037E128` | 0x0037E128 | **excluded** |
| `func_0037E200` | 0x0037E200 | **excluded** |
| `func_0037E368` | 0x0037E368 | **excluded** |
| `func_0037E488` | 0x0037E488 | **excluded** |
| `MenuBrowse_update` | 0x0037E4C0 | **excluded** |
| `func_0037E670` | 0x0037E670 | **excluded** |
| `func_0037E8D8` | 0x0037E8D8 | **excluded** |
| `func_0037E908` | 0x0037E908 | **excluded** |
| `func_0037EDA8` | 0x0037EDA8 | **excluded** |
| `func_0037F0E0` | 0x0037F0E0 | **excluded** |
| `func_0037F4F8` | 0x0037F4F8 | **excluded** |
| `MenuCtl_readSlotStreamInfo` | 0x0037FAC8 | **excluded** |
| `func_0037FB70` | 0x0037FB70 | **excluded** |
| `func_0037FC28` | 0x0037FC28 | **excluded** |
| `func_0037FCC8` | 0x0037FCC8 | **excluded** |
| `func_0037FD28` | 0x0037FD28 | **excluded** |
| `func_0037FE40` | 0x0037FE40 | **excluded** |
| `func_0037FE78` | 0x0037FE78 | **excluded** |
| `func_0037FF98` | 0x0037FF98 | **excluded** |
| `func_00380048` | 0x00380048 | **excluded** |
| `func_00380138` | 0x00380138 | **excluded** |
| `func_00380280` | 0x00380280 | **excluded** |
| `func_00380638` | 0x00380638 | **excluded** |
| `func_00380678` | 0x00380678 | **excluded** |
| `InitObjectFull_3806D8` | 0x003806D8 | **excluded** |
| `func_00380720` | 0x00380720 | **excluded** |
| `func_003807E0` | 0x003807E0 | **excluded** |
| `func_00380870` | 0x00380870 | **excluded** |
| `func_003808A0` | 0x003808A0 | **excluded** |
| `func_00380AE8` | 0x00380AE8 | **excluded** |
| `func_00380B70` | 0x00380B70 | **excluded** |
| `func_00380D68` | 0x00380D68 | **excluded** |
| `func_00380DC0` | 0x00380DC0 | **excluded** |
| `func_00380E10` | 0x00380E10 | **excluded** |
| `func_00380E88` | 0x00380E88 | **excluded** |
| `func_00380EB0` | 0x00380EB0 | **excluded** |
| `func_00380F10` | 0x00380F10 | **excluded** |
| `MenuCtl_pollStreamAndRefresh` | 0x00380F80 | **excluded** |
| `func_00381010` | 0x00381010 | **excluded** |
| `func_00381070` | 0x00381070 | **excluded** |
| `func_003810F8` | 0x003810F8 | **excluded** |
| `AdjustRowScrollPosition` | 0x00381150 | **excluded** |
| `func_003812B0` | 0x003812B0 | **excluded** |
| `func_003813C8` | 0x003813C8 | **excluded** |
| `func_00381478` | 0x00381478 | **excluded** |
| `func_00381940` | 0x00381940 | **excluded** |
| `func_00381B38` | 0x00381B38 | **excluded** |
| `func_00381BC8` | 0x00381BC8 | **excluded** |
| `func_00381CE0` | 0x00381CE0 | **excluded** |
| `func_00381D38` | 0x00381D38 | **excluded** |
| `func_00381D60` | 0x00381D60 | **excluded** |
| `func_00381DC0` | 0x00381DC0 | **excluded** |
| `func_00381E30` | 0x00381E30 | **excluded** |
| `func_00381EA0` | 0x00381EA0 | **excluded** |
| `MixChan_stepPad` | 0x00381F18 | **excluded** |
| `func_003820C0` | 0x003820C0 | **excluded** |
| `func_003821D8` | 0x003821D8 | **excluded** |
| `func_003822D0` | 0x003822D0 | **excluded** |
| `func_003823E0` | 0x003823E0 | **excluded** |
| `func_00382520` | 0x00382520 | **excluded** |
| `func_003825A8` | 0x003825A8 | **excluded** |
| `MenuCtl_toggleSndMute` | 0x00382660 | **excluded** |
| `func_003827F0` | 0x003827F0 | **excluded** |
| `func_00382850` | 0x00382850 | **excluded** |
| `func_00382898` | 0x00382898 | **excluded** |
| `func_00382D30` | 0x00382D30 | **excluded** |
| `func_00382F00` | 0x00382F00 | **excluded** |
| `func_00382F40` | 0x00382F40 | **excluded** |
| `func_00383170` | 0x00383170 | **excluded** |
| `func_00383280` | 0x00383280 | **excluded** |
| `func_003832C8` | 0x003832C8 | **excluded** |
| `func_003833B0` | 0x003833B0 | **excluded** |
| `func_003833F8` | 0x003833F8 | **excluded** |
| `func_00383438` | 0x00383438 | **excluded** |
| `func_00383478` | 0x00383478 | **excluded** |
| `func_00383518` | 0x00383518 | **excluded** |
| `func_003835A0` | 0x003835A0 | **excluded** |
| `PhaseObj_updatePhase` | 0x00383690 | **excluded** |
| `func_00383708` | 0x00383708 | **excluded** |
| `func_003837E8` | 0x003837E8 | **excluded** |
| `func_00383848` | 0x00383848 | **excluded** |
| `ListCtl_stepSlot` | 0x00383878 | **excluded** |
| `func_00383A20` | 0x00383A20 | **excluded** |
| `func_00383B60` | 0x00383B60 | **excluded** |
| `func_00383C70` | 0x00383C70 | **excluded** |
| `MixChannel_isUniform` | 0x00383DD0 | **excluded** |
| `func_00383E40` | 0x00383E40 | **excluded** |
| `func_00383EB0` | 0x00383EB0 | **excluded** |
| `MenuCtl2_toggleSndMute` | 0x00383F50 | **excluded** |
| `MixChannel_isUniformC` | 0x00384138 | **excluded** |
| `func_00384198` | 0x00384198 | **excluded** |
| `func_00384350` | 0x00384350 | **excluded** |
| `func_00384590` | 0x00384590 | **excluded** |
| `func_00384828` | 0x00384828 | **excluded** |
| `func_00384980` | 0x00384980 | **excluded** |
| `func_003849F8` | 0x003849F8 | **excluded** |
| `func_00384B10` | 0x00384B10 | **excluded** |
| `func_00384B98` | 0x00384B98 | **excluded** |
| `MenuSndTest_printMuteRow` | 0x00384BC8 | **excluded** |
| `UpdateChildAndFreeSoundHandle` | 0x00384C60 | **excluded** |
| `func_00384CA0` | 0x00384CA0 | **excluded** |
| `func_00384EC8` | 0x00384EC8 | **excluded** |
| `func_00384FA8` | 0x00384FA8 | **excluded** |
| `StateObj_runStep` | 0x00385030 | **excluded** |
| `func_00385078` | 0x00385078 | **excluded** |
| `func_00385138` | 0x00385138 | **excluded** |
| `func_003851C0` | 0x003851C0 | **excluded** |
| `func_00385308` | 0x00385308 | **excluded** |
| `func_00385410` | 0x00385410 | **excluded** |
| `func_003854B0` | 0x003854B0 | **excluded** |
| `func_00385A20` | 0x00385A20 | **excluded** |
| `func_00385A68` | 0x00385A68 | **excluded** |
| `func_00385E98` | 0x00385E98 | **excluded** |
| `func_003863B8` | 0x003863B8 | **excluded** |
| `func_00386520` | 0x00386520 | **excluded** |
| `StdString_pathDepth` | 0x00386640 | **excluded** |
| `func_003866B8` | 0x003866B8 | **excluded** |
| `func_00386700` | 0x00386700 | **excluded** |
<!-- end excluded -->

## Sony SDK

<!-- begin sony -->
### Graphics (libgraph, DMA, GS system calls)

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `sceGsSyncV` | 0x00395398 | 15 | 0 | 0 | needed |
| `sceGsSyncPath` | 0x003950F8 | 6 | 0 | 0 | needed |
| `sceDmaSend` | 0x003973E8 | 6 | 0 | 0 | needed |
| `sceDmaSync` | 0x00397550 | 6 | 0 | 0 | needed |
| `func_00396008` (not identified, from graphdev.c) | 0x00396008 | 4 | 0 | 0 | needed |
| `sceGsSetHalfOffset` | 0x00396048 | 4 | 0 | 0 | needed |
| `func_003960D0` (not identified, from graphdev.c) | 0x003960D0 | 4 | 0 | 0 | needed |
| `sceGsResetGraph` | 0x003951F8 | 3 | 0 | 0 | needed |
| `sceGsSetDefLoadImage` | 0x00395430 | 3 | 0 | 0 | needed |
| `sceGsExecLoadImage` | 0x00395758 | 3 | 0 | 0 | needed |
| `Tramp_GsGetIMR_3964A0` (not identified) | 0x003964A0 | 2 | 0 | 0 | needed |
| `func_00395058` (not identified, from vu.c) | 0x00395058 | 1 | 0 | 0 | needed |
| `sceGsSetDefStoreImage` | 0x00395618 | 1 | 0 | 0 | needed |
| `sceGsExecStoreImage` | 0x003958D8 | 1 | 0 | 0 | needed |
| `sceGsSyncVCallback` | 0x00395F68 | 1 | 0 | 0 | needed |
| `func_00396158` (not identified, from graphdev.c) | 0x00396158 | 1 | 0 | 0 | needed |
| `sceGsSwapDBuff` | 0x00396440 | 1 | 0 | 0 | needed |
| `func_00397128` (not identified, from libdma.c) | 0x00397128 | 1 | 0 | 0 | needed |

### VU0 math

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `sceVu0ApplyMatrix` | 0x0030A2B0 | 413 | 4 | 0 | needed |
| `sceVu0InnerProduct` | 0x0030A348 | 57 | 2 | 0 | needed |
| `sceVu0FTOI4Vector` | 0x0030A570 | 43 | 0 | 0 | needed |
| `sceVu0Normalize` | 0x0030A370 | 38 | 0 | 0 | needed |
| `sceVu0OuterProduct` | 0x0030A328 | 32 | 0 | 0 | needed |
| `sceVu0DivVector` | 0x0030A468 | 30 | 0 | 0 | needed |
| `func_0030A548` (not identified) | 0x0030A548 | 29 | 0 | 0 | needed |
| `sceVu0CopyVector` | 0x0030A538 | 28 | 0 | 0 | needed |
| `sceVu0UnitMatrix` | 0x0030A5A0 | 22 | 0 | 0 | needed |
| `sceVu0ScaleVector` | 0x0030A4E8 | 21 | 0 | 0 | needed |
| `sceVu0MulMatrix` | 0x0030A2E0 | 18 | 0 | 0 | needed |
| `sceVu0ScaleVectorXYZ` | 0x0030ABA0 | 16 | 0 | 0 | needed |
| `sceVu0InversMatrix` | 0x0030A3F8 | 14 | 0 | 0 | needed |
| `func_0030A700` (not identified) | 0x0030A700 | 12 | 0 | 0 | needed |
| `sceVu0RotMatrixY` | 0x0030A7B8 | 12 | 0 | 0 | needed |
| `sceVu0SubVector` | 0x0030A4B8 | 11 | 0 | 0 | needed |
| `sceVu0AddVector` | 0x0030A4A0 | 9 | 0 | 0 | needed |
| `func_0030A650` (not identified) | 0x0030A650 | 7 | 0 | 0 | needed |
| `sceVu0RotTransPers` | 0x0030AB48 | 7 | 0 | 0 | needed |
| `sceVu0RotMatrix` | 0x0030A870 | 6 | 0 | 0 | needed |
| `sceVu0CameraMatrix` | 0x0030A8C8 | 5 | 0 | 0 | needed |
| `func_0030AA40` (not identified) | 0x0030AA40 | 4 | 0 | 0 | needed |
| `sceVu0MulVector` | 0x0030A4D0 | 3 | 0 | 0 | needed |
| `sceVu0TransposeMatrix` | 0x0030A3B0 | 1 | 0 | 0 | needed |
| `sceVu0NormalLightMatrix` | 0x0030A978 | 1 | 0 | 0 | needed |
| `func_0030ABD8` (not identified) | 0x0030ABD8 | 1 | 0 | 0 | needed |

### Pad

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `scePadInfoMode` | 0x00397F38 | 10 | 0 | 0 | needed |
| `scePadGetReqState` | 0x00397ED0 | 6 | 0 | 0 | needed |
| `func_00397D20` (not identified, from libpad.c) | 0x00397D20 | 3 | 0 | 0 | needed |
| `scePadPortOpen` | 0x003979E0 | 2 | 0 | 0 | needed |
| `scePadGetState` | 0x00397D98 | 2 | 0 | 0 | needed |
| `scePadSetMainMode` | 0x00398070 | 2 | 0 | 0 | needed |
| `scePadSetActAlign` | 0x003981F0 | 2 | 0 | 0 | needed |
| `scePadInfoPressMode` | 0x00398378 | 2 | 0 | 0 | needed |
| `scePadEnterPressMode` | 0x003983F8 | 2 | 0 | 0 | needed |
| `scePadInit` | 0x00397630 | 1 | 0 | 0 | needed |
| `scePadSetActDirect` | 0x00398128 | 1 | 0 | 0 | needed |

### CD/DVD and files

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `func_00399008` (not identified) | 0x00399008 | 2 | 0 | 0 | needed |
| `sceOpen` | 0x003B4220 | 1 | 0 | 1 | needed |
| `sceCdSearchFile` | 0x00398B90 | 1 | 0 | 0 | needed |
| `sceCdSync` | 0x00398DA0 | 1 | 0 | 0 | needed |
| `sceCdDiskReady` | 0x00399508 | 1 | 0 | 0 | needed |
| `sceCdRead` | 0x00399728 | 1 | 0 | 0 | needed |
| `func_003999A8` (not identified, from eecdvd.c) | 0x003999A8 | 1 | 0 | 0 | needed |
| `func_00399BD8` (not identified) | 0x00399BD8 | 1 | 0 | 0 | needed |
| `sceCdReadClock` | 0x00399CB0 | 0 | 1 | 0 | needed |
| `sceFsReset` | 0x003B41E8 | 1 | 0 | 0 | needed |
| `sceWrite` | 0x003B4AD8 | 1 | 0 | 0 | needed |
| `sceClose` | 0x003B44B0 | 0 | 0 | 2 | **excluded** |
| `sceLseek` | 0x003B4628 | 0 | 0 | 2 | **excluded** |
| `sceRead` | 0x003B4868 | 0 | 0 | 1 | **excluded** |
| `sceDopen` | 0x003B52F0 | 0 | 0 | 1 | **excluded** |
| `sceDclose` | 0x003B53B8 | 0 | 0 | 1 | **excluded** |
| `sceDread` | 0x003B5520 | 0 | 0 | 1 | **excluded** |

### Memory card

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `sceMcSync` | mcport.rel+0xDD78 | 0 | 2 | 0 | needed |
| `sceMcGetInfo` | mcport.rel+0xDE98 | 0 | 2 | 0 | needed |
| `sceMcInit` | mcport.rel+0xD260 | 0 | 1 | 0 | needed |
| `sceMcEnd` | mcport.rel+0xD4F8 | 0 | 1 | 0 | needed |
| `sceMcOpen` | mcport.rel+0xD738 | 0 | 1 | 0 | needed |
| `sceMcMkdir` | mcport.rel+0xD860 | 0 | 1 | 0 | needed |
| `sceMcClose` | mcport.rel+0xD898 | 0 | 1 | 0 | needed |
| `sceMcSeek` | mcport.rel+0xD958 | 0 | 1 | 0 | needed |
| `sceMcRead` | mcport.rel+0xDAE8 | 0 | 1 | 0 | needed |
| `sceMcGetDir` | mcport.rel+0xE088 | 0 | 1 | 0 | needed |
| `sceMcChdir` | mcport.rel+0xE268 | 0 | 1 | 0 | needed |
| `sceMcFormat` | mcport.rel+0xE3A8 | 0 | 1 | 0 | needed |
| `sceMcDelete` | mcport.rel+0xE478 | 0 | 1 | 0 | needed |
| `sceMcRename` | mcport.rel+0xE828 | 0 | 1 | 0 | needed |
| `sceMcUnformat` | mcport.rel+0xE980 | 0 | 1 | 0 | needed |
| `sceMcGetEntSpace` | mcport.rel+0xEA50 | 0 | 1 | 0 | needed |
| `sceMcWriteFast` | mcport.rel+0xF168 | 0 | 1 | 0 | needed |

### IOP RPC (SIF) and IOP modules

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `Tramp_sceSifFreeSysMemory_3B5A50` (not identified) | 0x003B5A50 | 4 | 0 | 0 | needed |
| `SifDmaStat` | 0x003B0040 | 3 | 0 | 0 | needed |
| `sceSifAllocIopHeap` | 0x003B5968 | 3 | 0 | 0 | needed |
| `sceSdRemote` | 0x003A12B8 | 2 | 0 | 0 | needed |
| `func_003B2148` (not identified, from sifcmd.c) | 0x003B2148 | 2 | 0 | 0 | needed |
| `sceSifInitRpc` | 0x003B2900 | 2 | 0 | 0 | needed |
| `func_003A11F8` (not identified) | 0x003A11F8 | 1 | 0 | 0 | needed |
| `sceSifInitIopHeap` | 0x003B58E0 | 1 | 0 | 0 | needed |
| `sceSifLoadFileReset` | 0x003B5C10 | 1 | 0 | 0 | needed |
| `func_003B5E50` (not identified, from eeloadfile.c) | 0x003B5E50 | 1 | 0 | 0 | needed |
| `sceSifLoadModule` | 0x003B60A0 | 1 | 0 | 0 | needed |
| `sceSifSyncIop` | 0x003B6240 | 1 | 0 | 0 | needed |
| `sceSifRebootIop` | 0x003B6290 | 1 | 0 | 0 | needed |

### Kernel (threads, semaphores, interrupts, timers, cache)

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `FlushCache` | 0x003AFF20 | 10 | 0 | 0 | needed |
| `SignalSema` | 0x003AFCC0 | 3 | 0 | 0 | needed |
| `iFlushCache` | 0x003AFF50 | 3 | 0 | 0 | needed |
| `scePrintf` | 0x003B1F28 | 3 | 0 | 0 | needed |
| `ExitDeleteThread` | 0x003AFAE0 | 2 | 0 | 0 | needed |
| `ChangeThreadPriority` | 0x003AFB30 | 2 | 0 | 0 | needed |
| `AddIntcHandler` | 0x003AF980 | 1 | 0 | 0 | needed |
| `CreateThread` | 0x003AFAA0 | 1 | 0 | 0 | needed |
| `DeleteThread` | 0x003AFAB0 | 1 | 0 | 0 | needed |
| `TerminateThread` | 0x003AFAF0 | 1 | 0 | 0 | needed |
| `SleepThread` | 0x003AFBC0 | 1 | 0 | 0 | needed |
| `WakeupThread` | 0x003AFBD0 | 1 | 0 | 0 | needed |
| `CreateSema` | 0x003AFCA0 | 1 | 0 | 0 | needed |
| `WaitSema` | 0x003AFCE0 | 1 | 0 | 0 | needed |
| `func_003B0640` (not identified, from cache.c) | 0x003B0640 | 1 | 0 | 0 | needed |
| `EnableIntc` | 0x003B0740 | 1 | 0 | 0 | needed |
| `StartThread` | 0x003B0BA8 | 1 | 0 | 0 | needed |
| `_InitSys` | 0x003B6610 | 1 | 0 | 0 | needed |
| `func_003B6820` (not identified) | 0x003B6820 | 1 | 0 | 0 | needed |

### IPU/MPEG

The game never calls these functions directly.
<!-- end sony -->

The game has no direct calls to the IPU/MPEG library. CRI Sofdec uses it for movies.

## CRI middleware

ADX functions play and stream sound and read files from AFS archives. The `mwPly` functions play Sofdec movies.

<!-- begin cri -->
### CRI ADX and Sofdec

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `func_00323000` (not identified) | 0x00323000 | 6 | 0 | 1 | needed |
| `ADXF_Close` | 0x00323A70 | 3 | 0 | 2 | needed |
| `func_00323E80` (not identified) | 0x00323E80 | 3 | 0 | 2 | needed |
| `func_003244C8` (not identified) | 0x003244C8 | 3 | 0 | 2 | needed |
| `func_00323918` (not identified) | 0x00323918 | 2 | 0 | 2 | needed |
| `func_00322A68` (not identified) | 0x00322A68 | 2 | 0 | 0 | needed |
| `func_00322F58` (not identified) | 0x00322F58 | 2 | 0 | 0 | needed |
| `func_00323618` (not identified) | 0x00323618 | 2 | 0 | 0 | needed |
| `func_00324008` (not identified) | 0x00324008 | 2 | 0 | 0 | needed |
| `Forward345EE0_345EC8` (not identified) | 0x00345EC8 | 2 | 0 | 0 | needed |
| `func_00345F48` (not identified) | 0x00345F48 | 2 | 0 | 0 | needed |
| `mwPlyGetStat` | 0x00346848 | 2 | 0 | 0 | needed |
| `func_003498E8` (not identified) | 0x003498E8 | 2 | 0 | 0 | needed |
| `func_00322AF8` (not identified) | 0x00322AF8 | 1 | 0 | 0 | needed |
| `func_00324258` (not identified) | 0x00324258 | 1 | 0 | 0 | needed |
| `func_003243C8` (not identified) | 0x003243C8 | 1 | 0 | 0 | needed |
| `StmMgr_start` (not identified) | 0x00324950 | 1 | 0 | 0 | needed |
| `ADXT_Finish` | 0x00324AC8 | 1 | 0 | 0 | needed |
| `func_00325638` (not identified) | 0x00325638 | 1 | 0 | 0 | needed |
| `ADXM_ShutdownThrd` | 0x00325818 | 1 | 0 | 0 | needed |
| `Forward325C98_325DC0` (not identified) | 0x00325DC0 | 1 | 0 | 0 | needed |
| `Forward33F690_325DD8` (not identified) | 0x00325DD8 | 1 | 0 | 0 | needed |
| `func_00326020` (not identified) | 0x00326020 | 1 | 0 | 0 | needed |
| `Obj3260_Tramp_00336E88_D148` (not identified) | 0x00326148 | 1 | 0 | 0 | needed |
| `Obj3260_Tramp_00337C00_D1F0` (not identified) | 0x003261F0 | 1 | 0 | 0 | needed |
| `Obj3260_Tramp_00337C88_D208` (not identified) | 0x00326208 | 1 | 0 | 0 | needed |
| `func_003290B8` (not identified) | 0x003290B8 | 1 | 0 | 0 | needed |
| `ADXPS2_LoadFcacheDvd` | 0x003291B8 | 1 | 0 | 0 | needed |
| `Obj3290_SetGlobal_D003D1400` (not identified) | 0x00329260 | 1 | 0 | 0 | needed |
| `Obj3290_Tramp_003313F0_9278` (not identified) | 0x00329278 | 1 | 0 | 0 | needed |
| `Obj3290_Tramp_003313E0_9298` (not identified) | 0x00329298 | 1 | 0 | 0 | needed |
| `ADX_InitHandlers` | 0x003292D8 | 1 | 0 | 0 | needed |
| `ADXT_SetOutputMono` | 0x0032BA30 | 1 | 0 | 0 | needed |
| `func_0032BAF0` (not identified) | 0x0032BAF0 | 1 | 0 | 0 | needed |
| `ModuleStart_refCounted` (not identified) | 0x0032D1A0 | 1 | 0 | 0 | needed |
| `AIXP_Finish` | 0x0032D250 | 1 | 0 | 0 | needed |
| `Forward3428A0_342870` (not identified) | 0x00342870 | 1 | 0 | 0 | needed |
| `Forward342910_342888` (not identified) | 0x00342888 | 1 | 0 | 0 | needed |
| `mwPlyCalcWorkCprmSfd` | 0x00342F98 | 1 | 0 | 0 | needed |
| `func_00343E28` (not identified) | 0x00343E28 | 1 | 0 | 0 | needed |
| `Forward3443E0_3443C8` (not identified) | 0x003443C8 | 1 | 0 | 0 | needed |
| `mwPlySetMallocFn` | 0x00344520 | 1 | 0 | 0 | needed |
| `func_003447A8` (not identified) | 0x003447A8 | 1 | 0 | 0 | needed |
| `mwPlyRelFrm` | 0x00344E88 | 1 | 0 | 0 | needed |
| `func_003452D8` (not identified) | 0x003452D8 | 1 | 0 | 0 | needed |
| `mwPlyFinishSfdFx` | 0x00345610 | 1 | 0 | 0 | needed |
| `func_00345B88` (not identified) | 0x00345B88 | 1 | 0 | 0 | needed |
| `mwPlyStartAfs` | 0x00346078 | 1 | 0 | 0 | needed |
| `Forward325F20_3466A8` (not identified) | 0x003466A8 | 1 | 0 | 0 | needed |
| `mwPlySetOutVol` | 0x00346A48 | 1 | 0 | 0 | needed |
| `mwPlySetTimerCh` | 0x00346B78 | 1 | 0 | 0 | needed |
| `Forward347218_3471F0` (not identified) | 0x003471F0 | 1 | 0 | 0 | needed |
| `mwPlyFxSetLumiPrm` | 0x00347700 | 1 | 0 | 0 | needed |
| `mwPlyStartAfsLp` | 0x00347BC0 | 1 | 0 | 0 | needed |
| `func_003481D8` (not identified, from mwsfdsst.c) | 0x003481D8 | 1 | 0 | 0 | needed |
| `Forward349988_349960` (not identified) | 0x00349960 | 1 | 0 | 0 | needed |
| `func_0032A6D0` (not identified) | 0x0032A6D0 | 0 | 0 | 23 | **excluded** |
| `AIXP_SetTrackVol` | 0x0032EC78 | 0 | 0 | 18 | **excluded** |
| `GuardedCall_00329FD0_329F98` (not identified) | 0x00329F98 | 0 | 0 | 11 | **excluded** |
| `func_0032DCD0` (not identified) | 0x0032DCD0 | 0 | 0 | 10 | **excluded** |
| `ADXT_SetOutVol` | 0x0032A9F0 | 0 | 0 | 8 | **excluded** |
| `func_0032A530` (not identified) | 0x0032A530 | 0 | 0 | 6 | **excluded** |
| `ADXT_SetOutBalance` | 0x0032A8C0 | 0 | 0 | 6 | **excluded** |
| `func_0032B300` (not identified) | 0x0032B300 | 0 | 0 | 6 | **excluded** |
| `func_0032A160` (not identified) | 0x0032A160 | 0 | 0 | 5 | **excluded** |
| `func_0032A4A8` (not identified) | 0x0032A4A8 | 0 | 0 | 4 | **excluded** |
| `func_0032A5B8` (not identified) | 0x0032A5B8 | 0 | 0 | 4 | **excluded** |
| `func_0032A648` (not identified) | 0x0032A648 | 0 | 0 | 4 | **excluded** |
| `func_0032B0B0` (not identified) | 0x0032B0B0 | 0 | 0 | 4 | **excluded** |
| `func_0032DC58` (not identified) | 0x0032DC58 | 0 | 0 | 4 | **excluded** |
| `func_0032E040` (not identified) | 0x0032E040 | 0 | 0 | 4 | **excluded** |
| `ADXT_Destroy` | 0x003298C0 | 0 | 0 | 3 | **excluded** |
| `func_0032AE10` (not identified) | 0x0032AE10 | 0 | 0 | 3 | **excluded** |
| `func_0032B188` (not identified) | 0x0032B188 | 0 | 0 | 3 | **excluded** |
| `func_0032B6E0` (not identified) | 0x0032B6E0 | 0 | 0 | 3 | **excluded** |
| `func_0032BDC0` (not identified) | 0x0032BDC0 | 0 | 0 | 3 | **excluded** |
| `func_0032D0C0` (not identified) | 0x0032D0C0 | 0 | 0 | 3 | **excluded** |
| `ADXT_Stop` | 0x00329EA8 | 0 | 0 | 2 | **excluded** |
| `func_0032A988` (not identified) | 0x0032A988 | 0 | 0 | 2 | **excluded** |
| `func_0032BB48` (not identified) | 0x0032BB48 | 0 | 0 | 2 | **excluded** |
| `ADXT_StartFname` | 0x0032BD50 | 0 | 0 | 2 | **excluded** |
| `func_0032D6F0` (not identified) | 0x0032D6F0 | 0 | 0 | 2 | **excluded** |
| `func_0032D9B8` (not identified) | 0x0032D9B8 | 0 | 0 | 2 | **excluded** |
| `func_0032DA28` (not identified) | 0x0032DA28 | 0 | 0 | 2 | **excluded** |
| `func_0032DE88` (not identified) | 0x0032DE88 | 0 | 0 | 2 | **excluded** |
| `func_0032DEF8` (not identified) | 0x0032DEF8 | 0 | 0 | 2 | **excluded** |
| `func_0032DF70` (not identified) | 0x0032DF70 | 0 | 0 | 2 | **excluded** |
| `func_0032E118` (not identified) | 0x0032E118 | 0 | 0 | 2 | **excluded** |
| `func_0032E1F0` (not identified) | 0x0032E1F0 | 0 | 0 | 2 | **excluded** |
| `func_0032E280` (not identified) | 0x0032E280 | 0 | 0 | 2 | **excluded** |
| `func_0032E310` (not identified) | 0x0032E310 | 0 | 0 | 2 | **excluded** |
| `func_003229D0` (not identified) | 0x003229D0 | 0 | 0 | 1 | **excluded** |
| `ADXPS2_GetNumDataSjtmp` | 0x00326160 | 0 | 0 | 1 | **excluded** |
| `ADXPS2_GetNumDataSjiop` | 0x003261A8 | 0 | 0 | 1 | **excluded** |
| `func_00329438` (not identified) | 0x00329438 | 0 | 0 | 1 | **excluded** |
| `func_0032AD10` (not identified) | 0x0032AD10 | 0 | 0 | 1 | **excluded** |
| `ADXT_ClearErrCode_32B118` (not identified) | 0x0032B118 | 0 | 0 | 1 | **excluded** |
| `func_0032D340` (not identified, from sj_mem.c) | 0x0032D340 | 0 | 0 | 1 | **excluded** |
| `func_0032DB70` (not identified) | 0x0032DB70 | 0 | 0 | 1 | **excluded** |
<!-- end cri -->

## Capcom's sound code

The driver sends commands to its other half on the IOP. The functions between ADX and the driver call mostly ADX and are called by both the game and the driver. No source file name or original symbol is known for them, so whether they belong to the driver isn't certain.

<!-- begin capcom -->
### `Sde*` sound driver

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `SdeSystemOutModeSet` | 0x00375700 | 16 | 0 | 0 | needed |
| `SdeSystemOutModeGet` | 0x003756F0 | 12 | 0 | 0 | needed |
| `func_00375050` (not identified, from sde_iss0.cpp) | 0x00375050 | 5 | 0 | 1 | needed |
| `UpdateEntryVolume_3751B8` (not identified) | 0x003751B8 | 4 | 0 | 0 | needed |
| `UpdateEntryParams_3752A0` (not identified) | 0x003752A0 | 3 | 0 | 0 | needed |
| `func_00374AE0` (not identified, from sde_efx.cpp) | 0x00374AE0 | 2 | 0 | 1 | needed |
| `func_00375128` (not identified) | 0x00375128 | 2 | 0 | 0 | needed |
| `func_00375380` (not identified) | 0x00375380 | 2 | 0 | 0 | needed |
| `func_00375500` (not identified) | 0x00375500 | 2 | 0 | 0 | needed |
| `StoreSoundEntry_3749D8` (not identified) | 0x003749D8 | 1 | 0 | 2 | needed |
| `SdeIssTblGet` | 0x00374CB8 | 1 | 0 | 1 | needed |
| `BuildSoundNode_374DF8` (not identified) | 0x00374DF8 | 1 | 0 | 1 | needed |
| `SdeIssStatusGetBySndId` | 0x003750E0 | 1 | 0 | 1 | needed |
| `SdeSystemVolSet` | 0x00375630 | 1 | 0 | 1 | needed |
| `SdePlayVolReset` | 0x00375748 | 1 | 0 | 1 | needed |
| `func_00374B70` (not identified) | 0x00374B70 | 1 | 0 | 0 | needed |
| `AddSoundEntry_374F30` (not identified) | 0x00374F30 | 1 | 0 | 0 | needed |
| `SdeIssEndCheck` | 0x00375180 | 1 | 0 | 0 | needed |
| `sndDrv_start` (not identified) | 0x00375318 | 1 | 0 | 0 | needed |
| `SdeSsqHedOpen` | 0x00375988 | 1 | 0 | 0 | needed |
| `func_00375A78` (not identified, from sde_iss0.cpp) | 0x00375A78 | 1 | 0 | 0 | needed |
| `SdeSndIdNew` | 0x00377FF8 | 1 | 0 | 0 | needed |
| `SdeStrStatusGetByWorkId` | 0x00387430 | 0 | 0 | 3 | **excluded** |
| `SdeSystemEfxGet` | 0x00374980 | 0 | 0 | 2 | **excluded** |
| `GetSoundEntryStatus_375EF8` (not identified) | 0x00375EF8 | 0 | 0 | 2 | **excluded** |
| `SdeSystemVolGet` | 0x00375600 | 0 | 0 | 1 | **excluded** |
| `SdeSsqTblGet` | 0x00375AB0 | 0 | 0 | 1 | **excluded** |
| `BuildSoundEvent_375BF0` (not identified) | 0x00375BF0 | 0 | 0 | 1 | **excluded** |
| `BuildSoundEventCd0_375CD0` (not identified) | 0x00375CD0 | 0 | 0 | 1 | **excluded** |
| `SdeSsqFadeSet` | 0x00375D98 | 0 | 0 | 1 | **excluded** |
| `func_00386DE0` (not identified, from sde_str0.cpp) | 0x00386DE0 | 0 | 0 | 1 | **excluded** |
| `SdeStrOpen` | 0x00386FA0 | 0 | 0 | 1 | **excluded** |
| `SdeStrPlay` | 0x003870E0 | 0 | 0 | 1 | **excluded** |
| `BuildObjEntry_387160` (not identified, from sde_str0.cpp) | 0x00387160 | 0 | 0 | 1 | **excluded** |
| `SdeStrFadeSet2` | 0x00387270 | 0 | 0 | 1 | **excluded** |

### Sound layer between ADX and the driver, original name unknown

| Name | Address | Boot ELF | Modules | Sound test | Status |
|---|---:|---:|---:|---:|---|
| `GetSequenceBlendWeight_373938` (not identified) | 0x00373938 | 7 | 0 | 0 | needed |
| `func_00373A58` (not identified) | 0x00373A58 | 6 | 0 | 0 | needed |
| `func_00373B30` (not identified) | 0x00373B30 | 6 | 0 | 0 | needed |
| `UpdateSequenceNodeWeighted_373560` (not identified) | 0x00373560 | 5 | 0 | 0 | needed |
| `func_003735E0` (not identified) | 0x003735E0 | 5 | 0 | 0 | needed |
| `ClearFlagBits_373858` (not identified) | 0x00373858 | 5 | 0 | 0 | needed |
| `func_00373A78` (not identified) | 0x00373A78 | 5 | 0 | 0 | needed |
| `func_003738A0` (not identified) | 0x003738A0 | 4 | 0 | 0 | needed |
| `GetSequenceResult_373770` (not identified) | 0x00373770 | 3 | 0 | 0 | needed |
| `SetSequenceFlags_373810` (not identified) | 0x00373810 | 3 | 0 | 0 | needed |
| `func_00373A50` (not identified) | 0x00373A50 | 3 | 0 | 0 | needed |
| `ResetNodeData_3733C8` (not identified) | 0x003733C8 | 2 | 0 | 0 | needed |
| `UpdateSequenceNode_373430` (not identified) | 0x00373430 | 2 | 0 | 0 | needed |
| `UpdateSequenceNodeSetFlag_373488` (not identified) | 0x00373488 | 2 | 0 | 0 | needed |
| `UpdateStateAndClearFlag_3734F0` (not identified) | 0x003734F0 | 2 | 0 | 0 | needed |
| `SetSequenceBlendWeight_3739A0` (not identified) | 0x003739A0 | 2 | 0 | 0 | needed |
| `SetSequenceParam_373A18` (not identified) | 0x00373A18 | 2 | 0 | 0 | needed |
| `Obj0000_Set_Field_80_372C68` (not identified) | 0x00372C68 | 1 | 0 | 0 | needed |
| `func_00372C80` (not identified) | 0x00372C80 | 1 | 0 | 0 | needed |
| `func_00372CB0` (not identified) | 0x00372CB0 | 1 | 0 | 0 | needed |
| `func_00373118` (not identified) | 0x00373118 | 1 | 0 | 0 | needed |
| `SetSequenceEntry_373158` (not identified) | 0x00373158 | 1 | 0 | 0 | needed |
| `UpdateSequenceEntry_373298` (not identified) | 0x00373298 | 1 | 0 | 0 | needed |
| `IsSequenceFlagSet_3737C8` (not identified) | 0x003737C8 | 1 | 0 | 0 | needed |
<!-- end capcom -->

## Calls between libraries

Calls to a platform function from a different library, including the C runtime and the memory card library in `mcport.rel`. Replacing the libraries that make them would make many of these unnecessary.

<!-- begin internal -->
### Graphics (libgraph, DMA, GS system calls)

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `GsPutIMR` | 0x003AFFE0 | 4 | no |
| `func_003951D0` (not identified) | 0x003951D0 | 3 | no |
| `sceDmaGetChan` | 0x00397100 | 3 | no |
| `GsGetIMR` | 0x003AFFC0 | 3 | no |
| `func_00395180` (not identified) | 0x00395180 | 2 | no |
| `func_003951B0` (not identified) | 0x003951B0 | 2 | no |
| `func_003951C0` (not identified) | 0x003951C0 | 2 | no |
| `SetGsCrt` | 0x003AF8A0 | 2 | no |
| `sceDmaSendN` | 0x00397450 | 1 | no |
| `sceDmaRecvN` | 0x003974D0 | 1 | no |
| `sceDmaSync` | 0x00397550 | 1 | yes |

### CD/DVD and files

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `sceCdSync` | 0x00398DA0 | 12 | yes |
| `sceCdRead` | 0x00399728 | 2 | yes |
| `func_003999D0` (not identified) | 0x003999D0 | 2 | no |
| `sceOpen` | 0x003B4220 | 2 | yes |
| `sceClose` | 0x003B44B0 | 2 | no |
| `sceRead` | 0x003B4868 | 2 | no |
| `sceCdLayerSearchFile` | 0x00398890 | 1 | no |
| `func_00399A68` (not identified) | 0x00399A68 | 1 | no |
| `func_00399B20` (not identified) | 0x00399B20 | 1 | no |
| `sceLseek` | 0x003B4628 | 1 | no |
| `sceIoctl` | 0x003B4D98 | 1 | no |
| `func_003B56A0` (not identified) | 0x003B56A0 | 1 | no |

### IOP RPC (SIF) and IOP modules

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `sceSifCallRpc` | 0x003B3128 | 44 | no |
| `sceSifWriteBackDCache` | 0x003B2850 | 21 | no |
| `sceSifBindRpc` | 0x003B2F48 | 12 | no |
| `sceSifInitRpc` | 0x003B2900 | 9 | yes |
| `SifSetReg` | 0x003B00A0 | 8 | no |
| `SifGetReg` | 0x003B00B0 | 6 | no |
| `sceSifCheckStatRpc` | 0x003B3328 | 5 | no |
| `SifSetDma` | 0x003B0060 | 4 | no |
| `sceSifAddCmdHandler` | 0x003B2488 | 4 | no |
| `sceSifAllocIopHeap` | 0x003B5968 | 4 | yes |
| `Tramp_sceSifFreeSysMemory_3B5A50` (not identified) | 0x003B5A50 | 4 | yes |
| `SifDmaStat` | 0x003B0040 | 3 | yes |
| `func_003B2148` (not identified, from sifcmd.c) | 0x003B2148 | 3 | yes |
| `func_003B3858` (not identified) | 0x003B3858 | 3 | no |
| `isceSifSetDma` | 0x003B0070 | 2 | no |
| `SifStopDma` | 0x003AFF70 | 1 | no |
| `SifSetDChain` | 0x003B0080 | 1 | no |
| `isceSifSetDChain` | 0x003B0090 | 1 | no |
| `sceSifRemoveCmdHandler` | 0x003B2500 | 1 | no |
| `sceSifSetRpcQueue` | 0x003B3368 | 1 | no |
| `sceSifRegisterRpc` | 0x003B3400 | 1 | no |
| `sceSifRemoveRpc` | 0x003B34D0 | 1 | no |
| `sceSifRemoveRpcQueue` | 0x003B3568 | 1 | no |
| `sceSifRpcLoop` | 0x003B3818 | 1 | no |

### Kernel (threads, semaphores, interrupts, timers, cache)

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `SignalSema` | 0x003AFCC0 | 77 | yes |
| `scePrintf` | 0x003B1F28 | 63 | yes |
| `DeleteSema` | 0x003AFCB0 | 53 | no |
| `EIntr` | 0x003B63F0 | 44 | no |
| `DIntr` | 0x003B63A0 | 40 | no |
| `WaitSema` | 0x003AFCE0 | 36 | yes |
| `PollSema` | 0x003AFCF0 | 25 | no |
| `CreateSema` | 0x003AFCA0 | 22 | yes |
| `ChangeThreadPriority` | 0x003AFB30 | 14 | yes |
| `iSignalSema` | 0x003AFCD0 | 8 | no |
| `FlushCache` | 0x003AFF20 | 8 | yes |
| `SyncDCache` | 0x003B0510 | 8 | no |
| `write` | 0x003B0268 | 7 | no |
| `WakeupThread` | 0x003AFBD0 | 6 | yes |
| `CreateThread` | 0x003AFAA0 | 5 | yes |
| `GetThreadId` | 0x003AFB90 | 5 | no |
| `ReferThreadStatus` | 0x003AFBA0 | 5 | no |
| `func_003B0640` (not identified, from cache.c) | 0x003B0640 | 5 | yes |
| `StartThread` | 0x003B0BA8 | 5 | yes |
| `ExitDeleteThread` | 0x003AFAE0 | 4 | yes |
| `DelayThread` | 0x003B0AE0 | 4 | no |
| `func_003B79C0` (not identified) | 0x003B79C0 | 4 | no |
| `RemoveIntcHandler` | 0x003AF9A0 | 3 | no |
| `RemoveDmacHandler` | 0x003AF9D0 | 3 | no |
| `func_003B06D8` (not identified, from intr.c) | 0x003B06D8 | 3 | no |
| `DisableDmac` | 0x003B07A8 | 3 | no |
| `EnableDmac` | 0x003B0810 | 3 | no |
| `func_003B1EE0` (not identified, from kprintf2.c) | 0x003B1EE0 | 3 | no |
| `AddDmacHandler2` | 0x003AF9C0 | 2 | no |
| `SleepThread` | 0x003AFBC0 | 2 | yes |
| `read` | 0x003B02E8 | 2 | no |
| `open` | 0x003B0360 | 2 | no |
| `func_003B0388` (not identified) | 0x003B0388 | 2 | no |
| `func_003B0390` (not identified) | 0x003B0390 | 2 | no |
| `func_003B0450` (not identified, from glue.c) | 0x003B0450 | 2 | no |
| `iWakeupThread_3B0A40` (not identified, from thread.c) | 0x003B0A40 | 2 | no |
| `GetTimerSystemTime` | 0x003B7180 | 2 | no |
| `func_003B7898` (not identified, from timeralarm.c) | 0x003B7898 | 2 | no |
| `AddIntcHandler` | 0x003AF980 | 1 | yes |
| `AddDmacHandler` | 0x003AF9B0 | 1 | no |
| `DeleteThread` | 0x003AFAB0 | 1 | yes |
| `TerminateThread` | 0x003AFAF0 | 1 | yes |
| `iReferThreadStatus` | 0x003AFBB0 | 1 | no |
| `SuspendThread` | 0x003AFC10 | 1 | no |
| `ResumeThread` | 0x003AFC30 | 1 | no |
| `Obj0000_Set_D_003FAE30_Field_10_Zero` (not identified) | 0x003B0120 | 1 | no |
| `VSync` | 0x003B0130 | 1 | no |
| `VSync2` | 0x003B01C0 | 1 | no |
| `sbrk` | 0x003B0398 | 1 | no |
| `isatty` | 0x003B0448 | 1 | no |
| `EnableIntc` | 0x003B0740 | 1 | yes |
| `TimerBusClock2USec` | 0x003B7590 | 1 | no |

### IPU/MPEG

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `func_0039AAD8` (not identified, from mpeg.c) | 0x0039AAD8 | 4 | no |
| `func_00399E40` (not identified) | 0x00399E40 | 1 | no |
| `sceMpegInit` | 0x0039A8E8 | 1 | no |
| `func_0039A998` (not identified) | 0x0039A998 | 1 | no |
| `sceMpegGetPicture` | 0x0039A9A8 | 1 | no |
| `sceMpegGetPictureRAW8` | 0x0039A9F0 | 1 | no |
| `sceMpegGetPictureAbort` | 0x0039AA38 | 1 | no |
| `func_0039AA48` (not identified, from mpeg.c) | 0x0039AA48 | 1 | no |

### CRI ADX and Sofdec

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `ADXT_Stop` | 0x00329EA8 | 2 | no |
| `func_0032A6D0` (not identified) | 0x0032A6D0 | 2 | no |
| `ADXT_SetReloadTime` | 0x0032ABE8 | 2 | no |
| `func_0032B300` (not identified) | 0x0032B300 | 2 | no |
| `ADXT_SetOutputMono` | 0x0032BA30 | 2 | yes |
| `func_0032E040` (not identified) | 0x0032E040 | 2 | no |
| `AIXP_SetTrackVol` | 0x0032EC78 | 2 | no |
| `fde_split` | 0x00322748 | 1 | no |
| `Forward33B658_325C60` (not identified) | 0x00325C60 | 1 | no |
| `Forward33B670_325C78` (not identified) | 0x00325C78 | 1 | no |
| `Obj3260_TrampVia0C_00337B30_D220` (not identified) | 0x00326220 | 1 | no |
| `Obj3260_TrampVia0C_00337B80_D238` (not identified, from adx_rnap.c) | 0x00326238 | 1 | no |
| `func_00329438` (not identified) | 0x00329438 | 1 | no |
| `func_003297A8` (not identified) | 0x003297A8 | 1 | no |
| `ADXT_Destroy` | 0x003298C0 | 1 | no |
| `GuardedCall_00329FD0_329F98` (not identified) | 0x00329F98 | 1 | no |
| `ADXT_SetOutVol` | 0x0032A9F0 | 1 | no |
| `func_0032B188` (not identified) | 0x0032B188 | 1 | no |
| `func_0032BB48` (not identified) | 0x0032BB48 | 1 | no |
| `func_0032BDC0` (not identified) | 0x0032BDC0 | 1 | no |
| `func_0032D340` (not identified, from sj_mem.c) | 0x0032D340 | 1 | no |
| `func_0032D6F0` (not identified) | 0x0032D6F0 | 1 | no |
| `func_0032DA28` (not identified) | 0x0032DA28 | 1 | no |
| `func_0032DB70` (not identified) | 0x0032DB70 | 1 | no |
| `func_0032DC58` (not identified) | 0x0032DC58 | 1 | no |
| `func_0032DCD0` (not identified) | 0x0032DCD0 | 1 | no |
| `AIXP_SetReloadTime` | 0x0032DDF8 | 1 | no |
| `func_0032DE88` (not identified) | 0x0032DE88 | 1 | no |
| `func_0032DEF8` (not identified) | 0x0032DEF8 | 1 | no |
| `func_0032DF70` (not identified) | 0x0032DF70 | 1 | no |
| `ADXT_SetOutPos` | 0x00336D08 | 1 | no |
| `func_0033F1A8` (not identified) | 0x0033F1A8 | 1 | no |
| `Obj0000_Set_D_003FC7AC_D_003FC7B0_3B9D98` (not identified) | 0x003B9D98 | 1 | no |
| `AC3CNV_Init` | 0x003B9E10 | 1 | no |
| `AC3CNV_Create` | 0x003B9EB0 | 1 | no |
| `CriServer_setCallback` | 0x003BA8C0 | 1 | no |
| `CriServer_setFreq` | 0x003BA900 | 1 | no |

### `Sde*` sound driver

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `SdeSystemOutModeGet` | 0x003756F0 | 2 | yes |

### Sound layer between ADX and the driver, original name unknown

| Name | Address | Calls from other libraries | Game calls it too |
|---|---:|---:|---:|
| `ResetNodeData_3733C8` (not identified) | 0x003733C8 | 2 | yes |
| `UpdateSequenceNode_373430` (not identified) | 0x00373430 | 2 | yes |
| `UpdateSequenceNodeWeighted_373560` (not identified) | 0x00373560 | 2 | yes |
| `ForwardSequenceItems_373690` (not identified) | 0x00373690 | 2 | no |
| `UpdateSequenceState_373708` (not identified) | 0x00373708 | 2 | no |
| `func_003738A0` (not identified) | 0x003738A0 | 2 | yes |
| `Obj0000_Set_Field_80_372C68` (not identified) | 0x00372C68 | 1 | yes |
| `func_00372CB0` (not identified) | 0x00372CB0 | 1 | yes |
| `func_00373118` (not identified) | 0x00373118 | 1 | yes |
| `UpdateSequenceEntry_373298` (not identified) | 0x00373298 | 1 | yes |
| `func_003735E0` (not identified) | 0x003735E0 | 1 | yes |
| `GetSequenceResult_373770` (not identified) | 0x00373770 | 1 | yes |
| `func_00373A68` (not identified) | 0x00373A68 | 1 | no |
| `GetSequenceHandle_373B68` (not identified) | 0x00373B68 | 1 | no |
<!-- end internal -->

## System calls

Functions that contain a `syscall` instruction and are either called or outside the SDK's table of wrappers. A negative number is the variant for interrupt handlers.

<!-- begin syscalls -->
| Name | System call | Instruction at | Calls from the game | Calls from libraries |
|---|---:|---:|---:|---:|
| `_start` | 0x3C | 0x001001C8 | 0 | 0 |
| `_start` | 0x3D | 0x001001E4 | 0 | 0 |
| `func_00100250` (not identified) | 0x23 | 0x00100254 | 0 | 0 |
| `func_00396560` (not identified) | 0x80 | 0x00396564 | 0 | 1 |
| `SetGsCrt` | 0x02 | 0x003AF8A4 | 0 | 2 |
| `KExit` | 0x04 | 0x003AF8C4 | 0 | 1 |
| `AddIntcHandler` | 0x10 | 0x003AF984 | 1 | 1 |
| `AddIntcHandler2` | 0x10 | 0x003AF994 | 0 | 1 |
| `RemoveIntcHandler` | 0x11 | 0x003AF9A4 | 0 | 3 |
| `AddDmacHandler` | 0x12 | 0x003AF9B4 | 0 | 1 |
| `AddDmacHandler2` | 0x12 | 0x003AF9C4 | 0 | 2 |
| `RemoveDmacHandler` | 0x13 | 0x003AF9D4 | 0 | 3 |
| `EnableIntc` | 0x14 | 0x003AF9E4 | 0 | 1 |
| `DisableIntc` | 0x15 | 0x003AF9F4 | 0 | 1 |
| `EnableDmac` | 0x16 | 0x003AFA04 | 0 | 1 |
| `DisableDmac` | 0x17 | 0x003AFA14 | 0 | 1 |
| `CreateThread` | 0x20 | 0x003AFAA4 | 1 | 5 |
| `DeleteThread` | 0x21 | 0x003AFAB4 | 1 | 0 |
| `StartThread` | 0x22 | 0x003AFAC4 | 0 | 1 |
| `ExitDeleteThread` | 0x24 | 0x003AFAE4 | 2 | 4 |
| `TerminateThread` | 0x25 | 0x003AFAF4 | 1 | 0 |
| `ChangeThreadPriority` | 0x29 | 0x003AFB34 | 2 | 15 |
| `RotateThreadReadyQueue` | 0x2B | 0x003AFB54 | 0 | 1 |
| `GetThreadId` | 0x2F | 0x003AFB94 | 0 | 5 |
| `ReferThreadStatus` | 0x30 | 0x003AFBA4 | 0 | 6 |
| `iReferThreadStatus` | -0x31 | 0x003AFBB4 | 0 | 1 |
| `SleepThread` | 0x32 | 0x003AFBC4 | 1 | 2 |
| `WakeupThread` | 0x33 | 0x003AFBD4 | 1 | 7 |
| `iWakeupThread` | -0x34 | 0x003AFBE4 | 0 | 1 |
| `SuspendThread` | 0x37 | 0x003AFC14 | 0 | 2 |
| `ResumeThread` | 0x39 | 0x003AFC34 | 0 | 1 |
| `EndOfHeap` | 0x3E | 0x003AFC84 | 0 | 1 |
| `CreateSema` | 0x40 | 0x003AFCA4 | 1 | 24 |
| `DeleteSema` | 0x41 | 0x003AFCB4 | 0 | 45 |
| `SignalSema` | 0x42 | 0x003AFCC4 | 3 | 48 |
| `iSignalSema` | -0x43 | 0x003AFCD4 | 0 | 6 |
| `WaitSema` | 0x44 | 0x003AFCE4 | 1 | 36 |
| `PollSema` | 0x45 | 0x003AFCF4 | 0 | 5 |
| `SetOsdConfigParam` | 0x4A | 0x003AFD44 | 0 | 2 |
| `GetOsdConfigParam` | 0x4B | 0x003AFD54 | 0 | 2 |
| `FlushCache` | 0x64 | 0x003AFF24 | 10 | 11 |
| `iFlushCache` | -0x68 | 0x003AFF54 | 3 | 0 |
| `SifStopDma` | 0x6B | 0x003AFF74 | 0 | 1 |
| `GsGetIMR` | 0x70 | 0x003AFFC4 | 0 | 3 |
| `GsPutIMR` | 0x71 | 0x003AFFE4 | 0 | 4 |
| `SetVSyncFlag` | 0x73 | 0x003B0014 | 0 | 1 |
| `SifDmaStat` | 0x76 | 0x003B0044 | 3 | 3 |
| `SifSetDma` | 0x77 | 0x003B0064 | 0 | 4 |
| `isceSifSetDma` | -0x77 | 0x003B0074 | 0 | 2 |
| `SifSetDChain` | 0x78 | 0x003B0084 | 0 | 1 |
| `isceSifSetDChain` | -0x78 | 0x003B0094 | 0 | 1 |
| `SifSetReg` | 0x79 | 0x003B00A4 | 0 | 8 |
| `SifGetReg` | 0x7A | 0x003B00B4 | 0 | 6 |
| `Deci2Call` | 0x7C | 0x003B00D4 | 0 | 1 |
| `GetMemorySize` | 0x7F | 0x003B0104 | 0 | 1 |
| `InitTLB` | 0x82 | 0x003B0114 | 0 | 1 |
| `iWakeupThread_3B0A40` (not identified) | -0x2F | 0x003B0A50 | 0 | 2 |
| `FindAddress` | 0x83 | 0x003B64EC | 0 | 4 |
| `func_003B6600` (not identified) | 0x74 | 0x003B6604 | 0 | 2 |
| `func_003B6668` (not identified) | 0x74 | 0x003B666C | 0 | 3 |
| `func_003B6678` (not identified) | 0x5A | 0x003B667C | 0 | 1 |
| `func_003B66C0` (not identified) | 0x5B | 0x003B66C4 | 0 | 1 |
| `func_003B6850` (not identified) | 0x74 | 0x003B6854 | 0 | 3 |
| `func_003B6860` (not identified) | 0x5A | 0x003B6864 | 0 | 2 |
| `func_003B68A8` (not identified) | 0x5B | 0x003B68AC | 0 | 1 |
| `func_003B7AD8` (not identified) | 0x5A | 0x003B7ADC | 0 | 1 |
| `func_003B7B20` (not identified) | 0x5B | 0x003B7B24 | 0 | 2 |
| `func_003B7B30` (not identified) | 0x74 | 0x003B7B34 | 0 | 4 |
| `func_003B7C08` (not identified) | 0x56 | 0x003B7C0C | 0 | 4 |
| `func_003B7E80` (not identified) | -0x54 | 0x003B7E98 | 0 | 0 |

The other 86 of the 156 `syscall` instructions are in wrapper functions that nothing in the boot ELF calls directly.
<!-- end syscalls -->

## Hardware registers

Loads and stores whose address could be worked out by following constants through each function. An access is missed if its address comes from memory, from another function or from a loop that advances a pointer. For example, the kernel functions at `0x003B6A00`, `0x003B6A10` and `0x003B6A20` pass the address of a timer 2 register to a shared function that writes it.

<!-- begin registers -->
| Block | Address | Register | Game reads | Game writes | Library reads | Library writes | Used by |
|---|---:|---:|---:|---:|---:|---:|---|
| Timers | 0x10000000 | `T0_COUNT` | 0 | 2 | 0 | 0 | game |
| Timers | 0x10000010 | `T0_MODE` | 2 | 2 | 0 | 0 | game |
| Timers | 0x10000020 | `T0_COMP` | 0 | 1 | 0 | 0 | game |
| Timers | 0x10000800 | `T1_COUNT` | 12 | 0 | 4 | 0 | `Sde*`, game |
| Timers | 0x10000810 | `T1_MODE` | 0 | 1 | 0 | 0 | game |
| Timers | 0x10001000 | `T2_COUNT` | 0 | 0 | 11 | 0 | kernel |
| Timers | 0x10001010 | `T2_MODE` | 0 | 0 | 9 | 0 | kernel |
| Timers | 0x10001810 | `T3_MODE` | 0 | 0 | 1 | 0 | kernel |
| IPU | 0x10002000 | `IPU_CMD` | 0 | 0 | 2 | 33 | CRI, IPU/MPEG |
| IPU | 0x10002010 | `IPU_CTRL` | 0 | 0 | 47 | 15 | CRI, IPU/MPEG |
| IPU | 0x10002020 | `IPU_BP` | 0 | 0 | 13 | 0 | CRI, IPU/MPEG |
| IPU | 0x10002030 | `IPU_TOP` | 0 | 0 | 8 | 0 | IPU/MPEG |
| GIF | 0x10003000 | `GIF_CTRL` | 0 | 1 | 0 | 2 | game, graphics |
| GIF | 0x10003020 | `GIF_STAT` | 0 | 0 | 1 | 0 | graphics |
| VIF0 | 0x10003810 | `VIF0_FBRST` | 0 | 0 | 0 | 1 | VU0 math |
| VIF0 | 0x10003820 | `VIF0_ERR` | 0 | 0 | 0 | 1 | VU0 math |
| VIF0 | 0x10003830 | `VIF0_MARK` | 0 | 0 | 0 | 1 | VU0 math |
| VIF1 | 0x10003C00 | `VIF1_STAT` | 6 | 2 | 7 | 2 | game, graphics |
| VIF1 | 0x10003C10 | `VIF1_FBRST` | 0 | 1 | 0 | 2 | game, graphics |
| VIF1 | 0x10003C20 | `VIF1_ERR` | 0 | 0 | 0 | 1 | graphics |
| FIFOs | 0x10004000 | `VIF0_FIFO` | 0 | 0 | 0 | 2 | VU0 math |
| FIFOs | 0x10005000 | `VIF1_FIFO` | 3 | 2 | 3 | 4 | game, graphics |
| FIFOs | 0x10007010 | `IPU_in_FIFO` | 0 | 0 | 0 | 10 | IPU/MPEG |
| DMA channels | 0x10009000 | `D1_CHCR` | 6 | 4 | 7 | 2 | game, graphics |
| DMA channels | 0x10009010 | `D1_MADR` | 0 | 2 | 0 | 2 | game, graphics |
| DMA channels | 0x10009020 | `D1_QWC` | 0 | 3 | 0 | 2 | game, graphics |
| DMA channels | 0x10009030 | `D1_TADR` | 0 | 1 | 0 | 0 | game |
| DMA channels | 0x1000A000 | `D2_CHCR` | 0 | 0 | 7 | 3 | graphics |
| DMA channels | 0x1000A010 | `D2_MADR` | 0 | 0 | 0 | 3 | graphics |
| DMA channels | 0x1000A020 | `D2_QWC` | 0 | 0 | 0 | 3 | graphics |
| DMA channels | 0x1000B000 | `D3_CHCR` | 0 | 0 | 6 | 12 | CRI, IPU/MPEG |
| DMA channels | 0x1000B010 | `D3_MADR` | 0 | 0 | 2 | 8 | CRI, IPU/MPEG |
| DMA channels | 0x1000B020 | `D3_QWC` | 0 | 0 | 7 | 12 | CRI, IPU/MPEG |
| DMA channels | 0x1000B400 | `D4_CHCR` | 0 | 0 | 6 | 12 | CRI, IPU/MPEG |
| DMA channels | 0x1000B410 | `D4_MADR` | 0 | 0 | 3 | 10 | CRI, IPU/MPEG |
| DMA channels | 0x1000B420 | `D4_QWC` | 0 | 0 | 6 | 13 | CRI, IPU/MPEG |
| DMA channels | 0x1000B430 | `D4_TADR` | 0 | 0 | 2 | 4 | CRI, IPU/MPEG |
| DMA channels | 0x1000C000 | `D5_CHCR` | 0 | 0 | 1 | 0 | SIF |
| DMA channels | 0x1000D000 | `D8_CHCR` | 0 | 1 | 1 | 1 | IPU/MPEG, game |
| DMA channels | 0x1000D010 | `D8_MADR` | 0 | 1 | 0 | 1 | IPU/MPEG, game |
| DMA channels | 0x1000D020 | `D8_QWC` | 0 | 1 | 1 | 1 | IPU/MPEG, game |
| DMA channels | 0x1000D080 | `D8_SADR` | 0 | 1 | 0 | 1 | IPU/MPEG, game |
| DMA channels | 0x1000D400 | `D9_CHCR` | 0 | 1 | 4 | 3 | IPU/MPEG, game |
| DMA channels | 0x1000D410 | `D9_MADR` | 0 | 1 | 0 | 1 | IPU/MPEG, game |
| DMA channels | 0x1000D420 | `D9_QWC` | 0 | 1 | 0 | 3 | IPU/MPEG, game |
| DMA channels | 0x1000D430 | `D9_TADR` | 0 | 0 | 0 | 1 | IPU/MPEG |
| DMA channels | 0x1000D480 | `D9_SADR` | 0 | 1 | 0 | 2 | IPU/MPEG, game |
| DMA controller | 0x1000E000 | `D_CTRL` | 0 | 0 | 4 | 2 | graphics |
| DMA controller | 0x1000E010 | `D_STAT` | 0 | 3 | 2 | 7 | IPU/MPEG, SIF, game, graphics |
| DMA controller | 0x1000E020 | `D_PCR` | 2 | 5 | 1 | 1 | game, graphics |
| DMA controller | 0x1000E030 | `D_SQWC` | 0 | 0 | 1 | 1 | graphics |
| DMA controller | 0x1000E040 | `D_RBSR` | 0 | 0 | 1 | 1 | graphics |
| DMA controller | 0x1000E050 | `D_RBOR` | 0 | 0 | 1 | 1 | graphics |
| Interrupt controller | 0x1000F000 | `I_STAT` | 0 | 0 | 2 | 4 | kernel |
| Serial port | 0x1000F130 | `SIO_ISR` | 0 | 0 | 1 | 0 | kernel |
| Serial port | 0x1000F180 | `SIO_TXFIFO` | 0 | 0 | 0 | 1 | kernel |
| Other EE registers | 0x1000F520 | `D_ENABLER` | 0 | 0 | 19 | 0 | CRI, IPU/MPEG, graphics |
| Other EE registers | 0x1000F590 | `D_ENABLEW` | 0 | 0 | 0 | 20 | CRI, IPU/MPEG, graphics |
| GS privileged registers | 0x12000000 | `PMODE` | 0 | 0 | 0 | 2 | graphics |
| GS privileged registers | 0x12000020 | `SMODE2` | 0 | 0 | 0 | 1 | graphics |
| GS privileged registers | 0x12000070 | `DISPFB1` | 0 | 0 | 0 | 1 | graphics |
| GS privileged registers | 0x12000080 | `DISPLAY1` | 0 | 0 | 0 | 1 | graphics |
| GS privileged registers | 0x12000090 | `DISPFB2` | 0 | 0 | 0 | 1 | graphics |
| GS privileged registers | 0x120000A0 | `DISPLAY2` | 0 | 0 | 0 | 1 | graphics |
| GS privileged registers | 0x120000C0 | `EXTDATA` | 0 | 0 | 0 | 1 | graphics |
| GS privileged registers | 0x120000E0 | `BGCOLOR` | 0 | 0 | 0 | 3 | CRI, graphics |
| GS privileged registers | 0x12001000 | `CSR` | 4 | 4 | 5 | 5 | game, graphics |
| GS privileged registers | 0x12001040 | `BUSDIR` | 0 | 3 | 0 | 3 | game, graphics |
| Scratchpad RAM | 0x70000000 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000008 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000010 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000018 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000020 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000028 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000030 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000038 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000040 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000048 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000050 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000058 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000060 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000068 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000070 |  | 0 | 1 | 0 | 0 | game |
| Scratchpad RAM | 0x70000078 |  | 0 | 1 | 0 | 0 | game |

Accesses found in the relocatable modules: 0.
<!-- end registers -->

## VU1 microprograms

The `.DVP.overlay` sections of the boot ELF.

<!-- begin microprograms -->
| Section | Bytes |
|---|---:|
| `.DVP.overlay..0x0.2186877155.18.0` | 2,048 |
| `.DVP.overlay..0x800.2186877155.398.1` | 112 |
| `.DVP.overlay..0x0.157544707.26.0` | 432 |
| `.DVP.overlay..0x0.157586691.13.0` | 40 |
| `.DVP.overlay..0x0.2520833123.13.0` | 872 |
| `.DVP.overlay..0x0.2986798851.13.0` | 1,328 |
| `.DVP.overlay..0x0.2419555027.13.0` | 2,048 |
| `.DVP.overlay..0x800.2419555027.475.1` | 2,048 |
| `.DVP.overlay..0x1000.2419555027.814.2` | 1,392 |
| `.DVP.overlay..0x0.544148659.13.0` | 1,544 |
| `.DVP.overlay..0x0.931678803.13.0` | 1,952 |
| `.DVP.overlay..0x0.544149667.13.0` | 1,800 |
| `.DVP.overlay..0x0.2419557955.13.0` | 1,176 |
| `.DVP.overlay..0x0.1678631603.13.0` | 944 |
| `.DVP.overlay..0x0.2186880819.11.0` | 1,280 |
| `.DVP.overlay..0x0.3377038467.13.0` | 2,048 |
| `.DVP.overlay..0x800.3377038467.459.1` | 2,048 |
| `.DVP.overlay..0x1000.3377038467.810.2` | 448 |
| `.DVP.overlay..0x0.1382128387.13.0` | 2,048 |
| `.DVP.overlay..0x800.1382128387.492.1` | 2,048 |
| `.DVP.overlay..0x1000.1382128387.827.2` | 1,040 |
| `.DVP.overlay..0x2000.1382130115.13.0` | 904 |
| `.DVP.overlay..0x0.2764262403.13.0` | 2,048 |
| `.DVP.overlay..0x800.2764262403.460.1` | 2,048 |
| `.DVP.overlay..0x1000.2764262403.798.2` | 672 |
| `.DVP.overlay..0x0.1233558851.13.0` | 2,048 |
| `.DVP.overlay..0x800.1233558851.463.1` | 2,048 |
| `.DVP.overlay..0x1000.1233558851.802.2` | 584 |
| `.DVP.overlay..0x0.691065347.13.0` | 2,048 |
| `.DVP.overlay..0x800.691065347.457.1` | 2,048 |
| `.DVP.overlay..0x1000.691065347.808.2` | 488 |
| `.DVP.overlay..0x0.1246507587.13.0` | 2,048 |
| `.DVP.overlay..0x800.1246507587.464.1` | 2,048 |
| `.DVP.overlay..0x1000.1246507587.815.2` | 504 |
| `.DVP.overlay..0x0.1233559683.13.0` | 2,048 |
| `.DVP.overlay..0x800.1233559683.461.1` | 2,048 |
| `.DVP.overlay..0x1000.1233559683.804.2` | 1,128 |
| `.DVP.overlay..0x0.691068099.13.0` | 848 |
| `.DVP.overlay..0x2000.1246512579.13.0` | 776 |

39 sections, 55,080 bytes.
<!-- end microprograms -->

## Relocatable modules

The game loads code from `_DATA.AFS` while running, in SN Systems' SNR2 format. Its class `cRelSys` manages the slots, and SN's loader links a module against the boot ELF's export table. The numbered modules appear to be one per room, `event.rel` holds event code, and `mcport.rel` holds the memory card menus and Sony's memory card library.

These functions load and unload modules:

<!-- begin loader -->
| Name | Address | Calls from the game |
|---|---:|---:|
| `cRelSys_loadSlot` | 0x002BE560 | 1 |
| `linkNoAlloc__7cRelSysPvPCcQ27cRelSys8eRelType` | 0x002BE890 | 1 |
| `unlinkNoFree__7cRelSysQ27cRelSys8eRelType` | 0x002BE8B0 | 2 |
| `snInitDllSystem` | 0x00394D58 | 1 |
| `snDllLoaded` | 0x00394DD8 | 2 |
<!-- end loader -->

All modules in the archive. The decompilation splits only `r207.rel`.

<!-- begin modules -->
| Module | Bytes | Symbols it defines | Symbols it imports | Platform calls to the boot ELF |
|---|---:|---:|---:|---:|
| `event.rel` | 80,431 | 270 | 122 | 0 |
| `mcport.rel` | 114,375 | 394 | 75 | 1 |
| `r000.rel` | 27,660 | 39 | 89 | 0 |
| `r001.rel` | 15,961 | 14 | 62 | 0 |
| `r002.rel` | 3,201 | 17 | 11 | 0 |
| `r003.rel` | 5,005 | 21 | 17 | 0 |
| `r004.rel` | 3,201 | 17 | 11 | 0 |
| `r005.rel` | 5,318 | 14 | 17 | 0 |
| `r006.rel` | 10,031 | 14 | 35 | 0 |
| `r007.rel` | 6,264 | 11 | 33 | 0 |
| `r008.rel` | 3,201 | 17 | 11 | 0 |
| `r020.rel` | 24,129 | 30 | 51 | 0 |
| `r021.rel` | 20,161 | 39 | 59 | 0 |
| `r022.rel` | 22,971 | 63 | 54 | 0 |
| `r023.rel` | 3,466 | 12 | 18 | 0 |
| `r040.rel` | 22,700 | 30 | 77 | 0 |
| `r043.rel` | 2,544 | 11 | 10 | 0 |
| `r04e.rel` | 2,621 | 12 | 15 | 0 |
| `r04f.rel` | 4,069 | 13 | 29 | 0 |
| `r100.rel` | 25,663 | 18 | 80 | 0 |
| `r101.rel` | 14,284 | 14 | 52 | 0 |
| `r102.rel` | 23,217 | 15 | 86 | 0 |
| `r103.rel` | 11,708 | 14 | 52 | 0 |
| `r104.rel` | 5,296 | 12 | 32 | 0 |
| `r105.rel` | 12,628 | 19 | 71 | 0 |
| `r110.rel` | 3,249 | 17 | 11 | 0 |
| `r200.rel` | 12,749 | 14 | 51 | 0 |
| `r201.rel` | 20,464 | 14 | 62 | 0 |
| `r202.rel` | 4,031 | 12 | 24 | 0 |
| `r203.rel` | 6,179 | 16 | 32 | 0 |
| `r204.rel` | 14,783 | 14 | 58 | 0 |
| `r205.rel` | 11,527 | 17 | 64 | 0 |
| `r206.rel` | 12,632 | 15 | 44 | 0 |
| `r207.rel` | 1,720 | 11 | 3 | 0 |
| `r300.rel` | 14,394 | 15 | 59 | 0 |
| `r301.rel` | 34,978 | 50 | 119 | 2 |
| `r302.rel` | 8,094 | 14 | 44 | 0 |
| `r303.rel` | 6,220 | 11 | 46 | 0 |
| `r304.rel` | 14,549 | 14 | 63 | 0 |
| `r305.rel` | 9,226 | 24 | 33 | 2 |
| `r400.rel` | 3,512 | 16 | 16 | 0 |
| `r401.rel` | 3,978 | 12 | 28 | 0 |
| `r402.rel` | 6,072 | 18 | 29 | 0 |
| `r403.rel` | 4,966 | 12 | 30 | 0 |
| `r404.rel` | 12,876 | 14 | 40 | 0 |
| `r405.rel` | 11,260 | 25 | 47 | 0 |
| `r406.rel` | 5,720 | 15 | 30 | 0 |
| `r407.rel` | 4,544 | 16 | 18 | 0 |
| `r408.rel` | 9,231 | 17 | 55 | 0 |
| `r409.rel` | 22,295 | 32 | 69 | 0 |
| `r500.rel` | 6,906 | 18 | 36 | 0 |
| `r501.rel` | 46,147 | 103 | 112 | 1 |
| `r502.rel` | 1,720 | 11 | 3 | 0 |
| `r503.rel` | 8,223 | 20 | 44 | 0 |
| `r504.rel` | 4,288 | 16 | 27 | 0 |
| `r505.rel` | 18,484 | 50 | 50 | 0 |
| `r506.rel` | 7,399 | 17 | 41 | 0 |
| `r507.rel` | 10,050 | 24 | 32 | 0 |
| `r508.rel` | 4,192 | 19 | 19 | 0 |
| `r509.rel` | 4,870 | 18 | 22 | 0 |
| `r600.rel` | 20,320 | 26 | 89 | 0 |
| `r601.rel` | 20,385 | 27 | 86 | 0 |
| `r602.rel` | 7,604 | 26 | 44 | 0 |
| `r603.rel` | 10,067 | 26 | 61 | 0 |
| `r604.rel` | 18,255 | 26 | 75 | 0 |
| `r605.rel` | 8,944 | 26 | 52 | 0 |
| `r606.rel` | 13,169 | 26 | 68 | 0 |
| `r607.rel` | 17,947 | 27 | 79 | 1 |
| `r608.rel` | 16,397 | 26 | 78 | 0 |
| `r700.rel` | 22,292 | 15 | 68 | 0 |
| `r701.rel` | 12,570 | 15 | 47 | 0 |
| `r702.rel` | 8,962 | 12 | 41 | 0 |
| `r703.rel` | 3,803 | 11 | 20 | 0 |
| `r704.rel` | 4,727 | 11 | 31 | 0 |
| `r800.rel` | 6,089 | 16 | 31 | 0 |
| `r801.rel` | 4,762 | 13 | 33 | 0 |
| `r802.rel` | 12,868 | 19 | 40 | 0 |
| `r803.rel` | 5,631 | 13 | 41 | 0 |
| `r804.rel` | 4,827 | 13 | 36 | 0 |
| `r805.rel` | 5,175 | 13 | 37 | 0 |
| `r806.rel` | 5,814 | 13 | 40 | 0 |

81 modules, 1,072,241 bytes.
<!-- end modules -->
