#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <string>

namespace lunar::ui {
enum class UpdatePhase { Checking, Downloading, Verifying, Applying, Ready, Deferred, Current, Failed };
inline bool updateBusy(UpdatePhase phase) {
    return phase == UpdatePhase::Checking || phase == UpdatePhase::Downloading ||
        phase == UpdatePhase::Verifying || phase == UpdatePhase::Applying;
}
inline bool updateCanRestart(UpdatePhase phase) {
    return phase == UpdatePhase::Ready || phase == UpdatePhase::Deferred;
}
// Only download progress has a measured fractional value. Later phases show
// completed work, never a fabricated percentage or an unverified 100%.
inline int updateDownloadPercent(size_t bytes, size_t total) {
    return total ? static_cast<int>(100.0 * std::min(bytes, total) / total) : -1;
}
// This model and its observer are exclusively accessed on the UI thread.
struct ReleaseUpdateState {
    UpdatePhase phase = UpdatePhase::Checking;
    std::string tag, detail;
    size_t bytes = 0, total = 0;
    std::function<void()> changed;
};
}
