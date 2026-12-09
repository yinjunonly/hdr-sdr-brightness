#include "tone_map.h"
#include "native_common.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
using Color=std::array<int,3>;
float Decode(int value) {
    float v=value/255.0f;
    return v<=0.04045f ? v/12.92f : std::pow((v+.055f)/1.055f,2.4f);
}
USHORT ToHalf(float value) {
    if(value==0) return 0;
    int exponent=0; float fraction=std::frexp(value,&exponent);
    int e=exponent+14;
    if(e<=0) return static_cast<USHORT>(std::ldexp(value,24)+.5f);
    return static_cast<USHORT>((e<<10)+static_cast<unsigned>((fraction*2-1)*1024+.5f));
}
native_capture::ToneMappedBitmap Convert(ID3D11Device* device,ID3D11DeviceContext* context,
                                        const std::vector<std::array<float,3>>& values,float white) {
    std::vector<USHORT> data;
    for(auto v:values) data.insert(data.end(),{ToHalf(v[0]*white),ToHalf(v[1]*white),ToHalf(v[2]*white),ToHalf(1)});
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=static_cast<UINT>(values.size()); desc.Height=1;
    desc.MipLevels=desc.ArraySize=1; desc.Format=DXGI_FORMAT_R16G16B16A16_FLOAT;
    desc.SampleDesc.Count=1;
    D3D11_SUBRESOURCE_DATA initial{}; initial.pSysMem=data.data(); initial.SysMemPitch=desc.Width*8;
    native_capture::ComPtr<ID3D11Texture2D> texture;
    if(FAILED(device->CreateTexture2D(&desc,&initial,texture.Put()))) return {};
    return native_capture::ReadbackAndToneMap(device,context,texture.Get(),white,false);
}
int failures=0;
void Check(bool ok,const char* message) {
    if(!ok) { ++failures; if(failures<12) std::fprintf(stderr,"FAIL: %s\n",message); }
}
}
int main() {
    native_capture::ComPtr<ID3D11Device> device;
    native_capture::ComPtr<ID3D11DeviceContext> context;
    if(FAILED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,
        device.Put(),nullptr,context.Put()))) return 2;
    // Anonymous same-frame browser edge values plus image/color-line samples.
    std::vector<Color> colors={{255,255,255},{77,77,77},{198,255,255},{77,77,134},
        {255,196,134},{134,196,255},{226,255,255},{77,105,169},{226,168,106},
        {77,136,198},{0,0,0},{128,128,128},{192,192,192},{224,224,224},{255,0,0},{0,255,0},
        {0,0,255},{255,128,0},{64,128,224},{20,170,90},{220,200,180}};
    // Grayscale AA and independently offset channel coverage (subpixel AA),
    // including a colored foreground/background pair; no spatial filtering.
    for(int i=0;i<=16;++i) {
        int v=static_cast<int>(255+(77-255)*(i/16.0)+.5);
        colors.push_back({v,v,v});
        Color subpixel{};
        for(int c=0;c<3;++c) {
            float coverage=std::fmin(1.0f,std::fmax(0.0f,(i+c-1)/16.0f));
            subpixel[c]=static_cast<int>(255+(77-255)*coverage+.5f);
        }
        colors.push_back(subpixel);
        colors.push_back({220-i*10,200-i*6,180-i*2});
    }
    constexpr double s=.9063317533440594;
    std::vector<std::array<float,3>> linear;
    for(auto c:colors) linear.push_back({Decode(c[0]),Decode(c[1]),Decode(c[2])});
    std::vector<BYTE> baseline;
    for(float white:{1.0f,2.5f,3.5f,6.0f}) {
        auto output=Convert(device.Get(),context.Get(),linear,white);
        Check(output.width==colors.size() && output.height==1,"SDR geometry changed");
        if(output.bgra.size()!=colors.size()*4) return 2;
        int aboveBackground=0;
        double maxCoverageError=0;
        for(size_t i=0;i<colors.size();++i) {
            for(int c=0;c<3;++c) {
                int actual=output.bgra[i*4+2-c];
                int expected=static_cast<int>(colors[i][c]*s+.5);
                Check(std::abs(actual-expected)<=1,"SDR encoded relationship changed");
                if(actual>232) ++aboveBackground;
                double sourceCoverage=(255-colors[i][c])/178.0;
                double mappedCoverage=(231-actual)/161.0;
                maxCoverageError=std::fmax(maxCoverageError,std::abs(sourceCoverage-mappedCoverage));
            }
            Check(output.bgra[i*4+3]==255,"alpha changed");
            if(colors[i][0]==colors[i][1] && colors[i][1]==colors[i][2])
                Check(output.bgra[i*4]==output.bgra[i*4+1] && output.bgra[i*4]==output.bgra[i*4+2],"neutral AA became colored");
        }
        Check(aboveBackground==0,"text channel exceeds mapped white background");
        Check(maxCoverageError<.012,"foreground/background channel coverage distorted beyond quantization");
        if(baseline.empty()) baseline=output.bgra;
        else for(size_t i=0;i<baseline.size();++i)
            Check(std::abs(int(output.bgra[i])-int(baseline[i]))<=1,"SDR white setting changes text contrast");
        std::printf("SDR white=%.1f coverageMax=%.6f aboveBackground=%d\n",white,maxCoverageError,aboveBackground);
    }
    // Dense *actual FP16* neutral inputs at both C1 joins; duplicate half values
    // are allowed but byte reversals or values above the available range are not.
    for(float white:{1.0f,3.5f,6.0f}) {
        std::vector<std::array<float,3>> ramp;
        for(int i=0;i<=4000;++i) { float v=.99f+i*.00003f; ramp.push_back({v,v,v}); }
        auto output=Convert(device.Get(),context.Get(),ramp,white);
        if(output.bgra.size()!=ramp.size()*4) return 2;
        for(size_t i=1;i<ramp.size();++i) {
            int previous=output.bgra[(i-1)*4],current=output.bgra[i*4];
            Check(current>=previous,"FP16 highlight transition reverses");
            Check(current-previous<=1,"FP16 highlight join jumps");
        }
        std::vector<std::array<float,3>> hdr;
        for(float v:{1.0f,1.5f,2.0f,4.0f,8.0f}) hdr.push_back({v,v,v});
        auto highlights=Convert(device.Get(),context.Get(),hdr,white);
        const int expected[]={231,241,245,250,253};
        for(size_t i=0;i<hdr.size();++i) {
            int value=highlights.bgra[i*4];
            Check(std::abs(value-expected[i])<=1,"existing HDR highlight budget changed");
            if(i) Check(value>highlights.bgra[(i-1)*4],"HDR highlight levels collapsed");
        }
        std::vector<std::array<float,3>> hdrColors={{{4,1,.25f}},{{0,8,2}},{{.5f,.5f,2}}};
        auto colored=Convert(device.Get(),context.Get(),hdrColors,white);
        for(size_t i=0;i<hdrColors.size();++i) {
            int largest=0;
            for(int c=1;c<3;++c) if(hdrColors[i][c]>hdrColors[i][largest]) largest=c;
            int mappedMaximum=colored.bgra[i*4+2-largest];
            Check(mappedMaximum>200 && mappedMaximum<255,"colored HDR headroom clipped");
            double maxEncoded=1.055*std::pow(hdrColors[i][largest],1.0/2.4)-.055;
            for(int c=0;c<3;++c) {
                double v=hdrColors[i][c];
                double encoded=v<=.0031308 ? v*12.92 : 1.055*std::pow(v,1.0/2.4)-.055;
                double actual=colored.bgra[i*4+2-c]/double(mappedMaximum);
                Check(std::abs(actual-encoded/maxEncoded)<.012,"colored HDR encoded channel proportions changed");
            }
        }
    }
    if(failures) { std::fprintf(stderr,"FAIL: %d text/HDR checks failed\n",failures); return 1; }
    std::puts("PASS: same-frame text samples, grayscale/subpixel AA, image colors and HDR joins retain their policy.");
    return 0;
}
