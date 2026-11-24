// RomCloud Native : opérations appelées par le code machine traduit (recompiler/src/native.rs), pour ce
// qui serait long à écrire instruction par instruction : SSE sur 128 bits, conversions et fonctions
// mathématiques du x87, divisions. Elles reprennent les fonctions en ligne de rcn.h, utilisées par le
// générateur C, pour que les deux traductions se comportent de la même façon.
#include <math.h>
#include <stdlib.h>

#include "rcn_internal.h"

#define LOAD128(name, src)   \
    RcnXmm name;             \
    memcpy(&name, src, 16)

// --- SSE : dst = op(dst, src), dst = op(src), décalages, masques, mélanges ---

#define OP_BIN(n)                                           \
    void rcn_op_##n(RcnXmm *d, const void *s) {             \
        LOAD128(b, s);                                      \
        *d = rcn_##n(*d, b);                                \
    }
#define OP_UN(n)                                            \
    void rcn_op_##n(RcnXmm *d, const void *s) {             \
        LOAD128(a, s);                                      \
        *d = rcn_##n(a);                                    \
    }
// La source n'occupe que 64 bits.
#define OP_LOW(n)                                           \
    void rcn_op_##n(RcnXmm *d, const void *s) {             \
        u64 q;                                              \
        memcpy(&q, s, 8);                                   \
        *d = rcn_##n(rcn_xmm_q(q));                         \
    }
#define OP_SHIFT(n) \
    void rcn_op_##n(RcnXmm *d, u64 count) { *d = rcn_##n(*d, count); }
#define OP_MASK(n) \
    u32 rcn_op_##n(const RcnXmm *s) { return rcn_##n(*s); }
#define OP_IMM1(n)                                          \
    void rcn_op_##n(RcnXmm *d, const void *s, int imm) {    \
        LOAD128(a, s);                                      \
        *d = rcn_##n(a, imm);                               \
    }
#define OP_IMM2(n)                                          \
    void rcn_op_##n(RcnXmm *d, const void *s, int imm) {    \
        LOAD128(b, s);                                      \
        *d = rcn_##n(*d, b, imm);                           \
    }

OP_BIN(addps) OP_BIN(subps) OP_BIN(mulps) OP_BIN(divps) OP_BIN(minps) OP_BIN(maxps)
OP_BIN(addpd) OP_BIN(subpd) OP_BIN(mulpd) OP_BIN(divpd) OP_BIN(minpd) OP_BIN(maxpd)
OP_BIN(andps) OP_BIN(andpd) OP_BIN(pand) OP_BIN(orps) OP_BIN(orpd) OP_BIN(por) OP_BIN(xorps) OP_BIN(xorpd) OP_BIN(pxor)
OP_BIN(andnps) OP_BIN(andnpd) OP_BIN(pandn)
OP_BIN(paddb) OP_BIN(paddw) OP_BIN(paddd) OP_BIN(paddq) OP_BIN(psubb) OP_BIN(psubw) OP_BIN(psubd) OP_BIN(psubq)
OP_BIN(pcmpeqb) OP_BIN(pcmpeqw) OP_BIN(pcmpeqd) OP_BIN(pcmpgtb) OP_BIN(pcmpgtw) OP_BIN(pcmpgtd)
OP_BIN(pmullw) OP_BIN(pmulld) OP_BIN(pmuludq)
OP_BIN(punpcklbw) OP_BIN(punpcklwd) OP_BIN(punpckldq) OP_BIN(punpcklqdq)
OP_BIN(punpckhbw) OP_BIN(punpckhwd) OP_BIN(punpckhdq) OP_BIN(punpckhqdq)
OP_BIN(unpcklps) OP_BIN(unpckhps) OP_BIN(unpcklpd) OP_BIN(unpckhpd)
OP_BIN(pminub) OP_BIN(pmaxub) OP_BIN(pminsw) OP_BIN(pmaxsw)
OP_BIN(packuswb) OP_BIN(packsswb) OP_BIN(packssdw) OP_BIN(movlhps) OP_BIN(movhlps)
OP_BIN(paddusb) OP_BIN(psubusb) OP_BIN(pavgb) OP_BIN(pmaddwd) OP_BIN(haddps)
OP_BIN(addsubps) OP_BIN(addsubpd) OP_BIN(hsubps) OP_BIN(haddpd) OP_BIN(hsubpd) OP_BIN(pmaddubsw) OP_BIN(pshufb)
OP_BIN(phaddw) OP_BIN(phaddd) OP_BIN(phaddsw) OP_BIN(phsubw) OP_BIN(phsubd) OP_BIN(phsubsw) OP_BIN(pmulhrsw)
OP_BIN(psignb) OP_BIN(psignw) OP_BIN(psignd) OP_UN(pabsb) OP_UN(pabsw) OP_UN(pabsd) OP_IMM2(palignr)
OP_UN(sqrtps) OP_UN(sqrtpd) OP_UN(cvtdq2ps) OP_UN(cvtps2dq) OP_UN(cvttps2dq) OP_UN(cvtpd2ps) OP_UN(cvttpd2dq) OP_UN(cvtpd2dq) OP_UN(rsqrtps) OP_BIN(paddsb) OP_BIN(psubsb) OP_BIN(paddsw) OP_BIN(psubsw) OP_BIN(paddusw) OP_BIN(psubusw) OP_BIN(pmulhw) OP_BIN(pmulhuw) OP_BIN(pavgw) OP_BIN(psadbw) OP_UN(movsldup) OP_UN(movshdup) OP_UN(rcpps)
OP_LOW(cvtdq2pd) OP_LOW(cvtps2pd) OP_LOW(movddup)
OP_SHIFT(psllw) OP_SHIFT(pslld) OP_SHIFT(psllq) OP_SHIFT(psrlw) OP_SHIFT(psrld) OP_SHIFT(psrlq)
OP_SHIFT(psraw) OP_SHIFT(psrad) OP_SHIFT(pslldq) OP_SHIFT(psrldq)
OP_MASK(movmskps) OP_MASK(movmskpd) OP_MASK(pmovmskb)
OP_IMM1(pshufd) OP_IMM1(pshuflw) OP_IMM1(pshufhw)
OP_IMM2(shufps) OP_IMM2(shufpd) OP_IMM2(cmpps) OP_IMM2(cmppd)
// SSE4.1 : celles que le traducteur ne fait pas en ligne. blendv* : masque dans xmm0.
OP_BIN(pmuldq) OP_IMM2(dpps) OP_IMM2(dppd) OP_UN(phminposuw)
#define OP_BLENDV(n)                                                    void rcn_op_##n(RcnXmm *d, const void *s, const RcnXmm *m) {            LOAD128(b, s);                                                      *d = rcn_##n(*d, b, *m);                                        }
OP_BLENDV(blendvps) OP_BLENDV(blendvpd) OP_BLENDV(pblendvb)
// SSE4.2 : pcmp[ei]str[im] (rcn.h) ; lit rax / rdx, écrit ecx ou xmm0 et les drapeaux.
void rcn_op_pcmpstr(RcnCtx *ctx, const RcnXmm *a, const void *s, u32 info) {
    LOAD128(b, s);
    rcn_pcmpstr(ctx, *a, b, info);
}

// --- MMX : registres de 64 bits, opérations de SSE2 faites sur la moitié basse ---
// Rang de l'opération : celui de MMX_BINARY / MMX_SHIFT dans le traducteur (native.rs), même ordre.
typedef RcnXmm (*MmxOp)(RcnXmm, RcnXmm);
static const MmxOp mmx_ops[] = {
    rcn_paddb, rcn_paddw, rcn_paddd, rcn_paddq, rcn_psubb, rcn_psubw, rcn_psubd, rcn_psubq,
    rcn_paddsb, rcn_paddsw, rcn_paddusb, rcn_paddusw, rcn_psubsb, rcn_psubsw, rcn_psubusb, rcn_psubusw,
    rcn_pmullw, rcn_pmulhw, rcn_pmulhuw, rcn_pmaddwd, rcn_pmuludq,
    rcn_pand, rcn_pandn, rcn_por, rcn_pxor,
    rcn_pcmpeqb, rcn_pcmpeqw, rcn_pcmpeqd, rcn_pcmpgtb, rcn_pcmpgtw, rcn_pcmpgtd,
    rcn_punpcklbw, rcn_punpcklwd, rcn_punpckldq, rcn_punpcklbw, rcn_punpcklwd, rcn_punpckldq,
    rcn_packsswb, rcn_packssdw, rcn_packuswb,
    rcn_pminub, rcn_pmaxub, rcn_pminsw, rcn_pmaxsw, rcn_pavgb, rcn_pavgw, rcn_psadbw,
    // SSSE3 sur registres MMX
    rcn_pmaddubsw, rcn_pshufb, rcn_pmulhrsw, rcn_psignb, rcn_psignw, rcn_psignd, rcn_phaddw, rcn_phaddd, rcn_phsubw, rcn_phsubd,
};
enum { MMX_UNPACK_HIGH = 34, MMX_PACK = 37, MMX_PSHUFB = 48, MMX_HADD = 53, MMX_COUNT = sizeof mmx_ops / sizeof mmx_ops[0] };
void rcn_op_mmx(u64 *d, const void *s, u32 op) {
    RcnXmm a = {{0}}, b = {{0}}, r;
    memcpy(&a.q[0], d, 8);
    memcpy(&b.q[0], s, 8);
    if (op >= MMX_COUNT) return;
    // punpckh* de MMX : moitiés hautes (32 bits) entrelacées = punpckl* des moitiés hautes descendues.
    if (op >= MMX_UNPACK_HIGH && op < MMX_PACK) a.q[0] >>= 32, b.q[0] >>= 32;
    // pshufb de MMX : indices de 3 bits (bit 7 : octet nul).
    if (op == MMX_PSHUFB) b.q[0] &= 0x8787878787878787ull;
    r = mmx_ops[op](a, b);
    u64 out = r.q[0];
    // pack*, phadd*, phsub* : la moitié tirée de la seconde source est en tête de la moitié haute.
    if ((op >= MMX_PACK && op < MMX_PACK + 3) || op >= MMX_HADD) out = (u64)r.d[0] | (u64)r.d[2] << 32;
    memcpy(d, &out, 8);
}
typedef RcnXmm (*MmxShift)(RcnXmm, u64);
static const MmxShift mmx_shifts[] = {rcn_psllw, rcn_pslld, rcn_psllq, rcn_psrlw, rcn_psrld, rcn_psrlq, rcn_psraw, rcn_psrad};
void rcn_op_mmx_shift(u64 *d, u64 count, u32 op) {
    if (op >= sizeof mmx_shifts / sizeof mmx_shifts[0]) return;
    RcnXmm a = {{0}};
    memcpy(&a.q[0], d, 8);
    RcnXmm r = mmx_shifts[op](a, count);
    memcpy(d, &r.q[0], 8);
}

// Conversion flottant → entier de cvt(t)ss2si / cvt(t)sd2si (la valeur d'un float est exacte en double).
i64 rcn_op_cvt(double v, u32 bits, u32 truncate) {
    if (bits == 64) return truncate ? rcn_cvtt_f64_i64(v) : rcn_cvt_f64_i64(v);
    return (u32)(truncate ? rcn_cvtt_f64_i32(v) : rcn_cvt_f64_i32(v));
}
u32 rcn_op_fcmp(double a, double b, int pred) { return (u32)rcn_cmp_f64(a, b, pred); }

// --- Divisions : rdx:rax / b (ou dx:ax, ah:al) ---

void rcn_op_div(RcnCtx *ctx, u64 b, u32 bits, u32 is_signed, u64 rva) {
    switch (bits) {
    case 64:
        if (is_signed) rcn_idiv64(ctx, b, rva);
        else rcn_div64(ctx, b, rva);
        return;
    case 32:
        if (is_signed) rcn_idiv32(ctx, (u32)b, rva);
        else rcn_div32(ctx, (u32)b, rva);
        return;
    case 16: {
        u32 n = (u32)(u16)ctx->r[2] << 16 | (u16)ctx->r[0];
        if ((u16)b == 0) rcn_trap(ctx, rva, "division par zero");
        u32 q, r;
        if (is_signed) {
            i32 sn = (i32)n, sb = (i16)b;
            i32 sq = sn / sb;
            if (sq != (i16)sq) rcn_trap(ctx, rva, "debordement de division");
            q = (u32)sq;
            r = (u32)(sn % sb);
        } else {
            q = n / (u16)b;
            if (q > 0xFFFF) rcn_trap(ctx, rva, "debordement de division");
            r = n % (u16)b;
        }
        ctx->r[0] = (ctx->r[0] & ~0xFFFFull) | (u16)q;
        ctx->r[2] = (ctx->r[2] & ~0xFFFFull) | (u16)r;
        return;
    }
    default: { // 8 bits : ax / b → al (quotient), ah (reste)
        u32 n = (u16)ctx->r[0];
        if ((u8)b == 0) rcn_trap(ctx, rva, "division par zero");
        u32 q, r;
        if (is_signed) {
            i32 sn = (i16)n, sb = (i8)b;
            i32 sq = sn / sb;
            if (sq != (i8)sq) rcn_trap(ctx, rva, "debordement de division");
            q = (u32)sq;
            r = (u32)(sn % sb);
        } else {
            q = n / (u8)b;
            if (q > 0xFF) rcn_trap(ctx, rva, "debordement de division");
            r = n % (u8)b;
        }
        ctx->r[0] = (ctx->r[0] & ~0xFFFFull) | (u8)q | (u32)(u8)r << 8;
        return;
    }
    }
}

// --- cmpxchg16b ---
// Atomique si le compilateur sait faire une comparaison-échange de 16 octets (ARM64 : LDAXP/STLXP) ;
// sinon sous un verrou choisi d'après l'adresse.
void rcn_op_cmpxchg8b(RcnCtx *ctx, u64 addr) {
    u64 expected = (u64)(u32)ctx->r[2] << 32 | (u32)ctx->r[0]; // EDX:EAX
    u64 desired = (u64)(u32)ctx->r[1] << 32 | (u32)ctx->r[3];  // ECX:EBX
    u64 old = __sync_val_compare_and_swap((u64 *)(uintptr_t)addr, expected, desired);
    ctx->zf = (u8)(old == expected);
    if (old != expected) {
        ctx->r[0] = (u32)old;
        ctx->r[2] = (u32)(old >> 32);
    }
}

void rcn_op_cmpxchg16b(RcnCtx *ctx, u64 addr) {
    u64 expected_lo = ctx->r[0], expected_hi = ctx->r[2];
    u64 desired_lo = ctx->r[3], desired_hi = ctx->r[1];
    u64 old_lo, old_hi;
    int equal;
#if defined(__GCC_HAVE_SYNC_COMPARE_AND_SWAP_16)
    unsigned __int128 expected = (unsigned __int128)expected_hi << 64 | expected_lo;
    unsigned __int128 desired = (unsigned __int128)desired_hi << 64 | desired_lo;
    unsigned __int128 old = __sync_val_compare_and_swap((unsigned __int128 *)(uintptr_t)addr, expected, desired);
    old_lo = (u64)old;
    old_hi = (u64)(old >> 64);
    equal = old == expected;
#else
    static pthread_mutex_t locks[64] = {[0 ... 63] = PTHREAD_MUTEX_INITIALIZER};
    pthread_mutex_t *lock = &locks[(addr >> 4) & 63];
    pthread_mutex_lock(lock);
    old_lo = rd64(addr);
    old_hi = rd64(addr + 8);
    equal = old_lo == expected_lo && old_hi == expected_hi;
    if (equal) {
        wr64(addr, desired_lo);
        wr64(addr + 8, desired_hi);
    }
    pthread_mutex_unlock(lock);
#endif
    ctx->zf = (u8)equal;
    if (!equal) {
        ctx->r[0] = old_lo;
        ctx->r[2] = old_hi;
    }
}

// --- Drapeaux ---

// sahf : SF, ZF, AF, PF, CF depuis ah ; lahf : l'inverse.
void rcn_op_sahf(RcnCtx *ctx) { rcn_set_flags(ctx, (rcn_get_flags(ctx) & ~0xD5u) | ((ctx->r[0] >> 8) & 0xD5)); }
void rcn_op_lahf(RcnCtx *ctx) { ctx->r[0] = (ctx->r[0] & ~0xFF00ull) | (u64)((rcn_get_flags(ctx) & 0xD7) << 8); }

// --- x87 ---

void rcn_op_fcom(RcnCtx *ctx, double a, double b) { rcn_fcom(ctx, a, b); }
double rcn_op_fround(RcnCtx *ctx, double v) { return rcn_fround(ctx, v); }
u32 rcn_op_fsw(RcnCtx *ctx) { return rcn_fsw(ctx); }

i64 rcn_op_fist(RcnCtx *ctx, double v, u32 bits, u32 truncate) {
    switch (bits) {
    case 16: return truncate ? rcn_fistt16(ctx, v) : rcn_fist16(ctx, v);
    case 32: return truncate ? rcn_fistt32(ctx, v) : rcn_fist32(ctx, v);
    default: return truncate ? rcn_fistt64(ctx, v) : rcn_fist64(ctx, v);
    }
}

// Numérotées comme Math1 et Math2 dans native.rs.
double rcn_op_math1(double v, u32 which) {
    switch (which) {
    case 0: return sin(v);
    case 1: return cos(v);
    case 2: return tan(v);
    case 3: return log2(v);
    default: return exp2(v) - 1.0;
    }
}
double rcn_op_math2(double a, double b, u32 which) {
    switch (which) {
    case 0: return atan2(a, b);
    case 1: return fmod(a, b);
    case 2: return remainder(a, b);
    case 3: return scalbn(a, (int)rcn_fistt32(NULL, b));
    case 4: return a * log2(b);
    default: return a * log2(b + 1.0);
    }
}

// --- Fonctions que Cranelift appelle quand le processeur n'a pas l'instruction (libcall:…) ---

static float ceil_f32(float v) { return ceilf(v); }
static double ceil_f64(double v) { return ceil(v); }
static float floor_f32(float v) { return floorf(v); }
static double floor_f64(double v) { return floor(v); }
static float trunc_f32(float v) { return truncf(v); }
static double trunc_f64(double v) { return trunc(v); }
static float nearest_f32(float v) { return nearbyintf(v); }
static double nearest_f64(double v) { return nearbyint(v); }
static float fma_f32(float a, float b, float c) { return fmaf(a, b, c); }
static double fma_f64(double a, double b, double c) { return fma(a, b, c); }

// Arrêt du jeu sur une instruction ou un saut non gérés : message rangé avec le code.
// Opération atomique sur une adresse non alignée (refusée par le processeur ARM64) : sous un verrou global.
// op : 0 add, 1 sub, 2 and, 3 or, 4 xor, 5 xchg, 6 cmpxchg (expected). Rend l'ancienne valeur.
static pthread_mutex_t unaligned_lock = PTHREAD_MUTEX_INITIALIZER;
u64 rcn_op_atomic_unaligned(u64 addr, u32 op, u32 size, u64 value, u64 expected) {
    u64 mask = size >= 8 ? ~0ull : (1ull << (8 * size)) - 1, old = 0, now;
    pthread_mutex_lock(&unaligned_lock);
    memcpy(&old, PTR(addr), size);
    switch (op) {
    case 0: now = old + value; break;
    case 1: now = old - value; break;
    case 2: now = old & value; break;
    case 3: now = old | value; break;
    case 4: now = old ^ value; break;
    case 5: now = value; break;
    default: now = ((old ^ expected) & mask) == 0 ? value : old; break;
    }
    now &= mask;
    memcpy(PTR(addr), &now, size);
    pthread_mutex_unlock(&unaligned_lock);
    return old & mask;
}

u64 rcn_op_rcx(RcnCtx *ctx, u64 value, u64 count, u32 info) {
    u32 size = info & 0xFF, bits = size * 8;
    int left = (info & 0x100) != 0;
    u64 mask = bits == 64 ? ~0ull : (1ull << bits) - 1;
    // Compte masqué comme le processeur, puis réduit modulo (bits + 1) pour 8 et 16 bits.
    u32 n = (u32)count & (bits == 64 ? 63 : 31);
    if (bits < 32) n %= bits + 1;
    value &= mask;
    if (n == 0) return value;
    u64 cf = ctx->cf & 1;
    for (u32 i = 0; i < n; i++) {
        if (left) {
            u64 out = value >> (bits - 1) & 1;
            value = ((value << 1) | cf) & mask;
            cf = out;
        } else {
            u64 out = value & 1;
            value = (value >> 1) | (cf << (bits - 1));
            cf = out;
        }
    }
    ctx->cf = (u8)cf;
    // OF (défini pour un compte de 1) : rcl : MSB xor CF ; rcr : xor des deux bits de poids fort.
    if (left) ctx->of = (u8)((value >> (bits - 1) & 1) ^ cf);
    else ctx->of = (u8)((value >> (bits - 1) ^ value >> (bits - 2)) & 1);
    return value;
}

// FXSAVE : FCW 0, FSW 2, FTW abrégé 4, MXCSR 24, MXCSR_MASK 28, ST(i) 32 + 16 i, XMM(i) 160 + 16 i.
void rcn_op_fxsave(RcnCtx *ctx, u64 a) {
    memset(PTR(a), 0, 512);
    wr16(a, ctx->fp_cw);
    wr16(a + 2, (u16)((ctx->fp_sw & ~0x3800u) | (u16)((ctx->fp_top & 7) << 11)));
    wr8(a + 4, 0xFF);
    wr32(a + 24, ctx->mxcsr);
    wr32(a + 28, 0xFFFF);
    for (int i = 0; i < 8; i++) rcn_st80(a + 32 + 16 * (u64)i, ST(i));
    for (int i = 0; i < 16; i++) memcpy(PTR(a + 160 + 16 * (u64)i), &ctx->xmm[i], 16);
}
void rcn_op_fxrstor(RcnCtx *ctx, u64 a) {
    ctx->fp_cw = rd16(a);
    u16 sw = rd16(a + 2);
    ctx->fp_top = (sw >> 11) & 7;
    ctx->fp_sw = sw;
    ctx->mxcsr = rd32(a + 24);
    for (int i = 0; i < 8; i++) ST(i) = rcn_ld80(a + 32 + 16 * (u64)i);
    for (int i = 0; i < 16; i++) memcpy(&ctx->xmm[i], PTR(a + 160 + 16 * (u64)i), 16);
}

// Environnement x87 au format 32 bits protégé : FCW 0, FSW 4, FTW 8 (2 bits par registre), FIP 12, FCS 16,
// FDP 20, FDS 24 (adresses des dernières instructions : non suivies, à zéro) ; fnsave ajoute ST0 … ST7 en
// 80 bits à partir de 28, puis réinitialise l'unité comme fninit. Les étiquettes ne sont pas suivies : toutes
// valides à l'enregistrement, ignorées au chargement.
void rcn_op_fenv(RcnCtx *ctx, u64 a, u32 which) {
    int save = which == 0 || which == 2, regs = which >= 2;
    if (save) {
        memset(PTR(a), 0, 28);
        wr16(a, ctx->fp_cw);
        wr16(a + 2, 0xFFFF);
        wr16(a + 4, (u16)((ctx->fp_sw & ~0x3800u) | (u16)((ctx->fp_top & 7) << 11)));
        wr16(a + 6, 0xFFFF);
        wr16(a + 10, 0xFFFF);
        if (regs) {
            for (int i = 0; i < 8; i++) rcn_st80(a + 28 + 10 * (u64)i, ST(i));
            ctx->fp_cw = 0x037F;
            ctx->fp_sw = 0;
            ctx->fp_top = 0;
        }
    } else {
        ctx->fp_cw = rd16(a);
        u16 sw = rd16(a + 4);
        ctx->fp_top = (sw >> 11) & 7;
        ctx->fp_sw = sw;
        if (regs)
            for (int i = 0; i < 8; i++) ST(i) = rcn_ld80(a + 28 + 10 * (u64)i);
    }
}

_Noreturn void rcn_trap_index(RcnCtx *ctx, u64 rva, u32 index) {
    // Module du code traduit qui s'arrête : celui qui contient l'adresse de retour (exécutable ou DLL).
    const RcnModule *m = rcn_code_module((u64)(uintptr_t)__builtin_return_address(0));
    if (!m) m = ctx->proc->module;
    rcn_fail(ctx, "%s (%s+0x%llx)", index < m->message_count ? m->messages[index] : "arret", m->name, (unsigned long long)rva);
}

// --- AVX : instructions sans équivalent SSE moitié par moitié (native.rs, fn avx) ---
// Registres de 256 bits : moitié basse ctx->xmm[n], moitié haute ctx->ymmh[n]. regs : destination (bits
// 0-7), première source (8-15), seconde source (16-23 ; 0xFF : opérande mémoire `mem`), 256 bits (bit 24).
// Une opération sur 128 bits remet à zéro la moitié haute de sa destination, comme le matériel.
enum {
    AVX_BROADCAST = 1, // imm : taille de l'élément (1, 2, 4, 8, 16 octets)
    AVX_INSERT128,     // d = a, moitié imm&1 remplacée par b (128 bits)
    AVX_EXTRACT128,    // d (xmm ou mémoire) = moitié imm&1 de a
    AVX_PERM2X128,     // d = deux moitiés choisies parmi a et b (imm)
    AVX_PERMQ,         // d = éléments de 64 bits de b réordonnés par imm (vpermq, vpermpd)
    AVX_PERMD,         // d = éléments de 32 bits de b choisis par les indices de a (vpermd, vpermps)
    AVX_PERMIL_IMM,    // imm bits 8-15 : 4 (ps) ou 8 (pd) ; d = b réordonné dans chaque moitié par imm
    AVX_PERMIL_VAR,    // imm : 4 (ps) ou 8 (pd) ; d = a réordonné par les indices de b
    AVX_FMA,           // imm : forme (0 132, 1 213, 2 231) | 4 produit négatif | 8 soustraction | type << 4
                       // (0 ps, 1 pd, 2 ss, 3 sd) | 64 addsub | 128 subadd
    AVX_BLENDV,        // imm : taille de l'élément (1, 4, 8) | registre du masque << 8 ; d = masque ? b : a
    AVX_BLEND_IMM,     // imm bits 0-7 : masque, bits 8-15 : taille de l'élément (4 ; 32 bits) : vpblendd
    AVX_CVT,           // imm : 0 ps2pd, 1 dq2pd, 2 pd2ps, 3 tpd2dq, 4 pd2dq, 5 ph2ps, 6 ps2ph
    AVX_PMOVX,         // imm : taille source | taille destination << 4 | signé << 8
    AVX_PTEST,         // imm : 0 ptest, 4 testps, 8 testpd (drapeaux)
    AVX_MOVMSK,        // imm : 1 octets, 4 ps, 8 pd ; d : registre général
    AVX_CMP,           // imm : prédicat (0-31) | type << 8 (0 ps, 1 pd, 2 ss, 3 sd)
    AVX_VSHIFT,        // imm : 0 sllvd, 1 srlvd, 2 sravd, 3 sllvq, 4 srlvq
    AVX_MASKLOAD,      // imm : taille de l'élément (4, 8) ; d = mem masqué par a
    AVX_MASKSTORE,     // imm : taille de l'élément ; mem = b masqué par a (b : registre en bits 16-23)
};

typedef union {
    u8 b[32];
    u16 w[16];
    u32 d[8];
    u64 q[4];
    i8 sb[32];
    i16 sw[16];
    i32 sd[8];
    i64 sq[4];
    float f[8];
    double db[4];
} Ymm;

static void ymm_get(RcnCtx *ctx, u32 n, Ymm *y) {
    memcpy(y->b, &ctx->xmm[n], 16);
    memcpy(y->b + 16, &ctx->ymmh[n], 16);
}
static void ymm_put(RcnCtx *ctx, u32 n, const Ymm *y, int wide) {
    memcpy(&ctx->xmm[n], y->b, 16);
    if (wide) memcpy(&ctx->ymmh[n], y->b + 16, 16);
    else memset(&ctx->ymmh[n], 0, 16);
}
// Source : registre, ou mémoire (`bytes` octets lus).
static void ymm_src(RcnCtx *ctx, u32 n, u64 mem, u32 bytes, Ymm *y) {
    memset(y, 0, sizeof *y);
    if (n != 0xFF) ymm_get(ctx, n, y);
    else memcpy(y->b, PTR(mem), bytes);
}

// Comparaison flottante à 32 prédicats d'AVX (vcmpps…) : les 8 de SSE, leurs inverses, versions signalantes.
static int avx_fcmp(double a, double b, u32 pred) {
    int un = isnan(a) || isnan(b);
    int r;
    switch (pred & 7) {
    case 0: r = !un && a == b; break; // EQ
    case 1: r = !un && a < b; break;  // LT
    case 2: r = !un && a <= b; break; // LE
    case 3: r = un; break;            // UNORD
    case 4: r = un || a != b; break;  // NEQ
    case 5: r = un || !(a < b); break; // NLT
    case 6: r = un || !(a <= b); break; // NLE
    default: r = !un; break;          // ORD
    }
    switch ((pred >> 3) & 3) {
    case 0: return r;
    case 1: // 8-15 : EQ_UQ, NGE, NGT, FALSE, NEQ_OQ, GE, GT, TRUE
        switch (pred & 7) {
        case 0: return un || a == b;
        case 1: return un || !(a >= b);
        case 2: return un || !(a > b);
        case 3: return 0;
        case 4: return !un && a != b;
        case 5: return !un && a >= b;
        case 6: return !un && a > b;
        default: return 1;
        }
    default: // 16-31 : mêmes prédicats, signalants (sans exception ici)
        return avx_fcmp(a, b, pred & 15);
    }
}

void rcn_op_avx(RcnCtx *ctx, u32 op, u32 regs, u64 mem, u32 imm) {
    u32 d = regs & 0xFF, a = (regs >> 8) & 0xFF, b = (regs >> 16) & 0xFF;
    int wide = (regs >> 24) & 1;
    u32 bytes = wide ? 32 : 16;
    Ymm x, y, r;
    memset(&r, 0, sizeof r);
    switch (op) {
    case AVX_BROADCAST: {
        u32 size = imm;
        ymm_src(ctx, b, mem, size, &y);
        for (u32 i = 0; i < bytes; i += size) memcpy(r.b + i, y.b, size);
        ymm_put(ctx, d, &r, wide);
        return;
    }
    case AVX_INSERT128:
        ymm_get(ctx, a, &r);
        ymm_src(ctx, b, mem, 16, &y);
        memcpy(r.b + 16 * (imm & 1), y.b, 16);
        ymm_put(ctx, d, &r, 1);
        return;
    case AVX_EXTRACT128:
        ymm_get(ctx, a, &x);
        if (d == 0xFF) memcpy(PTR(mem), x.b + 16 * (imm & 1), 16);
        else {
            memcpy(r.b, x.b + 16 * (imm & 1), 16);
            ymm_put(ctx, d, &r, 0);
        }
        return;
    case AVX_PERM2X128:
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, 32, &y);
        for (int h = 0; h < 2; h++) {
            u32 sel = (imm >> (4 * h)) & 0xF;
            if (sel & 8) memset(r.b + 16 * h, 0, 16);
            else memcpy(r.b + 16 * h, (sel & 2 ? y.b : x.b) + 16 * (sel & 1), 16);
        }
        ymm_put(ctx, d, &r, 1);
        return;
    case AVX_PERMQ:
        ymm_src(ctx, b, mem, 32, &y);
        for (int i = 0; i < 4; i++) r.q[i] = y.q[(imm >> (2 * i)) & 3];
        ymm_put(ctx, d, &r, 1);
        return;
    case AVX_PERMD:
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, 32, &y);
        for (int i = 0; i < 8; i++) r.d[i] = y.d[x.d[i] & 7];
        ymm_put(ctx, d, &r, 1);
        return;
    case AVX_PERMIL_IMM: {
        ymm_src(ctx, b, mem, bytes, &y);
        u32 sel = imm & 0xFF;
        if ((imm >> 8) == 8) {
            for (u32 i = 0; i < bytes / 8; i++) r.q[i] = y.q[(i & ~1u) | ((sel >> i) & 1)];
        } else {
            for (u32 i = 0; i < bytes / 4; i++) r.d[i] = y.d[(i & ~3u) | ((sel >> (2 * (i & 3))) & 3)];
        }
        ymm_put(ctx, d, &r, wide);
        return;
    }
    case AVX_PERMIL_VAR:
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, bytes, &y);
        if (imm == 8) {
            for (u32 i = 0; i < bytes / 8; i++) r.q[i] = x.q[(i & ~1u) | ((y.q[i] >> 1) & 1)];
        } else {
            for (u32 i = 0; i < bytes / 4; i++) r.d[i] = x.d[(i & ~3u) | (y.d[i] & 3)];
        }
        ymm_put(ctx, d, &r, wide);
        return;
    case AVX_FMA: {
        Ymm dst;
        ymm_get(ctx, d, &dst);
        ymm_get(ctx, a, &x);
        u32 type = (imm >> 4) & 3, form = imm & 3;
        int neg_mul = (imm & 4) != 0, sub = (imm & 8) != 0, addsub = (imm & 64) != 0, subadd = (imm & 128) != 0;
        u32 esize = type & 1 ? 8 : 4;
        u32 count = type >= 2 ? 1 : bytes / esize;
        ymm_src(ctx, b, mem, type >= 2 ? esize : bytes, &y);
        r = dst;
        for (u32 i = 0; i < count; i++) {
            // Opérandes du produit et de l'addition selon la forme : 132 d*b+a, 213 a*d+b, 231 a*b+d.
            double p, q, c;
            double vd = esize == 8 ? dst.db[i] : dst.f[i], va = esize == 8 ? x.db[i] : x.f[i], vb = esize == 8 ? y.db[i] : y.f[i];
            if (form == 0) p = vd, q = vb, c = va;
            else if (form == 1) p = va, q = vd, c = vb;
            else p = va, q = vb, c = vd;
            int s = sub;
            if (addsub) s = (i & 1) == 0; // vfmaddsub : soustraction aux éléments pairs
            if (subadd) s = (i & 1) != 0; // vfmsubadd : soustraction aux éléments impairs
            if (esize == 8) r.db[i] = fma(neg_mul ? -p : p, q, s ? -c : c);
            else r.f[i] = fmaf(neg_mul ? -(float)p : (float)p, (float)q, s ? -(float)c : (float)c);
        }
        ymm_put(ctx, d, &r, wide && type < 2);
        return;
    }
    case AVX_BLENDV: {
        u32 size = imm & 0xFF, m = (imm >> 8) & 0xFF;
        Ymm mask;
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, bytes, &y);
        ymm_get(ctx, m, &mask);
        for (u32 i = 0; i < bytes; i += size) {
            int set = (mask.b[i + size - 1] & 0x80) != 0;
            memcpy(r.b + i, (set ? y.b : x.b) + i, size);
        }
        ymm_put(ctx, d, &r, wide);
        return;
    }
    case AVX_BLEND_IMM:
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, bytes, &y);
        for (u32 i = 0; i < bytes / 4; i++) r.d[i] = ((imm >> (i & 7)) & 1) ? y.d[i] : x.d[i];
        ymm_put(ctx, d, &r, wide);
        return;
    case AVX_CVT:
        switch (imm) {
        case 0: // vcvtps2pd : 2 ou 4 flottants → doubles
            ymm_src(ctx, b, mem, bytes / 2, &y);
            for (u32 i = 0; i < bytes / 8; i++) r.db[i] = y.f[i];
            ymm_put(ctx, d, &r, wide);
            return;
        case 1: // vcvtdq2pd
            ymm_src(ctx, b, mem, bytes / 2, &y);
            for (u32 i = 0; i < bytes / 8; i++) r.db[i] = y.sd[i];
            ymm_put(ctx, d, &r, wide);
            return;
        case 2:   // vcvtpd2ps : 2 ou 4 doubles → xmm
        case 3:   // vcvttpd2dq
        case 4: { // vcvtpd2dq
            ymm_src(ctx, b, mem, bytes, &y);
            for (u32 i = 0; i < bytes / 8; i++) {
                double v = y.db[i];
                if (imm == 2) r.f[i] = (float)v;
                else if (isnan(v) || v >= 2147483648.0 || v < -2147483648.0) r.sd[i] = INT32_MIN;
                else r.sd[i] = (i32)(imm == 3 ? trunc(v) : nearbyint(v));
            }
            ymm_put(ctx, d, &r, 0);
            return;
        }
        case 5: { // vcvtph2ps (F16C)
            ymm_src(ctx, b, mem, bytes / 2, &y);
            for (u32 i = 0; i < bytes / 4; i++) {
                u32 h = y.w[i], s = (h >> 15) & 1, e = (h >> 10) & 0x1F, m = h & 0x3FF;
                float v;
                if (e == 0) v = ldexpf((float)m, -24);
                else if (e == 31) v = m ? NAN : INFINITY;
                else v = ldexpf((float)(m | 0x400), (int)e - 25);
                r.f[i] = s ? -v : v;
            }
            ymm_put(ctx, d, &r, wide);
            return;
        }
        case 6: { // vcvtps2ph (F16C, arrondi au plus proche)
            ymm_get(ctx, a, &x);
            for (u32 i = 0; i < bytes / 4; i++) {
                float v = x.f[i];
                u32 s = signbit(v) ? 0x8000 : 0, h;
                float av = fabsf(v);
                if (isnan(v)) h = 0x7E00;
                else if (av >= 65520.0f) h = 0x7C00;
                else if (av < ldexpf(1.0f, -24)) h = 0;
                else {
                    int e;
                    frexpf(av, &e); // av = f * 2^e, 0.5 <= f < 1
                    if (e < -13) h = (u32)nearbyintf(ldexpf(av, 24));               // dénormal
                    else h = ((u32)(e + 14) << 10) + (u32)nearbyintf(ldexpf(av, 11 - e)) - 0x400;
                }
                r.w[i] = (u16)(s | h);
            }
            if (d == 0xFF) memcpy(PTR(mem), r.b, bytes / 2);
            else ymm_put(ctx, d, &r, 0);
            return;
        }
        }
        break;
    case AVX_PMOVX: {
        u32 from = imm & 0xF, to = (imm >> 4) & 0xF, sign = (imm >> 8) & 1, count = bytes / to;
        ymm_src(ctx, b, mem, count * from, &y);
        for (u32 i = 0; i < count; i++) {
            i64 v;
            if (from == 1) v = sign ? y.sb[i] : (i64)y.b[i];
            else if (from == 2) v = sign ? y.sw[i] : (i64)y.w[i];
            else v = sign ? y.sd[i] : (i64)y.d[i];
            memcpy(r.b + i * to, &v, to);
        }
        ymm_put(ctx, d, &r, wide);
        return;
    }
    case AVX_PTEST: {
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, bytes, &y);
        int zf = 1, cf = 1;
        for (u32 i = 0; i < bytes; i++) {
            u8 m = imm == 4 ? ((i & 3) == 3 ? 0x80 : 0) : imm == 8 ? ((i & 7) == 7 ? 0x80 : 0) : 0xFF;
            if (x.b[i] & y.b[i] & m) zf = 0;
            if (~x.b[i] & y.b[i] & m) cf = 0;
        }
        ctx->zf = (u8)zf;
        ctx->cf = (u8)cf;
        ctx->of = ctx->sf = ctx->af = ctx->pf = 0;
        return;
    }
    case AVX_MOVMSK: {
        ymm_get(ctx, a, &x);
        u32 m = 0;
        for (u32 i = 0; i < bytes / imm; i++) m |= (u32)((x.b[i * imm + imm - 1] >> 7) & 1) << i;
        ctx->r[d] = m;
        return;
    }
    case AVX_CMP: {
        u32 pred = imm & 0x1F, type = (imm >> 8) & 3, esize = type & 1 ? 8 : 4;
        u32 count = type >= 2 ? 1 : bytes / esize;
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, type >= 2 ? esize : bytes, &y);
        r = x;
        for (u32 i = 0; i < count; i++) {
            int t = esize == 8 ? avx_fcmp(x.db[i], y.db[i], pred) : avx_fcmp(x.f[i], y.f[i], pred);
            if (esize == 8) r.q[i] = t ? ~0ull : 0;
            else r.d[i] = t ? ~0u : 0;
        }
        ymm_put(ctx, d, &r, wide && type < 2);
        return;
    }
    case AVX_VSHIFT:
        ymm_get(ctx, a, &x);
        ymm_src(ctx, b, mem, bytes, &y);
        if (imm < 3) {
            for (u32 i = 0; i < bytes / 4; i++) {
                u32 c = y.d[i];
                if (imm == 0) r.d[i] = c > 31 ? 0 : x.d[i] << c;
                else if (imm == 1) r.d[i] = c > 31 ? 0 : x.d[i] >> c;
                else r.sd[i] = x.sd[i] >> (c > 31 ? 31 : c);
            }
        } else {
            for (u32 i = 0; i < bytes / 8; i++) {
                u64 c = y.q[i];
                if (imm == 3) r.q[i] = c > 63 ? 0 : x.q[i] << c;
                else r.q[i] = c > 63 ? 0 : x.q[i] >> c;
            }
        }
        ymm_put(ctx, d, &r, wide);
        return;
    case AVX_MASKLOAD:
        ymm_get(ctx, a, &x);
        for (u32 i = 0; i < bytes; i += imm)
            if (x.b[i + imm - 1] & 0x80) memcpy(r.b + i, (u8 *)PTR(mem) + i, imm);
        ymm_put(ctx, d, &r, wide);
        return;
    case AVX_MASKSTORE:
        ymm_get(ctx, a, &x);
        ymm_get(ctx, b, &y);
        for (u32 i = 0; i < bytes; i += imm)
            if (x.b[i + imm - 1] & 0x80) memcpy((u8 *)PTR(mem) + i, y.b + i, imm);
        return;
    }
    rcn_fail(ctx, "instruction AVX non geree (operation %u)", op);
}


void rcn_setjmp_native(RcnCtx *ctx, u64 guest_buf, u64 token, u32 site);

// Code traduit avec --nan-probe : une opération flottante vient de produire un NaN à partir d'opérandes qui
// n'en étaient pas (0/0, inf-inf, racine d'un négatif…). Noté une fois par instruction, avec la pile du jeu.
void rcn_op_nan_born(RcnCtx *ctx, u64 rva) {
    const RcnModule *m = rcn_code_module((u64)(uintptr_t)__builtin_return_address(0));
    if (!m) m = ctx->proc->module;
    static struct {
        const RcnModule *m;
        u64 rva;
    } seen[1024];
    static int count;
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&lock);
    int known = 0;
    for (int i = 0; i < count && !known; i++) known = seen[i].m == m && seen[i].rva == rva;
    if (!known && count < 1024) seen[count].m = m, seen[count].rva = rva, count++;
    pthread_mutex_unlock(&lock);
    if (known) return;
    char what[96];
    snprintf(what, sizeof what, "%s né en %s+0x%llx", rva >> 63 ? "infini" : "NaN", m->name, (unsigned long long)(rva & ~(1ull << 63)));
    rcn_guest_stack_once(ctx, what);
}

// Code traduit avec --probe-fn : entrée d'une fonction surveillée, notée une fois (avec la pile du jeu),
// puis comptée ; le compte de chacune est écrit toutes les 2000 entrées.
// Jeux 32 bits : chaque entrée est aussi rangée par « site » — la première adresse de retour de la pile du jeu
// qui pointe dans du code traduit à la volée (méthode compilée par Mono qui a mené ici) — et les sites les
// plus fréquents sont écrits avec le compte.
void rcn_op_probe(RcnCtx *ctx, u64 rva, u64 esp) {
    enum { SITES = 256 };
    static struct {
        u64 rva, count;
        u32 site[SITES], hits[SITES];
    } seen[16];
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    u32 site = 0;
    if (ctx->bits32 && esp >= 0x10000) {
        for (int i = 0; i < 48 && !site; i++) {
            u32 v = rd32(esp + 4u * (u32)i);
            const RcnLoaded *l = v >= 0x10000 ? rcn_loaded_at(ctx->proc, v) : NULL;
            if (l && !strncmp(l->name, "code@", 5)) site = v;
        }
    }
    pthread_mutex_lock(&lock);
    int k = 0;
    while (k < 16 && seen[k].rva && seen[k].rva != rva) k++;
    u64 n = 0;
    if (k < 16) {
        seen[k].rva = rva;
        n = ++seen[k].count;
        for (u32 j = 0; j < SITES; j++) {
            if (seen[k].site[j] == site || !seen[k].hits[j]) {
                seen[k].site[j] = site, seen[k].hits[j]++;
                break;
            }
        }
    }
    if (k < 16 && n % 20000 == 0) {
        char text[600];
        size_t len = 0;
        // Les dix sites les plus fréquents (tri par sélection sur une copie).
        u32 hits[SITES], sites[SITES];
        memcpy(hits, seen[k].hits, sizeof hits);
        memcpy(sites, seen[k].site, sizeof sites);
        text[0] = 0;
        for (int top = 0; top < 10; top++) {
            u32 best = 0, at = 0;
            for (u32 j = 0; j < SITES; j++)
                if (hits[j] > best) best = hits[j], at = j;
            if (!best) break;
            len += (size_t)snprintf(text + len, sizeof text - len, " %x:%u", sites[at], best);
            hits[at] = 0;
            if (len >= sizeof text) break;
        }
        rcn_log("fonction surveillée 0x%llx : %llu entrées ; sites%s", (unsigned long long)rva, (unsigned long long)n, text);
    }
    // Toutes les 500 000 entrées : les 32 premiers mots de la pile du jeu, tels quels.
    if (k < 16 && n % 500000 == 0 && ctx->bits32 && esp >= 0x10000) {
        char words[400];
        size_t len = 0;
        for (int i = 0; i < 32 && len + 10 < sizeof words; i++) len += (size_t)snprintf(words + len, sizeof words - len, " %x", rd32(esp + 4u * (u32)i));
        rcn_log("fonction surveillée 0x%llx, pile du jeu (esp %llx) :%s", (unsigned long long)rva, (unsigned long long)esp, words);
        // Deuxième argument (trampolines de Mono : adresse de retour du site d'appel) : les 16 octets qui le
        // précèdent, l'instruction d'appel.
        u32 code = rd32(esp + 8);
        void *start = NULL;
        size_t size = 0;
        if (code > 0x10010 && rcn_low_block_range(PTR(code - 16), &start, &size)) {
            len = 0;
            for (u32 a = code - 16; a < code + 4; a++) len += (size_t)snprintf(words + len, sizeof words - len, a == code ? "|%02x" : " %02x", *(const u8 *)PTR(a));
            rcn_log("fonction surveillée 0x%llx, code avant %x :%s", (unsigned long long)rva, code, words);
        }
    }
    pthread_mutex_unlock(&lock);
    if (n == 1) {
        char what[64];
        snprintf(what, sizeof what, "fonction surveillée 0x%llx", (unsigned long long)rva);
        rcn_guest_stack_once(ctx, what);
    }
}

// Fonctions que le code machine traduit peut appeler, par leur nom (fichier .rcnx).
#define H(name) {#name, (void *)name}
void rcn_op_guest_fault(RcnCtx *ctx, u64 eip, u64 address, u32 write); // rcn_fault.c
void rcn_op_resume_note(RcnCtx *ctx, u64 entry, u32 kind);
void rcn_op_callcheck(RcnCtx *ctx, u64 site, u64 target, u64 before);
u64 rcn_op_watch_get(RcnCtx *ctx);
void rcn_op_watch_check(RcnCtx *ctx, u64 site, u64 target, u64 before);
void rcn_op_store_hit(RcnCtx *ctx, u64 eip, u64 addr);
#define HOP(name) {"rcn_op_" #name, (void *)rcn_op_##name}
const RcnHelper rcn_helpers[] = {
    H(rcn_call), H(rcn_trap_index), HOP(nan_born), HOP(probe), H(rcn_cpuid), H(rcn_rdtsc), H(rcn_movs), H(rcn_stos), H(rcn_lods), H(rcn_cmps),
    H(rcn_scas), H(rcn_get_flags), H(rcn_set_flags), H(rcn_setjmp_native), H(rcn_ld80), H(rcn_st80), H(rcn_fxam),
    HOP(mmx), HOP(mmx_shift), HOP(div), HOP(cmpxchg8b), HOP(cmpxchg16b), HOP(fxsave), HOP(fxrstor), HOP(fenv), HOP(avx), HOP(rcx), HOP(atomic_unaligned), HOP(guest_fault), HOP(resume_note), HOP(callcheck), HOP(watch_get), HOP(watch_check), HOP(store_hit), HOP(sahf), HOP(lahf), HOP(cvt), HOP(fcmp), HOP(fcom), HOP(fround), HOP(fsw), HOP(fist), HOP(math1), HOP(math2),
    HOP(addps), HOP(subps), HOP(mulps), HOP(divps), HOP(minps), HOP(maxps),
    HOP(addpd), HOP(subpd), HOP(mulpd), HOP(divpd), HOP(minpd), HOP(maxpd),
    HOP(andps), HOP(andpd), HOP(pand), HOP(orps), HOP(orpd), HOP(por), HOP(xorps), HOP(xorpd), HOP(pxor),
    HOP(andnps), HOP(andnpd), HOP(pandn),
    HOP(paddb), HOP(paddw), HOP(paddd), HOP(paddq), HOP(psubb), HOP(psubw), HOP(psubd), HOP(psubq),
    HOP(pcmpeqb), HOP(pcmpeqw), HOP(pcmpeqd), HOP(pcmpgtb), HOP(pcmpgtw), HOP(pcmpgtd),
    HOP(pmullw), HOP(pmulld), HOP(pmuludq),
    HOP(punpcklbw), HOP(punpcklwd), HOP(punpckldq), HOP(punpcklqdq),
    HOP(punpckhbw), HOP(punpckhwd), HOP(punpckhdq), HOP(punpckhqdq),
    HOP(unpcklps), HOP(unpckhps), HOP(unpcklpd), HOP(unpckhpd),
    HOP(pminub), HOP(pmaxub), HOP(pminsw), HOP(pmaxsw),
    HOP(packuswb), HOP(packsswb), HOP(packssdw), HOP(movlhps), HOP(movhlps),
    HOP(paddusb), HOP(psubusb), HOP(pavgb), HOP(pmaddwd), HOP(haddps),
    HOP(addsubps), HOP(addsubpd), HOP(hsubps), HOP(haddpd), HOP(hsubpd), HOP(pmaddubsw), HOP(pshufb),
    HOP(phaddw), HOP(phaddd), HOP(phaddsw), HOP(phsubw), HOP(phsubd), HOP(phsubsw), HOP(pmulhrsw),
    HOP(psignb), HOP(psignw), HOP(psignd), HOP(pabsb), HOP(pabsw), HOP(pabsd), HOP(palignr),
    HOP(sqrtps), HOP(sqrtpd), HOP(cvtdq2ps), HOP(cvtps2dq), HOP(cvttps2dq), HOP(cvtpd2ps), HOP(cvttpd2dq), HOP(cvtpd2dq), HOP(rsqrtps), HOP(paddsb), HOP(psubsb), HOP(paddsw), HOP(psubsw), HOP(paddusw), HOP(psubusw), HOP(pmulhw), HOP(pmulhuw), HOP(pavgw), HOP(psadbw), HOP(movsldup), HOP(movshdup), HOP(rcpps),
    HOP(cvtdq2pd), HOP(cvtps2pd), HOP(movddup),
    HOP(psllw), HOP(pslld), HOP(psllq), HOP(psrlw), HOP(psrld), HOP(psrlq), HOP(psraw), HOP(psrad), HOP(pslldq), HOP(psrldq),
    HOP(movmskps), HOP(movmskpd), HOP(pmovmskb),
    HOP(pshufd), HOP(pshuflw), HOP(pshufhw), HOP(shufps), HOP(shufpd), HOP(cmpps), HOP(cmppd),
    HOP(pmuldq), HOP(dpps), HOP(dppd), HOP(phminposuw), HOP(blendvps), HOP(blendvpd), HOP(pblendvb), HOP(pcmpstr),
    {"libcall:CeilF32", (void *)ceil_f32}, {"libcall:CeilF64", (void *)ceil_f64},
    {"libcall:FloorF32", (void *)floor_f32}, {"libcall:FloorF64", (void *)floor_f64},
    {"libcall:TruncF32", (void *)trunc_f32}, {"libcall:TruncF64", (void *)trunc_f64},
    {"libcall:NearestF32", (void *)nearest_f32}, {"libcall:NearestF64", (void *)nearest_f64},
    {"libcall:FmaF32", (void *)fma_f32}, {"libcall:FmaF64", (void *)fma_f64},
    {"libcall:Memcpy", (void *)memcpy}, {"libcall:Memset", (void *)memset}, {"libcall:Memmove", (void *)memmove},
};
const size_t rcn_helper_count = sizeof rcn_helpers / sizeof rcn_helpers[0];
