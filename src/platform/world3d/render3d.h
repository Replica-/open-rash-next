/* world3d\render3d.h - the true-3D world renderer's Direct3D 11 back end (analysis\TRUE3D_PROJECT.md M3 / M4).  Header-only (static functions).
 *
 * Draws on the ID3D11Device of the SDL3 renderer (SDL_PROP_RENDERER_D3D11_DEVICE_POINTER) into the ID3D11Texture2D of an SDL target texture, with its
 * own depth buffer.  Commands are recorded on a deferred context and executed with RestoreContextState = TRUE, so the SDL renderer's own device state is
 * untouched (call SDL_FlushRenderer first so SDL's queued drawing comes before ours).  Without deferred-context support it draws on the immediate context;
 * SDL_FlushRenderer invalidates SDL's cached state, so SDL sets everything again on its next draw.
 * Shaders are HLSL compiled at start-up by d3dcompiler_47.dll (part of Windows).
 * Textures: RGBA8 with a full mip chain, sampled anisotropic 8x; colour key = alpha < 0.5 discarded (sprites / billboards).
 */
#ifndef RR_RENDER3D_H
#define RR_RENDER3D_H
#define COBJMACROS
#define CINTERFACE
#include <d3d11.h>
#include <d3dcompiler.h>
#include "fsr1/upscale_cso.h"
#include <string.h>
#include <stdlib.h>

typedef struct R3Vert { float x, y, z; float u, v; unsigned rgba; float tex; float ox, oy; } R3Vert;   /* = C3Vert (course3d.h); ox, oy = billboard offset (camera right, world up) */
enum { R3_MAXTEX = 4096, R3_MAXEXT = 2048, R3_EXT = 0x100000 };

#define R3_NVAR 4   /* the world's shaders: 0 = the one for everything, 1..3 = for one kind of weather (R3_Var) */
typedef struct R3 {
    ID3D11Device *dev;
    ID3D11DeviceContext *imm, *ctx;     /* ctx = deferred context (or imm) */
    int deferred;
    ID3D11VertexShader *vs; ID3D11PixelShader *ps, *psGlow, *psLens; ID3D11InputLayout *il; ID3D11BlendState *bsAdd, *bsShadow, *bsLens, *bsSmoke; ID3D11DepthStencilState *dsShadow;
    ID3D11Buffer *cb, *vbStatic, *vbDyn, *vbLive; int nStatic, capDyn, nLive, capLive;
    ID3D11PixelShader *psSkirt, *psVar[R3_NVAR], *psNow;   /* psVar: the world's shader for one kind of weather (R3_Var), psNow = this frame's */
     ID3D11RasterizerState *rs; ID3D11DepthStencilState *dsOn, *dsTest; ID3D11BlendState *bsOff, *bsAlpha; ID3D11SamplerState *smp;
    ID3D11Texture2D *depth; ID3D11DepthStencilView *dsv; int dw, dh;
    ID3D11Texture2D *rfDepth; ID3D11DepthStencilView *rfDsv; ID3D11RenderTargetView *rfRtv; ID3D11ShaderResourceView *rfSrv; int rw, rh;   /* the puddles' mirror picture (R3Frame.reflect), half size */
    ID3D11ShaderResourceView *tex[R3_MAXTEX]; int ntex;
    ID3D11ShaderResourceView *ext[R3_MAXEXT]; int next;   /* views of textures owned by others (R3_External), batch tex = R3_EXT + index; released by R3_ExternalClear */
    ID3D11ShaderResourceView *white;
    ID3D11ShaderResourceView *snowN;   /* the snow's noise (R3_SnowNoise), t8 */
    ID3D11ShaderResourceView *waterN;   /* the sea's bump map (R3_WaterNormals), t4 */
    ID3D11Texture2D *shTex; ID3D11DepthStencilView *shDsv; ID3D11ShaderResourceView *shSrv; ID3D11Texture2D *sqTex; ID3D11DepthStencilView *sqDsv; ID3D11ShaderResourceView *sqSrv;   /* (sq: the trees', poles' and riders' own, for the sprites: R3Frame.cardVP) */ ID3D11SamplerState *smpCmp; ID3D11VertexShader *vsSh; ID3D11PixelShader *psSh;   /* the sun's shadow map (R3Frame.shadow) */
    ID3D11VertexShader *vsGrass; ID3D11PixelShader *psGrass; ID3D11InputLayout *ilGrass; ID3D11Buffer *vbGrass, *cbGrass;   /* the grass tufts (R3_SetGrass) */
    ID3D11VertexShader *vsRain, *vsSpray; ID3D11PixelShader *psRain, *psSpray; ID3D11Buffer *cbRain;   /* the rain (R3_Rain) */
    ID3D11Query *qDis[4], *qTs[4][6]; int qi, qMade;   /* GPU timestamps of the passes (RR_PROFILE: R3_GpuTimes) */
    char err[512];
    ID3D11VertexShader *vsUp; ID3D11PixelShader *psEasu, *psRcas; ID3D11SamplerState *smpUp; ID3D11Buffer *cbUp; ID3D11Texture2D *upTex; ID3D11RenderTargetView *upRtv; ID3D11ShaderResourceView *upSrv; int upW, upH;   /* AMD FSR 1 (R3_Upscale) */
    D3D11_SAMPLER_DESC smpDesc; float lodUp;   /* smp as made; the mip bias added now (R3_LodUp) */
} R3;

typedef struct R3Tuft { float x, y, z; unsigned rgba; float th, dens, sz, htf; } R3Tuft;   /* a grass tuft (r3_hlsl vsgrass): sz < 0 = mirrored */
typedef struct R3Batch { int first, count, tex; int alpha; } R3Batch;   /* tex = index from R3_Texture (-1 = flat colour); alpha = blended, depth not written (3 = added: light halos; 4 = a shadow: darkens, once per pixel - stencil) */

static const char r3_hlsl[] =
    "cbuffer C : register(b0) { row_major float4x4 vp; float4 fogc; float4 fogp; float4 right; float4 eye; float4 tint; float4 litC; float4 lp[16]; float4 lc[16];\n"
    "  float4 spP[6]; float4 spD[6]; float4 spC[6]; float4 trkC; float4 fadC; float4 wat; float4 rflC; float4 sun; float4 opt; row_major float4x4 svp; float4 shp; float4 tnAC; float4 tnD; float4 tnB; float4 tnE; float4 tnP[8]; float4 tnW[8]; row_major float4x4 svq; float4 shq; };\n"   /* svp / shp: the sun's shadow map (R3Frame.shadow): its view-projection, strength, 1 / size, bias; spot lights (the bikes' headlights): position + range, direction + cos outer, colour + cos inner; trk.x = 1 / the tracks map's size, y = their strength, z = spots, w = night;
                                                                                                fad = distance fade start, 1 / its length (0 = none), rain puddles, time (s); wat = the sky colour water reflects, sun glints;
                                                                                                rfl = the mirror plane's height, 1 = this is the mirror pass, 1 / target size (0 = no mirror picture: puddles show the sky only) */
    /* the world's shader made for one kind of weather (R3_Var): what that weather has not got is 0 here, and the compiler leaves its code out - the same picture, less to run.  VAR 0 = everything,
       1 = a dry day, 2 = dry with lamps / headlights (night), 3 = snow; no tunnel in 1..3.  (GPU time of the world, 2026-12-25: day -10%, night -5%, snow -3%; one for rain gained nothing) */
    "#if VAR == 0\n#define V_L 1\n#define V_W 1\n#define V_S 1\n#define V_T 1\n#elif VAR == 1\n#define V_L 0\n#define V_W 0\n#define V_S 0\n#define V_T 0\n#elif VAR == 2\n#define V_L 1\n#define V_W 0\n#define V_S 0\n#define V_T 0\n"
    "#else\n#define V_L 1\n#define V_W 0\n#define V_S 1\n#define V_T 0\n#endif\n"
    "static float4 lit = float4(V_L ? litC.x : 0, V_S ? litC.y : 0, litC.zw), trk = float4(trkC.xy, V_L ? trkC.z : 0, V_L ? trkC.w : 0), fad = float4(fadC.xy, V_W ? fadC.z : 0, fadC.w), rfl = V_W ? rflC : 0, tnA = float4(tnAC.xyz, V_T ? tnAC.w : 0);\n"
    "#define FXD (opt.z > 0 ? opt.z : 7000)\n"   /* the effects' reach (R3Frame.opt[2]: True 3D detail > Effects distance; 0 = not given: 7000) */
    "struct VI { float3 p : POSITION; float2 t : TEXCOORD0; float4 c : COLOR; float k : TEXCOORD1; float2 o : TEXCOORD2; };\n"
    "struct VO { float4 p : SV_Position; float2 t : TEXCOORD0; float4 c : COLOR; float d : TEXCOORD1; float3 w : TEXCOORD2; float3 r : TEXCOORD3; float b : TEXCOORD4; };\n"   /* r: w from the eye - near nought, so its derivatives are exact (w is up to 600000: they jittered) */
    "Texture2D T : register(t0); Texture2D K : register(t1); Texture2D Rf : register(t2); Texture2D Sm : register(t3); Texture2D Wn : register(t4); Texture2D Mk : register(t5); Texture2D Fl : register(t6); Texture2D Sq : register(t7); Texture2D Sn : register(t8); SamplerState S : register(s0); SamplerComparisonState SC : register(s1);\n"
    "VO vsshadow(VI i) { VO o; o.b = 0; o.t = i.t; o.c = i.c; o.d = 0; o.w = i.p; o.r = 0;\n"   /* the shadow map's pass (the sun's view, svp in vp): only the buildings' walls cast (vertex */
    "  o.p = all(i.o == 0) ? mul(float4(i.p, 1), vp) : float4(0, 0, -1, 1); return o; }\n"   /* alpha 254, not billboards: the trees / lamps have their own) */
    "float4 psshadow(VO i) : SV_Target { float3 n = cross(ddx(i.w), ddy(i.w)); if (T.Sample(S, i.t).a * i.c.a < 0.08 || abs(n.y) > 0.8 * length(n) || abs(i.c.a - 0.9098) < 0.002 && i.t.x >= 95) discard; return 0; }\n"   /* (232 with u from 96: course3d.h C3_PenBank) */   /* (what lies flat casts nothing: the ground, the road over its verge - all of the verges were dark) */
    "VO vsmain(VI i) { VO o; o.b = any(i.o != 0) ? 1 : 0; float3 w = i.p + right.xyz * i.o.x + float3(0, i.o.y, 0);\n"   /* billboards: upright, facing the camera */
    "  if (lit.w > 0) { o.p = float4(i.p, 1); o.w = float3(i.k, i.o.x, i.o.y); o.r = o.w - eye.xyz; o.d = length(o.r); o.t = i.t; o.c = i.c; if (i.t.x > 15.5) { o.t.x -= 16; o.b = 2; } return o; }\n"   /* (u + 16: a rider, a police rider, a car - the shadows fall on it, below) */   /* lit.w: clip-space vertices (the sprites pass), (k, o) = their place in the world (lights, fog) */
    "  if (eye.w > 0 && any(i.o != 0)) { float3 d = w - eye.xyz; float l = length(d), bb = abs(i.c.a - 0.9294) < 0.0015 ? 25 : i.t.x > 39.5 && i.t.x < 41.5 || i.t.x > 29.5 && i.t.x < 31.5 && i.c.a > 0.99 ? 40 : eye.w; w = eye.xyz + d * (max(l - bb, l * 0.5) / l); }\n"   /* (grass tufts, vertex alpha 237 (world3d.inc W3Grass): only 25 - the rails and fences in front of them still cover them) */   /* (people on the beach, u 40 .. 41 (course3d.h C3_BeachPerson): 40 - with the rest's 400 they came through the promenade's wall, 2026-12-29) */   /* billboards: eye.w units nearer along the view ray (same place on screen): the ground / a rail just in front of the foot cannot cover them (the game draws sprites over their surroundings) */
    "  else if (eye.w > 0 && abs(i.c.a - 0.984) < 0.002) { float3 d = w - eye.xyz; float l = length(d); w = eye.xyz + d * (max(l - 160, l * 0.7) / l); }\n"   /* a shadow on the ground (world3d.inc): a little nearer too - the hillside beside the road rises above the caster's foot */
    "  if (abs(i.c.a - 0.980) < 0.0015 && lit.y > 0) w.y -= i.t.y * 0.88 * Fl.SampleLevel(S, i.p.xz * trk.x, 0).r;\n"   /* a snow bank: ridden flat along the wheels' way (Fl: world3d.inc TbStamp; t.y = its height) */
    "  if (shp.w > 0 && (abs(i.c.a - 0.8784) < 0.0015 && i.t.x == 9.5 || any(i.o != 0) && i.t.x >= 40)) w.y -= 700 * saturate((length(w.xz - eye.xz) - shp.w) / 1500 + 1);\n"   /* what people bring to the beach (course3d.h C3_BeachMark): sunk under the sand past shp.w */
    "  o.p = mul(float4(w, 1), vp); o.t = i.t; o.c = i.c; o.d = o.p.w; o.w = w; o.r = w - eye.xyz; return o; }\n"
    /* the grass tufts (user 2026-12-25 "I want to do more tuffs drawing distance to remove the popin on both steam deck and pc"): all the course's in one buffer, one instance each (R3Tuft), six
       corners made here.  gP = the reach, where it starts to thin out, the least half width per unit of distance.  Thinning: fewer and fewer towards the reach's end, a tuft growing up out of the
       ground to its size as the density climbs past its own threshold (g.x; g.y = the most there) */
    "cbuffer Gr : register(b1) { float4 gP; };\n"
    "struct GI { float3 p : POSITION; float4 c : COLOR; float4 g : TEXCOORD0; uint k : SV_VertexID; };\n"
    "VO vsgrass(GI q) { VO o; o.b = 1; VI i; float d = length(q.p.xz - eye.xz), dn = q.g.y * saturate((gP.x - d) / (gP.x - gP.y)), sz = max(abs(q.g.z), d * gP.z), ht = sz * q.g.w;\n"
    "  if (q.g.x >= dn) { o.p = float4(0, 0, -1, 1); o.t = 0; o.c = 0; o.d = 0; o.w = 0; o.r = 0; return o; }\n"
    "  if (dn < q.g.y) { float g = smoothstep(0, 1, (dn - q.g.x) / (0.3 * q.g.y)); ht *= g; sz *= 0.5 + 0.5 * g; }\n"
    "  bool lf = q.k == 0 || q.k == 1 || q.k == 4, bt = q.k == 0 || q.k == 2 || q.k == 3; i.p = q.p - float3(0, 1, 0); i.o = float2(lf ? -sz : sz, bt ? 0.01 : ht);\n"
    "  i.t = float2(lf == (q.g.z < 0) ? 1 : 0, bt ? 1 : 0); i.c = q.c; i.k = 0; return vsmain(i); }\n"
    "float H(float2 p) { return frac(sin(dot(p, float2(12.9898, 78.233))) * 43758.5453); }\n"
    "float Fog(float d, float3 w) { float f = saturate((d - fogp.x) * fogp.y) * fogp.z; if (fogc.w != 0) f *= saturate((eye.y + fogc.w - w.y) / 420) * 0.85 + saturate((d - fogp.x) * fogp.y * 0.25) * 0.15; return f; }\n"   /* fogc.w != 0: ground mist, lying up to fogc.w over the eye (a little haze above it far off) */
    "float N(float2 p) { float2 f = frac(p), q = floor(p); f = f * f * (3 - 2 * f); return lerp(lerp(H(q), H(q + float2(1, 0)), f.x), lerp(H(q + float2(0, 1)), H(q + 1), f.x), f.y); }\n"
    "float Hu(float2 q) { uint2 u = (uint2)(int2)q; uint h = u.x * 374761393u + u.y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return (h & 65535u) / 65535.0; }\n"   /* integer hash noise: the same */
    "float Nu(float2 p) { float2 f = frac(p), q = floor(p); f = f * f * (3 - 2 * f); return lerp(lerp(Hu(q), Hu(q + float2(1, 0)), f.x), lerp(Hu(q + float2(0, 1)), Hu(q + 1), f.x), f.y); }\n"   /* in C (world3d.inc W3PuddleAt) */
    /* the snow's own noise (user 2026-12-25 "the tyre tracks ... looks abit pixelayted and dirty", "even the snow looks pixelated"): a random slope at each point of the grid instead of a random
       height (Nu: squares show through), each octave turned out of line with the last; about 0 .. 1, 0.5 in the middle */
    /* ... worked out once into a picture (R3_SnowNoise: 64 x 64 points of the grid, wrapping; r = the height - 0.5, g b = its slope / 4) and looked up here: the snow on a road took some 15 of these a
       pixel, each ~55 instructions with 8 whole-number multiplies - the heaviest thing in the world on the Steam Deck (user 2027-01-02 "Yes, speed it up": Sierra at night in snow 53 fps) */
    "float2 Hg(float2 q) { uint2 u = (uint2)(int2)q; uint h = u.x * 374761393u + u.y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return float2(h & 255u, (h >> 8) & 255u) / 127.5 - 1; }\n"
    "float Sg(float2 p) { return 0.5 + Sn.SampleLevel(S, p / 64, 0).r; }\n"
    "float2 R1(float2 p) { return float2(p.x * 0.80 - p.y * 0.60, p.x * 0.60 + p.y * 0.80); }\n"
    "float2 R2(float2 p) { return float2(p.x * 0.28 + p.y * 0.96, p.y * 0.28 - p.x * 0.96); }\n"
    /* the riders' tracks (world3d.inc TkStamp, cells of 4 units): how near the tyre's way, cut at its width */
    "float Tk(float2 p) { return smoothstep(0.57, 0.75, K.SampleLevel(S, p * trk.x, 0).r); }\n"
    /* the snow's relief: drifts, lumps, clods, grain (the fine ones near only) - its slope, worked out with the noise itself (2026-12-25, profile: it was the noise's height at three places, 12 noises a pixel,
       snow's heaviest part on the GPU); the smaller lumps fade out as they shrink to a pixel */
    "float2 Sd(float2 p) { return Sn.SampleLevel(S, p / 64, 0).gb * 4; }\n"
    "float3 SnN(float2 p, float d) { float2 g = 0, k; [branch] if (d < 9000) { float e = (1.5 + d * 0.006) / 45; g = Sd(p / 330 + 3.1) * (34 / 330.0); k = Sd(R1(p) / 74 + 6.7) * (11 / 74.0) / (1 + e * e); g += float2(k.x * 0.80 + k.y * 0.60, k.y * 0.80 - k.x * 0.60);\n"
    "    [branch] if (d < 2600) { e *= 3.9; k = Sd(R2(p) / 19 + 1.3) * (2.6 / 19) * saturate(1 - d / 2600) / (1 + e * e); g += float2(k.x * 0.28 - k.y * 0.96, k.y * 0.28 + k.x * 0.96); }\n"
    "    [branch] if (d < 900) { k = Sd(R1(p) / 5.5 + 9.1) * (0.6 / 5.5) * saturate(1 - d / 900) * 0.8; g += float2(k.x * 0.80 + k.y * 0.60, k.y * 0.80 - k.x * 0.60); } }\n"
    "  return float3(-g.x, 0, -g.y) * 1.4 * saturate(1 - d / 9000); }\n"
    /* real gravel (GRAVELHD.png: modelled stones, 384 units a tile, height in alpha 0.6 .. 1): Gv = colour and height at world place p, now and then a quarter turned and shifted so no copy shows */
    "float4 Gv(float2 p, float2 gx, float2 gy, float tn) { p /= 384; gx /= 384; gy /= 384; if (tn > 0) { p = float2(-p.y, p.x) + float2(0.37, 0.61); gx = float2(-gx.y, gx.x); gy = float2(-gy.y, gy.x); } float4 g = T.SampleGrad(S, p, gx, gy); g.a = saturate((g.a - 0.6) * 2.5); return g; }\n"
    /* loose stones thrown over p, fewer as w goes 0 .. 1: three sizes, each one round-ish, lit, with its shadow (a 1 = a stone or its shadow here, 0 = none); px = a pixel's size there */
    "float4 Ls(float2 p, float w, float3 ld, float px) { float k = saturate(1 - w); k *= sqrt(k); float3 hit = 0, hv = 0; float sh = 0; float2 so = ld.xz / max(ld.y, 0.45) * 0.55;\n"
    "  [loop] for (int q = 0; q < 3; q++) { float cs = q == 0 ? 9 : q == 1 ? 16 : 27; float2 sp = p + q * float2(37.3, 61.7), ce = floor(sp / cs); float h0 = Hu(ce + q * 101), h1 = frac(h0 * 57.31), h2 = frac(h0 * 211.7), h3 = frac(h0 * 977.3), r = cs * (0.17 + 0.17 * h1) * saturate((cs * 0.8 - px) / (cs * 0.4) + 0.02);\n"
    "    if (h0 < (q == 0 ? 0.80 : q == 1 ? 0.50 : 0.22) * k && px < cs * 0.8) { float2 d = (sp - (ce + 0.5) * cs - (float2(h2, h3) - 0.5) * (cs - 2.9 * r)) / r, m = float2(1.0 + 0.5 * h2, 1.0 + 0.5 * h3), e = d + so;\n"
    "      float l = length((d + 0.09 * sin(d.yx * 3.1 + h1 * 9)) * m); if (l < 1) { hit = float3(d, l); hv = float3(1, h2, h3); } sh = max(sh, length((e + 0.09 * sin(e.yx * 3.1 + h1 * 9)) * m) < 1 ? 1 : 0); } }\n"
    "  float3 n = normalize(float3(hit.x, 0.35 + sqrt(saturate(1 - hit.z * hit.z)) * 0.9, hit.y)), bc = lerp(float3(0.38, 0.365, 0.345), float3(0.64, 0.61, 0.56), hv.y) * (hv.z > 0.97 ? float3(1.04, 0.90, 0.78) : 1);\n"
    "  return hv.x > 0 ? float4(bc * (0.60 + 0.55 * saturate(dot(n, ld)) / max(ld.y, 0.45)) * (0.88 + 0.24 * Nu(p * 0.8)), 1) : float4(0.085, 0.085, 0.09, sh); }\n"
    "float4 psmain(VO i) : SV_Target {\n#if TUFT\n  i.c.a = 237.0 / 255;\n#endif\n"   /* (psgrass: this shader for tufts alone - all the rest of it falls away) */
    "  float2 sz, dx = ddx(i.t), dy = ddy(i.t), uv = i.t; float3 n = cross(ddx(i.r), ddy(i.r)); T.GetDimensions(sz.x, sz.y);\n"   /* (by r, not w: w's jitter put a grain on what is close - the tram, City 4775) */
    "  if (abs(i.c.a - 0.984) < 0.002) { float2 o1 = (abs(dx) + abs(dy)) * 1.5; float s = (T.SampleGrad(S, i.t, dx, dy).a * 2 + T.SampleGrad(S, i.t + o1, dx, dy).a + T.SampleGrad(S, i.t - o1, dx, dy).a\n"   /* a shadow (vertex alpha 251, world3d.inc */
    "    + T.SampleGrad(S, i.t + float2(o1.x, -o1.y), dx, dy).a + T.SampleGrad(S, i.t - float2(o1.x, -o1.y), dx, dy).a) / 6; if (s < 0.2) discard;\n"                                   /* W3Shadows): the sprite's coverage, a */
    "    return float4(0, 0, 0, saturate(s * 1.4) * i.c.r * (1 - Fog(i.d, i.w))); }\n"                                                                                                 /* little soft; i.c.r = how dark */
    "  if (abs(i.c.a - 0.980) < 0.0015 && (lit.y <= 0 || lit.y * 1.6 - 0.35 < Nu(i.w.xz / 170 + 4.7) * 0.35 + Nu(i.w.xz / 31 + 1.1) * 0.30 + Nu(i.w.xz / 7 + 2.3) * 0.35)) discard;\n"   /* (grain by grain, and only once the snow lies: a third of the way it stood in big smooth-edged sheets like poured metal - user 2026-12-28, the sweep's 8) */   /* a snow bank by the road (vertex alpha 250, course3d.h C3_SnowBank): only while it snows (as it comes on: in patches first) */
    "  if (TUFT == 0 && right.w > 0 && !((i.b > 0.5 || abs(i.c.a - 0.9098) < 0.0015) && sz.y >= 500 && lit.w <= 0) && !(i.t.x > 255 && i.t.x < 500 && i.c.a > 0.998)) { float2 tc = i.t * sz; float m = max(length(dx * sz), length(dy * sz));\n"   /* right.w = crisp: a magnified texel (bigger than a pixel); not a boardwalk (its u + 256, course3d.h C3_BoardStrip): its gaps moired */
    "    uv = lerp(i.t, (floor(tc) + 0.5) / sz, saturate((1 - m) * 4)); dx *= 0.4; dy *= 0.4; }\n"       /* in its own colour, as the game draws (unfiltered); minified: a sharper mip (the game */
                                                                                                       /* has none: its ground's grain is the full texture's) */
    "  if (abs(i.c.a - 0.9098) < 0.0015 || abs(i.c.a - 0.9294) < 0.0015) { float m = 0.5 * max(abs(dx.y), abs(dy.y)) + 0.5 / sz.y; uv.y = clamp(uv.y, m, 1 - m); }\n"   /* a cut-out picture standing up (vertex alpha 232, course3d.h C3_CUTV): v kept a footprint off its top / bottom - the wrap took the other edge's texels in (a thin dark line over far hedges) */
    "  if (abs(i.c.a - 0.9137) < 0.0015) uv.y -= fad.w * 0.55;\n"   /* a waterfall (vertex alpha 233, course3d.h C3_Waterfalls): its streaks run down (and out, across the stream) */
    "  float4 c = T.SampleGrad(S, uv, dx, dy) * i.c;\n"
    "  if (abs(i.c.a - 0.8863) < 0.0015) { if (Mk.SampleGrad(S, i.t, dx, dy).a < 0.5) discard; c.a = T.SampleGrad(S, uv, dx, dy).a; }\n"   /* a masked overlay (vertex alpha 226, the sprites pass: R3Frame.dynMasks): a rider's picture again over his weapon, only where the
                                                                                                                                             pose's mask (t5) says it is in front - the fist over the handle, the helmet / bike over the weapon on his back (hdrider.inc HrOccluder) */
    "  bool gvl = abs(i.c.a - 0.9373) < 0.0015 && i.t.x > 512; float gvs = 1;\n"
    "  if (gvl) { float2 p = i.w.xz, gx = ddx(p) * 0.7, gy = ddy(p) * 0.7; float tn = Nu(p / 210 + 3.7) * 0.7 + Nu(p / 37 + 8.1) * 0.3 > 0.5 ? 1 : 0, near = saturate(1.25 - i.d / 1600);\n"
    "    [branch] if (i.t.x > 2560) { float so = i.t.x - 3072, fp = max(length(gx), length(gy)); if (so > 1.0) { discard; return 0; } fp = fp; if (so > 0.80) near = 0; }\n"   /* (the spill: nothing there to see - left before the work) */
    "    float3 V = normalize(eye.xyz - i.w), ld = sun.w > 0 ? sun.xyz : normalize(float3(0.3, 1, 0.2));\n"
    "    float4 g = Gv(p, gx, gy, tn); [branch] if (near > 0) { float2 st = -V.xz / max(V.y, 0.25) * 6.0 * near / 8; float lv = 1, hp = g.a, lp = 1; for (int q = 0; q < 8 && g.a < lv; q++) { hp = g.a; lp = lv; lv -= 1.0 / 8; p += st; g = Gv(p, gx, gy, tn); }\n"
    "      { float b = lp - hp, a1 = g.a - lv; p -= st * saturate(a1 / max(a1 + b, 1e-3)) * (lv < 1 ? 1 : 0); g = Gv(p, gx, gy, tn); }\n"   /* seen in depth: the stones hide the gaps behind them, */
    "      float2 e = float2(0.55, 0); float hx = Gv(p + e, gx, gy, tn).a - Gv(p - e, gx, gy, tn).a, hz = Gv(p + e.yx, gx, gy, tn).a - Gv(p - e.yx, gx, gy, tn).a, sh = 0; float2 sd = ld.xz / max(ld.y, 0.35);\n"
    "      sh = max(Gv(p + sd * 1.6, gx, gy, tn).a - g.a - 0.22, Gv(p + sd * 3.6, gx, gy, tn).a - g.a - 0.50); float3 bn = normalize(float3(-hx, 0.42, -hz));\n"   /* each lit by the sun, its shadow on the next */
    "      float lt = (0.56 + 0.52 * saturate(dot(bn, ld)) / max(ld.y, 0.35)) * (1 - 0.55 * saturate(sh * 3) * saturate(sun.w)); gvs = lerp(1, lt, near); }\n"
    "    c.rgb = g.rgb * i.c.rgb * gvs * (0.90 + 0.20 * Nu(i.w.xz / 700 + 5)) * (0.94 + 0.12 * Nu(i.w.xz / 95 + 2)); c.a = 1;\n"
    "    if (i.t.x > 1536) { float s = i.t.x - 2048, t = i.t.y * 6.2832, m = 0.60 + 0.6 * (0.21 * sin(t + 1.3) + 0.13 * sin(2 * t + 0.4) + 0.07 * sin(5 * t + 2.2) + 0.035 * sin(11 * t + 0.9)) + (g.a - 0.38) * 0.45 + (Nu(i.w.xz / 9) - 0.5) * 0.25; c.a = s < 0.05 || (s < m && s < 0.95) ? 1 : 0;\n"
    "      float px = max(length(gx), length(gy)) / 0.7, w = s * 0.95 + (Nu(p / 70 + 3) - 0.5) * 0.6; bool rd = i.t.x > 2560;\n"   /* loose stones on beyond it; rd: */
    "      if (rd) { s = i.t.x - 3072; w = s + (Nu(p / 230 + 1.7) - 0.5) * 0.55 + (Nu(p / 52 + 6.1) - 0.5) * 0.35; c.a = s < 1.1 && g.a > 0.16 + (w - 0.06) * 2.0 ? 1 : 0; }\n"   /* spilt on the road (C3_GravelSpill): thick at the very edge, over the line here and there, then loose stones, fewer and fewer, */
    "      [branch] if (c.a < 0.5 && s < (rd ? 1.1 : 0.97)) { float4 l = Ls(p, w, ld, px); if (l.a > 0.5) { c.rgb = l.rgb * i.c.rgb; c.a = 1; }\n"
    "        else if (rd) { float cz = 0.9 * exp2(ceil(log2(max(1.0, px * 0.85 / 0.9)))); float kf = saturate(1 - w); if (Hu(floor(p / cz)) < 0.40 - 0.55 * saturate(w) + 0.14 * kf * sqrt(kf) * saturate((px - 3.0) / 12.0)) { c.rgb = lerp(float3(0.36, 0.34, 0.31), float3(0.52, 0.49, 0.44), Hu(floor(p / cz) + 7)) * i.c.rgb; c.a = 1; } } } } }\n"   /* grit between them */
    "  if (i.t.x > 2560 && i.t.x < 3080 && i.c.b < i.c.r * 0.66 && i.c.g < i.c.r * 0.92 && i.c.g > i.c.r * 0.78) c.rgb = float3(0.90, 0.76, 0.54) * (0.72 + 0.42 * saturate(dot(c.rgb, 0.6) / max(i.c.r, 0.05))) * i.c.r / 0.886;\n"   /* (the Pacific's sand blown over the road's edge - course3d.h SAND OVER THE ROAD: the spill's grains in the sand's colour, told by their tint) */
    "  float3 c0 = c.rgb;\n"   /* (the texel as painted, before the light: a neon tube's own colour - below) */
    "  float wA = 1, wpx = max(length(ddx(i.w.xz)), length(ddy(i.w.xz))); [branch] if (abs(i.c.a - 0.9137) < 0.0015) { float2 q = i.t; float t = fad.w;\n"   /* water of a waterfall, see-through (user 2026-12-27 "Improve them"): u from 8 the pool at its foot, from 2 the thin strands in front, else the fall */
    "    [branch] if (q.x > 31.9) { float2 w = i.w.xz; float px = wpx, n0 = Nu(w / 620), n1 = Nu(w / 170 + t * 0.07), n2 = lerp(Nu(w / 60 - t * 0.12), 0.5, saturate(px / 45 - 0.5)), n3 = lerp(Nu(w / 21 + t * 0.15), 0.5, saturate(px / 15 - 0.5)), fl = n1 * 0.38 + n2 * 0.36 + n3 * 0.26;\n"   /* a beach's waves (course3d.h C3_BeachWash): */
    "      float ph = t / 7.0 + q.x, s = frac(ph), v = q.y + (n0 - 0.5) * 0.22 * saturate(q.y * 3), x = frac(max(v, 0) / 0.85 + ph + (n1 - 0.5) * 0.10), sea = step(0, q.y), cv = exp(-x * 3.4) * smoothstep(1.0, 0.95, x) * saturate(1.8 - v) * 1.05 + exp(-max(v, 0) / 0.16) * 0.25;\n"   /* rolling in, */
    "      float a = max(-q.y, 0) + (n0 - 0.5) * 0.26 + (n1 - 0.5) * 0.10, f = sin(3.14159 * pow(s, 0.55)) * (0.55 + 0.35 * Nu(float2(floor(ph) * 7.3, 0) + w / 1900)), d = f - a, in1 = smoothstep(0, 0.02, d);\n"   /* running up the sand (f: how far) and drawing back, no two as far */
    "      float cs = in1 * (exp(-max(d, 0) * 16) * (1.05 - 0.45 * s) + exp(-max(d, 0) * 3) * 0.42 * (1 - 0.6 * s)), c1 = saturate(lerp(cs, cv, sea)), fo = smoothstep(0.76 - c1 * 0.64, 1.04 - c1 * 0.58, fl); fo = lerp(fo, c1 * 0.6, saturate(px / 60 - 0.4)) * 0.93;\n"
    "      float fa2 = lerp(in1 * lerp(0.85, 0.34, saturate(a * 2.2)), 0.85 * saturate(1 - q.y / 0.55), sea), ws = (1 - sea) * 0.72 * smoothstep(1.02, 0.70, a); float3 fc = lerp(float3(0.33, 0.52, 0.56), float3(0.22, 0.42, 0.55), saturate(q.y / 0.5 + 0.5 - a));\n"   /* the thin water over the sand, the shallows; wet sand where it has been */
    "      float3 sd = lerp(float3(0.37, 0.27, 0.18), float3(0.50, 0.38, 0.25), n1 * 0.5 + n2 * 0.3 + n3 * 0.2) * lerp(1, 0.86, in1); float la = fa2 + (1 - fa2) * ws;\n"   /* (the sand where it has been: wet, mottled - over the painted strip's grid) */
    "      float3 lc = (fc * fa2 + sd * (1 - fa2) * ws) / max(la, 0.001); wA = fo + (1 - fo) * la; c.rgb = (float3(0.90, 0.96, 1.0) * fo + (1 - fo) * la * lc) / max(wA, 0.001) * i.c.rgb; wA *= smoothstep(1.9, 1.5, q.y) * smoothstep(-1.0, -0.94, q.y); }\n"
    "    else [branch] if (q.x > 15.9) { float2 w = i.w.xz; float n0 = Nu(w / 520), px = wpx, n1 = Nu(w / 170 + t * 0.10), n2 = lerp(Nu(w / 62 + float2(-t * 0.22, t * 0.13)), 0.5, saturate(px / 45 - 0.5)), n3 = lerp(Nu(w / 23 + t * 0.3), 0.5, saturate(px / 16 - 0.5));\n"   /* the surf at the coast's rocks (course3d.h C3_SurfBand): */
    "      float v = q.y + (n0 - 0.5) * 0.26, s = frac(t / 5.5 + q.x), x = frac(max(v, 0) / 0.62 + t / 5.5 + q.x + (n1 - 0.5) * 0.14), near = saturate(1.35 - v), v0 = max(v, 0), fl = n1 * 0.40 + n2 * 0.35 + n3 * 0.25;\n"   /* waves rolling in (x: how far behind the crest), */
    "      float cv = saturate(exp(-x * 3.2) * smoothstep(1.0, 0.94, x) * near * 1.0 + exp(-v0 / 0.13) * 0.45 + exp(-s * 2.2) * exp(-v0 / (0.14 + 0.55 * s)) * 0.9), fo = smoothstep(0.74 - cv * 0.62, 1.06 - cv * 0.56, fl); fo = lerp(fo, cv * 0.62, saturate(px / 60 - 0.4));\n"   /* foam left behind them, the churn along the rock, the burst as each lands washing back out */
    "      c.rgb = lerp(float3(0.55, 0.72, 0.80), float3(0.90, 0.96, 1.02), smoothstep(0.35, 0.8, fl + cv * 0.25)) * i.c.rgb; wA = fo * 0.92 * smoothstep(1.2, 0.95, q.y); }\n"
    "    else if (q.x > 7.9) { float u = q.x - 8, v = q.y * 1700; float2 fl = float2(u * 960, v - t * 110); float n0 = Nu(i.w.xz / 90 + t * 0.35), n1 = Nu(fl / 60 + n0 * 1.6), n2 = Nu(fl / 21 + float2(t * 0.7, 3)), n3 = Nu(fl / 8 + float2(9 - t * 1.1, 0));\n"   /* (ripples and foam, no streaks: user 2026-12-27 "i dont think the water should be streaky once it hits the bottom") */
    "      float rp = n1 * 0.45 + n2 * 0.33 + n3 * 0.22, fr = pow(1 - saturate(normalize(eye.xyz - i.w).y), 3), fo = saturate(exp(-v / 190) * (0.55 + 1.3 * rp) - 0.10) + smoothstep(0.62, 0.78, rp) * 0.55 * exp(-v / 800);\n"
    "      c.rgb = lerp(lerp(float3(0.13, 0.25, 0.26), float3(0.27, 0.43, 0.44), rp), float3(0.62, 0.74, 0.82), saturate(fr * (0.25 + 0.5 * n2))); c.rgb = lerp(c.rgb, float3(0.95, 0.98, 1.0), saturate(fo)) * i.c.rgb;\n"
    "      wA = saturate(min(u, 1 - u) * 26 - n1 * 0.9 + 0.2) * lerp(0.84, 1, saturate(fo)); }\n"
    "    else { bool ft = q.x > 1.9; float u = ft ? q.x - 2 : q.x, v = q.y, pxu = max(abs(dx.x), abs(dy.x)), u2 = u + (Nu(float2(u * 6, v * 5 - t * 3.0)) - 0.5) * 0.035;\n"
    "      float a1 = Nu(float2(u2 * 26, v * 1.6 - t * 1.0)), a2 = lerp(Nu(float2(u2 * 85 + 3.1, v * 4 - t * 2.6)), 0.5, saturate(pxu * 60 - 0.4)), a3 = lerp(Nu(float2(u2 * 230 + 9.7, v * 11 - t * 6.8)), 0.5, saturate(pxu * 160 - 0.4)), a0 = Nu(float2(u2 * 9 + 5.2, v * 0.9 - t * 0.55)), d = a0 * 0.26 + a1 * 0.30 + a2 * 0.25 + a3 * 0.19, fo = smoothstep(0.30, 0.66, d);\n"   /* (streaks finer than a pixel evened out: no shimmer) */
    "      c.rgb = lerp(float3(0.46, 0.60, 0.68), float3(0.86, 0.95, 1.04), fo) * i.c.rgb;\n"
    "      float e = smoothstep(0, 0.17, min(u, 1 - u) - Nu(float2(u > 0.5 ? 7.5 : 2.5, v * 4 - t * 1.8)) * 0.05 - (1 - d) * 0.05); wA = e * (ft ? smoothstep(0.44, 0.70, d) * 0.7 : lerp(0.30, 0.95, fo)); }\n"
    "    if (wA < 0.01) discard; c.a = 1; }\n"   /* falling water (user note 2026-12-06 "dynamic water ... instead of a texture"): */
                                                                                                                                                                                      /* foam streaks of three speeds running down over deep water, made here each frame */
    "  if (abs(i.c.a - 0.9255) < 0.0015 && lit.w == 0 && rfl.y <= 0) { float b = smoothstep(0.32, 0.68, Nu(i.w.xz / 2300 + 31)); if (b > 0.002) c = lerp(c, T.SampleGrad(S, uv + float2(0.37, 0.61), dx, dy) * i.c, b);\n"   /* the ground (vertex alpha 236, course3d.h C3_GROUNDA - not sprites): less alike */
    "    c.rgb *= 0.9 + 0.2 * Nu(i.w.xz / 5200 + 7); }\n"   /* from copy to copy (user, 2026-11-26 "less monotonous"): the same picture moved half over itself where a slow noise says, and light / dark patches */
    "  else if (abs(i.c.a - 0.9725) < 0.0015) c.rgb *= 0.95 + 0.1 * Nu(i.w.xz / 3600 + 3);\n"   /* (the road: patches only - its lane lines stay put) */
    "  if (abs(i.c.a - 0.9294) < 0.0015) c.a = min(c.a * (1 + opt.w * max(0, log2(max(length(dx * sz), length(dy * sz))))), i.c.a);\n"   /* grass tufts (vertex alpha 237): far off the smaller mips average the thin blades with the gaps between them and the cut-out lost them - the tufts thinned out with distance until the rider came near (user, 2026-11-15); alpha raised by the mip level */
    "  if (c.a < 0.5 || (rfl.y > 0 && (i.w.y < rfl.x - 40 || abs(normalize(n).y) > 0.8))) discard;\n"   /* (the mirror pass: only what stands up above the mirror - buildings, hillsides; not the road / ground) */
    "  float y = dot(c.rgb, float3(0.299, 0.587, 0.114)); float3 a = tint.rgb; int k; c.rgb = lerp(y.xxx, c.rgb, tint.w);\n"
    "  bool tun = false; if (tnA.w > 0) { float da = dot(i.w - tnA.xyz, tnD.xyz), db = dot(tnB.xyz - i.w, tnE.xyz); bool tin = false; for (int tq = 0; tq < 7; tq++) { float3 ab = tnP[tq + 1].xyz - tnP[tq].xyz, pa = i.w - tnP[tq].xyz; float3 pc = pa - ab * saturate(dot(pa, ab) / max(dot(ab, ab), 1)); if (dot(pc.xz, pc.xz) < tnP[tq].w * tnP[tq].w && pc.y < tnD.w) tin = true; } if (da > -30 && db > -30 && tin && i.w.y > tnE.w) tun = true; if (da > 0 && db > 0 && tin && i.w.y > tnE.w) { float dl = min(da, db) / tnB.w; for (int tw = 0; tw < 8; tw++) if (tnW[tw].w > 0) dl = min(dl, length(i.w.xz - tnW[tw].xz) / tnW[tw].w); a *=1 - tnA.w * saturate(dl); } }\n"   /* a tunnel (world3d.inc W3TunnelPlanes): */
                                                                                                                       /* dark between its two openings, the daylight reaching in tnB.w from each - what lies beyond them as lit as ever */   /* time of day / weather: saturation, then the light */
    "  bool road = abs(i.c.a - 0.9725) < 0.0015;\n"   /* the road surface (vertex alpha 248, course3d.h C3_Lanes) */
    "  if (abs(i.c.a - 0.9333) < 0.0015) { float3 rn2 = normalize(n); if (dot(rn2, eye.xyz - i.w) < 0) rn2 = -rn2; float3 ld = sun.w > 0 ? sun.xyz : normalize(float3(0.3, 1, 0.2));\n"   /* a rock (vertex alpha 238, */
    "    c.rgb *= (0.55 + 0.65 * saturate(dot(rn2, ld))) * (0.9 + 0.2 * Nu(i.w.xz / 6 + i.w.y / 9)); }\n"   /* course3d.h C3_Rock): its facets lit and shaded, a grain */
    "  float facK = 0, facLit = 0; float3 facE = 0, facN = 0;\n"   /* the City set's facades (CITY_SCENERY.md, world3d.inc W3LoadCityArt): texels (0,0) / (1,0) = the layout */
    "  if (abs(i.c.a - 0.996) < 0.002) { float4 L0 = T.Load(int3(0, 0, 0)), L1 = T.Load(int3(1, 0, 0));\n"
    "    if (abs(L0.a - 0.996) < 0.003 && abs(L1.a - 0.996) < 0.003) {\n"
    "      float F = max(1, round(L0.r * 255)), C = max(1, round(L0.g * 255)), ct = L0.b, sv = L1.r, B = max(1, round(L1.g * 255));\n"   /* floors, bays, cornice / shop line (v), shop bays */
    "      float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y; det = abs(det) < 1e-14 ? 1e-14 : det;\n"
    "      float3 eu = (ddx(i.w) * tv.y - ddy(i.w) * tu.y) / det, ev = (ddy(i.w) * tu.x - ddx(i.w) * tv.x) / det, nf = normalize(n); if (dot(nf, eye.xyz - i.w) < 0) nf = -nf;\n"   /* world per u / v; facing the eye */
    "      float wg = abs(c.a - 0.698) < 0.02 ? 1 : abs(c.a - 0.600) < 0.02 ? 2 : 0;\n"   /* window glass (0xB2) / a shop window (0x99) */
    "      if (wg > 0 && i.d < FXD && opt.y > 0) { float U = i.t.x, base = floor(U), fu = U - base, v = i.t.y, cells = wg > 1 ? B : C, cu = min(floor(fu * cells), cells - 1), u0 = cu / cells, u1 = (cu + 1) / cells, v0, v1, fl;\n"
    "        if (wg > 1) { v0 = sv + 0.04; v1 = 0.988; fl = 99; } else { float fh = (sv - ct) / F; fl = clamp(floor((v - ct) / fh), 0, F - 1); v0 = ct + fl * fh; v1 = v0 + fh; }\n"   /* the room: its bay, its floor */
    "        float3 r = normalize(i.w - eye.xyz); float lu2 = max(dot(eu, eu), 1e-6), lv2 = max(dot(ev, ev), 1e-6), ru = dot(r, eu) / lu2, rv = dot(r, ev) / lv2, rz = max(dot(r, -nf), 0.04);\n"   /* the view ray in (u, v, depth) */
    "        float D = (u1 - u0) * sqrt(lu2) * (wg > 1 ? 1.3 : 0.9), su = ru > 0 ? (u1 - fu) / max(ru, 1e-9) : (u0 - fu) / min(ru, -1e-9), sw = rv > 0 ? (v1 - v) / max(rv, 1e-9) : (v0 - v) / min(rv, -1e-9), sd = D / rz, s = min(min(su, sw), sd);\n"
    "        float hu = saturate((fu + ru * s - u0) / (u1 - u0)), hv = saturate((v + rv * s - v0) / (v1 - v0)), hz = saturate(rz * s / D), rs = Hu(float2(cu + base * 11 + (nf.x > 0 ? 500 : 0), fl * 3 + (nf.z > 0 ? 77 : 0))), rs2 = frac(rs * 7.31 + 0.17);\n"   /* where it meets the room (interior mapping) */
    "        float3 wc = rs < 0.3 ? float3(0.62, 0.68, 0.74) : rs < 0.6 ? float3(0.84, 0.74, 0.58) : rs < 0.8 ? float3(0.70, 0.76, 0.62) : float3(0.86, 0.84, 0.80), col; float sh;\n"   /* each room's walls a colour of its own */
    "        if (s == sd) { col = wc; sh = 0.95;\n"   /* the back wall: a picture, or (a shop) shelves of goods */
    "          if (wg < 2 && rs2 > 0.45 && abs(hu - 0.5) < 0.17 && abs(hv - 0.45) < 0.12) col = lerp(float3(0.20, 0.26, 0.32), float3(0.72, 0.50, 0.30), rs2);\n"
    "          if (wg > 1) { float2 g = floor(float2(hu * 16, hv * 5)); col = frac(hv * 5) < 0.12 ? float3(0.36, 0.30, 0.25) : lerp(wc * (0.40 + 0.5 * Hu(g + rs * 9)), float3(Hu(g + rs * 9), Hu(g + 3.3), Hu(g + 7.7)) * 0.7 + 0.14, 0.45); } }\n"
    "        else if (s == su) { col = wc * 0.82; sh = 0.75; if (wg > 1) { float g = floor(hv * 5); col = frac(hv * 5) < 0.12 ? float3(0.36, 0.30, 0.25) : wc * (0.45 + 0.35 * Hu(float2(g + 21, rs * 9))); } }\n"   /* a side wall */
    "        else if (rv > 0) { col = wg > 1 ? float3(0.56, 0.53, 0.49) : (rs2 < 0.5 ? float3(0.44, 0.31, 0.20) : float3(0.36, 0.37, 0.42)); sh = 0.65; }\n"   /* the floor (wood / carpet) */
    "        else { col = float3(0.90, 0.89, 0.86); sh = 0.85; if (wg > 1) col = float3(0.36, 0.34, 0.31) * (0.7 + 0.6 * hz);\n"
    "          else if (length(float2(hu - 0.5, hz - 0.5)) < 0.09) col = float3(1.5, 1.4, 1.2); }\n"   /* (a shop: a dark ceiling, quiet shelves - plain and bright it was a daytime sky in the windows at night, City 4729, 2026-12-29) */
    /* the ceiling, a lamp */
    "        col *= sh * lerp(1.0, 0.55, hz);\n"   /* darker deeper in */
    "        { float rc = 7 / rz; float ra = T.SampleLevel(S, float2(U + ru * rc, v + rv * rc), 0).a; bool rev = abs(ra - c.a) > 0.03 && i.d < FXD * 0.72;\n"   /* the glass set back 7 units: at a slant the */
    "          float3 tx = c.rgb; c.rgb = rev ? T.SampleLevel(S, float2(U + ru * rc * 1.4, v + rv * rc * 1.4), 0).rgb * 0.45 : lerp(col * (wg > 1 ? 1.0 : 0.72), tx, wg > 1 ? 0.10 : 0.25);\n"   /* reveal (the wall's side, in shade); the room, the pane's own (curtains) */
    "          facLit = rev ? 0 : wg > 1 ? step(0.12, rs2) : step(rs, 0.5) * step(0.25, H(floor(i.w.xz / 900) + 3.1)); }\n"   /* night: half the rooms of three buildings in four; nearly every shop */
    "        facE = col * (rs2 < 0.3 ? float3(0.75, 0.85, 1.0) : float3(1.0, 0.80, 0.52)) * (wg > 1 ? 1.5 : 1.25); facK = wg; }\n"   /* warm or cool light */
    /* (not sign lettering, 0xA6 = 0.651: it glows in its own colour below - as glass it got rooms, warm or cool by the cell, on the fast food pole signs' badge a disc in stripes:
       user note 2026-12-22 track 1 piece 2104 "These signs are broken at night?") */
    "      else if ((trk.w > 0 || (wg > 0 && opt.y <= 0)) && c.a < 0.985 && c.a > 0.55 && abs(c.a - 0.651) >= 0.012 && (i.t.y < sv || i.t.y > sv + 0.045)) { if (wg > 0 && opt.y <= 0) c.rgb *= 0.6; float U = i.t.x, base = floor(U), fu = U - base, v = i.t.y, sp = v > sv ? 1 : 0;\n"   /* far off at night (user: "the window lights */
    "        float cells = sp > 0 ? B : C, cu = min(floor(fu * cells), cells - 1), fl = sp > 0 ? 99 : clamp(floor((v - ct) / ((sv - ct) / F)), 0, F - 1);\n"   /* dont show until the player is close"): the */
    "        float rs = Hu(float2(cu + base * 11 + (nf.x > 0 ? 500 : 0), fl * 3 + (nf.z > 0 ? 77 : 0))), rs2 = frac(rs * 7.31 + 0.17), f = saturate((1 - c.a) / (sp > 0 ? 0.40 : 0.302));\n"   /* mips blend glass into wall: */
    "        facK = 3; facLit = (sp > 0 ? step(0.12, rs2) : step(rs, 0.5) * step(0.25, H(floor(i.w.xz / 900) + 3.1))) * f;\n"   /* how much of the texel is glass (from its alpha) */
    "        facE = (rs2 < 0.3 ? float3(0.75, 0.85, 1.0) : float3(1.0, 0.80, 0.52)) * (sp > 0 ? 0.75 : 0.62); }\n"   /* lit by the same room rule, no rooms drawn */
    "      else if (wg == 0 && c.a > 0.9 && i.d < FXD * 0.5) { float2 o1 = float2(1 / sz.x, 0), o2 = float2(0, 1 / sz.y); float3 lw = float3(0.3, 0.59, 0.11);\n"   /* a wall: bump mapped from its brightness */
    "        float h0 = dot(c.rgb, lw), h1 = dot(T.SampleGrad(S, uv + o1, dx, dy).rgb, lw), h2 = dot(T.SampleGrad(S, uv + o2, dx, dy).rgb, lw), bk = 5 * saturate(1 - i.d / 3500);\n"   /* (mortar, joints, ornament: */
    "        facN = normalize(nf + (normalize(eu) * (h0 - h1) + normalize(ev) * (h0 - h2)) * bk); } } }\n"   /* darker = lower) */
    "  if (abs(i.c.a - 0.9608) < 0.0015) { float3 V = normalize(eye.xyz - i.w); float th = N(i.w.xz / 45) * 0.6 + N(i.w.xz / 14 + 2.1) * 0.4 + V.y * 1.8;\n"   /* an oil patch (vertex alpha 245, course3d.h C3_Patch): */
    "    float3 ir = 0.5 + 0.5 * cos(6.2832 * (th + float3(0, 0.33, 0.67))); float gz = pow(1 - saturate(V.y), 2);\n"   /* black, a thin film's rainbow that shifts as */
    "    c.rgb = float3(0.025, 0.025, 0.03) + ir * (0.10 + 0.22 * gz) * saturate(1 - 0.5 * (1 - y)); if (sun.w > 0) c.rgb += pow(saturate(dot(reflect(-V, float3(0, 1, 0)), sun.xyz)), 30) * 0.5 * sun.w; }\n"   /* you move, a glossy shine */
    "  if (abs(i.c.a - 0.9569) < 0.0015 || abs(i.c.a - 0.9529) < 0.0015) { float3 V = normalize(eye.xyz - i.w), Rw = reflect(-V, normalize(float3((N(i.w.xz / 30 + fad.w * 0.3) - 0.5) * 0.08, 1, (N(i.w.xz / 30 + 5.1) - 0.5) * 0.08)));\n"   /* a water / ice patch (vertex alpha 244 / 243): */
    "    bool ice = abs(i.c.a - 0.9529) < 0.0015; float fr = 0.25 + 0.6 * pow(1 - saturate(V.y), 4); float3 sk = lerp(fogc.rgb, float3(0.30, 0.46, 0.75) * max(tint.r, 0.35), saturate(Rw.y * 2.5)) / max(tint.rgb, 0.25);\n"   /* a puddle - the sky in it, more */
    "    c.rgb = lerp(ice ? float3(0.70, 0.78, 0.86) : float3(0.05, 0.06, 0.07), sk, ice ? fr * 0.5 : fr);\n"   /* the flatter you look; ice pale and frosted */
    "    if (sun.w > 0) c.rgb += pow(saturate(dot(Rw, sun.xyz)), ice ? 40 : 120) * (ice ? 0.6 : 1.4) * sun.w * float3(1, 0.96, 0.88) / max(tint.rgb, 0.25); }\n"   /* the sun's glint */
    "  float3 rn = float3(0, 1, 0); float pol = 0;\n"   /* the road's surface normal and polish for the sun (the improved road: bumped) */
    "  if (opt.x > 0 && road) { float2 q = i.w.xz; float mk = saturate(smoothstep(0.42, 0.55, y) + saturate((c.r - c.b) * 3 - 0.2)), gn = saturate(1 - i.d / 2600);\n"   /* the improved road (opt.x): the course's own */
    "    float mott = Nu(q / 600) * 0.6 + Nu(q / 170 + 2.2) * 0.4, gr = Nu(q / 2.2 + 5.1) * 0.5 + Nu(q / 5.5 + 1.7) * 0.5, u = i.t.x;\n"   /* asphalt kept (its colour, its gradient), with wear */
    "    pol = (exp(-pow((u - 0.28) / 0.08, 2)) + exp(-pow((u - 0.72) / 0.08, 2))) * (0.7 + 0.3 * Nu(q / 90 + 4.4));\n"   /* the wheel tracks in each lane: darker, polished */
    "    float3 asp = c.rgb * (0.90 + 0.18 * mott) * lerp(1, 0.86 + 0.28 * gr, gn) * (1 - 0.10 * pol);\n"   /* patches, a fine grain near, the tracks */
    "    c.rgb = lerp(asp, c.rgb, mk);\n"   /* the paint as it was (no tar-sealed cracks: user, 2026-11-19 "what are the squiggles doing on the road? ... remove them") */
    "    { float e = 0.35, hx = Nu((q + float2(e, 0)) / 0.9) - Nu((q - float2(e, 0)) / 0.9) + 0.6 * (Nu((q + float2(e, 0)) / 2 + 3.3) - Nu((q - float2(e, 0)) / 2 + 3.3)),\n"   /* the bump map: a fine */
    "        hz = Nu((q + float2(0, e)) / 0.9) - Nu((q - float2(0, e)) / 0.9) + 0.6 * (Nu((q + float2(0, e)) / 2 + 3.3) - Nu((q - float2(0, e)) / 2 + 3.3)), bn = saturate(1 - i.d / 1500);\n"   /* aggregate (~1 and 2 units: a lane is ~250) */
    "      rn = normalize(float3(-hx * 1.1 * bn * (1 - 0.6 * pol), 1, -hz * 1.1 * bn * (1 - 0.6 * pol))); } }\n"   /* -> a normal per pixel (the polished tracks smoother), near only */
    "  bool tile = abs(i.c.a - 0.9490) < 0.0015, walk = abs(i.c.a - 0.9647) < 0.0015 || tile, kerb = abs(i.c.a - 0.9686) < 0.0015, gut = abs(i.c.a - 0.9451) < 0.0015; float gloss = 0;\n"   /* the footpath (concrete 246 / tiles 242), the curb (247), the gutter (241): course3d.h C3_Roadside */
    "  if ((abs(i.c.a - 0.9373) < 0.0015 && !gvl) || abs(i.c.a - 0.9176) < 0.0015) { float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y; float3 wu = (ddx(i.w) * tv.y - ddy(i.w) * tu.y) / det, wv = (ddy(i.w) * tu.x - ddx(i.w) * tv.x) / det;\n"   /* dirt / sand (vertex alpha 239 / 234: course3d.h C3_TexDirt, the dunes; user, 2026-11-19 "give it a bump mapping finish"): */
    "    if (abs(det) < 1e-14 || any(abs(wu) > 1e5) || any(abs(wv) > 1e5)) { wu = float3(1, 0, 0); wv = float3(0, 0, 1); }\n"
    "    float2 e = float2(1.0 / 300, 0); float bn = saturate(1 - i.d / 3000), hx = dot(T.SampleGrad(S, i.t + e.xy, tu, tv).rgb - T.SampleGrad(S, i.t - e.xy, tu, tv).rgb, 0.333), hy = dot(T.SampleGrad(S, i.t + e.yx, tu, tv).rgb - T.SampleGrad(S, i.t - e.yx, tu, tv).rgb, 0.333);\n"   /* the picture's light / dark as height, near only, */
    "    float3 nn = normalize(n); if (nn.y < 0) nn = -nn; float3 du = normalize(wu - dot(wu, nn) * nn), dv = normalize(wv - dot(wv, nn) * nn), bnr = normalize(nn - (du * hx + dv * hy) * 5 * bn);\n"
    "    float3 ld = sun.w > 0 ? sun.xyz : normalize(float3(0.3, 1, 0.2)); c.rgb *= 0.82 + 0.36 * saturate(dot(bnr, ld)) / max(saturate(dot(nn, ld)), 0.25); }\n"   /* lit by the sun: grains and ripples in relief */
    /* the beach houses' sand (vertex alpha 231: course3d.h C3_BeachYard; user 2026-12-27 "smoothen ... also bump mapping if possible to shine against the shells"): the picture's ripples softened,
       their relief lit by the sun, a wet sheen low towards it, a grain glinting here and there, the shells (the pale, colourless spots of the picture) glossy */
    "  if (abs(i.c.a - 0.9059) < 0.0015) { float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y; float3 wu = (ddx(i.w) * tv.y - ddy(i.w) * tu.y) / det, wv = (ddy(i.w) * tu.x - ddx(i.w) * tv.x) / det;\n"
    "    if (abs(det) < 1e-14 || any(abs(wu) > 1e5) || any(abs(wv) > 1e5)) { wu = float3(1, 0, 0); wv = float3(0, 0, 1); }\n"
    "    float3 tx = T.SampleGrad(S, i.t, tu, tv).rgb, lo = T.SampleGrad(S, i.t, tu + float2(0.09, 0), tv + float2(0, 0.09)).rgb; float sh = smoothstep(0.60, 0.76, tx.b) * smoothstep(0.30, 0.16, (tx.r - tx.b) / max(tx.r, 0.05));\n"
    "    { float stp = smoothstep(0.93, 0.72, abs(normalize(n).y)); if (stp > 0) { float3 fl = T.SampleGrad(S, i.t, tu + float2(0.5, 0), tv + float2(0, 0.5)).rgb; float nz = Nu(i.w.xz / 210 + i.w.y / 130) * 0.6 + Nu(float2(i.w.x + i.w.z, i.w.y * 2.5) / 46) * 0.4; float3 st = fl * (0.88 + 0.24 * nz) * lerp(1, lo / max(fl, 0.05), 0.15); tx = lerp(tx, st, stp); lo = lerp(lo, st, stp); c.rgb = lerp(c.rgb, st * i.c.rgb, stp); sh *= 1 - stp; } }\n"   /* (a steep face of it - a bank behind the beach: smooth, wind-blown; the ripples' picture repeated up it in rows, Pacific 323, 2026-12-29) */
    "    float2 e = float2(1.0 / 256, 0), gu = tu + float2(0.010, 0), gv = tv + float2(0, 0.010); float bn = saturate(1 - i.d / 3500), hx = dot(T.SampleGrad(S, i.t + e.xy * 2, gu, gv).rgb - T.SampleGrad(S, i.t - e.xy * 2, gu, gv).rgb, 0.333), hy = dot(T.SampleGrad(S, i.t + e.yx * 2, gu, gv).rgb - T.SampleGrad(S, i.t - e.yx * 2, gu, gv).rgb, 0.333);\n"
    "    float3 nn = normalize(n); if (nn.y < 0) nn = -nn; float3 du = normalize(wu - dot(wu, nn) * nn), dv = normalize(wv - dot(wv, nn) * nn), bnr = normalize(nn - (du * hx + dv * hy) * (3.5 + 5 * sh) * bn), V = normalize(eye.xyz - i.w);\n"
    "    float3 ld = sun.w > 0 ? sun.xyz : normalize(float3(0.3, 1, 0.2)), H = normalize(ld + V); float day = max(sun.w, 0.15), gn = Hu(floor(i.w.xz * 0.9)), sp = saturate(dot(bnr, H));\n"
    "    c.rgb *= lerp(lerp(tx, lo, 0.62), tx, sh) / max(tx, 0.05); c.rgb *= 0.86 + 0.26 * saturate(dot(bnr, ld)) / max(saturate(dot(nn, ld)), 0.25);\n"
    "    c.rgb += float3(1, 0.96, 0.88) * day * (pow(sp, 18) * 0.07 + sh * (0.10 + pow(sp, 10) * 0.45) + step(0.985, gn) * pow(sp, 6) * 0.35 * saturate(1 - i.d / 900)); }\n"
    "  bool cob = abs(i.c.a - 0.9412) < 0.0015;\n"   /* cobbles (vertex alpha 240, course3d.h C3_Lanes - ground_art.h COBBLE; user, 2026-11-18: "a shine bump mapping like streets but for each cobble stone"): */
    "  if (cob) { float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y; float3 wu = (ddx(i.w) * tv.y - ddy(i.w) * tu.y) / det, wv = (ddy(i.w) * tu.x - ddx(i.w) * tv.x) / det;\n"   /* world per texture u / v */
    "    if (abs(det) < 1e-14 || any(abs(wu) > 1e5) || any(abs(wv) > 1e5)) { wu = float3(1, 0, 0); wv = float3(0, 0, 1); }\n"
    "    float2 e = float2(1.0 / 160, 0); float2 gu = tu * 2.5 + e * 0.5, gv = tv * 2.5 + e.yx * 0.5; float bn = saturate(1 - i.d / 2500);\n"   /* the picture a little blurred: each stone a dome, */
    "    float hx = dot(T.SampleGrad(S, i.t + e.xy, gu, gv).rgb - T.SampleGrad(S, i.t - e.xy, gu, gv).rgb, 0.333), hy = dot(T.SampleGrad(S, i.t + e.yx, gu, gv).rgb - T.SampleGrad(S, i.t - e.yx, gu, gv).rgb, 0.333);\n"   /* the joints (dark) low */
    "    float3 nn = normalize(n); if (nn.y < 0) nn = -nn; float3 du = normalize(wu - dot(wu, nn) * nn), dv = normalize(wv - dot(wv, nn) * nn); float lum = dot(c.rgb, 0.333);\n"
    "    rn = normalize(nn - (du * hx + dv * hy) * 7 * bn); gloss = 0.55 * smoothstep(0.18, 0.42, lum) * bn; }\n"   /* -> its normal; the stones polished, the joints not */
    "  if (opt.x > 0 && (walk || kerb)) { float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y, fp = length(ddx(i.r)) + length(ddy(i.r));\n"   /* improved street textures: */
    "    float3 wu = (ddx(i.r) * tv.y - ddy(i.r) * tu.y) / det, wv = (ddy(i.r) * tu.x - ddx(i.r) * tv.x) / det; float lu = length(wu), lv = length(wv);\n"   /* world units per texture u / v */
    "    if (abs(det) < 1e-14 || lu > 1e5 || lv > 1e5) { lu = 512; lv = 512; }\n"                                                                          /* (from the screen derivatives) */
    "    float gr = (Hu(floor(i.w.xz / 3 + i.w.y / 7)) - 0.5) * 0.07 * saturate(1 - i.d / 2500), st = 0.86 + 0.14 * Nu(i.w.xz / 90 + 4.1);\n"            /* grain, stains */
    "    if (walk) { float ku = i.t.x * lu, kl = max(1, round(lv / 300)), sz = tile ? 30 : 62, ns = max(1, round(lv / sz)), nx = max(1, round(max(lu - 40, 1) / sz));\n"
    "      float2 g = float2((ku - 40) / max(lu - 40, 1) * nx, i.t.y * ns), f = frac(g), id = floor(g); float3 p;\n"   /* slabs ~62 units (~0.9 m: a lane is ~250), a granite kerb top 40 wide at the road */
    "      float j = min(min(f.x, 1 - f.x) * max(lu - 40, 1) / nx, min(f.y, 1 - f.y) * lv / ns), jt;\n"
    "      float3 ctr = i.w + wu * ((id.x + 0.5 - g.x) * max(lu - 40, 1) / nx / lu) + wv * ((id.y + 0.5 - g.y) / ns);\n"
    "      float h = Hu(floor(ctr.xz / 20)), h2 = Hu(floor(ctr.xz / 20) + 7.3), ag = Nu(i.w.xz / 1.1 + 2.7) * 0.6 + Nu(i.w.xz / 3 + 8.1) * 0.4;\n"
    "      if (tile) { float hb = Hu(floor(ctr.xz / 2500) + 1.9); float3 tb = hb < 0.34 ? float3(0.40, 0.40, 0.43) : hb < 0.67 ? float3(0.60, 0.37, 0.27) : float3(0.78, 0.74, 0.66);\n"   /* glossy tiles ~30 units: a block of */
    "        p = tb * (0.91 + 0.14 * h) + (h2 - 0.5) * 0.03; p *= lerp(1.0, 0.95 + 0.10 * Hu(floor(i.w.xz * 0.8)), saturate(1 - i.d / 1500) * saturate(1.5 - fp * 0.5)); gloss = 1; }\n"   /* polished granite, terracotta or cream stone, each tile a shade, a fine speckle */
    "      else { p = float3(0.63, 0.62, 0.59) * (0.95 + 0.08 * h) + float3(0.012, 0.006, -0.008) * h2;\n"   /* light concrete in the road's grey family, each slab a shade of its own, */
    "        p *= 0.93 + 0.13 * lerp(0.5, ag, saturate(1 - i.d / 1800)); }\n"   /* the road's fine aggregate grain */
    "      if (ku < 40) { float fk = frac(i.t.y * kl); j = min(min(fk, 1 - fk) * lv / kl, 40 - ku); p = float3(0.68, 0.67, 0.65) * (1.03 - 0.07 * smoothstep(28, 40, ku)); }\n"   /* the kerb top: granite */
    "      jt = 1 - smoothstep(1.2 - fp * 0.5, 1.2 + fp * 0.5 + 0.8, j); c.rgb = (p * (tile ? 1 : st) + (tile ? 0 : gr)) * (1 - (tile ? 0.45 : 0.32) * jt * saturate(1.7 - fp * 0.14)); gloss *= 1 - jt;\n"   /* the joints, thin (the tiles' grout darker) */
    "      { float3 du = normalize(wu), dv = normalize(wv); float bn = saturate(1 - i.d / 2500), sl = ku >= 40 ? 1 : 0;\n"   /* the bump map (visible at a distance: a lane is ~250 units): */
    "        float ju = min(f.x, 1 - f.x) * max(lu - 40, 1) / nx, jv = min(f.y, 1 - f.y) * lv / ns;\n"
    "        float bu = (1 - smoothstep(0, 4, ju)) * (f.x < 0.5 ? -1 : 1) * sl, bv = (1 - smoothstep(0, 4, jv)) * (f.y < 0.5 ? -1 : 1);\n"   /* each slab's edges rounded off towards its joints, */
    "        float rg = cos(6.2832 * i.t.y * lv / 3) * 0.30 * sl; float2 q = i.w.xz; float e = 0.5;\n"   /* broom-finish ridges across the slab every 3 units, */
    "        float gx = (Nu((q + float2(e, 0)) / 3) - Nu((q - float2(e, 0)) / 3)) * 3 + (Nu((q + float2(e, 0)) / 8 + 4.4) - Nu((q - float2(e, 0)) / 8 + 4.4)) * 4,\n"   /* the concrete's own unevenness */
    "              gz = (Nu((q + float2(0, e)) / 3) - Nu((q - float2(0, e)) / 3)) * 3 + (Nu((q + float2(0, e)) / 8 + 4.4) - Nu((q - float2(0, e)) / 8 + 4.4)) * 4;\n"   /* (3 and 8 units) */
    "        rn = normalize(float3(0, 1, 0) + ((du * bu + dv * bv) * (tile ? 0.25 : 0.6) + (tile ? 0 : 1) * (dv * rg + float3(-gx, 0, -gz) * 0.22)) * bn); } }\n"   /* (the tiles: flat, only their edges eased) */
    "    else { float nk = max(1, round(lu / 300)), fk = frac(i.t.x * nk), j = min(fk, 1 - fk) * lu / nk, v = i.t.y, jt = 1 - smoothstep(2 - fp * 0.5, 3.5 + fp * 0.5, j);\n"
    "      float3 p = float3(0.64, 0.63, 0.61) * (0.92 + 0.12 * Hu(floor(i.t.x * nk) + 31.0 * floor(i.w.xz / 900)));\n"   /* the curb face: granite kerbstones ~300 units long, */
    "      p *= v < 0.14 ? 1.14 : 1.0; p *= 1 - 0.32 * smoothstep(0.55, 1.0, v); c.rgb = (p * st + gr) * (1 - 0.45 * jt); } }\n"   /* a bright chamfer on top, road grime at the foot */
    "  if (opt.x > 0 && gut) { float u = i.t.x, pc = floor(i.t.y), fv = frac(i.t.y), gh = Hu(float2(pc, 3.7)), glo = Hu(float2(pc, 5.3)) > 0.4 ? 0.02 : 0.16;\n"   /* the gutter (u 0 at the curb .. 1 out, v = piece) */
    "    float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y; float3 wu = (ddx(i.w) * tv.y - ddy(i.w) * tu.y) / (abs(det) < 1e-14 ? 1 : det), du = normalize(wu + 1e-6);\n"   /* (world direction of u) */
    "    float3 p = float3(0.40, 0.40, 0.41) * (0.94 + 0.10 * Nu(i.w.xz / 9 + 1.3)) * (1 - 0.22 * smoothstep(0.35, 0.0, u));\n"   /* a pan in the asphalt's grey, grimy at the curb, */
    "    p *= (1 - 0.18 * exp(-pow((u - 0.12) / 0.05, 2))) * (1 - 0.16 * exp(-pow((u - 0.93) / 0.03, 2))); gloss = 0.35; rn = float3(0, 1, 0);\n"   /* flat with the road (user 2026-12-22: no dip): a damp line, the joint */


    "    if (gh > 0.78 && fv > 0.42 && fv < 0.58 && u > glo && u < 0.86) { float gv = (fv - 0.42) / 0.16, gu = (u - glo) / (0.86 - glo), fr = gv < 0.09 || gv > 0.91 || gu < 0.08 || gu > 0.92 ? 1 : 0;\n"   /* a small drain of its own on about one piece in five (long slot grates ran along whole stretches, like train tracks: user 2026-12-28 "7"): */
    "      float bar = step(0.55, frac(gv * 7)); p = fr > 0 ? float3(0.32, 0.31, 0.30) : bar > 0 ? float3(0.24, 0.22, 0.20) * (0.9 + 0.2 * Hu(floor(i.w.xz))) : float3(0.025, 0.025, 0.03);\n"   /* an iron frame, */
    "      gloss = fr > 0 || bar > 0 ? 0.8 : 0; }\n"   /* bars across, the dark drop under them */
    "    if (fad.z > 0) { float wm = smoothstep(0.62, 0.42, u) * saturate(fad.z), fl = Nu(float2(u * 5, i.t.y * 9 - fad.w * 2.2)) - 0.5;\n"   /* rain: water running in it */
    "      float3 V = normalize(eye.xyz - i.w); float fz = 0.25 + 0.6 * pow(1 - saturate(V.y), 3);\n"   /* - dark, the sky in it, ripples flowing along */
    "      p = lerp(p, p * 0.35 + fogc.rgb * tint.rgb * fz * 0.6 + fl * 0.05, wm); gloss = lerp(gloss, 1.2, wm); rn = normalize(lerp(rn, float3(fl * 0.15, 1, fl * 0.1), wm)); }\n"
    "    c.rgb = p; }\n"
    /* the cliffs' real rock (vertex alpha 252, u over 48: course3d.h C3_CliffRock): the picture's own relief lit by the sun, a grain close by */
    "  bool ck = abs(i.c.a - 0.988) < 0.002 && i.t.x > 48; float cky = 0;\n"
    "  if (ck) { float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y; float3 wu = (ddx(i.w) * tv.y - ddy(i.w) * tu.y) / det, wv = (ddy(i.w) * tu.x - ddx(i.w) * tv.x) / det;\n"
    "    if (abs(det) < 1e-14 || any(abs(wu) > 1e5) || any(abs(wv) > 1e5)) { wu = float3(1, 0, 0); wv = float3(0, -1, 0); }\n"
    "    float2 e = float2(3.0 / 1024, 0); float bn = saturate(1 - i.d / 9000), hx = dot(T.SampleGrad(S, i.t + e.xy, tu, tv).rgb - T.SampleGrad(S, i.t - e.xy, tu, tv).rgb, 0.333), hy = dot(T.SampleGrad(S, i.t + e.yx, tu, tv).rgb - T.SampleGrad(S, i.t - e.yx, tu, tv).rgb, 0.333);\n"
    "    if (i.t.x > 200) { float2 t4 = i.t / 4 + float2(0, 0.37), t16 = i.t / 16 + float2(0, 0.61); float3 A = max(T.SampleGrad(S, i.t, tu, tv).rgb, 0.08), B = T.SampleGrad(S, t4, tu / 4, tv / 4).rgb, D = T.SampleGrad(S, t16, tu / 16, tv / 16).rgb;\n"   /* a very tall one (u over 200): the */
    "      float fr = smoothstep(1200, 9000, i.d); c.rgb *= lerp(A, B, fr) / A * lerp(1, B / 0.7, 0.45 * (1 - fr)) * lerp(1, D / 0.7, 0.55);\n"   /* same rock 4 and 16 times as large laid over it, more of it far off: no small copy to be seen over and over */
    "      float b4 = 1 - 0.6 * saturate(i.d / 40000); hx = hx * bn + (dot(T.SampleGrad(S, t4 + e.xy, tu / 4, tv / 4).rgb - T.SampleGrad(S, t4 - e.xy, tu / 4, tv / 4).rgb, 0.333)) * b4; hy = hy * bn + (dot(T.SampleGrad(S, t4 + e.yx, tu / 4, tv / 4).rgb - T.SampleGrad(S, t4 - e.yx, tu / 4, tv / 4).rgb, 0.333)) * b4; bn = 1; }\n"
    "    float3 nn = normalize(n); if (dot(nn, eye.xyz - i.w) < 0) nn = -nn; float3 du = normalize(wu - dot(wu, nn) * nn), dv = normalize(wv - dot(wv, nn) * nn), bnr = normalize(nn - (du * hx + dv * hy) * 3.2 * bn), ld = sun.w > 0 ? sun.xyz : normalize(float3(0.3, 1, 0.2)); cky = bnr.y;\n"
    "    c.rgb *= (0.80 + 0.42 * saturate(dot(bnr, ld))) * (1 + 0.16 * (Nu(float2(i.w.x + i.w.z, i.w.y) / 3) - 0.5) * saturate(1 - i.d / 1800)); }\n"
    "  if (abs(i.c.a - 0.988) < 0.002 && !ck) { float2 q = float2((i.w.x + i.w.z) / 70, i.w.y / 26), st; float cr, ny = abs(normalize(n).y);\n"   /* a cliff face (vertex alpha 252, course3d.h): strata, */
    "    st = float2(N(float2(i.w.y / 55, (i.w.x - i.w.z) / 900)), N(q * float2(0.3, 1)));\n"                                                           /* cracks running down it, */
    "    cr = smoothstep(0.47, 0.5, N(float2((i.w.x + i.w.z) / 45, i.w.y / 700))) * smoothstep(0.53, 0.5, N(float2((i.w.x + i.w.z) / 45, i.w.y / 700)));\n"
    "    c.rgb *= (0.78 + 0.32 * st.x + 0.14 * st.y) * (1 - 0.55 * cr);\n"
    "    c.rgb = lerp(c.rgb, c.rgb * float3(1.12, 1.08, 0.95) + 0.05, saturate((ny - 0.35) * 3)); }\n"                                                     /* ledges catching the light */
    "  if (lit.z > 0) {\n"
    /* snow (user 2026-12-23 "improve the snow on the road look and on the sides of the road, it looks very plain"): SnN's relief lit on every surface; the road ploughed by the
       traffic - wet asphalt in the wheel ruts (user 2026-12-24 "reveal more of the road where the current tyre tracks are baked in": wider, down to the bare road), slush, packed snow between, powder lying over it in streaks (still: user 2026-12-26 "dont animate the road tyre tracks for the snow"); the footpath trodden down the middle; the open ground patchy; the banks
       (vertex alpha 250, u = across: course3d.h C3_SnowBank) lumpy, dirty where the road throws slush on them; the grass tufts frosted */
    "    if (lit.y > 0 && abs(i.c.a - 0.9294) < 0.0015) c.rgb = lerp(c.rgb, float3(0.86, 0.90, 0.97), lit.y * (0.30 + 0.45 * smoothstep(0.22, 0.5, y)) * (0.6 + 0.6 * Nu(i.w.xz / 130)));\n"
    "    else if (lit.y > 0 && abs(i.c.a - 0.976) > 0.0015) { float3 gn = normalize(cross(ddx(i.r), ddy(i.r)) + float3(0, 1e-9, 0)); if (gn.y < 0) gn = -gn; bool bank = abs(i.c.a - 0.980) < 0.0015; float up = bank ? 1 : saturate((gn.y - 0.55) * 4);\n"
    "      if (road || walk || gut) { gn = float3(0, 1, 0); up = 1; }\n"   /* (close by, the slope worked out from pixel to pixel is rounding noise: 2 x 2 blocks of bare road stood out of the snow as black specks, Sierra 5014, 2026-12-29) */
    "      if (ck && i.t.x <= 200) { float2 q = float2(i.w.x + i.w.z, i.w.y * 1.6); up = 0.95 * smoothstep(0.38, 0.58, 0.40 * gn.y + 0.42 * cky + 0.55 * (Nu(q / 95) * 0.6 + Nu(q / 24) * 0.4 - 0.5)); }\n"   /* (a boulder, a stone: the same, smaller - whole facets were blank white, Sierra 4226, course scan 2027-01-01) */
    "      if (ck && i.t.x > 200) { float2 q = float2(i.w.x + i.w.z, i.w.y * 2.2); up = 0.92 * smoothstep(0.36, 0.56, 0.32 * gn.y + 0.50 * cky + 0.55 * (Nu(q / 620) * 0.6 + Nu(q / 130) * 0.4 - 0.5)); }\n"   /* (a tall cliff: lying on the rock's own ledges, broken - by its big flat pieces it was sharp triangles) */
    "      if (up > 0) { float2 p = i.w.xz; float hv = lit.y > 0.88 ? (lit.y - 0.88) * 2.4 : (lit.y - 0.88) * 0.72, hw = saturate((lit.y - 0.90) * 10), pt = 0, nr = saturate(1 - i.d / 2200), tr = Tk(p) * trk.y;\n"
    "        float n1 = Sg(p / 210 + 5.3), n2 = Sg(R1(p) / 58 + 2.1), n3 = Sg(R2(p) / 14 + 8.7), g, sl = 0;\n"
    "        bool roof = i.t.x == 0 && i.t.y == 0; float ac = bank ? (roof ? 0.6 : saturate((i.t.x * 260 + 110) / 225)) : 0;\n"
    "        if (bank && !roof) { if (ac < 0.15 * n2 - 0.01) discard;\n"
    /* the bank lit as one round ridge, not by its flat panels (user 2026-12-25 "can you make the side banks abit nicer too ... it looks abit squarish i can see the lines very visible"): the way across it
       from its texture u, the slope there of a smooth cross-section (up from the road, over the crest, down behind), its height rolling along the road */
    "          float3 rx = ddx(i.r), ry = ddy(i.r), rn1 = cross(rx, ry), b1 = cross(ry, rn1), b2 = cross(rn1, rx), bg = (b1 * ddx(i.t.x) + b2 * ddy(i.t.x)) * (dot(rx, b1) < 0 ? -1 : 1); float2 bl = bg.xz / max(length(bg.xz), 1e-9);\n"
    "          float a = i.t.x * 260, u1 = saturate((a + 110) / 140), u2 = saturate((a - 30) / 85), hb = 26 + 26 * Sg(p / 260 + 2.7), sl2 = hb * (6 * u1 * (1 - u1) / 140 - 6 * u2 * (1 - u2) / 85) * 0.92 * saturate(i.c.b * 2 - 1);\n"
    "          gn = normalize(float3(-bl.x * sl2, 1, -bl.y * sl2)); }\n"   /* (the foot thins out grain by grain into the road's snow, lit as it is) */
    "        float3 sn = normalize(gn + SnN(p, i.d) * (bank ? 0.60 : road ? 0.55 : 1)), ld = sun.w > 0 ? sun.xyz : normalize(float3(0.55, 0.60, 0.35));\n"
    "        if (trk.y > 0 && nr > 0) { float tx = Tk(p + float2(4, 0)) - Tk(p - float2(4, 0)), tz = Tk(p + float2(0, 4)) - Tk(p - float2(0, 4));\n"
    "          sn = normalize(sn + float3(tx, 0, tz) * 0.5 * nr); }\n"
    "        if (bank && !roof) { float2 e = float2(12, 0); float hx = Fl.SampleLevel(S, (p + e) * trk.x, 0).r - Fl.SampleLevel(S, (p - e) * trk.x, 0).r, hz = Fl.SampleLevel(S, (p + e.yx) * trk.x, 0).r - Fl.SampleLevel(S, (p - e.yx) * trk.x, 0).r;\n"
    "          sn = normalize(sn + float3(hx, 0, hz) * 2.6); }\n"   /* (the walls of a ridden way through it) */
    "        float df = saturate(dot(sn, ld)) / max(ld.y, 0.3);\n"
    "        float3 sc = lerp(float3(0.50, 0.59, 0.75), float3(0.93, 0.95, 0.98), smoothstep(0.35, 1.15, df)) * (0.95 + 0.05 * n1);\n"
    "        { float2 q = p / 2.2, o = Hg(floor(q)) * 0.25; sc += step(0.990, Hu(floor(q) + 71)) * smoothstep(0.24, 0.05, length(frac(q) - 0.5 - o)) * 0.14 * saturate(1 - i.d / 600); }\n"
    "        float3 sk = float3(0.46, 0.47, 0.49) * (0.80 + 0.35 * n3), wet = c.rgb * 0.66 + 0.03 + fogc.rgb * 0.16 * pow(1 - saturate(normalize(eye.xyz - i.w).y), 3);\n"
    "        if (bank) { float dt = roof ? 0 : smoothstep(0.04, 0.20, ac + (n2 - 0.5) * 0.10) * smoothstep(0.62, 0.22, ac + (n2 - 0.5) * 0.22) * (0.45 + 0.35 * n3) * saturate(1 - hv * 2.2);\n"   /* the road's snow at the foot, a soft
                                                     band of slush up the slope, clean snow on top (heavy snow: hardly any) */
    "          if (!roof) sc = lerp(sc, float3(0.64, 0.70, 0.81) * (0.86 + 0.24 * n3) * (0.72 + 0.28 * saturate(df)), 0.75 * Fl.SampleLevel(S, p * trk.x, 0).r) * (1 - 0.48 * tr);\n"   /* (packed down: duller, bluer; the tyre's groove in it) */
    "          c.rgb = lerp(sc * lerp(0.90, 1, smoothstep(0.05, 0.5, ac)), sk * (0.80 + 0.45 * df), dt); }\n"
    /* (hw: heavy snow.  user 2026-12-26 "in between the tracks in the snow ... reduce the snow effect there make it more road": there a thin, streaky dusting; "unless its heavy now then the
       tracks should be all covered barely visible") */
    /* the road: the wheel ruts swept down to the asphalt itself - its own bump map (rn) lit here, the sun's light being off under the snow clouds (user 2026-12-25 "the original road texture is
       bump mapped and looks really good") -, a firm edge, fine lines along it where the tyres ran, packed snow between; no grey slush */
    "        else { float rcl = 0; if (road) { float u = frac(i.t.x) + (Sg(p / 640 + 1.9) - 0.5) * 0.10 + (n2 - 0.5) * 0.035, wv = (Sg(R1(p) / 380 + 6.2) - 0.5) * 0.09, w2 = (Sg(R2(p) / 290 + 4.4) - 0.5) * 0.09, ru; uint rb = (uint)(i.c.g * 255 + 0.5) & 3; ru = (rb & 1 ? smoothstep(0.215 + wv, 0.055 + wv, abs(u - 0.28)) : 0) + (rb & 2 ? smoothstep(0.215 + w2, 0.055 + w2, abs(u - 0.72)) : 0);\n"
    "            float pw = Sg(float2(dot(p, float2(0.8, 0.6)) / 520, dot(p, float2(-0.6, 0.8)) / 46)) * Sg(p / 300 + float2(0, 7)), ln = Sg(float2(i.t.x * 58, Sg(p / 700) * 2.5 + 3)) * 0.6 + Sg(float2(i.t.x * 23 + 9, Sg(p / 420 + 5) * 3)) * 0.4 - 0.5;\n"
    "            pt = smoothstep(0.42, 0.55, y) + saturate((c0.r - c0.b) * 4 - 0.4); pt = saturate(pt); rcl = 1;\n"
    "            g = lerp(0.50 - 0.55 * ru * (0.72 + 0.42 * n1), 0.74 - 0.50 * ru * (0.8 + 0.4 * n1), hw) + (n1 - 0.5) * 0.30 * (1 - hw) + (n2 - 0.5) * lerp(0.42, 0.20, hw) + ln * lerp(0.62, 0.30, hw) * saturate(1 - i.d / 3500) + ((n3 - 0.5) * 0.26 + (i.d < 1200 ? (Sg(R1(p) / 4.5 + 4.2) - 0.5) * 0.20 * (1 - i.d / 1200) : 0)) * nr - tr * lerp(0.85, 0.62, hw) + (hv < 0 ? hv * 0.42 : hv) + 0.25 * smoothstep(0.30, 0.55, pw) * lerp(0.6, 1, hw); }\n"
    "          else if (walk) g = 0.86 - 0.42 * exp(-pow((i.t.x - 0.52) / 0.20, 2)) * (0.5 + 0.7 * n2) + (n3 - 0.5) * 0.30 * nr + hv - tr * 0.5;\n"
    "          else if (gut) g = 0.74 + (n2 - 0.5) * 0.24 + (n3 - 0.5) * 0.24 * nr + hv - tr * 0.5;\n"
    "          else g = 0.42 + 0.62 * (n1 * 0.55 + n2 * 0.45) + (n3 - 0.5) * 0.20 * nr + hv - tr * 0.35;\n"
    "          bool hard = road || walk || gut || kerb; float a1 = smoothstep(0.18, 0.44, g), a2 = (road ? smoothstep(0.36, 0.62, g) : smoothstep(0.38, 0.72, g)) * (1 - 0.62 * pt * (0.6 + 0.6 * n2) * (1 - 0.8 * hw));\n"
    "          float3 gr = hard ? lerp(wet, lerp(sk * (0.80 + 0.35 * df), c.rgb, pt), a1 * 0.9) : c.rgb * 0.80;\n"
    "          if (rcl > 0) { float3 Lr = normalize(float3(0.62, 0.55, 0.40)); gr = c.rgb * 0.84 * (1 + (dot(rn, Lr) - Lr.y) * 1.5) + fogc.rgb * 0.07 * pow(1 - saturate(normalize(eye.xyz - i.w).y), 3); gr = lerp(gr, sc * 0.86, 0.42 * smoothstep(0.08, 0.42, g) * (1 - pt)); }\n"
    "          if (!hard) gr = lerp(c.rgb, gr, saturate(lit.y * 1.3)); float thin = saturate((0.80 - lit.y) * 2);\n"
    "          if (hard) gr = lerp(gr, lerp(c.rgb, sc, 0.55 * a1 * (0.5 + n3)), thin);\n"   /* (snow coming on: a dusting, not slush yet) */
    "          c.rgb = lerp(c.rgb, lerp(gr, sc * (road ? 0.90 : 1), hard ? a2 : smoothstep(0.38, 0.60, g)), up); } } }\n"
    "    [loop] for (k = 0; k < 16; k++) { if (k >= (int)lit.x) break; { float3 d = lp[k].xyz - i.w; float q = saturate(1 - dot(d, d) / (lp[k].w * lp[k].w)); a += lc[k].rgb * q * q; } }\n"   /* point lights (lamps, police) */
    "    [loop] for (k = 0; k < 6; k++) { if (k >= (int)trk.z) break; { float3 d = i.w - spP[k].xyz; float l = length(d), q = saturate(1 - l / spP[k].w);\n"
    "      a += spC[k].rgb * q * q * smoothstep(spD[k].w, spC[k].w, dot(d, spD[k].xyz) / max(l, 1)); } } }\n"   /* the headlights' cones */
    /* the guard rails (vertex alpha 254, v + 64: course3d.h C3_RailQ; user 2026-12-28 "bump mapping so it reflects a little bit when its sunny"): bumped from the picture, the sun's glint and a little sky in the steel; rust dull */
    "  bool mtl = abs(i.c.a - 0.996) < 0.002 && i.t.y > 63 && i.t.y < 67; float mtg = 0;\n"
    "  if (mtl && sun.w > 0) { float2 tu = ddx(i.t), tv = ddy(i.t); float det = tu.x * tv.y - tv.x * tu.y; det = abs(det) < 1e-14 ? 1e-14 : det; float3 lw = float3(0.3, 0.59, 0.11), nf = normalize(n); if (dot(nf, eye.xyz - i.w) < 0) nf = -nf;\n"
    "    float3 eu = (ddx(i.w) * tv.y - ddy(i.w) * tu.y) / det, ev = (ddy(i.w) * tu.x - ddx(i.w) * tv.x) / det; float2 o1 = float2(2 / sz.x, 0), o2 = float2(0, 2 / sz.y); float3 b = T.SampleGrad(S, uv, dx, dy).rgb;\n"
    "    float h0 = dot(b, lw), h1 = dot(T.SampleGrad(S, uv + o1, dx, dy).rgb, lw), h2 = dot(T.SampleGrad(S, uv + o2, dx, dy).rgb, lw);\n"
    "    if (sz.x > 1000) { float an = -1.15 * sin((frac(i.t.y) * 39.2 - 9.4) * 0.3065); float3 ho = float3(nf.x, 0, nf.z); ho /= max(length(ho), 0.05); nf = normalize(ho * cos(an) + float3(0, sin(an), 0)); }\n"   /* the beam: its rolled ridges round (the model's are flat strips - the sun never lined up with one), so a line along them catches it */
    "    facN = normalize(nf + (normalize(eu) * (h0 - h1) + normalize(ev) * (h0 - h2)) * 2.5 * saturate(1 - i.d / 4000)); mtg = 1 - smoothstep(0.05, 0.18, max(max(b.r, b.g), b.b) - min(min(b.r, b.g), b.b)); }\n"
    "  if (sun.w > 0 && abs(i.c.a - 0.996) < 0.002) { float3 nn = normalize(n); if (dot(nn, eye.xyz - i.w) < 0) nn = -nn; if (any(facN != 0)) nn = facN;\n"   /* a building's wall (vertex alpha 254): lit by the sun - */
    "    c.rgb *= lerp(1, 0.66 + 0.52 * saturate(dot(nn, sun.xyz)), sun.w);\n"                                                                  /* brighter facing it, in shade away from it, */
    "    { float3 V = normalize(eye.xyz - i.w); float sr = saturate(dot(reflect(-V, nn), sun.xyz)), gl = 0.6 + 1.6 * saturate(0.45 - dot(c.rgb, float3(0.3, 0.59, 0.11)));\n"   /* and a sheen: the sun caught */
    "      c.rgb += ((pow(sr, 10) * 0.12 + pow(sr, 70) * 0.30) * float3(1, 0.96, 0.88) + pow(1 - saturate(abs(dot(V, nn))), 4) * 0.10 * fogc.rgb) * gl * sun.w; }\n"   /* towards it, the sky at a glancing angle - the dark glass more than the brick */
    "    if (mtl) { float3 V3 = normalize(eye.xyz - i.w), Rm = reflect(-V3, nn); float hm = saturate(dot(normalize(V3 + sun.xyz), nn)), fm = 0.10 + 0.35 * pow(1 - saturate(abs(dot(V3, nn))), 3);\n"
    "      c.rgb = lerp(c.rgb, lerp(fogc.rgb, float3(0.42, 0.56, 0.80) * max(tint.r, 0.4), saturate(Rm.y * 2)), fm * mtg * sun.w * 0.6);\n"
    "      c.rgb += min(pow(hm, 16) * 0.16 + pow(hm, 110) * 0.70, 0.75) * float3(1, 0.96, 0.88) * max(tint.rgb, 0.3) * sun.w * (0.12 + 0.88 * mtg); }\n"
    "    if (abs(c.a - 0.75) < 0.03 || facK > 0) { float3 V2 = normalize(eye.xyz - i.w), Rg = reflect(-V2, facK > 0 ? normalize(n) * sign(dot(normalize(n), V2)) : nn); float fz = 0.30 + 0.55 * pow(1 - saturate(abs(dot(V2, nn))), 3), pv = Hu(floor(i.w.xz / 120 + i.w.y / 160)) * 0.14;\n"   /* a window in the sun (texel alpha 0.75): */
    "      float3 sky = lerp(fogc.rgb, float3(0.30, 0.48, 0.80) * max(max(tint.r, tint.g), 0.4), saturate(Rg.y * 2.5)) * (0.86 + pv);\n"   /* reflective glass - the sky it faces, a pane a shade of its own, */
    "      sky = lerp(sky, float3(0.95, 0.96, 1.0) * max(tint.r, 0.5), smoothstep(0.55, 0.78, N(Rg.xz / max(Rg.y, 0.06) * 2.5 + 1.3)) * saturate(Rg.y * 4) * 0.55);\n"   /* the clouds in it, */
    "      c.rgb = lerp(c.rgb, sky / max(tint.rgb, 0.25), fz * sun.w * (facK > 1 ? 0.28 : facK > 0 ? 0.5 : 1)) + pow(saturate(dot(Rg, sun.xyz)), 250) * 2.4 * sun.w * float3(1, 0.95, 0.85) / max(tint.rgb, 0.25); } }\n"   /* more at a glancing angle (Fresnel), the sun's glint */
    /* the Sierra's river (vertex alpha 253, red over blue: course3d.h C3_River; user 2026-12-28 "flowing like a river and maybe a darker colour"): u 0 .. 1 across, v along in thousands; everything on it stretched along the
       run and carried down it, quicker in the middle; dark green-black, white at the banks and in riffles. */
    "  bool rv = abs(i.c.a - 0.992) < 0.002 && i.c.r > i.c.b * 1.5 && i.c.g < i.c.r * 1.4;\n"   /* (not the swamp, green over red: it was drawn as this river, foam streaks all over it - user 2026-12-28, the sweep's 7) */
    "  float2 rtu = ddx(i.t), rtv = ddy(i.t); float3 rwu = ddx(i.w), rwv = ddy(i.w);\n"   /* (outside: with a gradient in it the branch is no branch - every pixel of the world paid for the river, 129 -> 92 fps on the Deck) */
    "  [branch] if (rv) { float t = fad.w, sl = dot(wat.rgb, float3(0.30, 0.59, 0.11)), lt = saturate(0.30 + sl * 1.0); float3 V = normalize(eye.xyz - i.w); float2 q = float2(i.t.x * 2700, i.t.y * 1000);\n"
    "    { float ed = min(i.t.x, 1 - i.t.x), sp = 330 + 260 * saturate(ed * 4); float2 f1 = float2(q.x / 620, (q.y - t * sp) / 1500), f2 = float2(q.x / 230 + 0.3, (q.y - t * sp * 1.25) / 520), f3 = float2(q.x / 90, (q.y - t * sp * 1.5) / 190);\n"
    "      float2 rs = float2(2700, 1000), qx = rtu * rs, qy = rtv * rs; float px = max(length(qx), length(qy)), k3 = saturate(1.4 - px / 14), k2 = saturate(1.4 - px / 45); float2 g = (Wn.SampleGrad(S, f1, qx / float2(620, 1500), qy / float2(620, 1500)).rg - 0.5) * 0.36 + (Wn.SampleGrad(S, f2, qx / float2(230, 520), qy / float2(230, 520)).rg - 0.5) * 0.44 + (Wn.SampleGrad(S, f3, qx / float2(90, 190), qy / float2(90, 190)).rg - 0.5) * 0.30 * saturate(1.3 - i.d / 7000);\n"
    "      float det = rtu.x * rtv.y - rtv.x * rtu.y; det = abs(det) < 1e-14 ? 1e-14 : det; float3 al = (rwv * rtu.x - rwu * rtv.x) / det; al = normalize(float3(al.x, 0, al.z)); float3 ac = float3(al.z, 0, -al.x);\n"
    "      float3 Nw = normalize(float3(0, 1, 0) - ac * g.x - al * g.y), Rv = reflect(-V, Nw); float fr = 0.03 + 0.97 * pow(1 - saturate(dot(Nw, V)), 5), dp = saturate(ed * 5);\n"
    "      float3 body = lerp(float3(0.13, 0.215, 0.17), float3(0.045, 0.135, 0.135), dp) * lt, sk = lerp(float3(0.13, 0.205, 0.20) * lt, wat.rgb * float3(0.48, 0.62, 0.70), smoothstep(0.06, 0.42, Rv.y));\n"   /* the rock and the trees mirrored low down, the sky high up */
    "      c.rgb = lerp(body, sk, min(fr, 0.55)) + pow(saturate(dot(Rv, normalize(float3(-V.x, 0.35, -V.z)))), 220) * 0.30 * wat.w;\n"
    "      float n1 = Nu(float2(q.x / 150, (q.y - t * sp) / 700)), n2 = Nu(float2(q.x / 42, (q.y - t * sp * 1.1) / 210)), n3 = Nu(float2(q.x / 15, (q.y - t * sp * 1.2) / 60)), rf = Nu(float2(q.x / 900 + 3.1, q.y / 1900 + 7.7));\n"   /* streaks of foam down the run; more where it is shallow (rf stands still) and along the banks */
    "      float fo = smoothstep(0.0, 0.16 + 0.10 * (1 - k3), n1 * 0.45 + lerp(0.5, n2, k2) * 0.33 + lerp(0.5, n3, k3) * 0.22 - 0.72 + 0.20 * smoothstep(0.45, 0.75, rf) + 0.24 * (1 - smoothstep(0.0, 0.07, ed)));\n"
    "      c.rgb = lerp(c.rgb, float3(0.74, 0.81, 0.82) * lt * (0.75 + 0.3 * n3), fo * 0.80); c.a = 1; } }\n"
    "  if (abs(i.c.a - 0.992) < 0.002 && !rv) { float2 p = i.w.xz, g, w1, w2, w3; float t = fad.w, h, fr, sp, fo; float3 V = normalize(eye.xyz - i.w), Nw, Rv, sk, L; bool mh = i.c.g > i.c.r * 1.4 && i.c.g > i.c.b * 1.3;\n"   /* water (vertex alpha 253, course3d.h C3_Sea): a sea, */
    "    { float3 wa = Wn.Sample(S, p / 2600 + t * float2(0.050, 0.020)).rgb, wb = Wn.Sample(S, p / 2300 + float2(0.37, 0.61) + t * float2(0.034, -0.040)).rgb;\n"   /* bump mapped (R3_WaterNormals, t4), animated (user: "make it look like its water"): */
    "      w1 = wa.rg + wb.rg - 1; h = (wa.b + wb.b) * 0.5; }\n"                                                                                                                         /* each scale twice, moving different ways at about the speed of */
    "    w2 = Wn.Sample(S, p / 820 + t * float2(-0.090, 0.110)).rg + Wn.Sample(S, p / 760 + float2(0.21, 0.83) + t * float2(0.120, 0.070)).rg - 1;\n"                         /* a wave that size - the sum keeps changing shape instead of */
    "    w3 = Wn.Sample(S, p / 280 + t * float2(0.300, -0.220)).rg + Wn.Sample(S, p / 310 + float2(0.55, 0.17) + t * float2(-0.250, -0.330)).rg - 1;\n"                       /* sliding: swells, a cross sea, chop (mipmapped: calm far off) */
    "    bool sm = mh && i.c.b < i.c.g * 0.35; g = w1 * 0.26 + w2 * 0.18 + w3 * 0.11 * saturate(1.3 - i.d / 9000); float slo = mh ? smoothstep(0.9992, 0.9965, abs(normalize(n).y)) : 0; if (mh) g *= (sm ? 0.38 : 0.6) * saturate(1.25 - i.d / 9000) * (1 - 0.8 * slo);\n"    "    Nw = normalize(float3(-g.x, 1, -g.y)); Rv = reflect(-V, Nw); fr = 0.02 + 0.98 * pow(1 - saturate(dot(Nw, V)), 5);\n"                                                        /* -> normal; Fresnel */
    "    sk = lerp(wat.rgb * 0.6 + float3(0.02, 0.05, 0.08), float3(0.16, 0.30, 0.50) * (0.4 + 0.6 * max(max(wat.r, wat.g), wat.b)), saturate(max(Rv.y, 0.15) * 3));\n"   /* the sky it reflects: a deeper blue than the haze (some of it even at
                                                                     the grazing far edge - the horizon's own haze colour alone there laid an orange band along the far sea: note 2026-12-15 Peninsula 4225 "that haze
                                                                     should just be water") */
    "    { float3 body = lerp(lerp(float3(0.03, 0.19, 0.23), float3(0.02, 0.09, 0.18), saturate(i.d / 25000)),\n"
    "                         lerp(float3(0.20, 0.44, 0.64), float3(0.13, 0.31, 0.55), saturate(i.d / 25000)), saturate(wat.w));\n"   /* (in the sun - wat.w, the glint: clear weather by day - the
                                                                     original's sea blue (SEA128 / WATER128, about 60 122 178); overcast, rain, snow, night: the dark teal - user, 2026-12-06 "the current
                                                                     colour is good for rain otherwise it should be more like the original colour") */                                                                        /* the water's own colour: teal near, navy far */
    "      { float sl = dot(wat.rgb, float3(0.30, 0.59, 0.11)); body = lerp(body, wat.rgb * float3(0.50, 0.66, 0.80), 0.40) * saturate(0.35 + sl * 1.1); }\n"   /* (the sky's own colour and brightness in it: dark
                                                                     under a dark sky, warm at dusk - user note 2026-12-15 Sierra 1458 "the water should ideally match the sky colour as much as possible,
                                                                     so when its dark the water is dark etc.") */
    "      body += float3(0.02, 0.10, 0.09) * saturate(h * 1.4 - 0.4) * saturate(1 - V.y);\n"                                                                                     /* light through the crests */
    "      if (mh) { body = float3(0.13, 0.31, 0.24) * dot(body, float3(0.30, 0.59, 0.11)) * 1.1; sk = lerp(sk, float3(0.30, 0.42, 0.30) * dot(sk, float3(0.30, 0.59, 0.11)) * 1.5, 0.45) * 0.92; fr = fr * 1.3 + 0.08; }\n"   /* the Peninsula's marsh (vertex colour green over red and blue, course3d.h C3_MARSHT -
                                                                     user, 2026-12-15 "make the swamp water much darker than normal water", then "more of a water colour please", note 2858 "this doesnt look like water"): dark
                                                                     teal water, the sea's light / weather in it, rippling, more of the sky in it than the sea (a still pond mirrors) */
    "      if (sm) { float bl = dot(body, float3(0.30, 0.59, 0.11)), sl = dot(sk, float3(0.30, 0.59, 0.11)), si = Nu(p / 1100 + 5.1) * 0.65 + Nu(p / 260 + 1.7) * 0.35;\n"   /* (user 2026-12-28 "the water ... looks abit too pure"): brown with peat, silt clouding it in places, */
    "        body = lerp(float3(0.62, 0.72, 0.40), float3(1.25, 1.10, 0.62), smoothstep(0.35, 0.75, si)) * bl; sk = lerp(float3(0.44, 0.50, 0.40) * sl, wat.rgb * float3(0.66, 0.70, 0.70), smoothstep(0.015, 0.13, Rv.y + (si - 0.5) * 0.10)); }\n"   /* the trees round it mirrored low down, the sky higher */
    "      c.rgb = lerp(body, sk, min(fr * 0.9, sm ? 0.74 : mh ? 0.62 : 0.4)); }\n"                                                                                                                        /* Fresnel, capped: never a mirror (user: "a little bit less shiny") */
    "    L = normalize(float3(-V.x, 0.22, -V.z)); sp = min(pow(saturate(dot(Rv, L)), 500) * 0.6, 0.4);\n"                                                                           /* the sun's glints off the bumps, softer */
    "    fo = smoothstep(0.86, 0.97, h) * saturate(1 - i.d / 7000) * 0.25; if (mh) { fo = 0; sp *= 0.4; }\n"                                                                                                    /* a touch of foam on the highest crests, near */
    "    c.rgb = lerp(c.rgb, float3(0.8, 0.84, 0.86), fo) + sp * wat.w * float3(1, 0.95, 0.82) / max(tint.rgb, 0.2); c.a = 1;\n"
    "    if (sm) { float2 px = ddx(p), py = ddy(p); float2x2 rt = float2x2(0.8, -0.6, 0.6, 0.8); float3 s1 = lerp(T.SampleGrad(S, p / 520, px / 520, py / 520).rgb, T.SampleGrad(S, mul(rt, p) / 670 + 0.37, mul(rt, px) / 670, mul(rt, py) / 670).rgb, smoothstep(0.42, 0.58, Nu(p / 310 + 11.3))); float ll = dot(s1, float3(0.30, 0.59, 0.11));\n"   /* duckweed in rafts (course3d.h C3_SwScum's picture in the world's place, noise says where), lone leaves on the open water */
    "      float pn = Nu(p / 1500 + 2.3) * 0.5 + Nu(p / 430 + 7.9) * 0.32 + Nu(p / 120 + 3.1) * 0.18, cv = smoothstep(0.55, 0.61, pn + slo * 0.16 + (ll - 0.33) * 0.22), lf = smoothstep(0.58, 0.68, s1.r) * smoothstep(0.50, 0.57, pn);\n"
    "      float sl = saturate(0.30 + dot(wat.rgb, float3(0.30, 0.59, 0.11)) * 1.0); c.rgb = lerp(c.rgb, s1 * (0.66 + 0.34 * Nu(p / 700)) * sl, max(cv * 0.93, lf)); } }\n"
    "  if (!tun && shp.x > 0 && lit.w == 0 && rfl.y == 0 && sun.w > 0) { float3 gn = normalize(n); if (dot(gn, eye.xyz - i.w) < 0) gn = -gn;\n"   /* the buildings' shadows (the sun's shadow map): */
    "    bool tram = abs(i.c.a - 0.996) < 0.002 && i.t.x >= 16 && i.t.x < 40; if (tram || dot(gn, sun.xyz) > 0.02) { float4 sp = mul(float4(i.w + gn * (3 + i.d * 0.0008), 1), svp); float2 su = float2(sp.x * 0.5 + 0.5, 0.5 - sp.y * 0.5); int ix, iy; float sd = dot(gn, sun.xyz), bz = shp.z + (tram ? 0.06 : min(0.0016, 0.0002 * sqrt(1 - sd * sd) / sd) * shp.z / 0.0004);\n"   /* (the
                                                                     map's texels are ~5 units: a face the sun only grazes needs more room or it shades itself in stripes - Peninsula 1855's pleated bank; a tram is shaded by the buildings alone, all of it alike: its own shape in the map and its grainy normals gave speckles, City 4775 - course scan 2027-01-01) */   /* on whatever faces the sun (the road, */
    "      if (all(su > 0.002) && all(su < 0.998) && sp.z > 0) { float s2 = 0; [unroll] for (iy = -1; iy <= 1; iy++) [unroll] for (ix = -1; ix <= 1; ix++) s2 += Sm.SampleCmpLevelZero(SC, su + float2(ix, iy) * shp.y, sp.z + bz);\n"   /* the footpath, */
    "        c.rgb *= 1 - shp.x * (1 - s2 / 9) * (tram ? 0.8 : smoothstep(0.02, 0.24, sd)) * (shp.z > 0.00045 ? 1 - smoothstep(4500, 10000, i.d) : 1) * saturate(min(min(su.x, su.y), min(1 - su.x, 1 - su.y)) * (shp.z > 0.00045 ? 10 : 25)); } } }\n"   /* the other buildings), soft edged (3 x 3), faded at the map's edge */
    /* the shadows on the riders, police riders and cars, pixel by pixel (user 2027-01-02 "in sierra nevada the shadows didnt impact the rider" / "can you do per pixel shadow on the rider not overall
       shadow" / "anything that provides a shadow"): each pixel's own place in the world looked up in the sun's shadow map (walls, cliffs, buildings, rails) and in the cards' (Sq: trees, poles,
       lamps, the other riders - world3d.inc W3Cards); the darker of the two, as dark as on the road */
    "  if (lit.w > 0 && i.b > 1.5 && (shp.x > 0 || shq.x > 0)) { float dk = 0; int ix, iy;\n"
    "    if (shp.x > 0) { float4 sp = mul(float4(i.w, 1), svp); float2 su = float2(sp.x * 0.5 + 0.5, 0.5 - sp.y * 0.5); if (all(su > 0.002) && all(su < 0.998) && sp.z > 0) { float s2 = 0;\n"
    "      [unroll] for (iy = -1; iy <= 1; iy++) [unroll] for (ix = -1; ix <= 1; ix++) s2 += Sm.SampleCmpLevelZero(SC, su + float2(ix, iy) * shp.y, sp.z + shp.z); dk = shp.x * (1 - s2 / 9) * (1 - smoothstep(4500, 10000, i.d)); } }\n"
    "    if (shq.x > 0) { float4 sp = mul(float4(i.w, 1), svq); float2 su = float2(sp.x * 0.5 + 0.5, 0.5 - sp.y * 0.5); if (all(su > 0.002) && all(su < 0.998) && sp.z > 0) { float s2 = 0;\n"
    "      [unroll] for (iy = -1; iy <= 1; iy++) [unroll] for (ix = -1; ix <= 1; ix++) s2 += Sq.SampleCmpLevelZero(SC, su + float2(ix, iy) * shq.y, sp.z + shq.z); dk = max(dk, shq.x * (1 - s2 / 9) * (1 - smoothstep(shq.w * 0.6, shq.w, i.d))); } }\n"
    "    c.rgb *= 1 - dk; }\n"
    "  { float2 p = i.w.xz; float nn = Nu(p / 300 + 17.3) * 0.72 + Nu(p / 85 + 3.3) * 0.28, fl = saturate((abs(normalize(n).y) - 0.8) * 8), on = fad.z > 0 && lit.w == 0 && rfl.y == 0 && abs(i.c.a - 0.992) >= 0.002 && abs(i.c.a - 0.976) > 0.0015 ? min(fad.z, 1) * fl : 0, th = 0.59 - saturate(fad.z - 1) * 0.06;\n"   /* rain: puddles on what lies flat */
    "    float pd = smoothstep(th, th + 0.025, nn) * on, wet = smoothstep(th - 0.11, th + 0.01, nn) * on; float3 V = normalize(eye.xyz - i.w); c.rgb *= a;\n"                                      /* (irregular, a damp rim round them) */
    "    if (pd > 0) { float2 rg = 0, cl, q; float t = fad.w, fr; float3 sk = fogc.rgb * tint.rgb * 0.35, bd;\n"
    "      [unroll] for (k = 0; k < 2; k++) { float2 pp = p / 70 + k * 0.5; cl = floor(pp); q = frac(pp) - 0.5 - (float2(H(cl + 1.7), H(cl + 5.3)) - 0.5) * 0.4;\n"   /* raindrops: rings spreading */
    "        { float ph = frac(t * 0.9 + H(cl + k * 11.1)), r = length(q), w = sin((r - ph * 0.45) * 60) * saturate(1 - abs(r - ph * 0.45) * 12) * (1 - ph); rg += q / max(r, 0.001) * w; } }\n"   /* on the water */
    "      if (rfl.z > 0) { float4 R = Rf.SampleLevel(S, i.p.xy * rfl.zw + rg * 0.006, 0); sk = R.rgb + sk * (1 - R.a); }\n"                                                         /* the world mirrored in it */
    "      fr = (0.08 + 0.22 * pow(1 - saturate(V.y), 4)) * 0.7;\n"                                                                                                                          /* more mirror the flatter you look */
    "      bd = c.rgb * 0.6 * float3(0.9, 0.93, 1.0);\n"                                                                                                                            /* the road under the water, darker */
    "      c.rgb = lerp(c.rgb * (1 - 0.2 * wet), bd + sk * fr + (a - tint.rgb) * 0.35 + length(rg) * 0.02 * tint.rgb, pd); }\n"                                                    /* + the lights; the ripples catch the light */
    "    else c.rgb *= 1 - 0.2 * wet; }\n"                                                                                                                                          /* (damp road) */
    "  if (fad.z > 0 && lit.w == 0 && rfl.y == 0 && i.d < FXD * 0.72 && abs(i.c.a - 0.976) > 0.0015 && abs(i.c.a - 0.992) >= 0.002) { float2 p = i.w.xz / 45, q, cl; float rh = 0; int m;\n"   /* rain hitting the */
    "    [unroll] for (m = 0; m < 2; m++) { float2 pp = p + m * 0.5; cl = floor(pp); q = frac(pp) - 0.5 - (float2(Hu(cl + 2.1), Hu(cl + 4.7)) - 0.5) * 0.5;\n"                          /* ground: in each cell a */
    "      { float ph = frac(fad.w * 1.6 + Hu(cl + m * 3.3)), r = length(q) * 45, rr = ph * 60; rh += step(ph, 0.22) * saturate(1 - abs(r - rr) / 2.5) * (1 - ph / 0.22); } }\n"   /* drop's ring now and then, */
    "    c.rgb += rh * 0.07 * tint.rgb * saturate((abs(normalize(n).y) - 0.8) * 8) * saturate(1 - i.d / 5000); }\n"                                                                  /* faint, near only */
    "  if (trk.w > 0 && abs(i.c.a - 0.996) < 0.002 && abs(c.a - 0.75) < 0.03) { float3 ec = H(floor(i.w.xz / 700)) < 0.3 ? float3(0.75, 0.85, 1.0) : float3(1.0, 0.76, 0.42);\n"   /* a facade's window (alpha 0.75, world3d.inc): lit at night in */
    "    c.rgb = lerp(c.rgb, ec * saturate(0.3 + 1.5 * y) * 0.85, trk.w * (i.t.x >= 8 && i.t.x < 40 ? 0 : step(0.25, H(floor(i.w.xz / 900) + 3.1)))); }\n"                                        /* three buildings out of four, warm or cool */
    "  if (trk.w > 0 && abs(i.c.a - 0.996) < 0.002 && i.t.x >= 8 && i.t.x < 40 && c.a > 0.72 && c.a < 0.82) { float cd = floor(i.t.x / 8), gw = c.a > 0.768 ? 0.62 : 1;\n"   /* a Sierra house's window (u from 8: course3d.h C3_HsLit), its glass and curtains */
    "    float3 lc = cd < 1.5 ? float3(0, 0, 0) : cd < 2.5 ? float3(1.0, 0.74, 0.38) : cd < 3.5 ? float3(0.62, 0.36, 0.14) : float3(0.40, 0.56, 0.86) * (0.85 + 0.15 * sin(fad.w * 7) * sin(fad.w * 3.1));\n"   /* (alpha 0.784 the curtains): dark, lit, a dim lamp, a television */
    "    if (cd > 1.5) c.rgb = lerp(c.rgb, lc * (gw < 1 ? gw * (0.55 + 1.2 * y) : 0.80 + 0.35 * (1 - frac(i.t.y))), trk.w); }\n"
    "  if (trk.w > 0 && abs(i.c.a - 0.996) < 0.002 && abs(c.a - 0.65) < 0.03) c.rgb = lerp(c.rgb, i.t.x >= 16 ? saturate(c0 * float3(1, 0.98, 0.92) * 1.15) : c.rgb * 1.6 / max(max(tint.r, tint.g), 0.3) + 0.08, trk.w);\n"                 /* (the tram's lamps and sign, u from 16: their own colour whatever light falls on them - a car's tail lamps beside it made one headlamp pink) */ /* a shop sign (alpha 0.65): glowing in its own colour */
    "  if (trk.w > 0 && facK > 0) c.rgb = lerp(c.rgb, facE, trk.w * facLit);\n"   /* the City set at night: the lit rooms / shops (facLit, above) glow */
    "  if (abs(i.c.a - 0.996) < 0.002 && abs(c.a - 0.549) < 0.02) { float3 nb = NEONRAW ? c0 : c.rgb, nc = nb / max(max(max(nb.r, nb.g), nb.b), 0.02);\n"   /* a neon tube (0x8C): its own colour, */
    "    nc = pow(saturate(nc), 4); c.rgb = lerp(c.rgb * 1.15, nc * 1.8 + 0.10, saturate(trk.w * 1.2 + 0.2)); }\n"   /* faintly by day, blazing at night */
    "  if (road) { float mx = max(max(c.r, c.g), c.b), mn = min(min(c.r, c.g), c.b), w = 1 - smoothstep(0.05, 0.13, mx - mn);\n"   /* the asphalt grey: the original's palette made it */
    "    c.rgb = lerp(c.rgb, dot(c.rgb, float3(0.3, 0.59, 0.11)) * float3(1.0, 0.99, 0.97), 0.8 * w); }\n"   /* blue-violet (Sierra's PLAIN / WHITE ~ 85 80 93: a lavender road, RESUME open item) - its painted lines (saturated) kept */
    "  if ((road || walk || gut || cob) && sun.w > 0) { float3 V = normalize(eye.xyz - i.w), R = reflect(-V, rn); float d2 = saturate(dot(R, sun.xyz)), gk = walk || gut || cob ? (tile ? 0.6 : 1.0) : (opt.x > 0 ? 1.25 : 0.85) * (1 + 0.6 * pol);\n"   /* the road / footpath / gutter in the sun: a sheen off the (bumped) surface, */
    "    c.rgb *= 1 + (walk || cob ? 0.65 : 0.30) * (dot(rn, sun.xyz) - sun.y) * sun.w;\n"   /* the bumps lit and shaded by the sun (the footpath's more), */
    "    c.rgb += min(((pow(d2, 2) * 0.10 + pow(d2, 8) * 0.22 + pow(d2, 60) * 0.35 + pow(d2, 400) * 0.6) * float3(1, 0.97, 0.9) + pow(1 - saturate(V.y * 4), 3) * 0.07 * fogc.rgb) * sun.w * gk, 0.28);\n"   /* towards the sun, glossy far off (the course's own road a little less); capped (user, 2026-11-15: "cap the shine ... still excessive at some points of the day") */
    "    c.rgb += min((pow(d2, 140) * 1.4 + pow(d2, 24) * 0.25) * gloss * sun.w * float3(1, 0.97, 0.92), 0.45); }\n"   /* glossy (the tiles, the wet gutter, the grates' iron): a sharp glint, capped */
    "  if ((walk || gut || cob) && lit.w == 0) { float3 V = normalize(eye.xyz - i.w); float fr = pow(1 - saturate(dot(V, rn)), tile ? 3 : 4); c.rgb += fr * (tile ? 0.45 : 0.22) * fogc.rgb * (0.5 + 0.5 * sun.w); }\n"   /* the footpath: the sky in it at a glancing angle, whichever way (daytime; the tiles more) */
    "  if (abs(i.c.a - 0.9216) < 0.0015) { float2 g = i.t * float2(4, 4), ce = floor(g), fq = frac(g); float t = fad.w, wv = 0.5 + 0.5 * sin(ce.y * 0.45 - t * 3.0 + ce.x * 0.6),\n"   /* the rainbow road (vertex alpha 235, course3d.h C3_Lanes - ground_art.h RAINBOW; user, 2026-11-19): */
    "      hu = frac(ce.y * 0.035 + ce.x * 0.06 - t * 0.15), ed = smoothstep(0.0, 0.09, min(min(fq.x, 1 - fq.x), min(fq.y, 1 - fq.y)));\n"   /* squares, each a hue that drifts along the road, */
    "      float3 rc = saturate(abs(frac(hu + float3(0, 2.0 / 3, 1.0 / 3)) * 6 - 3) - 1); c.rgb = rc * (0.35 + 0.75 * wv) * (0.15 + 0.85 * ed) + rc * ed * 0.35 * wv * wv; }\n"   /* brightening in waves running down the road, dark gaps */
    "  float f = Fog(i.d, i.w), fa = 1 - saturate((i.d - fad.x) * fad.y); c.rgb = lerp(c.rgb, fogc.rgb, f) * fogp.w; fa *= wA;\n"   /* fogp.w = brightness (fades) */
    "  return float4(c.rgb * fa, fa); }\n"   /* towards the draw distance the world fades into the sky behind it (premultiplied: GpuCompose) - nothing pops in */
    "float4 psskirt(VO i) : SV_Target { float4 c = psmain(i); float2 dd = i.w.xz - eye.xz; clip((i.w.y < eye.y - 40 || dot(dd, dd) < 2.25e8) ? 1 : -1); return c; }\n"   /* the skirts (pass 2, course3d.h C3_Skirt):
                                                                       none above the eye past 15000 (nearer, beyond a hill's cut end, its underside is that hill's ground: Pacific Highway 1547) - a skirt there showed only its underside, a flat band floating across the horizon, near part green,
                                                                       far part in the haze, over the course's painted horizon (user notes 2026-12-06 Pacific Highway 1586 "weird occurence of green
                                                                       terrain here", the "gap here" ones); user 2026-12-10: the clip left real gaps in far hillside (Napa Valley: terrain "floating" from some camera heights / pitches), so skirts are now drawn whole;
                                                                       test switch RR_SKIRTCLIP=1: this clip back on */
    /* rain (user 2026-12-25 "make the rain better please abit more realistic to a bike travelling fast"): each drop is a thin, soft streak along the way it moved past the camera while the
       shutter was open, made here from its number alone (no vertices sent): three boxes of drops round the camera - near, middle, far - that wrap round it as it rides.  Drawn into the
       world's picture with its depth, so walls, cars and riders hide what falls behind them; lit by the sky's haze, the lamps and the headlights */
    "cbuffer Rn : register(b1) { float4 rO[3]; float4 rN; float4 rV; float4 rF; float4 rP; float4 rL; float4 rW; };\n"   /* rO = each box's drift (0..1) and size; rN = how many in each, the gusts' depth; rV = the way moved in the shutter's time; rF = the
                                                                       view's way, pixels a unit covers at 1; rP = target size, opacity, drop width; rL = the light on them; rW = the gusts' drift */
    "struct RO { float4 p : SV_Position; noperspective float2 q : TEXCOORD0; nointerpolation float4 c : COLOR; };\n"
    "float Hr(uint h) { h = (h ^ 61u) ^ (h >> 16); h *= 9u; h ^= h >> 4; h *= 668265261u; h ^= h >> 15; return (h & 65535u) / 65536.0; }\n"
    "RO vsrain(uint id : SV_VertexID) { RO o; uint d = id / 6, k = id % 6, g = d < (uint)rN.x ? 0 : d < (uint)(rN.x + rN.y) ? 1 : 2; int m; o.p = float4(0, 0, -1, 1); o.q = 0; o.c = 0;\n"
    "  float sd = (k == 1 || k == 2 || k == 4) ? 1 : -1, tl = (k == 2 || k == 4 || k == 5) ? 1 : 0, S = rO[g].w, e = Hr(d * 4 + 3);\n"
    "  float3 F = rF.xyz, ce = F * 0.44, a = (frac(float3(Hr(d * 4), Hr(d * 4 + 1), Hr(d * 4 + 2)) + rO[g].xyz - ce) - 0.5 + ce) * S, b = a - rV.xyz * (0.75 + 0.5 * e);\n"   /* a: the drop, b: where it was */
    "  float za = dot(a, F), zb = dot(b, F), zn = 24; if (za < zn && zb < zn) return o;\n"
    "  if (za < zn) a = lerp(a, b, (zn - za) / (zb - za)); else if (zb < zn) b = lerp(b, a, (zn - zb) / (za - zb)); za = max(za, zn); zb = max(zb, zn);\n"
    "  float4 A = mul(float4(eye.xyz + a, 1), vp), B = mul(float4(eye.xyz + b, 1), vp); float2 sa = A.xy / A.w * rP.xy, sb = B.xy / B.w * rP.xy, dr = sb - sa; float ln = length(dr); dr = ln > 0.01 ? dr / ln : float2(0, 1);\n"
    "  float z = tl > 0 ? zb : za, wp = rF.w * rP.w * (0.7 + 0.6 * e) / z, wt = clamp(wp, 1.0, 3.6), zm = (za + zb) * 0.5;\n"   /* never thinner than a pixel: fainter instead */
    "  float al = rP.z * (0.55 + 0.75 * e) * sqrt(saturate(wp / wt)) * saturate(1.15 - max(za, zb) / (S * 0.94)) * (0.35 + 0.65 * smoothstep(150, 1100, zm)) * smoothstep(20, 160, zm) * saturate((ln + 6) / 24);\n"
    "  float2 gp = (eye.xz + a.xz + rW.xy) / 2300; al *= lerp(1, 0.25 + 1.5 * smoothstep(0.25, 0.75, Nu(gp + 7.7)), rN.w);\n"   /* sheets of it, blown along */
    "  float3 w = eye.xyz + (a + b) * 0.5, l = rL.rgb;\n"
    "  [loop] for (m = 0; m < 16; m++) { if (m >= (int)lit.x) break; { float3 dd = lp[m].xyz - w; float q = saturate(1 - dot(dd, dd) / (lp[m].w * lp[m].w)); l += lc[m].rgb * q * q * rL.w; } }\n"
    "  [loop] for (m = 0; m < 6; m++) { if (m >= (int)trk.z) break; { float3 dd = w - spP[m].xyz; float dl = length(dd), q = saturate(1 - dl / spP[m].w); l += spC[m].rgb * q * smoothstep(spD[m].w, spC[m].w, dot(dd, spD[m].xyz) / max(dl, 1)) * rL.w; } }\n"
    "  o.p = tl > 0 ? B : A; o.p.xy += (float2(-dr.y, dr.x) * sd * wt + dr * (tl > 0 ? 1 : -1)) / rP.xy * o.p.w; o.q = float2(sd, tl); o.c = float4(l * fogp.w, al); return o; }\n"
    "float4 psrain(RO i) : SV_Target { float u = i.q.x, v = i.q.y, a = i.c.a * exp(-3.2 * u * u) * smoothstep(0, 0.10, v) * smoothstep(1, 0.45, v); return float4(i.c.rgb * (0.86 + 0.34 * exp(-14 * (u - 0.25) * (u - 0.25))), a); }\n"   /* a bright line down it, off the middle */
    /* the water off the tyres on a wet road (user 2026-12-25 "can you redo the water spray to be actual spray instead of what it is now from the tyres?"): each bike throws up a fan of very fine water -
       soft mist that spreads and thins out behind the wheel, with fine drops drawn out along their way through it; in a puddle more of it, higher and out to both sides.  Made from the particle's number
       and the time (nothing kept, nothing sent but where each tyre is), with the world's depth */
    "cbuffer Sy : register(b1) { float4 yA[12]; float4 yB[12]; float4 yL; float4 yP; };\n"   /* yA = the tyre on the road, how wet (0..1); yB = the way back x / z, speed 0..1, puddle 0..1; yL = the light, seconds; yP = half the target's size, pixels a unit covers at 1, lamps */
    "struct YO { float4 p : SV_Position; noperspective float2 q : TEXCOORD0; nointerpolation float4 c : COLOR; nointerpolation float2 s : TEXCOORD1; };\n"
    "YO vsspray(uint id : SV_VertexID) { YO o; uint d = id / 6, k = id % 6, b = d / 520; int m; o.p = float4(0, 0, -1, 1); o.q = 0; o.c = 0; o.s = 0; float str = yA[b].w, sp = yB[b].z, pud = max(yB[b].w, 0); bool sn = yB[b].w < 0;\n"
    "  float h0 = Hr(d * 5 + 11), life = ((d % 520) < 150 ? 0.32 + 0.42 * h0 : 0.16 + 0.24 * h0) * (sn ? 1.5 : 1), ag = yL.w / life + Hr(d * 5 + 12) * 7; uint cy = (uint)floor(ag), sd = d * 8 + cy * 7919u; float a = frac(ag), t = a * life;\n"
    "  float h1 = Hr(sd), h2 = Hr(sd + 1), h3 = Hr(sd + 2), h4 = Hr(sd + 3), h5 = Hr(sd + 4); if (h5 > str * (0.55 + 0.45 * pud)) return o; bool mist = (d % 520) < 150;\n"
    "  float3 bk = float3(yB[b].x, 0, yB[b].y), si = float3(-bk.z, 0, bk.x); float sg = h3 + Hr(sd + 5) - 1;\n"
    "  float vb = lerp(90, 300, sp) * (0.35 + 0.65 * h1), vu = lerp(45, 185, sp) * (mist ? 0.15 + 0.50 * h2 : 0.20 + 1.0 * h2) * (1 + 0.5 * pud), vs = sg * (mist ? 48 + 62 * sp : 46 + 84 * sp) * (1 + 1.1 * pud) + (mist ? 0 : sign(sg) * pud * 70 * h4), gr = mist ? 90 : 560, h0y = (mist ? 9 : 16) * h4 * h4;\n"
    "  if (sn) { vu *= mist ? 2.1 : 1.35; vs *= mist ? 1.3 : 1.5; vb *= mist ? 0.8 : 1; if (mist) gr = 70; }\n"   /* snow: powder that billows and hangs, lumps flung out of it */
    "  float3 v = bk * vb + si * vs + float3(0, vu - gr * t, 0), w = yA[b].xyz + bk * (1 + h0y * 0.35 + vb * t) + si * (sg * 7 + vs * t) + float3(0, 1.5 + h0y + vu * t - 0.5 * gr * t * t, 0);\n"
    "  float sz = mist ? lerp(3, 11 + 11 * sp + 6 * pud, sqrt(a)) * (0.7 + 0.6 * h1) * (sn ? 1.9 : 1) : (0.20 + 0.28 * h1) * (sn ? 1.3 + 3.0 * h4 * h4 : 1); if (w.y < yA[b].y + sz * 0.5) { if (!mist) return o; w.y = yA[b].y + sz * 0.5; }\n"
    "  float4 A = mul(float4(w, 1), vp), B = mul(float4(w - v * (mist ? 0.05 : sn ? 0.006 : 0.022), 1), vp); if (A.w < 30 || B.w < 30) return o; float2 sa = A.xy / A.w * yP.xy, sb = B.xy / B.w * yP.xy, dr = sb - sa; float ln = length(dr); dr = ln > 0.01 ? dr / ln : float2(0, 1);\n"
    "  float r = yP.z * sz / A.w, wt = mist ? max(r, 1.5) : clamp(r, 0.9, 3), al = mist ? 0.060 * (1 - a) * smoothstep(0, 0.16, a) * (0.6 + 0.4 * sp + 0.35 * pud) : 0.36 * min(1, r / wt + 0.35) * (1 - a) * smoothstep(0, 0.06, a);\n"
    "  if (sn) al = mist ? al * 3.6 : 0.85 * min(1, r / wt + 0.25) * (1 - a * a) * smoothstep(0, 0.05, a);\n"
    "  float sx = (k == 1 || k == 2 || k == 4) ? 1 : -1, tl = (k == 2 || k == 4 || k == 5) ? 1 : 0; float3 l = yL.rgb * (sn ? lerp(float3(0.84, 0.90, 1.00), 1.06, h1) : mist ? 0.96 : 1.06);\n"
    "  [loop] for (m = 0; m < 16; m++) { if (m >= (int)lit.x) break; { float3 dd = lp[m].xyz - w; float q = saturate(1 - dot(dd, dd) / (lp[m].w * lp[m].w)); l += lc[m].rgb * q * q * yP.w; } }\n"
    "  [loop] for (m = 0; m < 6; m++) { if (m >= (int)trk.z) break; { float3 dd = w - spP[m].xyz; float dl = length(dd), q = saturate(1 - dl / spP[m].w); l += spC[m].rgb * q * smoothstep(spD[m].w, spC[m].w, dot(dd, spD[m].xyz) / max(dl, 1)) * yP.w; } }\n"
    "  o.p = tl > 0 ? B : A; o.p.xy += (float2(-dr.y, dr.x) * sx * wt + dr * (tl > 0 ? 1 : -1) * (mist ? wt : 0.5)) / yP.xy * o.p.w; o.q = float2(sx, tl * 2 - 1); o.s = float2(mist ? 1 : 0, h1 * 60 + h4 * 7);\n"
    "  o.c = float4(l * fogp.w, al * (1 - Fog(A.w, w))); return o; }\n"
    "float4 psspray(YO i) : SV_Target { float2 q = i.q; if (i.s.x < 0.5) return float4(i.c.rgb, i.c.a * exp(-2.5 * q.x * q.x) * saturate(1.3 - abs(q.y) * 1.3));\n"
    "  float r2 = dot(q, q), n = Sg(q * 2.1 + i.s.y) * 0.6 + Sg(q * 5.3 + i.s.y * 1.7) * 0.4; return float4(i.c.rgb, i.c.a * saturate(1 - r2) * saturate(1 - r2) * smoothstep(0.30, 0.66, n + 0.18 * (1 - r2)) * 1.5); }\n"   /* mist: torn, not a round puff */
    "float4 psglow(VO i) : SV_Target { float4 c = T.Sample(S, i.t) * i.c; float f = Fog(i.d, i.w); if (i.t.x > 7.5) f *= 0.15;\n"   /* (texture u + 8: a fork sign's lamp, carrying through the fog) */   /* light halos (batch alpha 3): added, the target's alpha kept */
    "  return float4(c.rgb * c.a * (1 - f * 0.85) * fogp.w, 0); }\n"
    "float4 psid(VO i) : SV_Target { return float4(i.c.rgb, 1); }\n"   /* (test switch RR_PIECEID=1: every surface its vertex colour as is - world3d.inc W3PieceIdTint writes the piece number there) */
    "float4 pslens(VO i) : SV_Target { float4 c = T.Sample(S, i.t) * i.c; float f = Fog(i.d, i.w); if (i.t.x > 7.5) f *= 0.15;\n"   /* (texture u + 8: a fork sign's lamp, carrying through the fog) */   /* a lamp lens (batch alpha 5): its own light, laid over (alpha blend), the target's alpha kept */
    "  return float4(lerp(c.rgb, fogc.rgb, f * 0.85) * fogp.w, c.a); }\n";

typedef HRESULT (WINAPI *R3Compile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO *, ID3DInclude *, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob **, ID3DBlob **);

/* the compiled shaders kept in cache\shaders (2026-12-25, user "speed up loading of the course": compiling them was 3.3 s of the first race's load, every time the game was started).  The
   name has the source's checksum, so a changed shader is compiled again; the older ones of that name go.  Test switch RR_NOSHADERCACHE=1 */
#define R3_NWARM 15
static volatile LONG r3_warmAt, r3_warmNew; static void (*r3_warmTell)(void);   /* the shader R3_Warm's thread is at (1..R3_NWARM, 0 = not running); 1 = one had to be compiled, not only read; told at each step */
static CRITICAL_SECTION r3_shCs; static int r3_shCsOn;   /* (R3_Warm's thread and the race load: one compiles, the other waits and reads) */
static ID3DBlob *R3_CompileNow(R3 *r, R3Compile cc, const char *entry, const char *target);
static const char *r3_shMake;   /* R3_MakeShaders: the folder they are made in */
typedef HRESULT (WINAPI *R3MkBlob)(SIZE_T, ID3DBlob **);
static ID3DBlob *R3_ReadKept(const char *path, R3MkBlob mk)   /* { mark, size, the bytes' checksum, 0 } + the bytes */
{   FILE *f = fopen(path, "rb"); unsigned hd[4], h = 2166136261u; ID3DBlob *b = NULL; size_t i; const unsigned char *p;
    if (!f) return NULL;
    if (fread(hd, 4, 4, f) == 4 && hd[0] == 0x31534352 && hd[1] > 0 && hd[1] < 4000000 && SUCCEEDED(mk(hd[1], &b))) {
        p = (const unsigned char *)ID3D10Blob_GetBufferPointer(b);
        if (fread((void *)p, 1, hd[1], f) == hd[1]) for (i = 0; i < hd[1]; i++) h = (h ^ p[i]) * 16777619u; else h = ~hd[2];
        if (h != hd[2]) { ID3D10Blob_Release(b); b = NULL; } }
    fclose(f); return b; }
static ID3DBlob *R3_Compile(R3 *r, R3Compile cc, const char *entry, const char *target)
{
    const char *dir = getenv("RR_SHADER_DIR");   /* (test switch RR_SHADER_DIR=<folder>: kept there instead - an empty one = a first start) */
    HMODULE dc; R3MkBlob mk; char path[MAX_PATH], pat[MAX_PATH]; unsigned hd[4]; ID3DBlob *b = NULL; FILE *f; size_t i; int lock;
    unsigned long long k = 14695981039346656037ull; const char *q = getenv("RR_OLDNEON") ? "0" : "1";
    if (getenv("RR_NOSHADERCACHE") || (!(dc = GetModuleHandleA("rr_d3dcompiler_47.dll")) && !(dc = GetModuleHandleA("d3dcompiler_47.dll"))) || !(mk = (R3MkBlob)GetProcAddress(dc, "D3DCreateBlob"))) return R3_CompileNow(r, cc, entry, target);
    for (i = 0; i < sizeof r3_hlsl - 1; i++) k = (k ^ (unsigned char)r3_hlsl[i]) * 1099511628211ull;
    k = (k ^ (unsigned char)*q) * 1099511628211ull; for (q = target; *q; q++) k = (k ^ (unsigned char)*q) * 1099511628211ull;
    if (r3_shMake) dir = r3_shMake; else if (!dir || !*dir) dir = "cache\\shaders";
    _snprintf(path, sizeof path - 1, "%s\\%s_%08x%08x.cso", dir, entry, (unsigned)(k >> 32), (unsigned)k); path[sizeof path - 1] = 0;
    lock = r3_shCsOn && strncmp(entry, "psworld", 7) != 0;   /* (those are only made by the warm thread, a race goes without until then: it must not wait for them) */
    if (lock) EnterCriticalSection(&r3_shCs);
    b = R3_ReadKept(path, mk);
    if (!b && !r3_shMake && !getenv("RR_SHADER_DIR")) { char sh[MAX_PATH]; _snprintf(sh, sizeof sh - 1, "mod\\shaders%s", strrchr(path, '\\')); sh[sizeof sh - 1] = 0; b = R3_ReadKept(sh, mk); }   /* (the ones that came with the game) */
    if (!b && !cc) return NULL;   /* (only if it is kept: R3_Init, psworld) */
    if (!b && !r3_warmNew) { InterlockedExchange(&r3_warmNew, 1); if (r3_warmAt && r3_warmTell) r3_warmTell(); }
    if (!b && (b = R3_CompileNow(r, cc, entry, target)) != NULL) { WIN32_FIND_DATAA fd; HANDLE h; const unsigned char *p = (const unsigned char *)ID3D10Blob_GetBufferPointer(b); char tmp[MAX_PATH + 16]; int ok;
        if (!r3_shMake) { CreateDirectoryA("cache", NULL); CreateDirectoryA("cache\\shaders", NULL); }
        _snprintf(pat, sizeof pat - 1, "%s\\%s_*.cso", dir, entry); pat[sizeof pat - 1] = 0;
        if ((h = FindFirstFileA(pat, &fd)) != INVALID_HANDLE_VALUE) { do { char o[2 * MAX_PATH]; _snprintf(o, sizeof o - 1, "%s\\%s", dir, fd.cFileName); o[sizeof o - 1] = 0; DeleteFileA(o); } while (FindNextFileA(h, &fd)); FindClose(h); }
        hd[0] = 0x31534352; hd[1] = (unsigned)ID3D10Blob_GetBufferSize(b); hd[2] = 2166136261u; hd[3] = 0; for (i = 0; i < hd[1]; i++) hd[2] = (hd[2] ^ p[i]) * 16777619u;
        _snprintf(tmp, sizeof tmp - 1, "%s.%lu", path, GetCurrentProcessId()); tmp[sizeof tmp - 1] = 0;
        if ((f = fopen(tmp, "wb")) != NULL) { ok = fwrite(hd, 4, 4, f) == 4 && fwrite(p, 1, hd[1], f) == hd[1]; ok = fclose(f) == 0 && ok; if (!ok || !MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) { if (ok) CopyFileA(tmp, path, FALSE); DeleteFileA(tmp); } }   /* (a rename can be refused: copied then, as the course file) */ }
    if (lock) LeaveCriticalSection(&r3_shCs);
    return b;
}
/* the game's start: the shaders not kept yet are compiled behind the menus */
static const char *const r3_warm[R3_NWARM][2] = { { "vsmain", "vs_4_0" }, { "psmain", "ps_4_0" }, { "psglow", "ps_4_0" }, { "pslens", "ps_4_0" }, { "vsshadow", "vs_4_0" }, { "psshadow", "ps_4_0" },
        { "vsrain", "vs_4_0" }, { "psrain", "ps_4_0" }, { "vsspray", "vs_4_0" }, { "psspray", "ps_4_0" }, { "vsgrass", "vs_4_0" }, { "psgrass", "ps_4_0" },
        { "psworld1", "ps_4_0" }, { "psworld2", "ps_4_0" }, { "psworld3", "ps_4_0" } };   /* (psworld<n>: psmain with VAR n) */
static DWORD WINAPI R3_WarmThread(void *arg)
{
    static R3 r; int i; HMODULE dc = LoadLibraryA("rr_d3dcompiler_47.dll"); R3Compile cc; (void)arg;
    if (!dc) dc = LoadLibraryA("d3dcompiler_47.dll");
    cc = dc ? (R3Compile)GetProcAddress(dc, "D3DCompile") : NULL;
    for (i = 0; cc && i < R3_NWARM; i++) { ID3DBlob *b; InterlockedExchange(&r3_warmAt, i + 1); if (r3_warmNew && r3_warmTell) r3_warmTell(); b = R3_Compile(&r, cc, r3_warm[i][0], r3_warm[i][1]); if (b) ID3D10Blob_Release(b); }
    InterlockedExchange(&r3_warmAt, 0); if (r3_warmNew && r3_warmTell) r3_warmTell();
    return 0;
}
/* scripts\build_shaders.ps1: every shader made in `dir`, all at once - they go out with the game (data\mod\shaders), so nobody compiles them: on the Steam Deck psmain alone took 42 s with two cores
   busy, the psworld<n> minutes, and a game left before that began again at the next start ("fps was bad", user 2027-01-02) */
static R3Compile r3_makeCc;
static DWORD WINAPI R3_MakeThread(void *arg) { R3 *r = (R3 *)calloc(1, sizeof(R3)); int i = (int)(INT_PTR)arg; ID3DBlob *b = r ? R3_Compile(r, r3_makeCc, r3_warm[i][0], r3_warm[i][1]) : NULL; if (b) ID3D10Blob_Release(b); free(r); return b != NULL; }
static void R3_MakeShaders(const char *dir)
{   HANDLE th[R3_NWARM]; int i, n = 0; HMODULE dc = LoadLibraryA("d3dcompiler_47.dll"); r3_makeCc = dc ? (R3Compile)GetProcAddress(dc, "D3DCompile") : NULL; if (!r3_makeCc) return;
    r3_shMake = dir; for (i = 0; i < R3_NWARM; i++) if ((th[n] = CreateThread(NULL, 0, R3_MakeThread, (void *)(INT_PTR)i, 0, NULL)) != NULL) n++;
    WaitForMultipleObjects(n, th, TRUE, INFINITE); }
static void R3_Warm(void)
{
    HANDLE th; if (r3_shCsOn || getenv("RR_NOSHADERCACHE")) return;
    InitializeCriticalSection(&r3_shCs); r3_shCsOn = 1;
    if ((th = CreateThread(NULL, 0, R3_WarmThread, NULL, 0, NULL)) != NULL) { SetThreadPriority(th, THREAD_PRIORITY_BELOW_NORMAL); CloseHandle(th); }
}
static ID3DBlob *R3_CompileNow(R3 *r, R3Compile cc, const char *entry, const char *target)
{
    ID3DBlob *code = NULL, *msg = NULL; if (!cc) return NULL;
    D3D_SHADER_MACRO mac[4] = { { "NEONRAW", getenv("RR_OLDNEON") ? "0" : "1" }, { "VAR", strncmp(entry, "psworld", 7) ? "0" : entry + 7 }, { "TUFT", strcmp(entry, "psgrass") ? "0" : "1" }, { NULL, NULL } };   /* (a neon tube's colour from its texel as painted - at night the light's blue had
                                                                       turned every tube blue: user 2026-12-19 "at night make sure the ones that are supposed to be lit up are neon lit up"; RR_OLDNEON=1 as before) */
    HRESULT hr = cc(r3_hlsl, sizeof r3_hlsl - 1, "world3d", mac, NULL, strncmp(entry, "psworld", 7) && strcmp(entry, "psgrass") ? entry : "psmain", target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &msg);
    if (FAILED(hr)) {
        if (msg) { lstrcpynA(r->err, (const char *)ID3D10Blob_GetBufferPointer(msg), sizeof r->err); ID3D10Blob_Release(msg); }
        return NULL;
    }
    if (msg) ID3D10Blob_Release(msg);
    return code;
}

/* mip levels that keep a cut-out picture's coverage (user note 2026-12-15 Peninsula 3442 "the trees have some pop-in or flickering"): each level's alpha the mean of its four
   texels, scaled so as many of its texels pass the shader's 0.5 cut as the full picture's do - the majority rule (2 of 4 covered) dropped thin strands (the cypress moss,
   leaves) level by level, the far trees thinning in steps as the GPU went down the chain and shimmering where it switched; RR_OLDMIPS=1 as before */
static int R3_CoverMips(void) { static int on = -1; if (on < 0) on = getenv("RR_OLDMIPS") == NULL; return on; }
static void R3_KeepCover(const unsigned *top, int ntop, unsigned *lv, int n)
{   int i, c0 = 0, it; double lo = 0.25, hi = 16, want;
    for (i = 0; i < ntop; i++) if ((top[i] >> 24) >= 128) c0++;
    if (c0 == 0 || c0 == ntop) return;   /* (all clear / all solid: nothing to keep) */
    want = (double)c0 / ntop;
    for (it = 0; it < 14; it++) { double s = (lo + hi) * 0.5; int c = 0; for (i = 0; i < n; i++) if ((lv[i] >> 24) * s >= 128) c++; if ((double)c / n < want) lo = s; else hi = s; }
    {   double s = (lo + hi) * 0.5; for (i = 0; i < n; i++) { unsigned a = (unsigned)((lv[i] >> 24) * s + 0.5); if (a > 255) a = 255; lv[i] = (lv[i] & 0x00ffffffu) | (a << 24); } } }
typedef struct R3Mips { unsigned *lv[16]; int w, h, n; } R3Mips;   /* (lv[0]: the picture itself, the caller's; the others made here) */
static void R3_MakeMips(const unsigned *rgba, int w, int h, R3Mips *m)   /* no renderer, no state: a race's load makes them on several threads (world3d.inc W3TexAhead) */
{
    /* full mip chain, box-filtered here (colour-key alpha kept as coverage: a texel is opaque when most of its source texels are) */
    unsigned **lv = m->lv; int n = 0, cw = w, ch = h;
    m->w = w; m->h = h; lv[0] = (unsigned *)rgba;
    while (n < 15) {
        n++;
        if (cw == 1 && ch == 1) break;
        {   int nw = cw > 1 ? cw / 2 : 1, nh = ch > 1 ? ch / 2 : 1, x, y;
            unsigned *dst = (unsigned *)malloc((size_t)nw * nh * 4);
            for (y = 0; y < nh; y++) for (x = 0; x < nw; x++) {
                unsigned s[4], acc[4] = { 0, 0, 0, 0 }, k, cov = 0, wsum = 0;
                int x0 = x * 2 < cw ? x * 2 : cw - 1, x1 = x * 2 + 1 < cw ? x * 2 + 1 : cw - 1, y0 = y * 2 < ch ? y * 2 : ch - 1, y1 = y * 2 + 1 < ch ? y * 2 + 1 : ch - 1;
                s[0] = lv[n - 1][y0 * cw + x0]; s[1] = lv[n - 1][y0 * cw + x1]; s[2] = lv[n - 1][y1 * cw + x0]; s[3] = lv[n - 1][y1 * cw + x1];
                for (k = 0; k < 4; k++) {
                    unsigned a = s[k] >> 24;
                    if (a >= 128) { cov++; wsum++; acc[3] += a; acc[0] += s[k] & 0xff; acc[1] += (s[k] >> 8) & 0xff; acc[2] += (s[k] >> 16) & 0xff; }
                }
                if (!wsum) { dst[y * nw + x] = s[0] & 0x00ffffff; continue; }
                if (R3_CoverMips()) acc[3] = ((s[0] >> 24) + (s[1] >> 24) + (s[2] >> 24) + (s[3] >> 24)) / 4;   /* (the mean, all four: rescaled below) */
                else acc[3] = cov >= 2 ? acc[3] / wsum : 0;   /* the covered texels' mean opacity (translucent textures stay translucent) */
                dst[y * nw + x] = (acc[0] / wsum) | ((acc[1] / wsum) << 8) | ((acc[2] / wsum) << 16) | (acc[3] << 24);
            }
            if (R3_CoverMips()) R3_KeepCover(rgba, w * h, dst, nw * nh);
            cw = nw; ch = nh; lv[n] = dst;
        }
    }
    m->n = n;
}
/* a picture of thin dark lines close together (a boardwalk's planks, user 2026-12-28): its smaller levels fade towards their mean, else the gaps - thinner than a pixel a little way off - came and went
   in arcs along the walk.  No cost in the frame */
static void R3_CalmMips(R3Mips *m)
{   static const int keep[6] = { 256, 230, 165, 85, 32, 10 }; int i, j, k;
    for (i = 1; i < m->n; i++) { int w = m->w >> i > 1 ? m->w >> i : 1, h = m->h >> i > 1 ? m->h >> i : 1, e = w * h, f = i < 6 ? keep[i] : 0; double s[3] = { 0, 0, 0 }; unsigned *p = m->lv[i];
        for (j = 0; j < e; j++) for (k = 0; k < 3; k++) s[k] += p[j] >> (8 * k) & 255;
        for (j = 0; j < e; j++) { unsigned o = p[j] & 0xff000000u; for (k = 0; k < 3; k++) { int a = (int)(s[k] / e + 0.5), v = p[j] >> (8 * k) & 255; o |= (unsigned)(a + (v - a) * f / 256) << (8 * k); } p[j] = o; } }
}
static unsigned r3_texSum; static int r3_texSumOn;   /* (test switch RR_W3SUM=1, world3d.inc: every texture's texels, mip levels and all, in the order made) */
static ID3D11ShaderResourceView *R3_MipsTexture(R3 *r, R3Mips *m)   /* the texture of them (the made ones freed) */
{
    D3D11_TEXTURE2D_DESC td; D3D11_SUBRESOURCE_DATA sd[16]; ID3D11Texture2D *t = NULL; ID3D11ShaderResourceView *v = NULL; unsigned **lv = m->lv; int n = m->n, w = m->w, h = m->h, i;
    for (i = 0; i < n; i++) { sd[i].pSysMem = lv[i]; sd[i].SysMemPitch = (w >> i > 1 ? w >> i : 1) * 4; sd[i].SysMemSlicePitch = 0; }
    if (r3_texSumOn) for (i = 0; i < n; i++) { int j, e = (w >> i > 1 ? w >> i : 1) * (h >> i > 1 ? h >> i : 1); for (j = 0; j < e; j++) r3_texSum = (r3_texSum ^ lv[i][j]) * 16777619u; }
    memset(&td, 0, sizeof td);
    td.Width = w; td.Height = h; td.MipLevels = n; td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(r->dev, &td, sd, &t))) {
        ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)t, NULL, &v);
        ID3D11Texture2D_Release(t);
    }
    for (i = 1; i < n; i++) free(lv[i]);
    return v;
}

static ID3D11ShaderResourceView *R3_MakeTexture(R3 *r, const unsigned *rgba, int w, int h) { R3Mips m; R3_MakeMips(rgba, w, h, &m); return R3_MipsTexture(r, &m); }

/* the sea's bump map (user, 2026-11-15: "bump map the water instead of whatever that weird effect is"): a 256 x 256 tile of wind waves - sines whose
   wave vectors are whole numbers of cycles across the tile (so it repeats seamlessly), spread +-70 degrees round the wind, amplitude falling with the
   wave number - stored as its slopes (r = d/dx, g = d/dz: 0.5 + slope / 2) and its height (b); a full mip chain (R3_MakeTexture), so it never shimmers
   far off.  The shader (water, vertex alpha 253) lays it three times at different scales, drifting different ways */
/* the snow's noise (r3_hlsl Sg / Sd): a random slope at each point of a 64 x 64 grid that wraps, 8 texels from point to point; r = the height, g b = its slope / 4 (16 bits each: 2 MB) */
static ID3D11ShaderResourceView *R3_SnowNoise(R3 *r)
{   enum { NP = 64, TX = 8, NN = NP * TX }; static float g[NP][NP][2]; short *px = (short *)malloc(NN * NN * 8), *o = px; int x, y, k; D3D11_TEXTURE2D_DESC d; D3D11_SUBRESOURCE_DATA sd; ID3D11Texture2D *t = NULL; ID3D11ShaderResourceView *v = NULL;
    if (!px) return NULL;
    for (y = 0; y < NP; y++) for (x = 0; x < NP; x++) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; g[y][x][0] = (h & 255) / 127.5f - 1; g[y][x][1] = ((h >> 8) & 255) / 127.5f - 1; }
    for (y = 0; y < NN; y++) for (x = 0; x < NN; x++) {
        float fx = (x % TX + 0.5f) / TX, fy = (y % TX + 0.5f) / TX, wx = fx * fx * fx * (fx * (fx * 6 - 15) + 10), wy = fy * fy * fy * (fy * (fy * 6 - 15) + 10), dx = 30 * fx * fx * (fx * (fx - 2) + 1), dy = 30 * fy * fy * (fy * (fy - 2) + 1), out[4];
        int x0 = x / TX, y0 = y / TX, x1 = (x0 + 1) % NP, y1 = (y0 + 1) % NP; const float *a = g[y0][x0], *b = g[y0][x1], *c = g[y1][x0], *e = g[y1][x1];
        float va = a[0] * fx + a[1] * fy, vb = b[0] * (fx - 1) + b[1] * fy, vc = c[0] * fx + c[1] * (fy - 1), vd = e[0] * (fx - 1) + e[1] * (fy - 1), q = va - vb - vc + vd;
        out[0] = 0.85f * (va + wx * (vb - va) + wy * (vc - va) + wx * wy * q); out[3] = 0;
        out[1] = 0.2125f * (a[0] + wx * (b[0] - a[0]) + wy * (c[0] - a[0]) + wx * wy * (a[0] - b[0] - c[0] + e[0]) + dx * (wy * q + vb - va));
        out[2] = 0.2125f * (a[1] + wx * (b[1] - a[1]) + wy * (c[1] - a[1]) + wx * wy * (a[1] - b[1] - c[1] + e[1]) + dy * (wx * q + vc - va));
        for (k = 0; k < 4; k++) { float z = out[k] < -1 ? -1 : out[k] > 1 ? 1 : out[k]; *o++ = (short)(z * 32767); } }
    memset(&d, 0, sizeof d); d.Width = d.Height = NN; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_R16G16B16A16_SNORM; d.SampleDesc.Count = 1; d.Usage = D3D11_USAGE_IMMUTABLE; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    sd.pSysMem = px; sd.SysMemPitch = NN * 8; sd.SysMemSlicePitch = 0;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(r->dev, &d, &sd, &t))) { ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)t, NULL, &v); ID3D11Texture2D_Release(t); }
    free(px); return v; }
static ID3D11ShaderResourceView *R3_WaterNormals(R3 *r)
{
    enum { WN = 256, NW = 40 }; static float kx[NW], ky[NW], am[NW], ph[NW]; unsigned *px = (unsigned *)malloc(sizeof(unsigned) * WN * WN), s = 12345u; int i, x, y;
    ID3D11ShaderResourceView *v; float hmin = 1e9f, hmax = -1e9f, *hh = (float *)malloc(sizeof(float) * WN * WN), *gx = (float *)malloc(sizeof(float) * WN * WN), *gz = (float *)malloc(sizeof(float) * WN * WN), gmax = 0;
#define R3_WRND() ((s = s * 1664525u + 1013904223u) >> 8) / 16777216.0f
    if (!px || !hh || !gx || !gz) { free(px); free(hh); free(gx); free(gz); return NULL; }
    for (i = 0; i < NW; i++) {   /* wave numbers 2..20 (cycles per tile), directions round the wind (+x), amplitude ~ k^-1.6 */
        float k = 2 + 18 * R3_WRND() * R3_WRND(), a = (R3_WRND() - 0.5f) * 2.4f;
        kx[i] = floorf(k * cosf(a) + 0.5f); ky[i] = floorf(k * sinf(a) + 0.5f);
        if (kx[i] == 0 && ky[i] == 0) kx[i] = 2;
        am[i] = powf(sqrtf(kx[i] * kx[i] + ky[i] * ky[i]), -1.6f); ph[i] = R3_WRND() * 6.2832f; }
#undef R3_WRND
    for (y = 0; y < WN; y++) for (x = 0; x < WN; x++) {
        float h = 0, dx = 0, dz = 0;
        for (i = 0; i < NW; i++) { float w = 6.2832f * (kx[i] * x + ky[i] * y) / WN + ph[i], c = cosf(w), sh = sinf(w);
            h += am[i] * sh; dx += am[i] * c * kx[i]; dz += am[i] * c * ky[i]; }
        hh[y * WN + x] = h; gx[y * WN + x] = dx; gz[y * WN + x] = dz;
        if (h < hmin) hmin = h; if (h > hmax) hmax = h; if (fabsf(dx) > gmax) gmax = fabsf(dx); if (fabsf(dz) > gmax) gmax = fabsf(dz); }
    for (i = 0; i < WN * WN; i++) {
        int R = (int)(127.5f + 127.5f * gx[i] / gmax), G = (int)(127.5f + 127.5f * gz[i] / gmax), B = (int)(255 * (hh[i] - hmin) / (hmax - hmin + 1e-6f));
        px[i] = 0xff000000u | (unsigned)B << 16 | (unsigned)G << 8 | (unsigned)R; }
    v = R3_MakeTexture(r, px, WN, WN);
    free(px); free(hh); free(gx); free(gz);
    return v;
}

/* a view of a texture owned by someone else (an SDL texture's ID3D11Texture2D) for this frame's batches: returns R3_EXT + index, or -1 */
static int R3_External(R3 *r, ID3D11Texture2D *t)
{
    int i; ID3D11ShaderResourceView *v = NULL; ID3D11Resource *res;
    if (!t) return -1;
    for (i = 0; i < r->next; i++) { ID3D11ShaderResourceView_GetResource(r->ext[i], &res); ID3D11Resource_Release(res); if (res == (ID3D11Resource *)t) return R3_EXT + i; }
    if (r->next >= R3_MAXEXT || FAILED(ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)t, NULL, &v))) return -1;
    r->ext[r->next] = v;
    return R3_EXT + r->next++;
}
static void R3_ExternalClear(R3 *r) { int i; for (i = 0; i < r->next; i++) ID3D11ShaderResourceView_Release(r->ext[i]); r->next = 0; }

/* add a texture (RGBA8, alpha < 128 = transparent); returns its index or -1 */
static int R3_Texture(R3 *r, const unsigned *rgba, int w, int h)
{
    ID3D11ShaderResourceView *v;
    if (r->ntex >= R3_MAXTEX || (v = R3_MakeTexture(r, rgba, w, h)) == NULL) return -1;
    r->tex[r->ntex] = v;
    return r->ntex++;
}

static int R3_TextureMips(R3 *r, R3Mips *m)   /* R3_Texture of mips made already */
{
    ID3D11ShaderResourceView *v; int i;
    if (r->ntex >= R3_MAXTEX) { for (i = 1; i < m->n; i++) free(m->lv[i]); return -1; }
    if ((v = R3_MipsTexture(r, m)) == NULL) return -1;
    r->tex[r->ntex] = v;
    return r->ntex++;
}

static int R3_Init(R3 *r, ID3D11Device *dev)
{
    HMODULE dc = LoadLibraryA("rr_d3dcompiler_47.dll");   /* the release's own copy of Windows' compiler under a name Wine / Proton has no built-in of (the Steam */
    if (!dc) dc = LoadLibraryA("d3dcompiler_47.dll");     /* Deck: no DLL override needed); else the system's */
    R3Compile cc = dc ? (R3Compile)GetProcAddress(dc, "D3DCompile") : NULL;
    ID3DBlob *vsb, *psb;
    D3D11_INPUT_ELEMENT_DESC ie[5] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 2, DXGI_FORMAT_R32G32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0 } };
    D3D11_BUFFER_DESC bd; D3D11_RASTERIZER_DESC rd; D3D11_DEPTH_STENCIL_DESC dd; D3D11_BLEND_DESC bl; D3D11_SAMPLER_DESC sm;
    unsigned whitePx[4] = { 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu };
    memset(r, 0, sizeof *r);
    if (!dev) { lstrcpyA(r->err, "no D3D11 device"); return 0; }
    if (!cc) { lstrcpyA(r->err, "d3dcompiler_47.dll not found"); return 0; }
    r->dev = dev; ID3D11Device_AddRef(dev);
    ID3D11Device_GetImmediateContext(dev, &r->imm);
    r->deferred = SUCCEEDED(ID3D11Device_CreateDeferredContext(dev, 0, &r->ctx));
    if (!r->deferred) { r->ctx = r->imm; ID3D11DeviceContext_AddRef(r->ctx); }
    if (!(vsb = R3_Compile(r, cc, "vsmain", "vs_4_0")) || !(psb = R3_Compile(r, cc, getenv("RR_PIECEID") ? "psid" : "psmain", "ps_4_0"))) return 0;
    ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &r->vs);
    ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->ps);
    ID3D11Device_CreateInputLayout(dev, ie, 5, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), &r->il);
    ID3D10Blob_Release(vsb); ID3D10Blob_Release(psb);
    if (getenv("RR_SKIRTCLIP") && !getenv("RR_PIECEID") && (psb = R3_Compile(r, cc, "psskirt", "ps_4_0")) != NULL) { ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psSkirt); ID3D10Blob_Release(psb); }
    r->psNow = r->ps; if (!getenv("RR_PIECEID") && !getenv("RR_ONESHADER")) { int v, n = 0; char nm[16];   /* (test switch RR_ONESHADER=1: the one for everything only) */
        for (v = 1; v < R3_NVAR; v++) { sprintf(nm, "psworld%d", v); if ((psb = R3_Compile(r, NULL, nm, "ps_4_0")) != NULL) { if (SUCCEEDED(ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psVar[v]))) n++; ID3D10Blob_Release(psb); } }
        LOG("world shader: %d of %d made for one weather", n, R3_NVAR - 1); }
    if (!(psb = R3_Compile(r, cc, "psglow", "ps_4_0"))) return 0;
    ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psGlow); ID3D10Blob_Release(psb);
    if (!(psb = R3_Compile(r, cc, "pslens", "ps_4_0"))) return 0;
    ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psLens); ID3D10Blob_Release(psb);
    if ((vsb = R3_Compile(r, cc, "vsshadow", "vs_4_0")) != NULL) { ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &r->vsSh); ID3D10Blob_Release(vsb); }
    if ((psb = R3_Compile(r, cc, "psshadow", "ps_4_0")) != NULL) { ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psSh); ID3D10Blob_Release(psb); }
    if ((vsb = R3_Compile(r, cc, "vsgrass", "vs_4_0")) != NULL) {
        static const D3D11_INPUT_ELEMENT_DESC ge[3] = { { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1 }, { "COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 12, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
            { "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1 } }; D3D11_BUFFER_DESC gb; memset(&gb, 0, sizeof gb);
        ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &r->vsGrass);
        ID3D11Device_CreateInputLayout(dev, ge, 3, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), &r->ilGrass); ID3D10Blob_Release(vsb);
        gb.ByteWidth = 16; gb.Usage = D3D11_USAGE_DYNAMIC; gb.BindFlags = D3D11_BIND_CONSTANT_BUFFER; gb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; ID3D11Device_CreateBuffer(dev, &gb, NULL, &r->cbGrass);
        if ((psb = R3_Compile(r, cc, "psgrass", "ps_4_0")) != NULL) { ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psGrass); ID3D10Blob_Release(psb); } }
    if (!r->psGrass) LOG("grass shader: %s", r->err);
    if ((vsb = R3_Compile(r, cc, "vsrain", "vs_4_0")) != NULL) { ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &r->vsRain); ID3D10Blob_Release(vsb); } else LOG("rain shader: %s", r->err);
    if ((psb = R3_Compile(r, cc, "psrain", "ps_4_0")) != NULL) { ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psRain); ID3D10Blob_Release(psb); } else LOG("rain shader: %s", r->err);
    if ((vsb = R3_Compile(r, cc, "vsspray", "vs_4_0")) != NULL) { ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(vsb), ID3D10Blob_GetBufferSize(vsb), NULL, &r->vsSpray); ID3D10Blob_Release(vsb); } else LOG("spray shader: %s", r->err);
    if ((psb = R3_Compile(r, cc, "psspray", "ps_4_0")) != NULL) { ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(psb), ID3D10Blob_GetBufferSize(psb), NULL, &r->psSpray); ID3D10Blob_Release(psb); } else LOG("spray shader: %s", r->err);
    memset(&bd, 0, sizeof bd); bd.ByteWidth = 104 * 4; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE; ID3D11Device_CreateBuffer(dev, &bd, NULL, &r->cbRain);
    memset(&bd, 0, sizeof bd); bd.ByteWidth = 384 * 4;   /* (R3_Render: the constants) */ bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Device_CreateBuffer(dev, &bd, NULL, &r->cb);
    memset(&rd, 0, sizeof rd); rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    ID3D11Device_CreateRasterizerState(dev, &rd, &r->rs);
    memset(&dd, 0, sizeof dd); dd.DepthEnable = TRUE; dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; dd.DepthFunc = D3D11_COMPARISON_GREATER_EQUAL;   /* reversed depth (R3_Persp) */
    ID3D11Device_CreateDepthStencilState(dev, &dd, &r->dsOn);
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    ID3D11Device_CreateDepthStencilState(dev, &dd, &r->dsTest);
    dd.StencilEnable = TRUE; dd.StencilReadMask = dd.StencilWriteMask = 0xff;   /* shadows: only where none fell yet this frame (stencil 0 -> 1) */
    dd.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL; dd.FrontFace.StencilPassOp = D3D11_STENCIL_OP_INCR_SAT; dd.FrontFace.StencilFailOp = dd.FrontFace.StencilDepthFailOp = D3D11_STENCIL_OP_KEEP; dd.BackFace = dd.FrontFace;
    ID3D11Device_CreateDepthStencilState(dev, &dd, &r->dsShadow);
    memset(&bl, 0, sizeof bl); bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ID3D11Device_CreateBlendState(dev, &bl, &r->bsOff);
    bl.RenderTarget[0].BlendEnable = TRUE; bl.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA; bl.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    bl.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD; bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE; bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
    bl.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    {   D3D11_BLEND_DESC pm = bl; pm.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE; pm.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;   /* (psmain gives its colour already times its alpha: the waterfalls' see-through water over what is behind, the picture's own alpha whole) */
        ID3D11Device_CreateBlendState(dev, &pm, &r->bsAlpha); }
    bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO; bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;   /* the same, the target's alpha kept (lamp lenses) */
    ID3D11Device_CreateBlendState(dev, &bl, &r->bsLens);
    bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE; bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;   /* smoke (batch alpha 6): over, its alpha into the target's too -
                                                                    in front of the sky the target is empty, and with its alpha kept a puff was added to the sky (a glow) */
    ID3D11Device_CreateBlendState(dev, &bl, &r->bsSmoke);
    bl.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE; bl.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;   /* added colour, alpha kept (GpuCompose: the target is premultiplied) */
    bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO; bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    ID3D11Device_CreateBlendState(dev, &bl, &r->bsAdd);
    bl.RenderTarget[0].SrcBlend = D3D11_BLEND_ZERO; bl.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;   /* shadows: colour x (1 - a), alpha kept */
    ID3D11Device_CreateBlendState(dev, &bl, &r->bsShadow);
    memset(&sm, 0, sizeof sm); sm.Filter = D3D11_FILTER_ANISOTROPIC; sm.MaxAnisotropy = 16; sm.MipLODBias = -0.5f;   /* crisper ground at grazing angles (the game draws unfiltered texels) */ sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    sm.MaxLOD = D3D11_FLOAT32_MAX; sm.ComparisonFunc = D3D11_COMPARISON_NEVER;
    ID3D11Device_CreateSamplerState(dev, &sm, &r->smp); r->smpDesc = sm;
    memset(&sm, 0, sizeof sm); sm.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;   /* the shadow map: compared, */
    sm.BorderColor[0] = 0; sm.ComparisonFunc = D3D11_COMPARISON_GREATER_EQUAL; sm.MaxLOD = D3D11_FLOAT32_MAX;   /* lit where nothing nearer the sun (reversed depth: greater = nearer) */
    ID3D11Device_CreateSamplerState(dev, &sm, &r->smpCmp);
    r->white = R3_MakeTexture(r, whitePx, 2, 2);
    r->waterN = R3_WaterNormals(r); r->snowN = R3_SnowNoise(r);
    return r->vs && r->ps && r->psGlow && r->psLens && r->il && r->cb && r->bsAdd && r->white;
}

/* the translucent batches (alpha) after the opaque ones (they test the depth the opaque ones wrote, without writing it) - order kept otherwise */
static void R3_AlphaLast(R3Batch *b, int n)
{
    int i, k = 0; R3Batch *t = (R3Batch *)malloc(sizeof(R3Batch) * (n > 0 ? n : 1));
    if (!t) return;
    for (i = 0; i < n; i++) if (!b[i].alpha) t[k++] = b[i];
    for (i = 0; i < n; i++) if (b[i].alpha) t[k++] = b[i];
    memcpy(b, t, sizeof(R3Batch) * n); free(t);
}

static ID3D11Buffer *R3_Buffer(R3 *r, const R3Vert *v, int n, int dynamic)
{
    D3D11_BUFFER_DESC bd; D3D11_SUBRESOURCE_DATA sd; ID3D11Buffer *b = NULL;
    memset(&bd, 0, sizeof bd); bd.ByteWidth = (UINT)(sizeof(R3Vert) * (n > 0 ? n : 1)); bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.Usage = dynamic ? D3D11_USAGE_DYNAMIC : D3D11_USAGE_IMMUTABLE; bd.CPUAccessFlags = dynamic ? D3D11_CPU_ACCESS_WRITE : 0;
    sd.pSysMem = v; sd.SysMemPitch = sd.SysMemSlicePitch = 0;
    ID3D11Device_CreateBuffer(r->dev, &bd, v ? &sd : NULL, &b);
    return b;
}

/* the course's grass tufts (world3d.inc W3GrBake); n = 0: none */
static int R3_SetGrass(R3 *r, const R3Tuft *t, int n)
{
    D3D11_BUFFER_DESC bd; D3D11_SUBRESOURCE_DATA sd;
    if (r->vbGrass) { ID3D11Buffer_Release(r->vbGrass); r->vbGrass = NULL; }
    if (n <= 0 || !t) return 0;
    memset(&bd, 0, sizeof bd); bd.ByteWidth = (UINT)(sizeof(R3Tuft) * n); bd.BindFlags = D3D11_BIND_VERTEX_BUFFER; bd.Usage = D3D11_USAGE_IMMUTABLE;
    sd.pSysMem = t; sd.SysMemPitch = sd.SysMemSlicePitch = 0;
    return SUCCEEDED(ID3D11Device_CreateBuffer(r->dev, &bd, &sd, &r->vbGrass));
}
/* the static world (course mesh) */
static void R3_SetStatic(R3 *r, const R3Vert *v, int n)
{
    if (r->vbStatic) ID3D11Buffer_Release(r->vbStatic);
    r->vbStatic = n > 0 ? R3_Buffer(r, v, n, 0) : NULL; r->nStatic = r->vbStatic ? n : 0;
}
/* the part of the course rebuilt from the game's live road (drawn instead of that range of the static mesh); replaced whenever it changes */
static void R3_SetLive(R3 *r, const R3Vert *v, int n)   /* (one dynamic buffer, written over each time - a new immutable one every q pieces was a hitch: world3d.inc W3Live) */
{
    D3D11_MAPPED_SUBRESOURCE m;
    if (n <= 0) { r->nLive = 0; return; }
    if (n > r->capLive || !r->vbLive) { if (r->vbLive) ID3D11Buffer_Release(r->vbLive); r->capLive = n + n / 4; r->vbLive = R3_Buffer(r, NULL, r->capLive, 1); if (!r->vbLive) r->capLive = 0; }
    r->nLive = 0;
    if (r->vbLive && SUCCEEDED(ID3D11DeviceContext_Map(r->ctx, (ID3D11Resource *)r->vbLive, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        memcpy(m.pData, v, sizeof(R3Vert) * n); ID3D11DeviceContext_Unmap(r->ctx, (ID3D11Resource *)r->vbLive, 0); r->nLive = n; }
}

static void R3_Ensure(R3 *r, int w, int h)
{
    D3D11_TEXTURE2D_DESC td;
    if (r->dsv && r->dw == w && r->dh == h) return;
    if (r->dsv) { ID3D11DepthStencilView_Release(r->dsv); ID3D11Texture2D_Release(r->depth); r->dsv = NULL; }
    memset(&td, 0, sizeof td); td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_D32_FLOAT_S8X24_UINT; td.SampleDesc.Count = 1;   /* (+ stencil: shadows) */
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(r->dev, &td, NULL, &r->depth))) ID3D11Device_CreateDepthStencilView(r->dev, (ID3D11Resource *)r->depth, NULL, &r->dsv);
    r->dw = w; r->dh = h;
}

typedef struct R3Frame {
    ID3D11Texture2D *target;            /* render target (an SDL target texture's D3D11 texture) */
    int x, y, w, h;                     /* viewport in the target */
    float vp[16];                       /* view-projection, row-major, row vectors (v * M) */
    float clear[4]; int doClear;        /* colour clear of the viewport (0 = keep: draw over what is there) */
    int keepDepth;                      /* 1 = keep the depth buffer of the previous pass (a second pass into the same target) */
    float fogColour[4], fogStart, fogScale, fogMax;
    float right[3];                     /* camera right vector, horizontal (billboards) */
    float eye[3], bias;                 /* camera position and the billboards' depth bias (0 = none) */
    float bright; int useBright;        /* colour multiplier (fades); useBright 0 = 1 */
    int crisp;                          /* 1 = magnified texels unfiltered (the game's look; the world), 0 = filtered */
    float tint[4]; int useTint;         /* time of day / weather: colour multiplier rgb + saturation (useTint 0 = 1, 1, 1, 1) */
    float snow; int clipSpace;          /* snow cover of up-facing surfaces (0..1); clipSpace 1 = vertices in clip space, R3Vert.tex = their distance (fog) */
    float light[16][4], lightCol[16][4]; int nLights;   /* point lights: position + radius, colour (added to the tint) */
    float spot[6][3][4]; int nSpots;     /* headlight cones: position + range, direction + cos outer, colour + cos inner */
    float night;                        /* 0..1: facades' windows (texture alpha 0.75) and signs (0.65) light up */
    float fadeStart, fadeEnd;           /* distance fade into the sky (fadeEnd 0 = none) */
    float puddles, time, water[4];      /* rain puddles 0..1, seconds (water waves), the sky colour water reflects + sun glints */
    float opt[4];                       /* options: [0] 1 = the new road surface (render3d.h, road vertex alpha 248); [1] 1 = window interiors; [2] the effects' reach (0: 7000) */
    float sun[4];                       /* the sun: direction to it (world) + how strongly it shapes the buildings' walls (0 = none) */
    int reflect; float reflectY;        /* 1 = the puddles mirror the world: it is drawn mirrored in the plane y = reflectY first (half size) */
    ID3D11ShaderResourceView *tracks, *flat; float trackScale, trackAmt;   /* snow tracks map (world x / z, wrapping every 1 / trackScale units), how much it clears the snow */
    float beach;                        /* 0 = people and their things on the beach; else 1 + the distance from the eye past which they are gone (vertex alpha 224, course3d.h C3_BeachMark) */
    float shadow; float shadowVP[16];   /* the buildings' shadows: how dark (0 = none), the sun's view-projection (orthographic, reversed depth): R3_Render draws the walls' depth map first */
    float card, cardVP[16], cardFar; const R3Batch *cardBatches; int nCardBatches;   /* the sprites pass (clipSpace): the shadows of cards - trees, poles, riders - on its sprites: how dark, the sun's view-projection, how far; their vertices in dyn, in the world */
    float tunnelWin[8][4];              /* its windows (course3d.h C3_TunnelWin): the middle of each opening at the road's right edge (world), w the daylight's reach in from it; 0 none */
    float tunnelPath[8][4];             /* its tube: 8 points along it (world), w the radius of the stretch to the next (W3TunnelPlanes) */
    float tunnel[4][4];                 /* a tunnel's darkness: its entrance (a point, how dark: 0 none), the way in there, its exit (a point, the reach of the daylight in from either end), the way out */
    const R3Batch *staticBatches; int nStatic;
    const R3Batch *liveBatches; int nLive;   /* the live part (R3_SetLive) */
    const R3Vert *dyn; int nDyn; const R3Batch *dynBatches; int nDynBatches;   /* per-frame geometry (billboards) */
    const int *dynMasks;                /* per dyn batch: the mask texture (R3_External) of a masked overlay (vertex alpha 226), -1 none; NULL = none at all */
    const int (*grass)[2]; int nGrass, grassTex; float grassP[4];   /* grass tufts (R3_SetGrass): runs { first, count } of them; the picture; r3_hlsl gP */
} R3Frame;

static void R3_DrawPassM(R3 *r, ID3D11Buffer *vb, const R3Batch *b, int nb, int pass, const int *mk)   /* mk: per batch the mask texture (t5) of a masked overlay, -1 none (NULL: no masks) */
{
    UINT stride = sizeof(R3Vert), off = 0; int i;
    ID3D11DeviceContext_IASetVertexBuffers(r->ctx, 0, 1, &vb, &stride, &off);
    for (i = 0; i < nb; i++) {
        if (pass >= 0 && b[i].alpha != pass) continue;
        if (pass < 0 && b[i].alpha == 2) continue;
        if (b[i].count <= 0) continue;
        ID3D11ShaderResourceView *t = (b[i].tex >= R3_EXT && b[i].tex < R3_EXT + r->next) ? r->ext[b[i].tex - R3_EXT] : ((b[i].tex >= 0 && b[i].tex < r->ntex) ? r->tex[b[i].tex] : r->white);
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 0, 1, &t);
        if (mk && mk[i] >= R3_EXT && mk[i] < R3_EXT + r->next) ID3D11DeviceContext_PSSetShaderResources(r->ctx, 5, 1, &r->ext[mk[i] - R3_EXT]);
        if (b[i].alpha == 1) { ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsAlpha, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsTest, 0); }
        else if (b[i].alpha == 3) { ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsAdd, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsTest, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psGlow, NULL, 0); }
        else if (b[i].alpha == 5) { ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsLens, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsTest, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psLens, NULL, 0); }
        else if (b[i].alpha == 6) { ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsSmoke ? r->bsSmoke : r->bsLens, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsTest, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psLens, NULL, 0); }   /* (smoke: the lens shader - no colour key) */
        else if (b[i].alpha == 4) { ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsShadow, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsShadow, 0); }
        else { ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsOff, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsOn, 0); if (b[i].alpha == 2 && r->psSkirt) ID3D11DeviceContext_PSSetShader(r->ctx, r->psSkirt, NULL, 0); }
        ID3D11DeviceContext_Draw(r->ctx, b[i].count, b[i].first);
        if (b[i].alpha == 3 || b[i].alpha == 5 || b[i].alpha == 6 || (b[i].alpha == 2 && r->psSkirt)) ID3D11DeviceContext_PSSetShader(r->ctx, r->psNow, NULL, 0);
    }
}
static void R3_DrawPass(R3 *r, ID3D11Buffer *vb, const R3Batch *b, int nb, int pass) { R3_DrawPassM(r, vb, b, nb, pass, NULL); }   /* pass -1 = all batches, 0 = the opaque ones, 1 = the translucent ones, 2 = background (opaque, alpha 2) */
static void R3_Draw(R3 *r, ID3D11Buffer *vb, const R3Batch *b, int nb) { R3_DrawPass(r, vb, b, nb, -1); }

/* the immediate context's state this renderer changes (no deferred context: SDL's device is single-threaded); SDL_FlushRenderer only invalidates
   part of the SDL renderer's cached state (it sets the input layout, constant buffers ... once), so all of it is put back */
typedef struct R3Saved {
    ID3D11InputLayout *il; D3D11_PRIMITIVE_TOPOLOGY topo; ID3D11Buffer *vb, *ib; UINT vbStride, vbOff, ibOff; DXGI_FORMAT ibFmt;
    ID3D11VertexShader *vs; ID3D11PixelShader *ps; ID3D11Buffer *vcb[2], *pcb[2]; ID3D11ShaderResourceView *srv[2]; ID3D11SamplerState *smp[2];
    ID3D11RasterizerState *rs; D3D11_VIEWPORT vp[4]; UINT nvp; D3D11_RECT sc[4]; UINT nsc;
    ID3D11BlendState *bs; FLOAT bf[4]; UINT sm; ID3D11DepthStencilState *ds; UINT sref;
    ID3D11RenderTargetView *rtv; ID3D11DepthStencilView *dsv;
} R3Saved;
static void R3_Save(ID3D11DeviceContext *c, R3Saved *s)
{
    memset(s, 0, sizeof *s);
    ID3D11DeviceContext_IAGetInputLayout(c, &s->il); ID3D11DeviceContext_IAGetPrimitiveTopology(c, &s->topo);
    ID3D11DeviceContext_IAGetVertexBuffers(c, 0, 1, &s->vb, &s->vbStride, &s->vbOff); ID3D11DeviceContext_IAGetIndexBuffer(c, &s->ib, &s->ibFmt, &s->ibOff);
    ID3D11DeviceContext_VSGetShader(c, &s->vs, NULL, NULL); ID3D11DeviceContext_PSGetShader(c, &s->ps, NULL, NULL);
    ID3D11DeviceContext_VSGetConstantBuffers(c, 0, 2, s->vcb); ID3D11DeviceContext_PSGetConstantBuffers(c, 0, 2, s->pcb);
    ID3D11DeviceContext_PSGetShaderResources(c, 0, 2, s->srv); ID3D11DeviceContext_PSGetSamplers(c, 0, 2, s->smp);
    ID3D11DeviceContext_RSGetState(c, &s->rs); s->nvp = 4; ID3D11DeviceContext_RSGetViewports(c, &s->nvp, s->vp); s->nsc = 4; ID3D11DeviceContext_RSGetScissorRects(c, &s->nsc, s->sc);
    ID3D11DeviceContext_OMGetBlendState(c, &s->bs, s->bf, &s->sm); ID3D11DeviceContext_OMGetDepthStencilState(c, &s->ds, &s->sref);
    ID3D11DeviceContext_OMGetRenderTargets(c, 1, &s->rtv, &s->dsv);
}
#define R3_REL(p) do { if (p) IUnknown_Release((IUnknown *)(p)); } while (0)
static void R3_Restore(ID3D11DeviceContext *c, R3Saved *s)
{
    int i;
    ID3D11DeviceContext_IASetInputLayout(c, s->il); ID3D11DeviceContext_IASetPrimitiveTopology(c, s->topo);
    ID3D11DeviceContext_IASetVertexBuffers(c, 0, 1, &s->vb, &s->vbStride, &s->vbOff); ID3D11DeviceContext_IASetIndexBuffer(c, s->ib, s->ibFmt, s->ibOff);
    ID3D11DeviceContext_VSSetShader(c, s->vs, NULL, 0); ID3D11DeviceContext_PSSetShader(c, s->ps, NULL, 0);
    ID3D11DeviceContext_VSSetConstantBuffers(c, 0, 2, s->vcb); ID3D11DeviceContext_PSSetConstantBuffers(c, 0, 2, s->pcb);
    ID3D11DeviceContext_PSSetShaderResources(c, 0, 2, s->srv); ID3D11DeviceContext_PSSetSamplers(c, 0, 2, s->smp);
    ID3D11DeviceContext_RSSetState(c, s->rs); ID3D11DeviceContext_RSSetViewports(c, s->nvp, s->vp); ID3D11DeviceContext_RSSetScissorRects(c, s->nsc, s->sc);
    ID3D11DeviceContext_OMSetBlendState(c, s->bs, s->bf, s->sm); ID3D11DeviceContext_OMSetDepthStencilState(c, s->ds, s->sref);
    ID3D11DeviceContext_OMSetRenderTargets(c, 1, &s->rtv, s->dsv);
    R3_REL(s->il); R3_REL(s->vb); R3_REL(s->ib); R3_REL(s->vs); R3_REL(s->ps);
    for (i = 0; i < 2; i++) { R3_REL(s->vcb[i]); R3_REL(s->pcb[i]); R3_REL(s->srv[i]); R3_REL(s->smp[i]); }
    R3_REL(s->rs); R3_REL(s->bs); R3_REL(s->ds); R3_REL(s->rtv); R3_REL(s->dsv);
}

static void R3_Mul(float *o, const float *a, const float *b);   /* (below) */
/* the puddles' mirror picture: a colour target the main pass samples and its own depth buffer */
static int R3_EnsureRefl(R3 *r, int w, int h)
{
    D3D11_TEXTURE2D_DESC td; ID3D11Texture2D *t = NULL;
    if (r->rfRtv && r->rw == w && r->rh == h) return 1;
    R3_REL(r->rfRtv); R3_REL(r->rfSrv); R3_REL(r->rfDsv); R3_REL(r->rfDepth); r->rfRtv = NULL; r->rfSrv = NULL; r->rfDsv = NULL; r->rfDepth = NULL; r->rw = r->rh = 0;
    memset(&td, 0, sizeof td); td.Width = w; td.Height = h; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D11Device_CreateTexture2D(r->dev, &td, NULL, &t))) return 0;
    ID3D11Device_CreateRenderTargetView(r->dev, (ID3D11Resource *)t, NULL, &r->rfRtv); ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)t, NULL, &r->rfSrv);
    ID3D11Texture2D_Release(t);
    td.Format = DXGI_FORMAT_D32_FLOAT; td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    if (SUCCEEDED(ID3D11Device_CreateTexture2D(r->dev, &td, NULL, &r->rfDepth))) ID3D11Device_CreateDepthStencilView(r->dev, (ID3D11Resource *)r->rfDepth, NULL, &r->rfDsv);
    if (!r->rfRtv || !r->rfSrv || !r->rfDsv) return 0;
    r->rw = w; r->rh = h; return 1;
}

/* the sun's shadow map: a depth texture R3_SHMAP square, drawn from the sun (R3Frame.shadowVP) and compared in the main pass (t3 / s1) */
#define R3_SHMAP 2048
#define R3_SQMAP 1024   /* (the cards': R3Frame.cardVP) */
/* the shadow map is drawn again only every R3_SHEVERY-th frame (test switch RR_SHEVERY=<n>): what casts stands still and the map's box moves in whole texels, so in between the
   last one is read with the matrix it was drawn with (g_r3ShVP) - on the Steam Deck the pass cost the Sierra 7 ms a frame, 65 fps against 124 (2026-12-31) */
#define R3_SHEVERY 8
static int g_r3ShFade = 1;   /* (the wider map, faded in by distance: world3d.inc W3SunShadowMap; RR_OLDSHPOP=1: 0) */
static float g_r3ShVP[16], g_r3ShC[3], g_r3ShCNow[3]; static int g_r3ShHave, g_r3ShN;   /* (g_r3ShCNow: the box's middle now, set by the caller; g_r3ShC: as the map was drawn - moved 1500 or more, it is drawn at once) */
static int R3_EnsureShadow(R3 *r)
{
    D3D11_TEXTURE2D_DESC td; D3D11_DEPTH_STENCIL_VIEW_DESC dv; D3D11_SHADER_RESOURCE_VIEW_DESC sv;
    if (r->shSrv) return 1;
    if (!r->vsSh || !r->psSh || !r->smpCmp) return 0;
    memset(&td, 0, sizeof td); td.Width = td.Height = R3_SHMAP; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D11Device_CreateTexture2D(r->dev, &td, NULL, &r->shTex))) return 0;
    memset(&dv, 0, sizeof dv); dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    memset(&sv, 0, sizeof sv); sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1;
    if (FAILED(ID3D11Device_CreateDepthStencilView(r->dev, (ID3D11Resource *)r->shTex, &dv, &r->shDsv)) || FAILED(ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)r->shTex, &sv, &r->shSrv))) {
        R3_REL(r->shDsv); R3_REL(r->shSrv); R3_REL(r->shTex); r->shDsv = NULL; r->shSrv = NULL; r->shTex = NULL; return 0; }
    return 1;
}
static int R3_EnsureCards(R3 *r)   /* (the same, for the cards' shadows on the sprites) */
{
    D3D11_TEXTURE2D_DESC td; D3D11_DEPTH_STENCIL_VIEW_DESC dv; D3D11_SHADER_RESOURCE_VIEW_DESC sv; static int bad;
    if (r->sqSrv) return 1;
    if (bad || !r->vsSh || !r->psSh || !r->smpCmp) return 0;
    memset(&td, 0, sizeof td); td.Width = td.Height = R3_SQMAP; td.MipLevels = 1; td.ArraySize = 1; td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(ID3D11Device_CreateTexture2D(r->dev, &td, NULL, &r->sqTex))) { r->sqTex = NULL; bad = 1; return 0; }
    memset(&dv, 0, sizeof dv); dv.Format = DXGI_FORMAT_D32_FLOAT; dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    memset(&sv, 0, sizeof sv); sv.Format = DXGI_FORMAT_R32_FLOAT; sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sv.Texture2D.MipLevels = 1;
    if (FAILED(ID3D11Device_CreateDepthStencilView(r->dev, (ID3D11Resource *)r->sqTex, &dv, &r->sqDsv)) || FAILED(ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)r->sqTex, &sv, &r->sqSrv))) {
        R3_REL(r->sqDsv); R3_REL(r->sqSrv); R3_REL(r->sqTex); r->sqDsv = NULL; r->sqSrv = NULL; r->sqTex = NULL; bad = 1; return 0; }
    return 1;
}
/* GPU time of the world passes (RR_PROFILE, user 2026-11-15: the Steam Deck's 50 fps did not change with the CPU clock): timestamp queries round the
   shadow map, the puddle mirror and the world, read back 3 frames later without waiting; the milliseconds go to the shim's profiler (g_pfGpu[0..2],
   rrddraw.c).  r3mark: 0 = start (disjoint begun), 1 = after the shadow map, 2 = after the mirror, 3 = after the world, 4 = after the riders, cars, rain (world3d.inc W3Draw), 5 = after the upscale (disjoint ended, oldest read) */
static void R3_GpuMark(R3 *r, int k)
{   int i;
    if (g_pfOn <= 0) return;
    if (!r->qMade) { D3D11_QUERY_DESC qd; r->qMade = 1; memset(&qd, 0, sizeof qd);
        for (i = 0; i < 4; i++) { int j; qd.Query = D3D11_QUERY_TIMESTAMP_DISJOINT; ID3D11Device_CreateQuery(r->dev, &qd, &r->qDis[i]);
            qd.Query = D3D11_QUERY_TIMESTAMP; for (j = 0; j < 6; j++) ID3D11Device_CreateQuery(r->dev, &qd, &r->qTs[i][j]); } }
    if (!r->qDis[r->qi] || !r->qTs[r->qi][k]) return;
    if (k == 0) ID3D11DeviceContext_Begin(r->ctx, (ID3D11Asynchronous *)r->qDis[r->qi]);
    ID3D11DeviceContext_End(r->ctx, (ID3D11Asynchronous *)r->qTs[r->qi][k]);
    if (k == 5) { int o = (r->qi + 1) & 3; D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj; UINT64 t[6];
        ID3D11DeviceContext_End(r->ctx, (ID3D11Asynchronous *)r->qDis[r->qi]);
        r->qi = o;   /* (the oldest slot: written 3 frames ago - read it, then reuse it) */
        if (ID3D11DeviceContext_GetData(r->imm, (ID3D11Asynchronous *)r->qDis[o], &dj, sizeof dj, D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && !dj.Disjoint && dj.Frequency) {
            for (i = 0; i < 6; i++) if (ID3D11DeviceContext_GetData(r->imm, (ID3D11Asynchronous *)r->qTs[o][i], &t[i], sizeof t[i], D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) return;
            for (i = 0; i < 5; i++) g_pfGpu[i] += (double)(t[i + 1] - t[i]) * 1000.0 / (double)dj.Frequency;
            g_pfGpuN++; } } }
/* the frame's constants (render3d.h r3_hlsl cbuffer C); vpm = the view-projection to draw with, rfl = its rfl row */
static void R3_Consts(R3 *r, const R3Frame *f, const float *vpm, const float *rfl)
{
    D3D11_MAPPED_SUBRESOURCE m;
    if (SUCCEEDED(ID3D11DeviceContext_Map(r->ctx, (ID3D11Resource *)r->cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        float *c = (float *)m.pData;
        memcpy(c, vpm, 64); memcpy(c + 16, f->fogColour, 16); c[20] = f->fogStart; c[21] = f->fogScale; c[22] = f->fogMax; c[23] = f->useBright ? f->bright : 1.0f; c[24] = f->right[0]; c[25] = f->right[1]; c[26] = f->right[2]; c[27] = f->crisp ? 1.0f : 0.0f; c[28] = f->eye[0]; c[29] = f->eye[1]; c[30] = f->eye[2]; c[31] = f->bias;
        if (f->useTint) memcpy(c + 32, f->tint, 16); else c[32] = c[33] = c[34] = c[35] = 1.0f;
        c[36] = (float)(f->nLights < 16 ? f->nLights : 16); c[37] = f->snow; c[38] = 1.0f; c[39] = f->clipSpace ? 1.0f : 0.0f;
        memcpy(c + 40, f->light, 256); memcpy(c + 104, f->lightCol, 256); { int s; for (s = 0; s < 6; s++) { memcpy(c + 168 + s * 4, f->spot[s][0], 16); memcpy(c + 192 + s * 4, f->spot[s][1], 16); memcpy(c + 216 + s * 4, f->spot[s][2], 16); } }
        c[240] = f->trackScale; c[241] = f->tracks ? f->trackAmt : 0.0f; c[242] = (float)(f->nSpots < 6 ? f->nSpots : 6); c[243] = f->night;
        c[244] = f->fadeStart; c[245] = f->fadeEnd > f->fadeStart ? 1.0f / (f->fadeEnd - f->fadeStart) : 0.0f; c[246] = f->puddles; c[247] = f->time; memcpy(c + 248, f->water, 16);
        memcpy(c + 252, rfl, 16); memcpy(c + 256, f->sun, 16); memcpy(c + 260, f->opt, 16);
        memcpy(c + 264, g_r3ShHave ? g_r3ShVP : f->shadowVP, 64); c[280] = r->shSrv ? f->shadow : 0.0f; c[281] = 1.0f / R3_SHMAP; c[282] = g_r3ShFade ? 0.00054f : 0.0004f;   /* (the bias; above 0.00045 the shader also fades the shadows in by distance, 10000 .. 4500 from the eye: at the map's edge alone they popped in, a step every 8th frame - user 2027-01-01 "the shadow pop in is distracting") */ c[283] = f->beach;
        memcpy(c + 284, f->tunnel, 64); memcpy(c + 300, f->tunnelPath, 128); memcpy(c + 332, f->tunnelWin, 128);
        memcpy(c + 364, f->cardVP, 64); c[380] = r->sqSrv && f->nCardBatches > 0 ? f->card : 0.0f; c[381] = 1.0f / R3_SQMAP; c[382] = 0.0006f; c[383] = f->cardFar;
        ID3D11DeviceContext_Unmap(r->ctx, (ID3D11Resource *)r->cb, 0);
    }
}
/* the world's shader for this frame: the smallest that has all it needs (r3_hlsl VAR: what it leaves out is 0 in these constants - R3_Consts) */
static void R3_Var(R3 *r, const R3Frame *f)
{
    int lamps = f->nLights > 0 || f->nSpots > 0 || f->night != 0, v = 0;
    if (f->tunnel[0][3] == 0) v = f->snow != 0 ? (f->puddles == 0 ? 3 : 0) : f->puddles != 0 ? 0 : lamps ? 2 : 1;
    r->psNow = v && r->psVar[v] ? r->psVar[v] : r->ps;
    { static int last = -1, n; if (g_pfOn > 0 && v != last && n < 8) { last = v; n++; LOG("world shader: %d%s", v, r->psNow == r->ps ? " (the whole one)" : ""); } }
}
/* the world's batches into the bound target, viewport vpt: the opaque batches of both parts, the background (skirts), the translucent ones (they test
   the depth the others wrote), then the per-frame geometry (dyn: uploaded already) */
static void R3_DrawWorld(R3 *r, const R3Frame *f, const D3D11_VIEWPORT *vpt, int dyn, int mirror)
{
    int k; static const int order[3] = { 0, 2, 1 };
    for (k = 0; k < 3; k++) { int pass = order[k];
        if (pass == 2) {   /* (reversed depth: a skirt drawn as if twice as far as it is - behind the world round it, so a skirt's flat sheet does not cut through other parts of a
                              winding course, yet a near hill still hides the course far behind it: it was squeezed to the far end, behind everything, and the road 100
                              pieces on showed through the hill 40 pieces off - user note 2026-12-16 Napa 5149 "why can i see road behind it?".  RR_OLDSKIRTDEPTH=1 as
                              before; test switch RR_SKIRTPUSH=<0..1>: the depth scale, 0.5 = twice as far) */
            static float sc = -1; D3D11_VIEWPORT bv = *vpt;
            if (sc < 0) { const char *e = getenv("RR_SKIRTPUSH"); sc = getenv("RR_OLDSKIRTDEPTH") ? 1e-6f : e ? (float)atof(e) : 0.5f; if (sc < 1e-6f) sc = 1e-6f; if (sc > 1) sc = 1; }
            bv.MinDepth = 0.0f; bv.MaxDepth = sc; ID3D11DeviceContext_RSSetViewports(r->ctx, 1, &bv); }
        if (r->vbStatic && f->nStatic) R3_DrawPass(r, r->vbStatic, f->staticBatches, f->nStatic, pass);
        if (r->vbLive && f->nLive) R3_DrawPass(r, r->vbLive, f->liveBatches, f->nLive, pass);
        if (pass == 2) ID3D11DeviceContext_RSSetViewports(r->ctx, 1, vpt);
    }
    if (f->nGrass > 0 && !mirror && r->vbGrass && r->psGrass && r->ilGrass && r->cbGrass && f->grassTex >= 0 && f->grassTex < r->ntex) {   /* the tufts: over the opaque world (it hides most of those behind it) */
        D3D11_MAPPED_SUBRESOURCE m; UINT st = sizeof(R3Tuft), of = 0;
        if (SUCCEEDED(ID3D11DeviceContext_Map(r->ctx, (ID3D11Resource *)r->cbGrass, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, f->grassP, 16); ID3D11DeviceContext_Unmap(r->ctx, (ID3D11Resource *)r->cbGrass, 0); }
        ID3D11DeviceContext_IASetInputLayout(r->ctx, r->ilGrass); ID3D11DeviceContext_IASetVertexBuffers(r->ctx, 0, 1, &r->vbGrass, &st, &of);
        ID3D11DeviceContext_VSSetShader(r->ctx, r->vsGrass, NULL, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psGrass, NULL, 0); ID3D11DeviceContext_VSSetConstantBuffers(r->ctx, 1, 1, &r->cbGrass);
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 0, 1, &r->tex[f->grassTex]);
        ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsOff, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsOn, 0);
        for (k = 0; k < f->nGrass; k++) ID3D11DeviceContext_DrawInstanced(r->ctx, 6, f->grass[k][1], 0, f->grass[k][0]);
        ID3D11DeviceContext_IASetInputLayout(r->ctx, r->il); ID3D11DeviceContext_VSSetShader(r->ctx, r->vs, NULL, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psNow, NULL, 0);
    }
    if (dyn) { ID3D11ShaderResourceView *none = NULL; R3_DrawPassM(r, r->vbDyn, f->dynBatches, f->nDynBatches, -1, f->dynMasks); if (f->dynMasks) ID3D11DeviceContext_PSSetShaderResources(r->ctx, 5, 1, &none); }
}

static int R3_Render(R3 *r, const R3Frame *f)
{
    ID3D11RenderTargetView *rtv = NULL; D3D11_RENDER_TARGET_VIEW_DESC rv; D3D11_TEXTURE2D_DESC td; D3D11_VIEWPORT vpt; D3D11_MAPPED_SUBRESOURCE m;
    D3D11_RECT sc; R3Saved saved; float rfl[4] = { 0, 0, 0, 0 }; int dyn = 0, mirror; ID3D11ShaderResourceView *none = NULL;
    if (!f->target) return 0;
    ID3D11Texture2D_GetDesc(f->target, &td);
    memset(&rv, 0, sizeof rv); rv.Format = td.Format; rv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    if (FAILED(ID3D11Device_CreateRenderTargetView(r->dev, (ID3D11Resource *)f->target, &rv, &rtv))) return 0;
    if (!r->deferred) R3_Save(r->imm, &saved);
    R3_Ensure(r, td.Width, td.Height);
    mirror = f->reflect && f->puddles > 0 && !f->clipSpace && R3_EnsureRefl(r, (td.Width + 1) / 2, (td.Height + 1) / 2);
    R3_Var(r, f);
    ID3D11DeviceContext_RSSetState(r->ctx, r->rs);
    ID3D11DeviceContext_IASetInputLayout(r->ctx, r->il);
    ID3D11DeviceContext_IASetPrimitiveTopology(r->ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(r->ctx, r->vs, NULL, 0);
    ID3D11DeviceContext_PSSetShader(r->ctx, r->psNow, NULL, 0);
    ID3D11DeviceContext_VSSetConstantBuffers(r->ctx, 0, 1, &r->cb);
    ID3D11DeviceContext_PSSetConstantBuffers(r->ctx, 0, 1, &r->cb);
    ID3D11DeviceContext_PSSetSamplers(r->ctx, 0, 1, &r->smp);
    { ID3D11ShaderResourceView *k = f->snow > 0 ? f->flat : NULL; ID3D11DeviceContext_PSSetShaderResources(r->ctx, 6, 1, &k); ID3D11DeviceContext_VSSetShaderResources(r->ctx, 6, 1, &k); ID3D11DeviceContext_VSSetSamplers(r->ctx, 0, 1, &r->smp); }   /* (none bound reads 0: nothing pressed down) */
    { ID3D11ShaderResourceView *k = f->tracks ? f->tracks : r->white; ID3D11DeviceContext_PSSetShaderResources(r->ctx, 1, 1, &k); }
    { ID3D11ShaderResourceView *k = r->waterN ? r->waterN : r->white; ID3D11DeviceContext_PSSetShaderResources(r->ctx, 4, 1, &k); ID3D11DeviceContext_PSSetShaderResources(r->ctx, 8, 1, &r->snowN); }   /* (the sea's bump map; the snow's noise) */
    ID3D11DeviceContext_PSSetShaderResources(r->ctx, 2, 1, &none);
    if (f->nDyn > 0 && f->nDynBatches > 0) {
        if (f->nDyn > r->capDyn) { if (r->vbDyn) ID3D11Buffer_Release(r->vbDyn); r->capDyn = f->nDyn * 2; r->vbDyn = R3_Buffer(r, NULL, r->capDyn, 1); }
        if (r->vbDyn && SUCCEEDED(ID3D11DeviceContext_Map(r->ctx, (ID3D11Resource *)r->vbDyn, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            memcpy(m.pData, f->dyn, sizeof(R3Vert) * f->nDyn);
            ID3D11DeviceContext_Unmap(r->ctx, (ID3D11Resource *)r->vbDyn, 0);
            dyn = 1;
        }
    }
    ID3D11DeviceContext_PSSetShaderResources(r->ctx, 3, 1, &none);
    if (!f->clipSpace) R3_GpuMark(r, 0);   /* (RR_PROFILE: GPU time per pass) */
    if (!(f->shadow > 0) && !f->clipSpace) g_r3ShHave = 0;
    if (f->shadow > 0 && !f->clipSpace && R3_EnsureShadow(r)) {   /* the buildings' walls' depth from the sun (vsshadow / psshadow), no colour */
      static int ev = -1; if (ev < 0) { const char *e = getenv("RR_SHEVERY"); ev = e && atoi(e) > 0 ? atoi(e) : R3_SHEVERY; }
      if (g_r3ShHave && (++g_r3ShN % ev) != 0 && (g_r3ShCNow[0] - g_r3ShC[0]) * (g_r3ShCNow[0] - g_r3ShC[0]) + (g_r3ShCNow[2] - g_r3ShC[2]) * (g_r3ShCNow[2] - g_r3ShC[2]) < 1500.0f * 1500.0f) { ID3D11DeviceContext_PSSetShaderResources(r->ctx, 3, 1, &r->shSrv); ID3D11DeviceContext_PSSetSamplers(r->ctx, 1, 1, &r->smpCmp); }
      else {
        D3D11_VIEWPORT sv; float z4[4] = { 0, 0, 0, 0 };
        memcpy(g_r3ShVP, f->shadowVP, sizeof g_r3ShVP); memcpy(g_r3ShC, g_r3ShCNow, sizeof g_r3ShC); g_r3ShHave = 1; g_r3ShN = 0;
        R3_Consts(r, f, f->shadowVP, z4);
        ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 0, NULL, r->shDsv);
        ID3D11DeviceContext_ClearDepthStencilView(r->ctx, r->shDsv, D3D11_CLEAR_DEPTH, 0.0f, 0);   /* (reversed: 0 = far, nothing) */
        sv.TopLeftX = sv.TopLeftY = 0; sv.Width = sv.Height = (float)R3_SHMAP; sv.MinDepth = 0; sv.MaxDepth = 1;
        ID3D11DeviceContext_RSSetViewports(r->ctx, 1, &sv);
        { D3D11_RECT ss; ss.left = ss.top = 0; ss.right = ss.bottom = R3_SHMAP; ID3D11DeviceContext_RSSetScissorRects(r->ctx, 1, &ss); }
        ID3D11DeviceContext_VSSetShader(r->ctx, r->vsSh, NULL, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psSh, NULL, 0);
        if (r->vbStatic && f->nStatic) R3_DrawPass(r, r->vbStatic, f->staticBatches, f->nStatic, 0);
        if (r->vbLive && f->nLive) R3_DrawPass(r, r->vbLive, f->liveBatches, f->nLive, 0);
        ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 0, NULL, NULL);
        ID3D11DeviceContext_VSSetShader(r->ctx, r->vs, NULL, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psNow, NULL, 0);
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 3, 1, &r->shSrv); ID3D11DeviceContext_PSSetSamplers(r->ctx, 1, 1, &r->smpCmp);
      }
    }
    if (f->clipSpace && f->shadow > 0 && g_r3ShHave && r->shSrv) { ID3D11DeviceContext_PSSetShaderResources(r->ctx, 3, 1, &r->shSrv); ID3D11DeviceContext_PSSetSamplers(r->ctx, 1, 1, &r->smpCmp); }   /* (the sprites: the world pass's map) */
    if (f->clipSpace && dyn && f->nCardBatches > 0 && f->card > 0 && R3_EnsureCards(r)) {   /* the cards' depth from the sun: every frame - the riders move; some 50 quads */
        D3D11_VIEWPORT sv; D3D11_RECT ss; float z4[4] = { 0, 0, 0, 0 };
        R3_Consts(r, f, f->cardVP, z4);
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 7, 1, &none); ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 0, NULL, r->sqDsv); ID3D11DeviceContext_ClearDepthStencilView(r->ctx, r->sqDsv, D3D11_CLEAR_DEPTH, 0.0f, 0);
        sv.TopLeftX = sv.TopLeftY = 0; sv.Width = sv.Height = (float)R3_SQMAP; sv.MinDepth = 0; sv.MaxDepth = 1; ss.left = ss.top = 0; ss.right = ss.bottom = R3_SQMAP;
        ID3D11DeviceContext_RSSetViewports(r->ctx, 1, &sv); ID3D11DeviceContext_RSSetScissorRects(r->ctx, 1, &ss);
        ID3D11DeviceContext_VSSetShader(r->ctx, r->vsSh, NULL, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psSh, NULL, 0);
        R3_DrawPass(r, r->vbDyn, f->cardBatches, f->nCardBatches, 0);
        ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 0, NULL, NULL);
        ID3D11DeviceContext_VSSetShader(r->ctx, r->vs, NULL, 0); ID3D11DeviceContext_PSSetShader(r->ctx, r->psNow, NULL, 0);
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 7, 1, &r->sqSrv); ID3D11DeviceContext_PSSetSamplers(r->ctx, 1, 1, &r->smpCmp);
    }
    if (!f->clipSpace) R3_GpuMark(r, 1);
    if (mirror) {   /* the world mirrored in the plane y = reflectY (p' = p * M * vp, M: y -> 2 reflectY - y), what is above it only, at half size */
        float mm[16], mvp[16], clr[4] = { 0, 0, 0, 0 }; D3D11_VIEWPORT hv; D3D11_RECT hs;
        memset(mm, 0, sizeof mm); mm[0] = 1; mm[5] = -1; mm[10] = 1; mm[13] = 2 * f->reflectY; mm[15] = 1;
        R3_Mul(mvp, mm, f->vp);
        rfl[0] = f->reflectY; rfl[1] = 1;
        R3_Consts(r, f, mvp, rfl);
        ID3D11DeviceContext_ClearRenderTargetView(r->ctx, r->rfRtv, clr); ID3D11DeviceContext_ClearDepthStencilView(r->ctx, r->rfDsv, D3D11_CLEAR_DEPTH, 0.0f, 0);
        hv.TopLeftX = f->x * 0.5f; hv.TopLeftY = f->y * 0.5f; hv.Width = f->w * 0.5f; hv.Height = f->h * 0.5f; hv.MinDepth = 0; hv.MaxDepth = 1;
        hs.left = f->x / 2; hs.top = f->y / 2; hs.right = (f->x + f->w + 1) / 2; hs.bottom = (f->y + f->h + 1) / 2;
        ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 1, &r->rfRtv, r->rfDsv);
        ID3D11DeviceContext_RSSetViewports(r->ctx, 1, &hv); ID3D11DeviceContext_RSSetScissorRects(r->ctx, 1, &hs);
        R3_DrawWorld(r, f, &hv, 0, 1);   /* (the world only: no cars, no light halos) */
        ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 0, NULL, NULL);
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 2, 1, &r->rfSrv);
        rfl[1] = 0; rfl[2] = 1.0f / td.Width; rfl[3] = 1.0f / td.Height;
    }
    if (!f->clipSpace) R3_GpuMark(r, 2);
    if (f->doClear) {
        if (f->x == 0 && f->y == 0 && f->w == (int)td.Width && f->h == (int)td.Height) ID3D11DeviceContext_ClearRenderTargetView(r->ctx, rtv, f->clear);
    }
    if (!f->keepDepth) ID3D11DeviceContext_ClearDepthStencilView(r->ctx, r->dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 0.0f, 0);   /* reversed depth: 0 = far */
    R3_Consts(r, f, f->vp, rfl);
    vpt.TopLeftX = (float)f->x; vpt.TopLeftY = (float)f->y; vpt.Width = (float)f->w; vpt.Height = (float)f->h; vpt.MinDepth = 0; vpt.MaxDepth = 1;
    sc.left = f->x; sc.top = f->y; sc.right = f->x + f->w; sc.bottom = f->y + f->h;
    ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 1, &rtv, r->dsv);
    ID3D11DeviceContext_RSSetViewports(r->ctx, 1, &vpt);
    ID3D11DeviceContext_RSSetScissorRects(r->ctx, 1, &sc);
    R3_DrawWorld(r, f, &vpt, dyn, 0);
    if (!f->clipSpace) R3_GpuMark(r, 3);
    ID3D11DeviceContext_PSSetShaderResources(r->ctx, 2, 1, &none); ID3D11DeviceContext_PSSetShaderResources(r->ctx, 3, 1, &none); if (f->clipSpace) ID3D11DeviceContext_PSSetShaderResources(r->ctx, 7, 1, &none);
    if (r->deferred) {
        ID3D11CommandList *cl = NULL;
        if (SUCCEEDED(ID3D11DeviceContext_FinishCommandList(r->ctx, FALSE, &cl))) { ID3D11DeviceContext_ExecuteCommandList(r->imm, cl, TRUE); ID3D11CommandList_Release(cl); }
    } else R3_Restore(r->imm, &saved);
    ID3D11RenderTargetView_Release(rtv);
    return 1;
}

/* the rain (vsrain / psrain) or the tyres' spray (vsspray / psspray), over what R3_Render put into f->target, with its depth.  n = quads, c = the shader's own cbuffer (nc floats, at most 104) */
static void R3_Drops(R3 *r, const R3Frame *f, ID3D11VertexShader *vs, ID3D11PixelShader *ps, const float *c, int nc, int n)
{
    ID3D11RenderTargetView *rtv = NULL; D3D11_RENDER_TARGET_VIEW_DESC rv; D3D11_TEXTURE2D_DESC td; D3D11_VIEWPORT vpt; D3D11_RECT sc; D3D11_MAPPED_SUBRESOURCE m; R3Saved saved; float z4[4] = { 0, 0, 0, 0 };
    if (!f->target || !vs || !ps || !r->cbRain || !r->dsv || n <= 0) return;
    ID3D11Texture2D_GetDesc(f->target, &td); if ((int)td.Width != r->dw || (int)td.Height != r->dh) return;
    memset(&rv, 0, sizeof rv); rv.Format = td.Format; rv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    if (FAILED(ID3D11Device_CreateRenderTargetView(r->dev, (ID3D11Resource *)f->target, &rv, &rtv))) return;
    if (!r->deferred) R3_Save(r->imm, &saved);
    if (SUCCEEDED(ID3D11DeviceContext_Map(r->ctx, (ID3D11Resource *)r->cbRain, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, c, nc * 4); ID3D11DeviceContext_Unmap(r->ctx, (ID3D11Resource *)r->cbRain, 0); }
    R3_Consts(r, f, f->vp, z4);
    vpt.TopLeftX = (float)f->x; vpt.TopLeftY = (float)f->y; vpt.Width = (float)f->w; vpt.Height = (float)f->h; vpt.MinDepth = 0; vpt.MaxDepth = 1;
    sc.left = f->x; sc.top = f->y; sc.right = f->x + f->w; sc.bottom = f->y + f->h;
    ID3D11DeviceContext_RSSetState(r->ctx, r->rs); ID3D11DeviceContext_RSSetViewports(r->ctx, 1, &vpt); ID3D11DeviceContext_RSSetScissorRects(r->ctx, 1, &sc);
    ID3D11DeviceContext_IASetInputLayout(r->ctx, NULL); ID3D11DeviceContext_IASetPrimitiveTopology(r->ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(r->ctx, vs, NULL, 0); ID3D11DeviceContext_PSSetShader(r->ctx, ps, NULL, 0); ID3D11DeviceContext_PSSetConstantBuffers(r->ctx, 0, 1, &r->cb);
    ID3D11DeviceContext_VSSetConstantBuffers(r->ctx, 0, 1, &r->cb); ID3D11DeviceContext_VSSetConstantBuffers(r->ctx, 1, 1, &r->cbRain);
    ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 1, &rtv, r->dsv);
    ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsSmoke ? r->bsSmoke : r->bsLens, NULL, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(r->ctx, r->dsTest, 0);
    ID3D11DeviceContext_Draw(r->ctx, n * 6, 0);
    if (r->deferred) { ID3D11CommandList *cl = NULL;
        if (SUCCEEDED(ID3D11DeviceContext_FinishCommandList(r->ctx, FALSE, &cl))) { ID3D11DeviceContext_ExecuteCommandList(r->imm, cl, TRUE); ID3D11CommandList_Release(cl); }
    } else R3_Restore(r->imm, &saved);
    ID3D11RenderTargetView_Release(rtv);
}

/* ---- AMD FidelityFX Super Resolution 1.0 (fsr1\ffx_fsr1.h, MIT licence; the shaders: fsr1\upscale.hlsl): the 3D picture drawn with fewer pixels, brought up to the window's size
   with its edges kept (EASU), then sharpened (RCAS).  src = the small picture, dst = the target of the full size; sharp in stops, 0 = the most.  0 = not possible here: the caller stretches it ---- */
#define FSR_U(v) (fsrU.f = (float)(v), fsrU.u)
static int R3_Upscale(R3 *r, ID3D11Texture2D *src, ID3D11Texture2D *dst, float sharp)
{
    D3D11_TEXTURE2D_DESC a, b; ID3D11ShaderResourceView *sv = NULL, *none = NULL; ID3D11RenderTargetView *rtv = NULL; D3D11_VIEWPORT vpt; D3D11_RECT sc; R3Saved saved; int pass; float bf[4] = { 0, 0, 0, 0 };
    union { float f; unsigned u; } fsrU;
    static int bad; if (bad || !src || !dst) return 0;
    if (!r->vsUp) {
        D3D11_SAMPLER_DESC sm; D3D11_BUFFER_DESC bd; memset(&sm, 0, sizeof sm); memset(&bd, 0, sizeof bd);
        sm.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP; sm.ComparisonFunc = D3D11_COMPARISON_NEVER; sm.MaxLOD = D3D11_FLOAT32_MAX;
        bd.ByteWidth = 64; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(ID3D11Device_CreateVertexShader(r->dev, fsr_vsup, sizeof fsr_vsup, NULL, &r->vsUp)) || FAILED(ID3D11Device_CreatePixelShader(r->dev, fsr_pseasu, sizeof fsr_pseasu, NULL, &r->psEasu))
            || FAILED(ID3D11Device_CreatePixelShader(r->dev, fsr_psrcas, sizeof fsr_psrcas, NULL, &r->psRcas)) || FAILED(ID3D11Device_CreateSamplerState(r->dev, &sm, &r->smpUp))
            || FAILED(ID3D11Device_CreateBuffer(r->dev, &bd, NULL, &r->cbUp))) { bad = 1; LOG("fsr: not on this graphics card - the 3D picture is stretched"); return 0; } }
    ID3D11Texture2D_GetDesc(src, &a); ID3D11Texture2D_GetDesc(dst, &b);
    if (!r->upTex || r->upW != (int)b.Width || r->upH != (int)b.Height) {
        D3D11_TEXTURE2D_DESC td = b; R3_REL(r->upSrv); R3_REL(r->upRtv); R3_REL(r->upTex); r->upSrv = NULL; r->upRtv = NULL; r->upTex = NULL;
        td.MipLevels = 1; td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE; td.CPUAccessFlags = 0; td.MiscFlags = 0;
        if (FAILED(ID3D11Device_CreateTexture2D(r->dev, &td, NULL, &r->upTex))) { r->upTex = NULL; return 0; }
        if (FAILED(ID3D11Device_CreateRenderTargetView(r->dev, (ID3D11Resource *)r->upTex, NULL, &r->upRtv)) || FAILED(ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)r->upTex, NULL, &r->upSrv))) {
            R3_REL(r->upSrv); R3_REL(r->upRtv); R3_REL(r->upTex); r->upSrv = NULL; r->upRtv = NULL; r->upTex = NULL; return 0; }
        r->upW = b.Width; r->upH = b.Height; LOG("fsr: the 3D picture %ux%u -> %ux%u", a.Width, a.Height, b.Width, b.Height); }
    if (FAILED(ID3D11Device_CreateShaderResourceView(r->dev, (ID3D11Resource *)src, NULL, &sv))) return 0;
    if (FAILED(ID3D11Device_CreateRenderTargetView(r->dev, (ID3D11Resource *)dst, NULL, &rtv))) { R3_REL(sv); return 0; }
    if (!r->deferred) R3_Save(r->imm, &saved);
    vpt.TopLeftX = vpt.TopLeftY = 0; vpt.Width = (float)b.Width; vpt.Height = (float)b.Height; vpt.MinDepth = 0; vpt.MaxDepth = 1; sc.left = sc.top = 0; sc.right = b.Width; sc.bottom = b.Height;
    ID3D11DeviceContext_RSSetState(r->ctx, r->rs); ID3D11DeviceContext_RSSetViewports(r->ctx, 1, &vpt); ID3D11DeviceContext_RSSetScissorRects(r->ctx, 1, &sc);
    ID3D11DeviceContext_IASetInputLayout(r->ctx, NULL); ID3D11DeviceContext_IASetPrimitiveTopology(r->ctx, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(r->ctx, r->vsUp, NULL, 0); ID3D11DeviceContext_OMSetBlendState(r->ctx, r->bsOff, bf, 0xffffffff);
    ID3D11DeviceContext_PSSetSamplers(r->ctx, 0, 1, &r->smpUp); ID3D11DeviceContext_PSSetConstantBuffers(r->ctx, 0, 1, &r->cbUp);
    for (pass = 0; pass < 2; pass++) { unsigned c[16]; float iw = 1.0f / a.Width, ih = 1.0f / a.Height, rx = (float)a.Width / b.Width, ry = (float)a.Height / b.Height; D3D11_MAPPED_SUBRESOURCE m; ID3D11RenderTargetView *t = pass ? rtv : r->upRtv;
        memset(c, 0, sizeof c);
        if (!pass) {   /* (FsrEasuCon) */
            c[0] = FSR_U(rx); c[1] = FSR_U(ry); c[2] = FSR_U(0.5f * rx - 0.5f); c[3] = FSR_U(0.5f * ry - 0.5f); c[4] = FSR_U(iw); c[5] = FSR_U(ih); c[6] = FSR_U(iw); c[7] = FSR_U(-ih);
            c[8] = FSR_U(-iw); c[9] = FSR_U(2 * ih); c[10] = FSR_U(iw); c[11] = FSR_U(2 * ih); c[12] = FSR_U(0); c[13] = FSR_U(4 * ih); }
        else c[0] = FSR_U(pow(2.0, -sharp));   /* (FsrRcasCon) */
        if (SUCCEEDED(ID3D11DeviceContext_Map(r->ctx, (ID3D11Resource *)r->cbUp, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, c, sizeof c); ID3D11DeviceContext_Unmap(r->ctx, (ID3D11Resource *)r->cbUp, 0); }
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 0, 1, &none); ID3D11DeviceContext_OMSetRenderTargets(r->ctx, 1, &t, NULL);
        ID3D11DeviceContext_PSSetShaderResources(r->ctx, 0, 1, pass ? &r->upSrv : &sv); ID3D11DeviceContext_PSSetShader(r->ctx, pass ? r->psRcas : r->psEasu, NULL, 0);
        ID3D11DeviceContext_Draw(r->ctx, 3, 0); }
    ID3D11DeviceContext_PSSetShaderResources(r->ctx, 0, 1, &none);
    if (r->deferred) { ID3D11CommandList *cl = NULL;
        if (SUCCEEDED(ID3D11DeviceContext_FinishCommandList(r->ctx, FALSE, &cl))) { ID3D11DeviceContext_ExecuteCommandList(r->imm, cl, TRUE); ID3D11CommandList_Release(cl); }
    } else R3_Restore(r->imm, &saved);
    R3_REL(sv); R3_REL(rtv);
    return 1;
}
/* fewer pixels: the textures' mip level picked nearer to what the full size would have (half way: there is no anti-aliasing to calm a finer one) */
static void R3_LodUp(R3 *r, float bias)
{
    D3D11_SAMPLER_DESC d = r->smpDesc; ID3D11SamplerState *n = NULL; if (fabs(bias - r->lodUp) < 0.01f || !r->smp) return;
    d.MipLODBias += bias; r->lodUp = bias; if (SUCCEEDED(ID3D11Device_CreateSamplerState(r->dev, &d, &n))) { ID3D11SamplerState_Release(r->smp); r->smp = n; }
}

/* ---- matrices (row vectors: p' = p * M) ---- */
static void R3_Mul(float *o, const float *a, const float *b)
{
    float t[16]; int i, j, k;
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) { float s = 0; for (k = 0; k < 4; k++) s += a[i * 4 + k] * b[k * 4 + j]; t[i * 4 + j] = s; }
    memcpy(o, t, sizeof t);
}
/* view matrix: eye, forward and up (orthonormalised here), left-handed (x right, y up, z forward) */
static void R3_LookTo(float *m, const float *eye, const float *fwd, const float *up)
{
    float z[3], x[3], y[3], l; int i;
    l = sqrtf(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]); for (i = 0; i < 3; i++) z[i] = fwd[i] / l;
    x[0] = up[1] * z[2] - up[2] * z[1]; x[1] = up[2] * z[0] - up[0] * z[2]; x[2] = up[0] * z[1] - up[1] * z[0];
    l = sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]); for (i = 0; i < 3; i++) x[i] /= l;
    y[0] = z[1] * x[2] - z[2] * x[1]; y[1] = z[2] * x[0] - z[0] * x[2]; y[2] = z[0] * x[1] - z[1] * x[0];
    m[0] = x[0]; m[1] = y[0]; m[2] = z[0]; m[3] = 0;
    m[4] = x[1]; m[5] = y[1]; m[6] = z[1]; m[7] = 0;
    m[8] = x[2]; m[9] = y[2]; m[10] = z[2]; m[11] = 0;
    m[12] = -(x[0] * eye[0] + x[1] * eye[1] + x[2] * eye[2]);
    m[13] = -(y[0] * eye[0] + y[1] * eye[1] + y[2] * eye[2]);
    m[14] = -(z[0] * eye[0] + z[1] * eye[1] + z[2] * eye[2]); m[15] = 1;
}
/* perspective with focal lengths fx, fy in pixels of a w x h viewport and the projection centre (cx, cy) in pixels (the original's centre is not the
   middle of the viewport: horizon at 90 px) */
static void R3_Persp(float *m, float fx, float fy, float cx, float cy, int w, int h, float zn, float zf)
{
    memset(m, 0, 64);
    m[0] = 2 * fx / w;
    m[5] = 2 * fy / h;
    m[8] = 2 * cx / w - 1;              /* x_ndc = (x * 2fx/w) / z + (2cx/w - 1) */
    m[9] = 1 - 2 * cy / h;
    /* reversed depth: z = zn (zf - d) / (d (zf - zn)), 1 at the near plane, 0 at the far one (cleared to 0, tested GREATER_EQUAL).  With the
       float depth buffer this keeps its precision at any distance (the usual 0 = near puts it all next to the camera): faces a unit apart
       (a window on a car, the sidewalk corner over the ground) no longer flicker far away.  R3_Depth gives the same value for a distance */
    m[10] = -zn / (zf - zn); m[11] = 1;
    m[14] = zn * zf / (zf - zn);
}
static double R3_Depth(double d, double zn, double zf) { return zn * (zf - d) / (d * (zf - zn)); }   /* depth buffer value at distance d (R3_Persp) */
#endif
