/* hdrout.inc - HDR output (Video Options > HDR, video.ini hdr=1; test switch RR_HDR=1 / 0).
 *
 * The game draws every frame exactly as without HDR: the SDL renderer stays an ordinary sRGB one.  (SDL's own HDR mode - a linear output colour space -
 * makes every 8-bit texture an sRGB-format one and blends in linear light: the sky's haze and all see-through layers came out paler, and the True 3D
 * passes that write those textures themselves were encoded twice.  Tried and dropped, 2026-12-30.)
 *
 * With HDR on, the frame is drawn into an 8-bit picture of the window's size instead of the window (g_hdrF: the "back buffer" - HdrBack() wherever the
 * code set the render target to the window), and HdrPresent shows it through a swap chain of its own: 16-bit float, scRGB (linear light, 1.0 = 80 nits),
 * on a child window that covers the game window (a window can have only one such swap chain, and SDL's sits on the game window).  One pass turns the
 * frame into linear light at the display's SDR white.  The child window lies under the game's own (invisible) menu windows and passes the mouse on (HTTRANSPARENT); winscale.inc's menu-window scaling leaves it alone (it was
 * scaled into the 4:3 picture as if it were a menu control, and its presence switched the widescreen menu strips off: black bars, user 2026-12-30).
 *
 * Highlights: in a race the frame is copied just before the dashboard and the HUD are drawn (HdrSnap -> g_hdrP).  Where the finished frame still is that
 * picture - the world, the sky, the sun's glare, the riders; not the HUD's letters - colours above the knee are pushed on towards g_hdrPeak times white
 * (cubed: only what was nearly clipped glows - lamps, the sun, glints, snow in the sun).  Menus have no such copy: plain SDR brightness.
 * Frame dumps read g_hdrF: the same pictures as with HDR off.
 */
#include <dxgi1_4.h>
static const GUID k_hdrIidTex2D = { 0x6f15aaf2, 0xd208, 0x4e89, { 0x9a, 0xb4, 0x48, 0x95, 0x35, 0xd3, 0x4f, 0x9c } };
static const GUID k_hdrIidDxgiDev = { 0x54ec77fa, 0x1377, 0x44e6, { 0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c } };
static const GUID k_hdrIidFactory2 = { 0x50c83a1c, 0xe072, 0x4c48, { 0x87, 0xb0, 0x36, 0x30, 0xfa, 0x36, 0xa6, 0xd0 } };
static const GUID k_hdrIidSwap3 = { 0x94d99bdb, 0xf1f8, 0x4ab0, { 0xb2, 0x36, 0x7d, 0xa0, 0x17, 0x0e, 0xda, 0xb1 } };

static SDL_Texture *g_hdrF, *g_hdrP; static int g_hdrW, g_hdrH2, g_hdrHaveP;
static IDXGISwapChain3 *g_hdrSc; static int g_hdrScW, g_hdrScH;

static SDL_Texture *HdrBack(void) { return g_hdrOn ? g_hdrF : NULL; }
static ID3D11Texture2D *HdrD3D(SDL_Texture *t) { return t ? (ID3D11Texture2D *)SDL_GetPointerProperty(SDL_GetTextureProperties(t), SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL) : NULL; }
static ID3D11Device *HdrDev(void) { return (ID3D11Device *)SDL_GetPointerProperty(SDL_GetRendererProperties(g_ren), SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, NULL); }

static LRESULT CALLBACK HdrWndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{   if (m == WM_PAINT) { ValidateRect(h, NULL); return 0; } if (m == WM_ERASEBKGND) return 1; if (m == WM_NCHITTEST) return HTTRANSPARENT;
    return DefWindowProcA(h, m, w, l); }

/* the child window and its swap chain; 0 = no HDR (the game goes on as without it) */
static int HdrInit(void)
{   ID3D11Device *dev = HdrDev(); IDXGIDevice *dd = NULL; IDXGIAdapter *ad = NULL; IDXGIFactory2 *fa = NULL; IDXGISwapChain1 *s1 = NULL; DXGI_SWAP_CHAIN_DESC1 d; RECT rc; WNDCLASSA wc; UINT sup = 0; HRESULT hr = E_FAIL;
    if (!dev || !g_hwnd) return 0;
    memset(&wc, 0, sizeof wc); wc.lpfnWndProc = HdrWndProc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "OpenRashHdrOut"; RegisterClassA(&wc);
    GetClientRect(g_hwnd, &rc); if (rc.right < 16) rc.right = 16; if (rc.bottom < 16) rc.bottom = 16;
    g_hdrWnd = CreateWindowExA(WS_EX_NOPARENTNOTIFY, "OpenRashHdrOut", "", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, rc.right, rc.bottom, g_hwnd, NULL, wc.hInstance, NULL);
    if (!g_hdrWnd) { LOG("hdr: no output window (%lu)", GetLastError()); return 0; }
    memset(&d, 0, sizeof d); d.Width = rc.right; d.Height = rc.bottom; d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2;
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; d.AlphaMode = DXGI_ALPHA_MODE_IGNORE; d.Scaling = DXGI_SCALING_STRETCH;
    if (SUCCEEDED(ID3D11Device_QueryInterface(dev, &k_hdrIidDxgiDev, (void **)&dd)) && SUCCEEDED(IDXGIDevice_GetAdapter(dd, &ad)) && SUCCEEDED(IDXGIAdapter_GetParent(ad, &k_hdrIidFactory2, (void **)&fa)))
        hr = IDXGIFactory2_CreateSwapChainForHwnd(fa, (IUnknown *)dev, g_hdrWnd, &d, NULL, NULL, &s1);
    if (fa) { IDXGIFactory2_MakeWindowAssociation(fa, g_hdrWnd, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES); IDXGIFactory2_Release(fa); } if (ad) IDXGIAdapter_Release(ad); if (dd) IDXGIDevice_Release(dd);
    if (SUCCEEDED(hr) && s1) { hr = IDXGISwapChain1_QueryInterface(s1, &k_hdrIidSwap3, (void **)&g_hdrSc); IDXGISwapChain1_Release(s1); }
    if (SUCCEEDED(hr) && g_hdrSc && SUCCEEDED(IDXGISwapChain3_CheckColorSpaceSupport(g_hdrSc, DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709, &sup)) && (sup & DXGI_SWAP_CHAIN_COLOR_SPACE_SUPPORT_FLAG_PRESENT))
        hr = IDXGISwapChain3_SetColorSpace1(g_hdrSc, DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709); else if (SUCCEEDED(hr)) hr = E_FAIL;
    if (FAILED(hr)) { LOG("hdr: no HDR swap chain (%08lx) - SDR", (unsigned long)hr); if (g_hdrSc) { IDXGISwapChain3_Release(g_hdrSc); g_hdrSc = NULL; } DestroyWindow(g_hdrWnd); g_hdrWnd = NULL; return 0; }
    g_hdrScW = rc.right; g_hdrScH = rc.bottom; SetWindowPos(g_hdrWnd, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);   /* (under the game's own invisible menu windows: they take the mouse) */
    return 1; }

/* the frame pictures and the output window at the game window's size; the logical presentation and scale of the old frame picture go to the new one (each
   render target has its own) */
static void HdrMake(void)
{   int w = 0, h = 0, lw = 0, lh = 0; SDL_RendererLogicalPresentation lm = SDL_LOGICAL_PRESENTATION_DISABLED; float sx = 1, sy = 1; RECT rc;
    if (!g_hdrOn) return;
    {   LONG st = GetWindowLongA(g_hwnd, GWL_STYLE); if (st & WS_CLIPCHILDREN) SetWindowLongA(g_hwnd, GWL_STYLE, st & ~WS_CLIPCHILDREN); }   /* (the output window covers the client area: with
                                 WS_CLIPCHILDREN nothing of the game window was ever invalid - its menus, drawn from WM_PAINT, never came; winscale.inc sets the style again on a mode change) */
    GetClientRect(g_hwnd, &rc); w = rc.right; h = rc.bottom; if (w < 16 || h < 16) return;   /* (minimised: as it is) */
    if (g_hdrSc && (w != g_hdrScW || h != g_hdrScH)) { SetWindowPos(g_hdrWnd, HWND_BOTTOM, 0, 0, w, h, SWP_NOACTIVATE);
        if (SUCCEEDED(IDXGISwapChain3_ResizeBuffers(g_hdrSc, 0, w, h, DXGI_FORMAT_UNKNOWN, 0))) { g_hdrScW = w; g_hdrScH = h; } }
    if (g_hdrF && w == g_hdrW && h == g_hdrH2) return;
    if (g_hdrF) { SDL_SetRenderTarget(g_ren, g_hdrF); SDL_GetRenderLogicalPresentation(g_ren, &lw, &lh, &lm); SDL_GetRenderScale(g_ren, &sx, &sy); }
    else { SDL_GetRenderLogicalPresentation(g_ren, &lw, &lh, &lm); SDL_GetRenderScale(g_ren, &sx, &sy); }
    SDL_SetRenderTarget(g_ren, NULL);
    if (g_hdrF) SDL_DestroyTexture(g_hdrF); if (g_hdrP) SDL_DestroyTexture(g_hdrP);
    g_hdrF = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h); g_hdrP = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    g_hdrW = w; g_hdrH2 = h; g_hdrHaveP = 0;
    if (!g_hdrF || !g_hdrP) { LOG("hdr: no frame pictures (%s) - SDR, drawn straight to the window", SDL_GetError());
        if (g_hdrF) SDL_DestroyTexture(g_hdrF); if (g_hdrP) SDL_DestroyTexture(g_hdrP); g_hdrF = g_hdrP = NULL; g_hdrOn = 0; if (g_hdrWnd) ShowWindow(g_hdrWnd, SW_HIDE);
        if (lm != SDL_LOGICAL_PRESENTATION_DISABLED) SDL_SetRenderLogicalPresentation(g_ren, lw, lh, lm); else SDL_SetRenderScale(g_ren, sx, sy); return; }
    SDL_SetTextureBlendMode(g_hdrF, SDL_BLENDMODE_NONE); SDL_SetTextureScaleMode(g_hdrF, SDL_SCALEMODE_NEAREST);
    SDL_SetRenderTarget(g_ren, g_hdrF); SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255); SDL_RenderClear(g_ren);
    if (lm != SDL_LOGICAL_PRESENTATION_DISABLED) SDL_SetRenderLogicalPresentation(g_ren, lw, lh, lm); else SDL_SetRenderScale(g_ren, sx, sy);
    LOG("hdr: frame %dx%d", w, h); }

/* the frame as it is now = what the HUD is drawn over (gpuscene.inc, before HhDraw) */
static void HdrSnap(void)
{   ID3D11Device *dev; ID3D11DeviceContext *c = NULL; ID3D11Texture2D *f, *q;
    if (!g_hdrOn || !g_hdrF || !g_hdrP || SDL_GetRenderTarget(g_ren) != g_hdrF) return;
    SDL_FlushRenderer(g_ren);
    dev = HdrDev(); f = HdrD3D(g_hdrF); q = HdrD3D(g_hdrP); if (!dev || !f || !q) return;
    ID3D11Device_GetImmediateContext(dev, &c); if (!c) return;
    ID3D11DeviceContext_CopyResource(c, (ID3D11Resource *)q, (ID3D11Resource *)f); ID3D11DeviceContext_Release(c); g_hdrHaveP = 1; }

/* frame (8 bits, sRGB) -> scRGB: linear light, `white` = the display's SDR white (1.0 = 80 nits); highlights above the knee up to `peak` times white where
   the frame is still `pre` (NULL: nowhere) */
static int HdrPass(SDL_Texture *frame, SDL_Texture *pre, ID3D11Texture2D *dst, float peak, float white)
{
    static const char sh[] =
        "Texture2D T : register(t0); Texture2D P : register(t1); cbuffer C : register(b0) { float4 k; };\n"
        "float4 vs(uint i : SV_VertexID) : SV_Position { return float4((i == 1) ? 3.0 : -1.0, (i == 2) ? -3.0 : 1.0, 0, 1); }\n"
        "float3 lin(float3 c) { return lerp(c / 12.92, pow(max((c + 0.055) / 1.055, 0), 2.4), step(0.04045, c)); }\n"
        "float4 ps(float4 p : SV_Position) : SV_Target { float3 c = T.Load(int3(p.xy, 0)).rgb, l = lin(c), d = abs(c - P.Load(int3(p.xy, 0)).rgb);\n"
        "    float w = k.z * (1 - smoothstep(0.02, 0.08, max(d.r, max(d.g, d.b)))), m = max(l.r, max(l.g, l.b)), t = saturate((m - k.y) / (1 - k.y));\n"
        "    return float4(l * k.w * (1 + (k.x - 1) * t * t * t * w), 1); }\n";
    static ID3D11VertexShader *vs; static ID3D11PixelShader *ps; static ID3D11Buffer *cb; static int bad;
    ID3D11Device *dev = HdrDev(); ID3D11DeviceContext *c = NULL;
    ID3D11Texture2D *src = HdrD3D(frame), *pr = HdrD3D(pre ? pre : frame); D3D11_TEXTURE2D_DESC b; ID3D11ShaderResourceView *sv[2] = { NULL, NULL }, *none[2] = { NULL, NULL }; ID3D11RenderTargetView *rtv = NULL;
    D3D11_VIEWPORT vpt; D3D11_RECT sc; R3Saved saved; float bf[4] = { 0, 0, 0, 0 }, k[4]; D3D11_MAPPED_SUBRESOURCE m;
    if (bad || !dev || !src || !pr || !dst) return 0;
    if (!ps) { HMODULE dc = LoadLibraryA("rr_d3dcompiler_47.dll"); R3Compile cc; ID3DBlob *bv = NULL, *bp = NULL; D3D11_BUFFER_DESC bd; memset(&bd, 0, sizeof bd);
        if (!dc) dc = LoadLibraryA("d3dcompiler_47.dll");
        cc = dc ? (R3Compile)GetProcAddress(dc, "D3DCompile") : NULL;
        bd.ByteWidth = 16; bd.Usage = D3D11_USAGE_DYNAMIC; bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER; bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (!cc || FAILED(cc(sh, sizeof sh - 1, "hdr", NULL, NULL, "vs", "vs_4_0", 0, 0, &bv, NULL)) || FAILED(cc(sh, sizeof sh - 1, "hdr", NULL, NULL, "ps", "ps_4_0", 0, 0, &bp, NULL))
            || FAILED(ID3D11Device_CreateVertexShader(dev, ID3D10Blob_GetBufferPointer(bv), ID3D10Blob_GetBufferSize(bv), NULL, &vs))
            || FAILED(ID3D11Device_CreatePixelShader(dev, ID3D10Blob_GetBufferPointer(bp), ID3D10Blob_GetBufferSize(bp), NULL, &ps)) || FAILED(ID3D11Device_CreateBuffer(dev, &bd, NULL, &cb))) {
            bad = 1; ps = NULL; LOG("hdr: the conversion pass could not be made"); }
        if (bv) ID3D10Blob_Release(bv); if (bp) ID3D10Blob_Release(bp);
        if (bad) return 0; }
    ID3D11Device_GetImmediateContext(dev, &c); if (!c) return 0;
    ID3D11Texture2D_GetDesc(dst, &b);
    if (FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)src, NULL, &sv[0])) || FAILED(ID3D11Device_CreateShaderResourceView(dev, (ID3D11Resource *)pr, NULL, &sv[1]))
        || FAILED(ID3D11Device_CreateRenderTargetView(dev, (ID3D11Resource *)dst, NULL, &rtv))) { R3_REL(sv[0]); R3_REL(sv[1]); ID3D11DeviceContext_Release(c); return 0; }
    R3_Save(c, &saved);
    vpt.TopLeftX = vpt.TopLeftY = 0; vpt.Width = (float)b.Width; vpt.Height = (float)b.Height; vpt.MinDepth = 0; vpt.MaxDepth = 1; sc.left = sc.top = 0; sc.right = b.Width; sc.bottom = b.Height;
    k[0] = peak < 1 ? 1 : peak; k[1] = 0.55f; k[2] = pre ? 1.0f : 0.0f; k[3] = white;
    if (SUCCEEDED(ID3D11DeviceContext_Map(c, (ID3D11Resource *)cb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) { memcpy(m.pData, k, sizeof k); ID3D11DeviceContext_Unmap(c, (ID3D11Resource *)cb, 0); }
    ID3D11DeviceContext_PSSetShaderResources(c, 0, 2, none); ID3D11DeviceContext_OMSetRenderTargets(c, 1, &rtv, NULL);
    ID3D11DeviceContext_RSSetState(c, NULL); ID3D11DeviceContext_RSSetViewports(c, 1, &vpt); ID3D11DeviceContext_RSSetScissorRects(c, 1, &sc);
    ID3D11DeviceContext_IASetInputLayout(c, NULL); ID3D11DeviceContext_IASetPrimitiveTopology(c, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11DeviceContext_VSSetShader(c, vs, NULL, 0); ID3D11DeviceContext_PSSetShader(c, ps, NULL, 0); ID3D11DeviceContext_OMSetBlendState(c, NULL, bf, 0xffffffff); ID3D11DeviceContext_OMSetDepthStencilState(c, NULL, 0);
    ID3D11DeviceContext_PSSetConstantBuffers(c, 0, 1, &cb); ID3D11DeviceContext_PSSetShaderResources(c, 0, 2, sv); ID3D11DeviceContext_Draw(c, 3, 0);
    ID3D11DeviceContext_PSSetShaderResources(c, 0, 2, none);
    R3_Restore(c, &saved);
    R3_REL(sv[0]); R3_REL(sv[1]); R3_REL(rtv); ID3D11DeviceContext_Release(c);
    return 1;
}

static float HdrHalf(unsigned short h) { int e = (h >> 10) & 31, m = h & 1023; float v = e == 0 ? m / 1024.0f / 16384.0f : e == 31 ? 65504.0f : (1 + m / 1024.0f) * (float)pow(2.0, e - 15); return h & 0x8000 ? -v : v; }
static void HdrCheck(ID3D11Texture2D *bb, float white)
{   ID3D11Device *dev = HdrDev(); ID3D11DeviceContext *c = NULL; ID3D11Texture2D *st = NULL; D3D11_TEXTURE2D_DESC d; D3D11_MAPPED_SUBRESOURCE m;
    ID3D11Texture2D_GetDesc(bb, &d); d.Usage = D3D11_USAGE_STAGING; d.BindFlags = 0; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; d.MiscFlags = 0;
    if (!dev || FAILED(ID3D11Device_CreateTexture2D(dev, &d, NULL, &st))) return;
    ID3D11Device_GetImmediateContext(dev, &c); ID3D11DeviceContext_CopyResource(c, (ID3D11Resource *)st, (ID3D11Resource *)bb);
    if (SUCCEEDED(ID3D11DeviceContext_Map(c, (ID3D11Resource *)st, 0, D3D11_MAP_READ, 0, &m))) { unsigned x, y, over = 0, tot = 0; float mx = 0, sum = 0; const unsigned short *q;
        for (y = 0; y < d.Height; y += 2) { q = (const unsigned short *)((const char *)m.pData + (size_t)y * m.RowPitch);
            for (x = 0; x < d.Width; x += 2) { float r = HdrHalf(q[x * 4]), g = HdrHalf(q[x * 4 + 1]), b = HdrHalf(q[x * 4 + 2]), v = r > g ? (r > b ? r : b) : (g > b ? g : b); if (v > mx) mx = v; if (v > white * 1.02f) over++; sum += v; tot++; } }
        q = (const unsigned short *)((const char *)m.pData + (size_t)(d.Height / 2) * m.RowPitch) + (d.Width / 2) * 4;
        LOG("hdr check: %ux%u middle %.2f %.2f %.2f, brightest %.2f (white %.2f), mean %.2f, above white %.2f%%", d.Width, d.Height, HdrHalf(q[0]), HdrHalf(q[1]), HdrHalf(q[2]), mx, white, sum / (tot ? tot : 1), 100.0 * over / (tot ? tot : 1));
        {   const char *pth = getenv("RR_HDRCHECK"); static int nf;   /* (RR_HDRCHECK=<folder>: the output saved too, hdrNN.bmp - values / white, clipped, sRGB) */
            if (pth && pth[0] && pth[1]) { char fn[300]; FILE *f; _snprintf(fn, sizeof fn, "%s\\hdr%02d.bmp", pth, nf++ % 40); fn[sizeof fn - 1] = 0; f = fopen(fn, "wb");
                if (f) { BITMAPFILEHEADER bf; BITMAPINFOHEADER bi; unsigned char *row = (unsigned char *)malloc(d.Width * 4); int yy; memset(&bf, 0, sizeof bf); memset(&bi, 0, sizeof bi);
                    bf.bfType = 0x4d42; bf.bfOffBits = sizeof bf + sizeof bi; bf.bfSize = bf.bfOffBits + d.Width * d.Height * 4; bi.biSize = sizeof bi; bi.biWidth = d.Width; bi.biHeight = -(int)d.Height; bi.biPlanes = 1; bi.biBitCount = 32;
                    fwrite(&bf, sizeof bf, 1, f); fwrite(&bi, sizeof bi, 1, f);
                    for (yy = 0; row && yy < (int)d.Height; yy++) { q = (const unsigned short *)((const char *)m.pData + (size_t)yy * m.RowPitch);
                        for (x = 0; x < d.Width; x++) { int ch; for (ch = 0; ch < 3; ch++) { float v = HdrHalf(q[x * 4 + ch]) / white; v = v < 0 ? 0 : v > 1 ? 1 : v; v = v <= 0.0031308f ? v * 12.92f : 1.055f * (float)pow(v, 1 / 2.4) - 0.055f; row[x * 4 + 2 - ch] = (unsigned char)(v * 255 + 0.5f); } row[x * 4 + 3] = 255; }
                        fwrite(row, 4, d.Width, f); }
                    free(row); fclose(f); } } }
        ID3D11DeviceContext_Unmap(c, (ID3D11Resource *)st, 0); }
    ID3D11DeviceContext_Release(c); ID3D11Texture2D_Release(st); }

/* SDL_RenderPresent for every frame of the game */
static void HdrPresent(void)
{   float peak, white; ID3D11Texture2D *bb = NULL; SDL_PropertiesID wp;
    if (!g_hdrOn || !g_hdrF || !g_hdrSc || SDL_GetRenderTarget(g_ren) != g_hdrF) { SDL_RenderPresent(g_ren); if (g_hdrOn) HdrMake(); return; }
    wp = SDL_GetWindowProperties(g_win);
    white = SDL_GetFloatProperty(wp, SDL_PROP_WINDOW_SDR_WHITE_LEVEL_FLOAT, 1.0f); peak = SDL_GetFloatProperty(wp, SDL_PROP_WINDOW_HDR_HEADROOM_FLOAT, 1.0f);
    if (white < 1.0f) white = 1.0f; if (peak > g_hdrPeak) peak = g_hdrPeak;
    SDL_FlushRenderer(g_ren);
    if (SUCCEEDED(IDXGISwapChain3_GetBuffer(g_hdrSc, 0, &k_hdrIidTex2D, (void **)&bb)) && bb) { static int told;
        HdrPass(g_hdrF, g_hdrHaveP && peak > 1.01f ? g_hdrP : NULL, bb, peak, white); ID3D11Texture2D_Release(bb);
        {   /* (test switch RR_HDRCHECK=1: every 120th frame's output read back - its middle pixel, its brightest value and how much of it is above SDR white) */
            static int on = -1, n; if (on < 0) on = getenv("RR_HDRCHECK") != NULL;
            if (on && ++n % 60 == 30) HdrCheck(bb, white); }
        if (!told) { told = 1; LOG("hdr: showing - SDR white %.2f (x 80 nits), highlights up to %.2f x white", white, peak); } }
    IDXGISwapChain3_Present(g_hdrSc, g_vid.vsync ? 1 : 0, 0);
    g_hdrHaveP = 0; HdrMake(); }
