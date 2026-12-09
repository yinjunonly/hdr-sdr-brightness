#pragma once

namespace session_brightness_policy {

struct StoredSettings {
    bool startupEnabled;
    bool initialized;
    bool hasDay;
    int dayBrightness;
    bool hasNight;
    int nightBrightness;
};

struct Decision {
    bool shouldApply;
    int targetBrightness;
};

Decision Evaluate(const StoredSettings& settings, bool night, bool hasCurrentBrightness,
                  int currentBrightness);

}  // namespace session_brightness_policy
