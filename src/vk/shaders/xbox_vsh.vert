#version 450

/* The NV2A vertex program, interpreted per vertex on the GPU: a port of
 * nv2a_vsh_run (toolkit nv2a_vsh_interp.c), reading the program in
 * nv2a_vsh_export's format, the 192 constants and the vertex's packed inputs
 * from the frame's upload buffer. The output is the same post-program vertex
 * xbox.vert gets from the CPU path, and leaves the same way.
 *
 * VSH_SPEC (xbox_vsh_spec): the same steps with the program's words as
 * specialization constants (constant_id 5*i .. 5*i+4: instruction i's words
 * 0-4), unrolled, so the driver folds the interpreter down to the program
 * itself and R[] / O[] become registers. The interpreting loop kept them in
 * local memory and fetched and decoded every instruction for every vertex:
 * ~15 ms of a 20 ms frame in NBA matches at the stock 384 MHz, whatever the
 * resolution (2026-11-30). Words after the final instruction are 0, a no-op
 * step (vkr.c vprog_id). */

layout(std430, set = 0, binding = 5) readonly buffer F { vec4 f[]; };
layout(std430, set = 0, binding = 5) readonly buffer U { uvec4 u[]; };

layout(push_constant) uniform PC {
    vec2 inv_size;      /* 1 / render target size in pixels */
    float inv_zmax;     /* 1 / depth range */
    float fog_mode;     /* 0 = fog off, else the NV097 fog mode (0x800..0x804) */
    vec2 fog_param;
    float point_size;   /* pixels (SET_POINT_SIZE / 8) */
    float point_params; /* > 0: the size is the program's oPts.x (xemu vsh.c) times this (the internal resolution scale) */
    uint in_base;       /* vec4 index of vertex 0's inputs */
    uint nin;           /* inputs per vertex */
    uint prog_base;     /* uvec4 index of the program (2 per instruction) */
    uint const_base;    /* vec4 index of c[0] */
    float squeeze2d;    /* widescreen: x of 2D vertices (w == 1) times this */
    float squeeze_all;  /* 1: every vertex (pillarboxed 4:3 picture) */
    float hud_shift;    /* 2D draws anchored to a screen edge: NDC x offset after the squeeze */
    float keep_edges;   /* 1: a full-width pass -- its vertices on the screen edges stay there */
} pc;

layout(location = 0) out vec4 v_d0;
layout(location = 1) out vec4 v_d1;
layout(location = 2) out vec4 v_fog;
layout(location = 3) out vec4 v_tex0;
layout(location = 4) out vec4 v_tex1;
layout(location = 5) out vec4 v_tex2;
layout(location = 6) out vec4 v_tex3;
layout(location = 7) out float v_gx;   /* guest x, 0..1 (xbox.frag 2D clip) */

float fog_factor(float d)
{
    if (pc.fog_mode == 0.0)
        return 1.0;
    float px = pc.fog_param.x, py = pc.fog_param.y, fo;
    int m = int(pc.fog_mode + 0.5);
    if (m == 0x800 || m == 0x802)
        fo = px + exp2(d * py * 16.0) - 1.5;
    else if (m == 0x801 || m == 0x803)
        fo = px + exp2(-d * d * py * py * 32.0) - 1.5;
    else
        fo = px + d * py - 1.0;
    if (m == 0x802 || m == 0x803 || m == 0x804)
        fo = abs(fo);
    if (isnan(fo))
        fo = 1.0;
    return clamp(fo, 0.0, 1.0);
}

vec4 R[13];             /* R0..R11, R12 = oPos */
vec4 O[13];             /* output registers by address */
int a0;

vec4 src(uint w, uint vbase)
{
    uint mux = w & 3u;
    vec4 s;
    if (mux == 1u)
        s = R[(w >> 2) & 15u];
    else if (mux == 2u)
        s = f[vbase + ((w >> 6) & 15u)];
    else {
        int ci = int((w >> 20) & 255u) + (((w >> 11) & 1u) != 0u ? a0 : 0);
        if (ci < 0 || ci >= 192)
            ci = 0;
        s = f[pc.const_base + uint(ci)];
    }
    s = vec4(s[(w >> 12) & 3u], s[(w >> 14) & 3u], s[(w >> 16) & 3u], s[(w >> 18) & 3u]);
    return ((w >> 10) & 1u) != 0u ? -s : s;
}

void masked(inout vec4 d, vec4 v, uint m)
{
    if ((m & 8u) != 0u) d.x = v.x;
    if ((m & 4u) != 0u) d.y = v.y;
    if ((m & 2u) != 0u) d.z = v.z;
    if ((m & 1u) != 0u) d.w = v.w;
}

vec4 mac(uint op, vec4 a, vec4 b, vec4 c)
{
    switch (op) {
    case 1u:  return a;
    case 2u:  return a * b;
    case 3u:  return a + c;
    case 4u:  return a * b + c;
    case 5u:  return vec4(dot(a.xyz, b.xyz));
    case 6u:  return vec4(dot(a.xyz, b.xyz) + b.w);
    case 7u:  return vec4(dot(a, b));
    case 8u:  return vec4(1.0, a.y * b.y, a.z, b.w);
    case 9u:  return min(a, b);
    case 10u: return vec4(a.x >= b.x ? a.x : b.x, a.y >= b.y ? a.y : b.y,
                          a.z >= b.z ? a.z : b.z, a.w >= b.w ? a.w : b.w);
    case 11u: return vec4(lessThan(a, b));
    case 12u: return vec4(greaterThanEqual(a, b));
    case 13u: a0 = int(floor(a.x + 0.001)); return a;
    }
    return a;
}

vec4 ilu(uint op, vec4 c)
{
    float x = c.x;
    switch (op) {
    case 1u: return c;
    case 2u: return vec4(x == 0.0 ? uintBitsToFloat(0x7F800000u) : 1.0 / x);
    case 3u: {
        float r = 1.0 / x;
        if (abs(r) < 5.42101e-20) r = r < 0.0 ? -5.42101e-20 : 5.42101e-20;
        if (abs(r) > 1.884467e19) r = r < 0.0 ? -1.884467e19 : 1.884467e19;
        return vec4(r);
    }
    case 4u: return vec4(inversesqrt(abs(x)));
    case 5u: {
        float fl = floor(x);
        return vec4(exp2(fl), x - fl, exp2(x), 1.0);
    }
    case 6u: {
        float ax = abs(x);
        if (ax == 0.0) {
            float ninf = uintBitsToFloat(0xFF800000u);
            return vec4(ninf, 1.0, ninf, 1.0);
        }
        float e = floor(log2(ax));
        return vec4(e, ax / exp2(e), log2(ax), 1.0);
    }
    case 7u: {
        float nl = max(c.x, 0.0), nh = max(c.y, 0.0);
        float p = clamp(c.w, -127.9961, 127.9961);
        return vec4(1.0, nl, c.x > 0.0 ? pow(nh, p) : 0.0, 1.0);
    }
    }
    return c;
}

/* One instruction: ctl = word 0, oa = word 1 (output address), wa / wb / wc =
 * the A, B, C source words (2, 3, 4). */
void vstep(uint ctl, uint oa, uint wa, uint wb, uint wc, uint vbase)
{
    uint mop = ctl & 15u, iop = (ctl >> 4) & 7u;
    uint mmask = (ctl >> 8) & 15u, imask = (ctl >> 12) & 15u;
    uint tdst = (ctl >> 16) & 15u, omask = (ctl >> 20) & 15u;
    vec4 a = src(wa, vbase), b = src(wb, vbase), c = src(wc, vbase);
    vec4 mr = vec4(0.0), ir = vec4(0.0);
    if (mop != 0u)
        mr = mac(mop, a, b, c);
    if (iop != 0u)
        ir = ilu(iop, c);
    if (mop != 0u && mop != 13u && mmask != 0u && tdst <= 12u)
        masked(R[tdst], mr, mmask);
    if (iop != 0u && imask != 0u) {
        /* Paired with a MAC op the ILU can only write R1. */
        uint it = mop != 0u ? 1u : tdst;
        if (it <= 12u)
            masked(R[it], ir, imask);
    }
    if (omask != 0u) {
        vec4 v = ((ctl >> 24) & 1u) != 0u ? ir : mr;
        uint oaddr = oa;
        if (((ctl >> 25) & 1u) != 0u) {
            if (oaddr == 0u)
                masked(R[12], v, omask);
            else if (oaddr < 13u)
                masked(O[oaddr], v, omask);
        }
        /* writes to c[] never reach here: those programs stay on the CPU */
    }
}

#ifdef VSH_SPEC
/* VSH_STEPS: how many steps this variant has (16, 32, 64 or 136, default
 * 136); vkr.c picks the shortest that holds the program. The compile time
 * grows with the steps the driver has to fold away: 136 took ~4 s per
 * pipeline on the A57 for programs of 7-20 instructions (2026-11-30). */
#ifndef VSH_STEPS
#define VSH_STEPS 136
#endif
#define VSPEC(n)     layout(constant_id = 5 * n + 0) const uint P##n##_0 = 0u;     layout(constant_id = 5 * n + 1) const uint P##n##_1 = 0u;     layout(constant_id = 5 * n + 2) const uint P##n##_2 = 0u;     layout(constant_id = 5 * n + 3) const uint P##n##_3 = 0u;     layout(constant_id = 5 * n + 4) const uint P##n##_4 = 0u;
VSPEC(0)
VSPEC(1)
VSPEC(2)
VSPEC(3)
VSPEC(4)
VSPEC(5)
VSPEC(6)
VSPEC(7)
VSPEC(8)
VSPEC(9)
VSPEC(10)
VSPEC(11)
VSPEC(12)
VSPEC(13)
VSPEC(14)
VSPEC(15)
#if VSH_STEPS > 16
VSPEC(16)
VSPEC(17)
VSPEC(18)
VSPEC(19)
VSPEC(20)
VSPEC(21)
VSPEC(22)
VSPEC(23)
VSPEC(24)
VSPEC(25)
VSPEC(26)
VSPEC(27)
VSPEC(28)
VSPEC(29)
VSPEC(30)
VSPEC(31)
#endif
#if VSH_STEPS > 32
VSPEC(32)
VSPEC(33)
VSPEC(34)
VSPEC(35)
VSPEC(36)
VSPEC(37)
VSPEC(38)
VSPEC(39)
VSPEC(40)
VSPEC(41)
VSPEC(42)
VSPEC(43)
VSPEC(44)
VSPEC(45)
VSPEC(46)
VSPEC(47)
VSPEC(48)
VSPEC(49)
VSPEC(50)
VSPEC(51)
VSPEC(52)
VSPEC(53)
VSPEC(54)
VSPEC(55)
VSPEC(56)
VSPEC(57)
VSPEC(58)
VSPEC(59)
VSPEC(60)
VSPEC(61)
VSPEC(62)
VSPEC(63)
#endif
#if VSH_STEPS > 64
VSPEC(64)
VSPEC(65)
VSPEC(66)
VSPEC(67)
VSPEC(68)
VSPEC(69)
VSPEC(70)
VSPEC(71)
VSPEC(72)
VSPEC(73)
VSPEC(74)
VSPEC(75)
VSPEC(76)
VSPEC(77)
VSPEC(78)
VSPEC(79)
VSPEC(80)
VSPEC(81)
VSPEC(82)
VSPEC(83)
VSPEC(84)
VSPEC(85)
VSPEC(86)
VSPEC(87)
VSPEC(88)
VSPEC(89)
VSPEC(90)
VSPEC(91)
VSPEC(92)
VSPEC(93)
VSPEC(94)
VSPEC(95)
VSPEC(96)
VSPEC(97)
VSPEC(98)
VSPEC(99)
VSPEC(100)
VSPEC(101)
VSPEC(102)
VSPEC(103)
VSPEC(104)
VSPEC(105)
VSPEC(106)
VSPEC(107)
VSPEC(108)
VSPEC(109)
VSPEC(110)
VSPEC(111)
VSPEC(112)
VSPEC(113)
VSPEC(114)
VSPEC(115)
VSPEC(116)
VSPEC(117)
VSPEC(118)
VSPEC(119)
VSPEC(120)
VSPEC(121)
VSPEC(122)
VSPEC(123)
VSPEC(124)
VSPEC(125)
VSPEC(126)
VSPEC(127)
VSPEC(128)
VSPEC(129)
VSPEC(130)
VSPEC(131)
VSPEC(132)
VSPEC(133)
VSPEC(134)
VSPEC(135)
#endif
#define VSTEP(n) vstep(P##n##_0, P##n##_1, P##n##_2, P##n##_3, P##n##_4, vbase);
#endif

void main()
{
    uint vbase = pc.in_base + uint(gl_VertexIndex) * pc.nin;
    for (int i = 0; i < 13; i++) {
        R[i] = vec4(0.0);
        O[i] = vec4(0.0);
    }
    O[3].w = 1.0; O[4].w = 1.0;
    O[9].w = 1.0; O[10].w = 1.0; O[11].w = 1.0; O[12].w = 1.0;
    a0 = 0;

#ifdef VSH_SPEC
    VSTEP(0)
    VSTEP(1)
    VSTEP(2)
    VSTEP(3)
    VSTEP(4)
    VSTEP(5)
    VSTEP(6)
    VSTEP(7)
    VSTEP(8)
    VSTEP(9)
    VSTEP(10)
    VSTEP(11)
    VSTEP(12)
    VSTEP(13)
    VSTEP(14)
    VSTEP(15)
#if VSH_STEPS > 16
    VSTEP(16)
    VSTEP(17)
    VSTEP(18)
    VSTEP(19)
    VSTEP(20)
    VSTEP(21)
    VSTEP(22)
    VSTEP(23)
    VSTEP(24)
    VSTEP(25)
    VSTEP(26)
    VSTEP(27)
    VSTEP(28)
    VSTEP(29)
    VSTEP(30)
    VSTEP(31)
#endif
#if VSH_STEPS > 32
    VSTEP(32)
    VSTEP(33)
    VSTEP(34)
    VSTEP(35)
    VSTEP(36)
    VSTEP(37)
    VSTEP(38)
    VSTEP(39)
    VSTEP(40)
    VSTEP(41)
    VSTEP(42)
    VSTEP(43)
    VSTEP(44)
    VSTEP(45)
    VSTEP(46)
    VSTEP(47)
    VSTEP(48)
    VSTEP(49)
    VSTEP(50)
    VSTEP(51)
    VSTEP(52)
    VSTEP(53)
    VSTEP(54)
    VSTEP(55)
    VSTEP(56)
    VSTEP(57)
    VSTEP(58)
    VSTEP(59)
    VSTEP(60)
    VSTEP(61)
    VSTEP(62)
    VSTEP(63)
#endif
#if VSH_STEPS > 64
    VSTEP(64)
    VSTEP(65)
    VSTEP(66)
    VSTEP(67)
    VSTEP(68)
    VSTEP(69)
    VSTEP(70)
    VSTEP(71)
    VSTEP(72)
    VSTEP(73)
    VSTEP(74)
    VSTEP(75)
    VSTEP(76)
    VSTEP(77)
    VSTEP(78)
    VSTEP(79)
    VSTEP(80)
    VSTEP(81)
    VSTEP(82)
    VSTEP(83)
    VSTEP(84)
    VSTEP(85)
    VSTEP(86)
    VSTEP(87)
    VSTEP(88)
    VSTEP(89)
    VSTEP(90)
    VSTEP(91)
    VSTEP(92)
    VSTEP(93)
    VSTEP(94)
    VSTEP(95)
    VSTEP(96)
    VSTEP(97)
    VSTEP(98)
    VSTEP(99)
    VSTEP(100)
    VSTEP(101)
    VSTEP(102)
    VSTEP(103)
    VSTEP(104)
    VSTEP(105)
    VSTEP(106)
    VSTEP(107)
    VSTEP(108)
    VSTEP(109)
    VSTEP(110)
    VSTEP(111)
    VSTEP(112)
    VSTEP(113)
    VSTEP(114)
    VSTEP(115)
    VSTEP(116)
    VSTEP(117)
    VSTEP(118)
    VSTEP(119)
    VSTEP(120)
    VSTEP(121)
    VSTEP(122)
    VSTEP(123)
    VSTEP(124)
    VSTEP(125)
    VSTEP(126)
    VSTEP(127)
    VSTEP(128)
    VSTEP(129)
    VSTEP(130)
    VSTEP(131)
    VSTEP(132)
    VSTEP(133)
    VSTEP(134)
    VSTEP(135)
#endif
#else
    for (uint s = 0u; s < 136u; s++) {
        uvec4 i0 = u[pc.prog_base + 2u * s];
        uvec4 i1 = u[pc.prog_base + 2u * s + 1u];
        uint ctl = i0.x;
        vstep(ctl, i0.y, i0.z, i0.w, i1.x, vbase);
        if (((ctl >> 26) & 1u) != 0u)
            break;
    }
#endif

    vec4 pos = R[12];
    float w = pos.w;
    vec2 ndc = pos.xy * pc.inv_size * 2.0 - 1.0;
    /* 2D (screen space, w == 1): keep 4:3 proportions around the centre --
     * except vertices on the screen's left/right edge (full-screen quads:
     * fades, colour/blur passes), which stay at the edges of the 16:9 frame. */
    if (pc.squeeze_all > 0.5)
        ndc.x *= pc.squeeze2d;
    else if (w == 1.0 && pc.keep_edges < 1.5 && (pc.keep_edges < 0.5 || abs(ndc.x) < 0.999))
        ndc.x = ndc.x * pc.squeeze2d + pc.hud_shift;   /* HUD at the edges (vkr_backend.c) */
    /* Back to clip space: the program divided by w with RCC, whose
     * reciprocal is clamped to 1.884467e19 -- undo that, not 1/w. A vertex
     * almost exactly on the camera plane (|w| < 5.4e-20: the camera drifting
     * into the floor at the start gate) otherwise came back near x = y = 0,
     * the screen centre: the floor stretched to the vanishing point (the
     * rider) for a frame. Every other vertex gets ndc * w as before. */
    float rw = w == 0.0 ? 1.884467e19 : 1.0 / w;
    if (abs(rw) > 1.884467e19) rw = rw < 0.0 ? -1.884467e19 : 1.884467e19;
    gl_Position = vec4(ndc / rw, pos.z * pc.inv_zmax / rw, w);
    /* Vertex colours are clamped to 0..1 before interpolation (NV2A, xemu). */
    v_d0 = clamp(O[3], 0.0, 1.0); v_d1 = clamp(O[4], 0.0, 1.0);
    v_fog = vec4(fog_factor(O[5].x), 0.0, 0.0, 0.0);
    v_tex0 = O[9]; v_tex1 = O[10]; v_tex2 = O[11]; v_tex3 = O[12];
    v_gx = pos.x * pc.inv_size.x;
    /* The NV2A's point size tops out at 64 pixels (SET_POINT_SIZE is 6.3
     * fixed point; Xbox D3D's MaxPointSize is 64): a particle program whose
     * oPts grows near the camera -- the trick-multiplier pickup sparkle --
     * otherwise drew screen-sized sprites, 224 of them a frame, 50-100 ms of
     * GPU time at 5120x1440. */
    gl_PointSize = pc.point_params > 0.0 ? clamp(O[6].x, 1.0, 64.0) * pc.point_params : pc.point_size;
}
