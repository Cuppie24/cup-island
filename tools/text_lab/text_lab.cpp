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

struct Variant { const char* name; DWRITE_RENDERING_MODE1 mode; float gamma; float contrast; float gray; DWRITE_GRID_FIT_MODE grid; bool cleartype; };
struct Sample { const wchar_t* family; float size; int weight; float r, g, b, a; const wchar_t* text; };

int main()
{
    CHECK(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    ID2D1Factory* d2d = nullptr; CHECK(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d));
    IDWriteFactory3* dw = nullptr; CHECK(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory3), reinterpret_cast<IUnknown**>(&dw)));
    IWICImagingFactory* wic = nullptr; CHECK(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));

    IDWriteRenderingParams* defaults = nullptr; CHECK(dw->CreateRenderingParams(&defaults));
    IDWriteRenderingParams1* d1 = nullptr; defaults->QueryInterface(&d1);
    float g = defaults->GetGamma();
    printf("system gamma %.2f contrast %.2f gray %.2f cleartype %.2f mode %d\n", g, defaults->GetEnhancedContrast(), d1 ? d1->GetGrayscaleEnhancedContrast() : -1.0f,
           defaults->GetClearTypeLevel(), (int)defaults->GetRenderingMode());
    float sysGray = d1 ? d1->GetGrayscaleEnhancedContrast() : 1.0f;
    BOOL has = FALSE; UINT32 idx;
    IDWriteFontCollection* fonts = nullptr; dw->GetSystemFontCollection(&fonts);
    fonts->FindFamilyName(L"Segoe UI Variable Text", &idx, &has); printf("Segoe UI Variable: %d\n", has);
    const wchar_t* text = has ? L"Segoe UI Variable Text" : L"Segoe UI";
    const wchar_t* smallCut = has ? L"Segoe UI Variable Small" : L"Segoe UI";

    std::vector<Variant> variants = {
        { "A_app_now_symmetric_c1.5", DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC, g, 1, 1.5f, DWRITE_GRID_FIT_MODE_DEFAULT, false },
        { "B_symmetric_csys", DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC, g, 1, sysGray, DWRITE_GRID_FIT_MODE_DEFAULT, false },
        { "C_symmetric_c0", DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC, g, 1, 0.0f, DWRITE_GRID_FIT_MODE_DEFAULT, false },
        { "D_symmetric_nogrid_c1", DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC, g, 1, 1.0f, DWRITE_GRID_FIT_MODE_DISABLED, false },
        { "E_natural_c1", DWRITE_RENDERING_MODE1_NATURAL, g, 1, 1.0f, DWRITE_GRID_FIT_MODE_DEFAULT, false },
        { "F_outline", DWRITE_RENDERING_MODE1_OUTLINE, g, 0, 0.0f, DWRITE_GRID_FIT_MODE_DEFAULT, false },
        { "G_downsampled_c1", DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC_DOWNSAMPLED, g, 1, 1.0f, DWRITE_GRID_FIT_MODE_DEFAULT, false },
        { "H_default_grayscale", DWRITE_RENDERING_MODE1_DEFAULT, g, 1, sysGray, DWRITE_GRID_FIT_MODE_DEFAULT, false },
        { "R_cleartype_native", DWRITE_RENDERING_MODE1_NATURAL, g, 1, sysGray, DWRITE_GRID_FIT_MODE_DEFAULT, true },
    };
    // The window's text at 100%: title 18*0.85 bold, body 16*0.85 semibold, caption 15*0.85 / 14*0.85 semibold, grey.
    std::vector<Sample> samples = {
        { text, 15.3f, 700, 20 / 255.f, 20 / 255.f, 28 / 255.f, 1.0f, L"Reset statistics?" },
        { smallCut, 11.9f, 700, 20 / 255.f, 20 / 255.f, 28 / 255.f, 0.58f, L"Every day before today is cleared: records and days (11.9 Small)" },
        { text, 12.75f, 600, 20 / 255.f, 20 / 255.f, 28 / 255.f, 0.58f, L"Every day before today is cleared: records and days (12.75)" },
        { text, 13.6f, 600, 20 / 255.f, 20 / 255.f, 28 / 255.f, 0.9f, L"Cancel   Task 1   Update and restart (13.6)" },
        { text, 12.0f, 400, 20 / 255.f, 20 / 255.f, 28 / 255.f, 0.58f, L"Every day before today is cleared: records (12 regular)" },
        { text, 14.0f, 400, 20 / 255.f, 20 / 255.f, 28 / 255.f, 0.9f, L"Cancel   Task 1   Update and restart (14 regular)" },
    };
    const UINT W = 520, H = 30 * (UINT)samples.size() + 10;
    for (const Variant& v : variants) {
        IWICBitmap* bmp = nullptr; CHECK(wic->CreateBitmap(W, H, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp));
        ID2D1RenderTarget* rt = nullptr;
        auto props = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        CHECK(d2d->CreateWicBitmapRenderTarget(bmp, props, &rt));
        IDWriteRenderingParams3* params = nullptr;
        CHECK(dw->CreateCustomRenderingParams(v.gamma, v.contrast, v.gray, v.cleartype ? 1.0f : 0.0f, v.cleartype ? DWRITE_PIXEL_GEOMETRY_RGB : DWRITE_PIXEL_GEOMETRY_FLAT,
                                              v.mode, v.grid, &params));
        rt->BeginDraw();
        rt->Clear(D2D1::ColorF(227 / 255.f, 227 / 255.f, 232 / 255.f, 1.0f)); // the dialog's panel, opaque
        rt->SetTextAntialiasMode(v.cleartype ? D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE : D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        rt->SetTextRenderingParams(params);
        float y = 6;
        for (const Sample& s : samples) {
            IDWriteTextFormat* f = nullptr;
            CHECK(dw->CreateTextFormat(s.family, nullptr, (DWRITE_FONT_WEIGHT)s.weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, s.size, L"en-us", &f));
            ID2D1SolidColorBrush* b = nullptr; rt->CreateSolidColorBrush(D2D1::ColorF(s.r, s.g, s.b, s.a), &b);
            rt->DrawText(s.text, (UINT32)wcslen(s.text), f, D2D1::RectF(8, y, (float)W, y + 30), b);
            y += 30;
            release(b); release(f);
        }
        CHECK(rt->EndDraw());
        std::string name = std::string("lab_") + v.name + ".png";
        std::wstring wname(name.begin(), name.end());
        IWICStream* st = nullptr; wic->CreateStream(&st); CHECK(st->InitializeFromFilename(wname.c_str(), GENERIC_WRITE));
        IWICBitmapEncoder* enc = nullptr; wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc); enc->Initialize(st, WICBitmapEncoderNoCache);
        IWICBitmapFrameEncode* fr = nullptr; enc->CreateNewFrame(&fr, nullptr); fr->Initialize(nullptr);
        fr->WriteSource(bmp, nullptr); fr->Commit(); enc->Commit();
        release(fr); release(enc); release(st); release(params); release(rt); release(bmp);
        printf("wrote %s\n", name.c_str());
    }
    // As the app draws: a D3D device (WARP here), a D2D device context, a transparent premultiplied target,
    // grayscale text; the result composited over the panel colour afterwards (like DirectComposition).
    ID3D11Device* d3d = nullptr;
    CHECK(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr));
    IDXGIDevice* dxgi = nullptr; CHECK(d3d->QueryInterface(&dxgi));
    ID2D1Factory1* f1 = nullptr; CHECK(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &f1));
    ID2D1Device* dev = nullptr; CHECK(f1->CreateDevice(dxgi, &dev));
    for (int axisPass = 0; axisPass < 2; ++axisPass)
    for (const Variant& v : variants) {
        if (v.cleartype) continue;
        ID2D1DeviceContext* dc = nullptr; CHECK(dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc));
        auto pf = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        ID2D1Bitmap1* target = nullptr; CHECK(dc->CreateBitmap(D2D1::SizeU(W, H), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, pf), &target));
        ID2D1Bitmap1* cpu = nullptr; CHECK(dc->CreateBitmap(D2D1::SizeU(W, H), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, pf), &cpu));
        dc->SetTarget(target);
        IDWriteRenderingParams3* params = nullptr;
        CHECK(dw->CreateCustomRenderingParams(v.gamma, v.contrast, v.gray, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT, v.mode, v.grid, &params));
        dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        dc->SetTextRenderingParams(params);
        float y = 6;
        for (const Sample& s : samples) {
            IDWriteTextFormat* f = nullptr;
            CHECK(dw->CreateTextFormat(s.family, nullptr, (DWRITE_FONT_WEIGHT)s.weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, s.size, L"en-us", &f));
            if (axisPass) { // as the app: the exact weight on the weight axis
                IDWriteTextFormat3* f3 = nullptr;
                if (SUCCEEDED(f->QueryInterface(&f3))) { DWRITE_FONT_AXIS_VALUE a{ DWRITE_FONT_AXIS_TAG_WEIGHT, (float)s.weight }; f3->SetFontAxisValues(&a, 1); release(f3); }
            }
            ID2D1SolidColorBrush* b = nullptr; dc->CreateSolidColorBrush(D2D1::ColorF(s.r, s.g, s.b, s.a), &b);
            dc->DrawText(s.text, (UINT32)wcslen(s.text), f, D2D1::RectF(8, y, (float)W, y + 30), b);
            y += 30;
            release(b); release(f);
        }
        CHECK(dc->EndDraw());
        D2D1_POINT_2U origin{ 0, 0 }; D2D1_RECT_U all{ 0, 0, W, H };
        CHECK(cpu->CopyFromBitmap(&origin, target, &all));
        D2D1_MAPPED_RECT m{}; CHECK(cpu->Map(D2D1_MAP_OPTIONS_READ, &m));
        IWICBitmap* bmp = nullptr; CHECK(wic->CreateBitmapFromMemory(W, H, GUID_WICPixelFormat32bppPBGRA, m.pitch, m.pitch * H, m.bits, &bmp));
        cpu->Unmap();
        std::string name = std::string(axisPass ? "labX_" : "labT_") + v.name + ".png";
        std::wstring wname(name.begin(), name.end());
        IWICStream* st = nullptr; wic->CreateStream(&st); CHECK(st->InitializeFromFilename(wname.c_str(), GENERIC_WRITE));
        IWICBitmapEncoder* enc = nullptr; wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc); enc->Initialize(st, WICBitmapEncoderNoCache);
        IWICBitmapFrameEncode* fr = nullptr; enc->CreateNewFrame(&fr, nullptr); fr->Initialize(nullptr);
        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppPBGRA; fr->SetPixelFormat(&fmt);
        fr->WriteSource(bmp, nullptr); fr->Commit(); enc->Commit();
        release(fr); release(enc); release(st); release(bmp); release(params); release(cpu); release(target); release(dc);
        printf("wrote %s\n", name.c_str());
    }
    return 0;
}
