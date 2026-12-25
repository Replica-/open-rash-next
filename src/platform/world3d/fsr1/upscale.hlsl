// AMD FidelityFX Super Resolution 1.0 (ffx_fsr1.h, MIT licence: license.txt) for the 3D picture: vsup = one triangle over the target, pseasu = the upscale (EASU),
// psrcas = the sharpening after it (RCAS).  Compiled by scripts\make_fsr.ps1 into upscale_cso.h.
// The picture is see-through where the sky shows (premultiplied alpha): its alpha goes through the same filter, so roofs keep a clean edge against the sky.
cbuffer C : register(b0) { uint4 c0, c1, c2, c3; };
Texture2D T : register(t0); SamplerState S : register(s0);
#define A_GPU 1
#define A_HLSL 1
#include "ffx_a.h"
#define FSR_EASU_F 1
#define FSR_RCAS_F 1
AF4 FsrEasuRF(AF2 p) { return T.GatherRed(S, p, int2(0, 0)); }
AF4 FsrEasuGF(AF2 p) { return T.GatherGreen(S, p, int2(0, 0)); }
AF4 FsrEasuBF(AF2 p) { return T.GatherBlue(S, p, int2(0, 0)); }
AF4 FsrRcasLoadF(ASU2 p) { return T.Load(int3(p, 0)); }
void FsrRcasInputF(inout AF1 r, inout AF1 g, inout AF1 b) {}
#include "ffx_fsr1.h"
// the same upscale once more for the alpha, by itself
#undef FSR_RCAS_F
#undef FSR_RCAS_LIMIT
#define FsrEasuRF AlRF
#define FsrEasuGF AlGF
#define FsrEasuBF AlRF
#define FsrEasuTapF AlTapF
#define FsrEasuSetF AlSetF
#define FsrEasuF AlEasuF
#define FsrEasuCon AlEasuCon
#define FsrEasuConOffset AlEasuConOffset
#define FsrRcasCon AlRcasCon
#define FsrLfgaF AlLfgaF
#define FsrSrtmF AlSrtmF
#define FsrSrtmInvF AlSrtmInvF
#define FsrTepdDitF AlTepdDitF
#define FsrTepdC8F AlTepdC8F
#define FsrTepdC10F AlTepdC10F
AF4 AlRF(AF2 p) { return 0; }
AF4 AlGF(AF2 p) { return T.GatherAlpha(S, p, int2(0, 0)); }
#include "ffx_fsr1.h"
#undef FsrEasuF

float4 vsup(uint i : SV_VertexID) : SV_Position { return float4(i == 1 ? 3 : -1, i == 2 ? -3 : 1, 0, 1); }

float4 pseasu(float4 p : SV_Position) : SV_Target
{
    AF3 c, a; FsrEasuF(c, uint2(p.xy), c0, c1, c2, c3);
    float4 g = T.GatherAlpha(S, (floor(p.xy) * asfloat(c0.xy) + asfloat(c0.zw) + 0.5) * asfloat(c1.xy), int2(0, 0)); float al = 1;   /* (wholly opaque nearly everywhere) */
    [branch] if (min(min(g.x, g.y), min(g.z, g.w)) < 0.999) { if (max(max(g.x, g.y), max(g.z, g.w)) < 0.001) return float4(c, 0); AlEasuF(a, uint2(p.xy), c0, c1, c2, c3); al = a.g; }
    return float4(c, saturate(al));
}

float4 psrcas(float4 p : SV_Position) : SV_Target
{
    AF3 c; FsrRcasF(c.r, c.g, c.b, uint2(p.xy), c0); return float4(c, T.Load(int3(p.xy, 0)).a);
}
