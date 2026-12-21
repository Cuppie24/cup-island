#pragma once

#include "platform/win.h"
#include <d2d1_1.h>
#include <windows.graphics.interop.h>
#include <winrt/Windows.Graphics.h>
#include <utility>

namespace cup::platform {

// How Composition takes a Direct2D geometry: an object that hands it over.
struct GeometrySource : winrt::implements<GeometrySource, winrt::Windows::Graphics::IGeometrySource2D,
                                          ABI::Windows::Graphics::IGeometrySource2DInterop> {
    explicit GeometrySource(winrt::com_ptr<ID2D1Geometry> geometry) : geometry_(std::move(geometry)) {}
    HRESULT __stdcall GetGeometry(ID2D1Geometry** value) noexcept override
    {
        geometry_.copy_to(value);
        return S_OK;
    }
    HRESULT __stdcall TryGetGeometryUsingFactory(ID2D1Factory*, ID2D1Geometry** value) noexcept override
    {
        *value = nullptr;
        return E_NOTIMPL;
    }

private:
    winrt::com_ptr<ID2D1Geometry> geometry_;
};

} // namespace cup::platform
