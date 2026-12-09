#include "capture_pipeline.h"
#include "native_capture_backend.h"
#include "tone_map.h"
#include "bmp_output.h"
#include "clipboard_output.h"
#include "capture_bitmap.h"
#include "selection_overlay.h"
#include <cstdio>
namespace {
class FakeItem final : public ABI::Windows::Graphics::Capture::IGraphicsCaptureItem {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID,void**) override{return E_NOINTERFACE;}
    ULONG STDMETHODCALLTYPE AddRef() override{return 2;}
    ULONG STDMETHODCALLTYPE Release() override{return 1;}
    HRESULT STDMETHODCALLTYPE GetIids(ULONG*,IID**) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE get_DisplayName(HSTRING*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE get_Size(ABI::Windows::Graphics::SizeInt32*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE add_Closed(ABI::Windows::Foundation::ITypedEventHandler<ABI::Windows::Graphics::Capture::GraphicsCaptureItem*,IInspectable*>*,EventRegistrationToken*) override{return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE remove_Closed(EventRegistrationToken) override{return E_NOTIMPL;}
} fakeItem;
int failures=0, saves=0, captures=0, resolutions=0, initializations=0;
bool disappear=false;
std::wstring initialized;
float mappedWhite=0;
RECT selectedBounds{};
void Check(bool value, const char* label) { if (!value) { ++failures; std::fprintf(stderr,"FAIL %s\n",label); } }
}
namespace native_capture {
bool ResolveMonitorTarget(const std::wstring& name, MonitorTarget* target) {
    ++resolutions;
    if (name==L"missing" || (disappear && resolutions>1)) return false;
    target->deviceName=name.empty()?L"sdr":name;
    target->monitor=reinterpret_cast<HMONITOR>(target->deviceName==L"hdr"?1:2);
    target->bounds=target->deviceName==L"hdr"?RECT{0,0,3440,1440}:RECT{-1920,-200,0,880};
    target->hdr=target->deviceName==L"hdr";
    target->sdrWhite=target->hdr?3.5f:1.f;
    return true;
}
bool SameMonitorTarget(const MonitorTarget& a,const MonitorTarget& b) {return a.deviceName==b.deviceName;}
bool InitializeMonitorRuntime(const MonitorTarget& target,bool,NativeCaptureRuntime* runtime) {
    ++initializations; initialized=target.deviceName; runtime->target=target; runtime->item.CopyFrom(&fakeItem); return true;
}
bool CaptureFrame(NativeCaptureRuntime*,bool,NativeCapturedFrame*) {++captures;return true;}
ToneMappedBitmap ReadbackAndToneMap(ID3D11Device*,ID3D11DeviceContext*,ID3D11Texture2D*,float white,bool,ReadbackRegion) {
    mappedWhite=white;ToneMappedBitmap bitmap;bitmap.width=bitmap.height=1;bitmap.bgra={3,2,1,255};return bitmap;
}
void PixelStats::Print(UINT) const {}
bool SaveTopDownBmp(const std::wstring&,UINT,UINT,const std::vector<BYTE>&) {++saves;return true;}
bool CopyBgraToClipboard(UINT,UINT,const std::vector<BYTE>&) {return true;}
bool SelectMonitorRegion(const RECT& bounds,UINT,UINT,const BYTE*,RECT* region) {selectedBounds=bounds;*region={0,0,1,1};return true;}
ToneMappedBitmap CropToneMappedBitmap(const ToneMappedBitmap& bitmap,const RECT&) {ToneMappedBitmap result;result.width=bitmap.width;result.height=bitmap.height;result.bgra=bitmap.bgra;return result;}
}
int main() {
    using namespace native_capture;
    CaptureRequest request;request.targetDeviceName=L"sdr";request.sdrWhite=9;
    NativeCaptureRuntime runtime;
    Check(RunCaptureRequest(request,&runtime)==0,"SDR request succeeds");
    Check(initialized==L"sdr"&&mappedWhite==1,"SDR uses locked target and its white, not caller HDR white");
    Check(initializations==1,"initial request initializes exactly once");
    Check(RunCaptureRequest(request,&runtime)==0&&initializations==1,"same-screen second request reuses warm runtime");
    request.sdrWhiteOverride=true;
    Check(RunCaptureRequest(request,&runtime)==0&&mappedWhite==9,"explicit legacy CLI white override preserved");
    request.sdrWhiteOverride=false;
    request.targetDeviceName=L"hdr";
    Check(RunCaptureRequest(request,&runtime)==0&&initialized==L"hdr"&&mappedWhite==3.5f&&initializations==2,"warm server switches to HDR target and its white");
    int before=captures, saved=saves;request.targetDeviceName=L"missing";
    Check(RunCaptureRequest(request,&runtime)==8&&captures==before&&saves==saved,"missing explicit target cannot capture or save primary");
    request.targetDeviceName=L"sdr";disappear=true;resolutions=0;saved=saves;
    Check(RunCaptureRequest(request,&runtime)==8&&saves==saved,"target disappears during capture: discard frame");
    disappear=false;resolutions=0;
    Check(RunSelectedRegionCapture(request,&runtime)==0&&selectedBounds.left==-1920&&selectedBounds.top==-200,"region overlay uses selected negative-origin screen");
    request.targetDeviceName=L"";
    Check(RunCaptureRequest(request)==0&&initialized==L"sdr","legacy request resolves cursor screen once");
    if(failures)return 1;
    std::puts("PASS: target dispatch, HDR/SDR white, persistent server switch, disappearing target and negative-origin region.");
}
