//
//  core.c
//  emex64e_shared_aarch64
//
//  Created by Catelyn on 26.12.26.
//

#include <stdlib.h>
#if defined(__APPLE__)
#include <CoreFoundation/CFRunLoop.h>
#include <pthread/qos.h>
#endif /* __APPLE__ */
#include "core.h"
#include "opcode.h"
#include "bitbolt.h"
#include "ncall.h"

const emex64_opfunc_entry_t kE64OpfuncTable[] = {
    /* core operations */
    [kE64OpcodeHLT] = { .func = e64hlt, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeNOP] = { .func = e64nop, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 15 },

    /* data operations */
    [kE64OpcodeMOV] = { .func = e64mov, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeMOVZ] = { .func = e64movz, .minargs = 2, .maxargs = 2, .argmask = 0b11000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSWP] = { .func = e64swp, .minargs = 2, .maxargs = 2, .argmask = 0b11000000000000000000000000000000, .isa = 15 },
    [kE64OpcodePUSH] = { .func = e64push, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodePOP] = { .func = e64pop, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b11111111111111111111111111111111, .isa = 15 },
    [kE64OpcodeLDB] = { .func = e64ldb, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeLDW] = { .func = e64ldw, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeLDD] = { .func = e64ldd, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeLDQ] = { .func = e64ldq, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSTB] = { .func = e64stb, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSTW] = { .func = e64std, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSTD] = { .func = e64stw, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSTQ] = { .func = e64stq, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },

    /* arithmetic operations */
    [kE64OpcodeADD] = { .func = e64add, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSUB] = { .func = e64sub, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeMUL] = { .func = e64mul, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeDIV] = { .func = e64div, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeIDIV] = { .func = e64idiv, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeMOD] = { .func = e64mod, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeNOT] = { .func = e64not, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b11111111111111111111111111111111, .isa = 15 },
    [kE64OpcodeNEG] = { .func = e64neg, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b11111111111111111111111111111111, .isa = 15 },
    [kE64OpcodeAND] = { .func = e64and, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeOR] = { .func = e64or, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeXOR] = { .func = e64xor, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSHR] = { .func = e64shr, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSHL] = { .func = e64shl, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeSAR] = { .func = e64sar, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeROR] = { .func = e64ror, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeROL] = { .func = e64rol, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodePDEP] = { .func = e64pdep, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodePEXT] = { .func = e64pext, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBSWAPW] = { .func = e64bswapw, .minargs = 1, .maxargs = 1, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBSWAPD] = { .func = e64bswapd, .minargs = 1, .maxargs = 1, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBSWAPQ] = { .func = e64bswapq, .minargs = 1, .maxargs = 1, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeINC] = { .func = e64inc, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b11111111111111111111111111111111, .isa = 15 },
    [kE64OpcodeDEC] = { .func = e64dec, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b11111111111111111111111111111111, .isa = 15 },

    /* control flow operations */
    [kE64OpcodeB] = { .func = e64b, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeCMP] = { .func = e64cmp, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBE] = { .func = e64be, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBNE] = { .func = e64bne, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBLT] = { .func = e64blt, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBGT] = { .func = e64bgt, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBLE] = { .func = e64ble, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBGE] = { .func = e64bge, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBZ] = { .func = e64bz, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBNZ] = { .func = e64bnz, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBLW] = { .func = e64blw, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeWRET] = { .func = e64wret, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeIRET] = { .func = e64iret, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBL] = { .func = e64bl, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeRET] = { .func = e64ret, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 15 },

    /* data operations v2 */
    [kE64OpcodeCLR] = { .func = e64clr, .minargs = 1, .maxargs = EMEX64_MAX_ARGS, .argmask = 0b11111111111111111111111111111111, .isa = 15 },
    [kE64OpcodeCMOV] = { .func = e64cmov, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeCMOVB] = { .func = e64cmovb, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeCLAR] = { .func = e64clar, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 15 },

    /* control flow operations v2 */
    [kE64OpcodeBBZ] = { .func = e64bbz, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },
    [kE64OpcodeBBNZ] = { .func = e64bbnz, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 15 },

    /* ISA v16 (data operations v3) */
    [kE64OpcodeRDRND] = { .func = e64rdrnd, .minargs = 1, .maxargs = 1, .argmask = 0b10000000000000000000000000000000, .isa = 16 },
    [kE64OpcodeMOVM] = { .func = e64movm, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 16 },
    [kE64OpcodeCPYM] = { .func = e64cpym, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 16 },
    [kE64OpcodeSETM] = { .func = e64setm, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 16 },

    /* ISA v16 (control flow operations v3) */
    [kE64OpcodeSVC] = { .func = e64svc, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 16 },

    /* ISA v17 (trap model and atomics) */
    [kE64OpcodeERET] = { .func = e64eret, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 17 },
    [kE64OpcodeCSWP] = { .func = e64cswp, .minargs = 2, .maxargs = 2, .argmask = 0b01000000000000000000000000000000, .isa = 17 },
    [kE64OpcodeXCHG] = { .func = e64xchg, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 17 },
    [kE64OpcodeCAS] = { .func = e64cas, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 17 },

    /* ISA v18 (floating point unit) */
    [kE64OpcodeFADD] = { .func = e64fadd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFSUB] = { .func = e64fsub, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMUL] = { .func = e64fmul, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFDIV] = { .func = e64fdiv, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMIN] = { .func = e64fmin, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMAX] = { .func = e64fmax, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFSQRT] = { .func = e64fsqrt, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMADD] = { .func = e64fmadd, .minargs = 4, .maxargs = 4, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFNEG] = { .func = e64fneg, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFABS] = { .func = e64fabs, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCMP] = { .func = e64fcmp, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFADDS] = { .func = e64fadds, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFSUBS] = { .func = e64fsubs, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMULS] = { .func = e64fmuls, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFDIVS] = { .func = e64fdivs, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMINS] = { .func = e64fmins, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMAXS] = { .func = e64fmaxs, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFSQRTS] = { .func = e64fsqrts, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFMADDS] = { .func = e64fmadds, .minargs = 4, .maxargs = 4, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFNEGS] = { .func = e64fnegs, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFABSS] = { .func = e64fabbs, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCMPS] = { .func = e64fcmps, .minargs = 2, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTDS] = { .func = e64fcvtds, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTSD] = { .func = e64fcvtsd, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTDI] = { .func = e64fcvtdi, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTDU] = { .func = e64fcvtdu, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTID] = { .func = e64fcvtid, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTUD] = { .func = e64fcvtud, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTSI] = { .func = e64fcvtsi, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTSU] = { .func = e64fcvtsu, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTIS] = { .func = e64fcvtis, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },
    [kE64OpcodeFCVTUS] = { .func = e64fcvtus, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 18 },

    /* ISA v19 (efficiency additions) */
    [kE64OpcodeSEXT] = { .func = e64sext, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeCBLT] = { .func = e64cblt, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeCLZ] = { .func = e64clz, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeCTZ] = { .func = e64ctz, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodePOPCNT] = { .func = e64popcnt, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeMULH] = { .func = e64mulh, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeUMULH] = { .func = e64umulh, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeADC] = { .func = e64adc, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeSBB] = { .func = e64sbb, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 19 },

    /* ISA v19 (PAC extension) */
    [kE64OpcodePACIA] = { .func = e64pacia, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeAUTIA] = { .func = e64autia, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodePACDA] = { .func = e64pacda, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeAUTDA] = { .func = e64autda, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeXPAC] = { .func = e64xpac, .minargs = 1, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 19 },
    [kE64OpcodePACRET] = { .func = e64pacret, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 19 },
    [kE64OpcodeRETA] = { .func = e64reta, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 19 },

    /* ISA v20 (performance update) */
    [kE64OpcodeRDTIME] = { .func = e64rdtime, .minargs = 1, .maxargs = 1, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeWFE] = { .func = e64wfe, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeSEV] = { .func = e64sev, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodePAUSE] = { .func = e64pause, .minargs = 0, .maxargs = 0, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeCBEQ] = { .func = e64cbeq, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeCBNE] = { .func = e64cbne, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeCBGE] = { .func = e64cbge, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeCBLTU] = { .func = e64cbltu, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeCBGEU] = { .func = e64cbgeu, .minargs = 3, .maxargs = 3, .argmask = 0b00000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDSB] = { .func = e64ldsb, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDSW] = { .func = e64ldsw, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDSD] = { .func = e64ldsd, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDADD] = { .func = e64ldadd, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDAND] = { .func = e64ldand, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDOR] = { .func = e64ldor, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDXOR] = { .func = e64ldxor, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeSWPADD] = { .func = e64ldswpadd, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDADDD] = { .func = e64ldaddd, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDANDD] = { .func = e64ldandd, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDORD] = { .func = e64ldord, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeLDXORD] = { .func = e64ldxord, .minargs = 3, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeSWPADDD] = { .func = e64ldswpaddd, .minargs = 2, .maxargs = 2, .argmask = 0b10000000000000000000000000000000, .isa = 20 },
    [kE64OpcodeTLBI] = { .func = e64tlbi, .minargs = 0, .maxargs = 2, .argmask = 0b00000000000000000000000000000000, .isa = 20 },

    /* ISA v21 (32bit arithmetic update) */
    [kE64OpcodeADDD] = { .func = e64addd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeIADDD] = { .func = e64iaddd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeSUBD] = { .func = e64subd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeISUBD] = { .func = e64isubd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeMULD] = { .func = e64muld, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeIMULD] = { .func = e64imuld, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeSHLD] = { .func = e64shld, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeISHLD] = { .func = e64ishld, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeSHRD] = { .func = e64shrd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeSARD] = { .func = e64sard, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeDIVD] = { .func = e64divd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeIDIVD] = { .func = e64idivd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },
    [kE64OpcodeMODD] = { .func = e64modd, .minargs = 2, .maxargs = 3, .argmask = 0b10000000000000000000000000000000, .isa = 21 },

    /* ISA v22 (calls that carry their arguments) */
    [kE64OpcodeBLA] = { .func = e64bla, .minargs = 1, .maxargs = 1 + EMEX64_CALL_ARGS, .argmask = 0b00000000000000000000000000000000, .isa = 22 },

    /* ISA v23 (debugging update) */
    [kE64OpcodeBRK] = { .func = e64brk, .minargs = 1, .maxargs = 1, .argmask = 0b00000000000000000000000000000000, .isa = 23 },

    /* ISA v25 (crypto update) */
    [kE64OpcodeKECCAKF1600] = { .func = e64keccakf1600, .minargs = 1, .maxargs = 1, .argmask = 0b10000000000000000000000000000000, .isa = 25 },
};

static const uint8_t kImmBits[] = {
    [kE64ParameterCodingImm4] = 4,
    [kE64ParameterCodingImm8] = 8,
    [kE64ParameterCodingImm16] = 16,
    [kE64ParameterCodingImm32] = 32,
    [kE64ParameterCodingImm64] = 64,
    [kE64ParameterCodingAddr64] = 64,
};

static __attribute__((noinline)) void __e64core_dexecute(e64core_t core,
                                                         uint64_t pc)
{
    static const uint64_t avail = EMEX64_MAX_ILEN;
    const uint64_t first = EMEX64_PAGE_SIZE - (pc & EMEX64_PAGE_MASK);
    
    /* fetch! */
    memcpy(core->op.inscache, (void*)pc, EMEX64_MAX_ILEN);
    
    /* decode! */
    bitbolt_t bb = { core->op.inscache, 0, 0, 0 };
    
    E64Opcode opcode = (uint8_t)bb_read(&bb, 8);
    if(opcode > kE64OpcodeMAX)
    {
        /* bad instruction */
        __builtin_trap();
    }
    
    core->op.opcode = opcode;
    core->op.opce = &kE64OpfuncTable[opcode];
    core->op.param = core->op.param_store;
    core->op.param_coding = core->op.coding_store;
    
    uint8_t maxarg = core->op.opce->maxargs;
    uint8_t i = 0;
    bool offsetMode = false;
    bool offsetAdd = false;
    uint8_t offsetI = 0;
    for(; i < maxarg; i++)
    {
        E64ParameterCoding coding = (uint8_t)bb_read(&bb, 4);
        core->op.param_coding[i] = coding;
        switch(coding)
        {
            case kE64ParameterCodingEnd:
                /* a the weekend reference lol */
                goto escape_from_la;
            case kE64ParameterCodingReg:
                core->op.param[i] = &(core->rl[(uint8_t)bb_read(&bb, 4)]);
                break;
            case kE64ParameterCodingRegExtended:
                core->op.param[i] = &(core->erl[(uint8_t)bb_read(&bb, 4)]);
                break;
            case kE64ParameterCodingRegFloat:
                core->op.param[i] = &(core->frl[(uint8_t)bb_read(&bb, 4)].u64);
                break;
            case kE64ParameterCodingAddr64:
                bb_align(&bb);
                [[fallthrough]];
            case kE64ParameterCodingImm4:
            case kE64ParameterCodingImm8:
            case kE64ParameterCodingImm16:
            case kE64ParameterCodingImm32:
            case kE64ParameterCodingImm64:
                core->op.immcache[i] = bb_read(&bb, kImmBits[coding]);
                core->op.param[i] = &(core->op.immcache[i]);
                break;
            case kE64ParameterCodingRegImmInc:
                core->op.immcache[i] = core->rl[(uint8_t)bb_read(&bb, 4)]++;
                core->op.param[i] = &(core->op.immcache[i]);
                break;
            case kE64ParameterCodingRegImmDec:
                core->op.immcache[i] = core->rl[(uint8_t)bb_read(&bb, 4)]--;
                core->op.param[i] = &(core->op.immcache[i]);
                break;
            case kE64ParameterCodingOffsetAdd:
            case kE64ParameterCodingOffsetSub:
                if(offsetMode)
                {
                    /* bad instruction */
                    __builtin_trap();
                }
                offsetMode = true;
                offsetAdd = (coding == kE64ParameterCodingOffsetAdd);
                maxarg += 3;
                offsetI = 2;
                goto skip_after_offsetmode_branch;
            default:
                /* bad instruction */
                __builtin_trap();
        }
        
        if(offsetMode)
        {
            if(--offsetI <= 0)
            {
                /* forcing operand to be offsetted to be a intermediate and giving it the offset */
                core->op.immcache[i - 2] = *core->op.param[i - 1];
                if(offsetAdd)
                {
                    core->op.immcache[i - 2] += *core->op.param[i];
                }
                else
                {
                    core->op.immcache[i - 2] -= *core->op.param[i];
                }
                core->op.param[i - 2] = &(core->op.immcache[i - 2]);    /* overriding the operand with the offsetted one */
                
                /* offsets aren't counted as operands */
                i -= 2;
                maxarg -= 3;
                offsetMode = false;
            }
        }
        
    skip_after_offsetmode_branch:
    }
    
escape_from_la:
    
    /* offsetting mode shall not be enabled now */
    if(offsetMode)
    {
        /* bad instruction */
        __builtin_trap();
    }
    
    /*
     * now we know all about this instruction, the
     * lenght and the amount of parameters, this is
     * very very very good.
     *
     * we had sex in the studio~~ nobody's watching~~   (the weekend escape from la reference xD)
     */
    core->op.param_cnt = i;
    core->op.ilen = (uint32_t)((bb.pos + 7u) >> 3);
    
    if(core->op.ilen > avail)
    {
        /* faulting is bad */
        __builtin_trap();
    }
    
    if(i < core->op.opce->minargs)
    {
        /* bad instruction */
        __builtin_trap();
    }
    
    /* execution */
    core->op.opce->func(core);
    core->rl[kE64RegisterPC] += core->op.ilen;
}

static void e64core_native_dispatch(e64core_t core)
{
    e64_native_frame_t frame = {0};
    frame.target = core->rl[kE64RegisterPC] & E64_ADDRESS_MASK;
    for(unsigned int i = 0; i < 8; i++)
    {
        frame.x[i] = core->rl[kE64RegisterR0 + i];
    }
    uint64_t fp = core->rl[kE64RegisterFP];
    uint64_t caller_fp = *(uint64_t *)(fp + 8);
    uint64_t caller_sp = fp + 16;
    if(!caller_fp || caller_fp < caller_sp)
    {
        abort();
    }
    size_t stack_bytes = caller_fp - caller_sp;
    if(stack_bytes > EMEX64_PAGE_SIZE * 4)
    {
        abort();
    }
    size_t stack_size = (stack_bytes + 15) & ~(size_t)15;
    void *stack_args = NULL;
    if(stack_size)
    {
        stack_args = calloc(1, stack_size);
        if (!stack_args)
        {
            abort();
        }
        memcpy(stack_args, (const void *)(uintptr_t)(caller_sp + 8), stack_bytes);
    }
    frame.stack_data = stack_args;
    frame.stack_size = stack_size;
    e64_native_call(&frame);
    free(stack_args);
    core->rl[kE64RegisterRR] = frame.x[0];
    e64ret(core);
}

static inline void __e64core_execute_instruction_at_pc(e64core_t core)
{
    uint64_t pc = core->rl[kE64RegisterPC];
    if((pc & E64_NATIVE_MASK) == E64_NATIVE_ARM64)
    {
        e64core_native_dispatch(core);
        return;
    }
    __e64core_dexecute(core, pc);
}

static e64core_t __e64core_create(void)
{
    return calloc(1, sizeof(struct e64core));
}

static uintptr_t __e64_stack_create(size_t size,
                                    uintptr_t *stack_allocation_ptr)
{
    if(stack_allocation_ptr == NULL)
    {
        return 0x0;
    }

    void *stack = NULL;
    if(posix_memalign(&stack, EMEX64_PAGE_SIZE, size) != 0)
    {
        return 0x0;
    }

    *stack_allocation_ptr = (uintptr_t)stack;
    return (uintptr_t)(((uintptr_t)stack + (uintptr_t)size) - 8);
}

static void __e64_stack_destroy(uintptr_t stack_allocation_ptr)
{
    if(stack_allocation_ptr == 0x0)
    {
        return;
    }
    free((void*)stack_allocation_ptr);
}

#include <stdio.h>

uint64_t e64_fn_call(uintptr_t fn,
                     uint64_t args[8])
{
    /* creating core */
    e64core_t core = __e64core_create();
    if(core == NULL)
    {
        return (uint64_t)(int)-1;
    }
    
    /* bootstrapping core */
    uintptr_t sp_alloc_ptr = 0x0;
    core->rl[kE64RegisterSP] = __e64_stack_create(EMEX64_PAGE_SIZE * 4, &sp_alloc_ptr);
    core->rl[kE64RegisterFP] = E64_NATIVE_ARM64;    /* marker */
    
    if(sp_alloc_ptr == 0x0)
    {
        free(core);
        return 0x0;
    }
    
#if defined(__APPLE__)
    /* for safety */
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif /* __APPLE__ */
    
    /* emulated call to the function */
    __e64push(core, core->rl[kE64RegisterPC] + core->op.ilen);
    __e64push(core, core->rl[kE64RegisterFP]);
    core->rl[kE64RegisterFP] = core->rl[kE64RegisterSP];
    core->op.ilen = 0;
    core->rl[kE64RegisterPC] = fn;
    
    /* executing function */
    while(core->rl[kE64RegisterFP] != E64_NATIVE_ARM64)
    {
        __e64core_execute_instruction_at_pc(core);
    }

    uint64_t ret = core->rl[kE64RegisterRR];
    
    /* unstrapping core */
    __e64_stack_destroy(sp_alloc_ptr);
    
    /* destroy core */
    free(core);
    
    return (int)ret;
}
