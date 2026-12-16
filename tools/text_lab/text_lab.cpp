// Renders sample text with several DirectWrite settings into PNGs (research only).
#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <cstdio>
#include <string>
#include <vector>
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

template <class T> void release(T*& p) { if (p) { p->Release(); p = nullptr; } }
#define CHECK(x) do { HRESULT hr_ = (x); if (FAILED(hr_)) { printf("FAILED 0x%08lx at %s:%d\n", (unsigned long)hr_, __FILE__, __LINE__); exit(1); } } while (0)


struct Sample { const wchar_t* family; float size; int weight; float ink; const wchar_t* text; };
struct Theme { const char* name; float bg[3]; bool darkInk; };

void save(IWICImagingFactory* wic, const std::string& name, UINT W, UINT H, std::vector<BYTE>& px)
{
    IWICBitmap* bmp = nullptr; CHECK(wic->CreateBitmapFromMemory(W, H, GUID_WICPixelFormat32bppBGRA, W * 4, W * 4 * H, px.data(), &bmp));
    std::wstring wname(name.begin(), name.end());
    IWICStream* st = nullptr; wic->CreateStream(&st); CHECK(st->InitializeFromFilename(wname.c_str(), GENERIC_WRITE));
    IWICBitmapEncoder* enc = nullptr; wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc); enc->Initialize(st, WICBitmapEncoderNoCache);
    IWICBitmapFrameEncode* fr = nullptr; enc->CreateNewFrame(&fr, nullptr); fr->Initialize(nullptr);
    WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA; fr->SetPixelFormat(&fmt);
    fr->WriteSource(bmp, nullptr); fr->Commit(); enc->Commit();
    release(fr); release(enc); release(st); release(bmp);
    printf("wrote %s\n", name.c_str());
}

int main()
{
    CHECK(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    IDWriteFactory3* dw = nullptr; CHECK(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory3), reinterpret_cast<IUnknown**>(&dw)));
    IWICImagingFactory* wic = nullptr; CHECK(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));
    IDWriteRenderingParams* defaults = nullptr; CHECK(dw->CreateRenderingParams(&defaults));
    float g = defaults->GetGamma();
    printf("system gamma %.2f contrast %.2f\n", g, defaults->GetEnhancedContrast());

    ID3D11Device* d3d = nullptr;
    CHECK(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr));
    IDXGIDevice* dxgi = nullptr; CHECK(d3d->QueryInterface(&dxgi));
    ID2D1Factory1* f1 = nullptr; CHECK(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &f1));
    ID2D1Device* dev = nullptr; CHECK(f1->CreateDevice(dxgi, &dev));

    // A window's text at 100% with islandScale 0.85, as 0.16.31 ships it.
    std::vector<Sample> samples = {
        { L"Segoe UI Variable Text", 15.3f, 700, 1.0f, L"Delete \x201CTasks\x201D? Reset statistics?" },
        { L"Segoe UI Variable Text", 13.6f, 600, 1.0f, L"Check for updates   Cancel   Delete   Add task" },
        { L"Segoe UI Variable Small", 11.9f, 600, 0.6f, L"Which version this is, and newer ones. Its 3 tasks go with it." },
        { L"Segoe UI Variable Text", 13.6f, 400, 1.0f, L"Check for updates   Cancel   Delete   Add task" },
        { L"Segoe UI Variable Small", 11.9f, 400, 0.6f, L"Which version this is, and newer ones. Its 3 tasks go with it." },
    };
    std::vector<Theme> themes = { { "light", { 243, 243, 246 }, true }, { "dark", { 30, 32, 42 }, false } };
    struct Grid { const char* name; DWRITE_GRID_FIT_MODE mode; };
    const UINT W = 470, H = 26 * (UINT)samples.size() + 8;
    for (const Theme& th : themes)
    for (float contrast : { 0.5f, 1.5f })
    for (Grid grid : { Grid{ "fit", DWRITE_GRID_FIT_MODE_DEFAULT }, Grid{ "nofit", DWRITE_GRID_FIT_MODE_DISABLED } })
    for (int masked = 0; masked < 2; ++masked) { // 1: as the app, painted white and coloured through a mask (decision 102)
        if (contrast > 1 && (grid.mode != DWRITE_GRID_FIT_MODE_DEFAULT || !masked)) continue;
        ID2D1DeviceContext* dc = nullptr; CHECK(dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc));
        auto pf = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        ID2D1Bitmap1* target = nullptr; CHECK(dc->CreateBitmap(D2D1::SizeU(W, H), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, pf), &target));
        ID2D1Bitmap1* cpu = nullptr; CHECK(dc->CreateBitmap(D2D1::SizeU(W, H), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, pf), &cpu));
        std::vector<BYTE> out(W * H * 4);
        for (UINT i = 0; i < W * H; ++i) { out[i * 4] = (BYTE)th.bg[2]; out[i * 4 + 1] = (BYTE)th.bg[1]; out[i * 4 + 2] = (BYTE)th.bg[0]; out[i * 4 + 3] = 255; }
        IDWriteRenderingParams3* params = nullptr;
        CHECK(dw->CreateCustomRenderingParams(g, defaults->GetEnhancedContrast(), contrast, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC, grid.mode, &params));
        float y = 4;
        for (const Sample& s : samples) { // one pass per line: each has its own ink
            float lum = th.darkInk ? 0.1f + (1 - s.ink) * 0.6f : s.ink; // light theme: near-black body, grey caption
            float ink = lum * 255;
            dc->SetTarget(target);
            dc->BeginDraw();
            dc->Clear(D2D1::ColorF(0, 0, 0, 0));
            dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            dc->SetTextRenderingParams(params);
            IDWriteTextFormat* f = nullptr;
            CHECK(dw->CreateTextFormat(s.family, nullptr, (DWRITE_FONT_WEIGHT)s.weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, s.size, L"en-us", &f));
            IDWriteTextFormat3* f3 = nullptr;
            if (SUCCEEDED(f->QueryInterface(&f3))) { DWRITE_FONT_AXIS_VALUE a{ DWRITE_FONT_AXIS_TAG_WEIGHT, (float)s.weight }; f3->SetFontAxisValues(&a, 1); release(f3); }
            float drawn = masked ? 1.0f : lum;
            ID2D1SolidColorBrush* b = nullptr; dc->CreateSolidColorBrush(D2D1::ColorF(drawn, drawn, drawn, 1.0f), &b);
            dc->DrawText(s.text, (UINT32)wcslen(s.text), f, D2D1::RectF(8, y, (float)W, y + 26), b);
            release(b); release(f);
            CHECK(dc->EndDraw());
            D2D1_POINT_2U origin{ 0, 0 }; D2D1_RECT_U all{ 0, 0, W, H };
            CHECK(cpu->CopyFromBitmap(&origin, target, &all));
            D2D1_MAPPED_RECT m{}; CHECK(cpu->Map(D2D1_MAP_OPTIONS_READ, &m));
            for (UINT yy = 0; yy < H; ++yy) for (UINT xx = 0; xx < W; ++xx) {
                const BYTE* p = m.bits + yy * m.pitch + xx * 4;
                float a = p[3] / 255.0f;
                if (a == 0) continue;
                for (int c = 0; c < 3; ++c) { // the compositor's blend: ink through the alpha, over the background
                    float v = ink * a + out[(yy * W + xx) * 4 + c] * (1 - a);
                    out[(yy * W + xx) * 4 + c] = (BYTE)(v + 0.5f);
                }
            }
            cpu->Unmap();
            y += 26;
        }
        char name[128]; sprintf_s(name, "lab_%s_c%.1f_%s_%s.png", th.name, contrast, grid.name, masked ? "mask" : "direct");
        save(wic, name, W, H, out);
        release(params); release(cpu); release(target); release(dc);
    }
    return 0;
}
