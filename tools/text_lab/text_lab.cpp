// Renders sample text with several DirectWrite settings into PNGs (research only).
#include <windows.h>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dxgi.h>
#include <dwrite_3.h>
#include <wincodec.h>
#include <cmath>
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
    ID3D11Device* d3d = nullptr;
    CHECK(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr));
    IDXGIDevice* dxgi = nullptr; CHECK(d3d->QueryInterface(&dxgi));
    ID2D1Factory1* f1 = nullptr; CHECK(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &f1));
    ID2D1Device* dev = nullptr; CHECK(f1->CreateDevice(dxgi, &dev));

    IDWriteFontCollection* fonts = nullptr; dw->GetSystemFontCollection(&fonts);
    BOOL has = FALSE; UINT32 idx = 0;
    fonts->FindFamilyName(L"Segoe Fluent Icons", &idx, &has); printf("Segoe Fluent Icons: %d\n", has);
    if (!has) { fonts->FindFamilyName(L"Segoe MDL2 Assets", &idx, &has); printf("Segoe MDL2 Assets: %d\n", has); }
    if (!has) return 1;
    IDWriteFontFamily* family = nullptr; CHECK(fonts->GetFontFamily(idx, &family));
    IDWriteFont* font = nullptr; CHECK(family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font));
    IDWriteFontFace* face = nullptr; CHECK(font->CreateFontFace(&face));
    DWRITE_FONT_METRICS fm{}; face->GetMetrics(&fm);

    const UINT32 codes[] = { 0xE9D5, 0xE9D2, 0xE710, 0xE74D, 0xE76C, 0xE712, 0xE72C, 0xE896, 0xE9E9, 0xE790, 0xE8C8, 0xE90C, 0xE739 };
    const int N = sizeof(codes) / sizeof(codes[0]);
    UINT16 glyphs[32]; CHECK(face->GetGlyphIndices(codes, N, glyphs));
    const float sizes[] = { 15.3f, 16.0f, 20.0f };
    // 0 as the font; 1 the app now: four more copies e to each side; 2 its outline filled and stroked 2e; 3 the text plus that stroke;
    // 4 as 2, stroked e (half as heavy).
    const int methods = 5;
    const UINT cell = 30, W = cell * N + 10, H = cell * methods * 3 + 10;
    struct Theme { const char* name; float bg[3]; float ink; };
    for (Theme th : { Theme{ "light", { 243, 243, 246 }, 0.1f }, Theme{ "dark", { 30, 32, 42 }, 1.0f } }) {
        ID2D1DeviceContext* dc = nullptr; CHECK(dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc));
        auto pf = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        ID2D1Bitmap1* target = nullptr; CHECK(dc->CreateBitmap(D2D1::SizeU(W, H), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, pf), &target));
        ID2D1Bitmap1* cpu = nullptr; CHECK(dc->CreateBitmap(D2D1::SizeU(W, H), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, pf), &cpu));
        IDWriteRenderingParams3* params = nullptr;
        CHECK(dw->CreateCustomRenderingParams(defaults->GetGamma(), defaults->GetEnhancedContrast(), 0.5f, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE1_NATURAL_SYMMETRIC, DWRITE_GRID_FIT_MODE_DEFAULT, &params));
        dc->SetTarget(target);
        dc->BeginDraw();
        dc->Clear(D2D1::ColorF(0, 0, 0, 0));
        dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        dc->SetTextRenderingParams(params);
        ID2D1SolidColorBrush* b = nullptr; dc->CreateSolidColorBrush(D2D1::ColorF(th.ink, th.ink, th.ink, 1.0f), &b);
        int row = 0;
        for (float size : sizes) for (int m = 0; m < methods; ++m, ++row) for (int i = 0; i < N; ++i) {
            float e = 0.02f * size;
            // Centred in its cell on whole pixels, as the app places an icon (decision 211).
            float x = std::round(5 + i * cell + (cell - size) / 2), top = std::round(5 + row * cell + (cell - size) / 2);
            float baseline = top + size * fm.ascent / (fm.ascent + fm.descent);
            if (size == 16.0f || size == 20.0f) baseline = std::round(baseline);
            DWRITE_GLYPH_RUN run{}; run.fontFace = face; run.fontEmSize = size; run.glyphCount = 1; run.glyphIndices = &glyphs[i];
            D2D1_POINT_2F at = D2D1::Point2F(x, baseline);
            if (m == 0 || m == 1 || m == 3) dc->DrawGlyphRun(at, &run, b);
            if (m == 1)
                for (D2D1_POINT_2F d : { D2D1::Point2F(-e, 0), D2D1::Point2F(e, 0), D2D1::Point2F(0, -e), D2D1::Point2F(0, e) })
                    dc->DrawGlyphRun(D2D1::Point2F(at.x + d.x, at.y + d.y), &run, b);
            if (m >= 2) {
                ID2D1PathGeometry* path = nullptr; CHECK(f1->CreatePathGeometry(&path));
                ID2D1GeometrySink* sink = nullptr; CHECK(path->Open(&sink));
                CHECK(face->GetGlyphRunOutline(size, &glyphs[i], nullptr, nullptr, 1, FALSE, FALSE, sink));
                sink->Close();
                dc->SetTransform(D2D1::Matrix3x2F::Translation(at.x, at.y));
                if (m != 3) dc->FillGeometry(path, b);
                dc->DrawGeometry(path, b, m == 4 ? e : 2 * e);
                dc->SetTransform(D2D1::Matrix3x2F::Identity());
                release(sink); release(path);
            }
        }
        CHECK(dc->EndDraw());
        D2D1_POINT_2U origin{ 0, 0 }; D2D1_RECT_U all{ 0, 0, W, H };
        CHECK(cpu->CopyFromBitmap(&origin, target, &all));
        D2D1_MAPPED_RECT mp{}; CHECK(cpu->Map(D2D1_MAP_OPTIONS_READ, &mp));
        std::vector<BYTE> out(W * H * 4);
        for (UINT yy = 0; yy < H; ++yy) for (UINT xx = 0; xx < W; ++xx) {
            const BYTE* p = mp.bits + yy * mp.pitch + xx * 4;
            float a = p[3] / 255.0f;
            for (int c = 0; c < 3; ++c) out[(yy * W + xx) * 4 + c] = (BYTE)(th.ink * 255 * a + th.bg[2 - c] * (1 - a) + 0.5f);
            out[(yy * W + xx) * 4 + 3] = 255;
        }
        cpu->Unmap();
        save(wic, std::string("lab_icons_") + th.name + ".png", W, H, out);
        release(b); release(params); release(cpu); release(target); release(dc);
    }
    return 0;
}
