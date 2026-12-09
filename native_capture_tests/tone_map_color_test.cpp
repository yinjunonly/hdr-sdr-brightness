#include "tone_map.h"
#include "native_common.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {
struct Color { BYTE r, g, b; };
const Color colors[] = {{0,0,0},{32,32,32},{64,64,64},{128,128,128},
    {192,192,192},{224,224,224},{255,255,255},{255,0,0},{0,255,0},
    {0,0,255},{255,255,0},{64,128,224},{255,255,255},{0,0,0},
    {255,255,255},{0,0,0}};
float Decode(BYTE value) {
    float v = value / 255.0f;
    return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
}
USHORT ToHalf(float value) {
    if (value == 0) return 0;
    int exponent;
    float fraction = std::frexp(value, &exponent);
    int halfExponent = exponent + 14;
    if (halfExponent <= 0) return static_cast<USHORT>(std::ldexp(value, 24) + 0.5f);
    unsigned mantissa = static_cast<unsigned>((fraction * 2 - 1) * 1024 + 0.5f);
    return static_cast<USHORT>((halfExponent << 10) + mantissa);
}
int Run(ID3D11Device* device, ID3D11DeviceContext* context, DXGI_FORMAT format, float white) {
    std::vector<BYTE> input;
    for (Color color : colors) {
        if (format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
            USHORT pixel[] = {ToHalf(Decode(color.r)*white),ToHalf(Decode(color.g)*white),
                              ToHalf(Decode(color.b)*white),ToHalf(1)};
            const BYTE* bytes = reinterpret_cast<const BYTE*>(pixel);
            input.insert(input.end(),bytes,bytes+sizeof(pixel));
        } else {
            input.insert(input.end(),{color.b,color.g,color.r,255});
        }
    }
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = sizeof(colors)/sizeof(colors[0]); desc.Height = 1;
    desc.MipLevels = desc.ArraySize = 1; desc.Format = format;
    desc.SampleDesc.Count = 1; desc.Usage = D3D11_USAGE_DEFAULT;
    D3D11_SUBRESOURCE_DATA data{}; data.pSysMem=input.data();
    data.SysMemPitch = static_cast<UINT>(input.size());
    native_capture::ComPtr<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&desc,&data,texture.Put()))) return 1000;
    auto result = native_capture::ReadbackAndToneMap(device,context,texture.Get(),white,false);
    if (result.width != desc.Width || result.height != 1 || result.bgra.size() != desc.Width*4) return 1000;
    int failures = 0;
    for (UINT i=0;i<desc.Width;++i) {
        const BYTE* actual=result.bgra.data()+i*4;
        Color expected=colors[i];
        if (format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
            // One encoded SDR gain preserves arbitrary AA/color relationships;
            // absolute midtone values intentionally change with this policy.
            constexpr float gain=.9063317533f;
            expected={static_cast<BYTE>(expected.r*gain+.5f),
                      static_cast<BYTE>(expected.g*gain+.5f),
                      static_cast<BYTE>(expected.b*gain+.5f)};
        }
        std::printf("%u,%.2f,%u,%u,%u,%u,%u,%u,%u\n",static_cast<UINT>(format),white,i,
            colors[i].r,colors[i].g,colors[i].b,actual[2],actual[1],actual[0]);
        int tolerance=format==DXGI_FORMAT_R16G16B16A16_FLOAT ? 1 : 0;
        if (format==DXGI_FORMAT_R16G16B16A16_FLOAT && expected.r==expected.g && expected.g==expected.b && expected.r>=219) tolerance=2;
        if (std::abs(int(actual[2])-expected.r)>tolerance || std::abs(int(actual[1])-expected.g)>tolerance ||
            std::abs(int(actual[0])-expected.b)>tolerance || actual[3]!=255) ++failures;
    }
    static std::vector<BYTE> baseline;
    if (format==DXGI_FORMAT_R16G16B16A16_FLOAT) {
        if (white==1.0f) baseline=result.bgra;
        else for (size_t i=0;i<result.bgra.size();++i)
            if (std::abs(int(result.bgra[i])-int(baseline[i]))>1) ++failures;
    }
    return failures;
}
int ReportHdrRamp(ID3D11Device* device, ID3D11DeviceContext* context, float white) {
    const float levels[] = {0.55f,0.599f,0.60f,0.601f,1.0f,1.5f,2.0f,4.0f,8.0f};
    std::vector<USHORT> input;
    for (float level : levels) {
        USHORT value=ToHalf(white*level);
        input.insert(input.end(),{value,value,value,ToHalf(1)});
    }
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=sizeof(levels)/sizeof(levels[0]); desc.Height=1;
    desc.MipLevels=desc.ArraySize=1; desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
    desc.SampleDesc.Count=1; desc.Usage=D3D11_USAGE_DEFAULT;
    D3D11_SUBRESOURCE_DATA data{}; data.pSysMem=input.data();
    data.SysMemPitch=static_cast<UINT>(input.size()*sizeof(USHORT));
    native_capture::ComPtr<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&desc,&data,texture.Put()))) return 1000;
    auto result=native_capture::ReadbackAndToneMap(device,context,texture.Get(),white,false);
    if (result.bgra.size()!=desc.Width*4) return 1000;
    const int expected[] = {178,184,184,184,231,241,245,250,253};
    int failures=0;
    for (UINT i=0;i<desc.Width;++i) {
        std::fprintf(stderr,"HDR_RAMP,white=%.2f,relative=%.2f,raw=%.3f,output=%u\n",
            white,levels[i],white*levels[i],result.bgra[i*4]);
        if (std::abs(int(result.bgra[i*4])-expected[i])>2) ++failures;
        if (i && result.bgra[i*4]<result.bgra[(i-1)*4]) ++failures;
        if (i && levels[i]-levels[i-1]>0.1f && result.bgra[i*4]==result.bgra[(i-1)*4]) ++failures;
        if (i==3 && std::abs(int(result.bgra[i*4])-int(result.bgra[(i-2)*4]))>1) ++failures;
    }
    if (int(result.bgra[8*4])-int(result.bgra[4*4])<20) ++failures;
    static std::vector<BYTE> baseline;
    if (white==1.0f) baseline=result.bgra;
    else for (size_t i=0;i<result.bgra.size();++i)
        if (std::abs(int(result.bgra[i])-int(baseline[i]))>1) ++failures;
    return failures;
}
}
int main() {
    native_capture::ComPtr<ID3D11Device> device;
    native_capture::ComPtr<ID3D11DeviceContext> context;
    if (FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,
        D3D11_SDK_VERSION,device.Put(),nullptr,context.Put()))) return 2;
    std::puts("format,sdrWhite,pixel,inputR,inputG,inputB,outputR,outputG,outputB");
    int failures=0;
    for (float white : {1.0f,2.5f,3.5f,6.0f}) {
        failures += Run(device.Get(),context.Get(),DXGI_FORMAT_R16G16B16A16_FLOAT,white);
        failures += Run(device.Get(),context.Get(),DXGI_FORMAT_B8G8R8A8_UNORM,white);
        failures += Run(device.Get(),context.Get(),DXGI_FORMAT_B8G8R8A8_UNORM_SRGB,white);
        failures += ReportHdrRamp(device.Get(),context.Get(),white);
    }
    if (failures) { std::fprintf(stderr,"FAIL: %d HDR-first color, highlight, continuity or cross-white checks failed.\n",failures); return 1; }
    std::puts("PASS: HDR-first mapping preserves SDR encoded relationships, highlight levels, encoded SDR bytes and pixel edges.");
    return 0;
}
