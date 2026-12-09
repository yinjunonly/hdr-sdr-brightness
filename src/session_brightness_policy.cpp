#include "session_brightness_policy.h"

#include <algorithm>

namespace session_brightness_policy {

Decision Evaluate(const StoredSettings& settings, bool night, bool hasCurrentBrightness,
                  int currentBrightness) {
    Decision decision = {};
    if (!settings.startupEnabled || !settings.initialized) return decision;
    if ((night && !settings.hasNight) || (!night && !settings.hasDay)) return decision;

    decision.targetBrightness = std::max(
        0, std::min(100, night ? settings.nightBrightness : settings.dayBrightness));
    decision.shouldApply =
        !hasCurrentBrightness || currentBrightness != decision.targetBrightness;
    return decision;
}

}  // namespace session_brightness_policy
