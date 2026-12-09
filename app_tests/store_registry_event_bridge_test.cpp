#define WIN32_LEAN_AND_MEAN

#include <windows.h>

#include <cstdio>
#include <string>

#include "../src/store_registry_event_bridge.h"

namespace {

bool Fail(const char* message) {
    std::fprintf(stderr, "FAIL: %s\n", message);
    return false;
}

}  // namespace

int main() {
    const wchar_t* subscriptionPath =
        L"Software\\Microsoft\\Windows\\CurrentVersion\\CloudStore\\Store";

    store_registry_event_bridge::Subscription subscription;
    if (!subscription.Start(subscriptionPath)) {
        return Fail("could not start the WMI registry event subscription for CloudStore") ? 0 : 1;
    }
    subscription.Stop();

    std::puts("PASS: Store WMI bridge subscribes to the production CloudStore root.");
    return 0;
}
