#include "monitor_target.h"
#include <cstdio>
namespace {
int checked=0;
BOOL CALLBACK CheckMonitor(HMONITOR monitor,HDC,LPRECT,LPARAM) {
    MONITORINFOEXW info{};info.cbSize=sizeof(info);
    native_capture::MonitorTarget target;
    if(!GetMonitorInfoW(monitor,&info)||!native_capture::ResolveMonitorTarget(info.szDevice,&target)||
       target.monitor!=monitor||!EqualRect(&target.bounds,&info.rcMonitor)) {checked=-1000;return FALSE;}
    ++checked;
    std::wprintf(L"Metadata only: %ls %ld,%ld %ldx%ld HDR=%d white=%.3f\n",info.szDevice,target.bounds.left,target.bounds.top,
        target.bounds.right-target.bounds.left,target.bounds.bottom-target.bounds.top,target.hdr,target.sdrWhite);
    return TRUE;
}
}
int main() {
    using namespace native_capture;
    MonitorTarget target;
    if(ResolveMonitorTarget(L"\\\\.\\DISPLAY_DOES_NOT_EXIST_92C7",&target)) {std::puts("FAIL: missing explicit monitor fell back");return 1;}
    MonitorTarget a,b;a.deviceName=b.deviceName=L"sdr";a.bounds=b.bounds={-1920,-200,0,880};
    if(!SameMonitorTarget(a,b))return 2;
    b.hdr=true;if(SameMonitorTarget(a,b))return 3;b=a;
    b.bounds.left=-1800;if(SameMonitorTarget(a,b))return 4;b=a;
    b.deviceName=L"hdr";if(SameMonitorTarget(a,b))return 5;b=a;
    b.sdrWhite=3.5f;if(SameMonitorTarget(a,b))return 6;
    EnumDisplayMonitors(nullptr,nullptr,CheckMonitor,0);
    if(checked<0)return 7;
    std::puts("PASS: missing target fails closed; runtime detects geometry, identity, HDR and SDR white changes.");
}
