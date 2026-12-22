/* logo_tint.h - the player's gang logo in his own colour (Restroom > Gang Colours, the shim's ridercol.inc; user 2026-12-22 "make it so i can also customise the colour of the
 * logo"): a symbol pixel that has a colour (saturation over ~0.18) takes the chosen colour's hue and saturation and keeps its own shading, moved towards the chosen
 * colour's lightness; black outlines, greys and whites stay as they are.  Shared by the game (ui\menu_widgets.c DrawGangSymbol, its low-res copy) and the shim
 * (menupics.inc: the sharp PNG over it), so both copies match.  No C runtime (the game links none). */
#ifndef LOGO_TINT_H
#define LOGO_TINT_H

static int LtI(float f) { int i; __asm { fld f } __asm { fistp i } return i; }   /* (float to int, rounded: no C runtime's conversion helper - the game links none) */
static float LtHue(float p, float q, float t) { if (t < 0) t += 1; if (t > 1) t -= 1; if (t < 1.0f / 6) return p + (q - p) * 6 * t; if (t < 0.5f) return q; if (t < 2.0f / 3) return p + (q - p) * (2.0f / 3 - t) * 6; return p; }
static void LtToHSL(unsigned c, float *h, float *s, float *l)
{   float r = (int)((c >> 16) & 255) / 255.0f, g = (int)((c >> 8) & 255) / 255.0f, b = (int)(c & 255) / 255.0f, mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b), d = mx - mn;
    *l = (mx + mn) / 2; *h = 0; *s = 0;
    if (d < 1e-4f) return;
    *s = *l > 0.5f ? d / (2 - mx - mn) : d / (mx + mn);
    if (mx == r) *h = (g - b) / d + (g < b ? 6 : 0); else if (mx == g) *h = (b - r) / d + 2; else *h = (r - g) / d + 4;
    *h /= 6; }
static unsigned LtFromHSL(float h, float s, float l)
{   float r, g, b, q, p;
    if (s < 1e-4f) r = g = b = l;
    else { q = l < 0.5f ? l * (1 + s) : l + s - l * s; p = 2 * l - q; r = LtHue(p, q, h + 1.0f / 3); g = LtHue(p, q, h); b = LtHue(p, q, h - 1.0f / 3); }
    return ((unsigned)LtI(r * 255) << 16) | ((unsigned)LtI(g * 255) << 8) | (unsigned)LtI(b * 255); }
/* pixel c (0x00RRGGBB, not premultiplied) in colour `to` (0x00RRGGBB).  grey = a generic logo (data\mod\shop\logo_NN, drawn in greys for this): every fill takes
   the colour, its lighter greys lighter - only the black outlines stay */
static unsigned LogoTint(unsigned c, unsigned to, int grey)
{   float h, s, l, H, S, L, w;
    LtToHSL(c & 0xffffff, &h, &s, &l);
    if (grey) { if (l < 0.12f) return c & 0xffffff;
        LtToHSL(to, &H, &S, &L);
        w = l < 0.22f ? (l - 0.12f) / 0.1f : 1.0f;   /* (a soft edge at the outline) */
        l = L + (l - 0.62f) * 0.75f; if (l < 0.04f) l = 0.04f; if (l > 0.96f) l = 0.96f;
        {   unsigned t = LtFromHSL(H, S, l), o = c & 0xffffff;
            if (w >= 1.0f) return t;
            return ((unsigned)LtI((int)((o >> 16) & 255) * (1 - w) + (int)((t >> 16) & 255) * w) << 16) | ((unsigned)LtI((int)((o >> 8) & 255) * (1 - w) + (int)((t >> 8) & 255) * w) << 8) | (unsigned)LtI((int)(o & 255) * (1 - w) + (int)(t & 255) * w); } }
    if (s < 0.12f || l < 0.05f) return c & 0xffffff;   /* (outlines, greys, whites: as they are) */
    LtToHSL(to, &H, &S, &L);
    w = s < 0.3f ? (s - 0.12f) / 0.18f : 1.0f;   /* (a soft edge between the coloured and the grey parts) */
    l = l + (L - 0.5f) * 0.9f * w; if (l < 0.03f) l = 0.03f; if (l > 0.97f) l = 0.97f;
    {   unsigned t = LtFromHSL(H, S, l), o = c & 0xffffff, r, g, b;
        if (w >= 1.0f) return t;
        r = (unsigned)LtI((int)((o >> 16) & 255) * (1 - w) + (int)((t >> 16) & 255) * w); g = (unsigned)LtI((int)((o >> 8) & 255) * (1 - w) + (int)((t >> 8) & 255) * w); b = (unsigned)LtI((int)(o & 255) * (1 - w) + (int)(t & 255) * w);
        return (r << 16) | (g << 8) | b; } }

#endif
