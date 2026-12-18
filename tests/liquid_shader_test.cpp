// Exercise the same compiler as the renderer, without a GPU or screen capture.
#include "../src/platform/liquid_shader.h"
#include <d3dcompiler.h>
#include <cstdio>

int main()
{
    using cup::platform::kLiquidShader;
    constexpr struct { const char* entry; const char* target; } shaders[] = {
        {"vs", "vs_5_0"}, {"ps", "ps_5_0"}, {"blurps", "ps_5_0"}
    };
    for (const auto& shader : shaders) {
        ID3DBlob *code = nullptr, *errors = nullptr;
        auto hr = D3DCompile(kLiquidShader, sizeof(kLiquidShader) - 1, nullptr, nullptr, nullptr, shader.entry,
                             shader.target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
        if (errors) {
            std::fwrite(errors->GetBufferPointer(), 1, errors->GetBufferSize(), stderr);
            errors->Release();
        }
        if (code) code->Release();
        if (FAILED(hr)) return 1;
    }
}
