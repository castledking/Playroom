#include "Autosave.h"
#include "Sandbox.h"
#include <algorithm>

namespace play {
// Scan only the original recovery filenames. This includes older per-slot
// histories without ever considering a manual save or an unfinished write.
static AutosaveHistory allAutosaves(const AutosaveReader& read) {
    AutosaveHistory files;
    for (int slot = 1; slot <= 9; ++slot) {
        for (int i = 0; i < autosaveCount; ++i) {
            auto info = read(slot, i);
            if (info.occupied) {
                files.push_back({slot, i, std::move(info)});
            }
        }
    }
    std::stable_sort(files.begin(), files.end(),
                     [](const auto& a, const auto& b) { return a.file.ticks > b.file.ticks; });
    return files;
}

AutosaveHistory recentAutosaves(const AutosaveReader& read) {
    auto files = allAutosaves(read);
    if (files.size() > autosaveCount) {
        files.resize(autosaveCount);
    }
    return files;
}

bool rotateAutosaves(int slot, const AutosaveReader& read,
                     const std::function<bool(int, const SlotInfo&)>& write,
                     const std::function<void(int, int)>& remove) {
    const auto files = allAutosaves(read);
    // Reserve the two most recent copies, even if both are from this slot.
    const size_t keep = std::min<size_t>(files.size(), autosaveCount - 1);
    std::array<bool, autosaveCount> reserved{};
    for (size_t i = 0; i < keep; ++i) {
        if (files[i].slot == slot) {
            reserved[files[i].index] = true;
        }
    }
    const int index = int(std::find(reserved.begin(), reserved.end(), false) - reserved.begin());
    if (!write(index, files.empty() ? SlotInfo{} : files.front().file)) {
        return false;
    }
    // The new file is complete. Discard only superseded recovery files.
    for (size_t i = keep; i < files.size(); ++i) {
        if (files[i].slot != slot || files[i].index != index) {
            remove(files[i].slot, files[i].index);
        }
    }
    return true;
}

void Autosave::start(const Sandbox& session) {
    active = session.slot();
    observed = session.editRevision();
    elapsed = quiet = 0;
    edited = false;
    baseline = session.save();
}

void Autosave::stop() {
    active = 0;
    baseline.clear();
}

bool Autosave::due(const Sandbox& session, double seconds) {
    if (!active) {
        return false;
    }
    if (observed != session.editRevision()) {
        observed = session.editRevision();
        quiet = 0;
        edited = true;
    }
    elapsed += seconds;
    quiet += seconds;
    // Let a burst of edits settle, but keep protecting continuous building.
    // Train movement alone should not churn through the history as quickly.
    return edited ? quiet >= 5 || elapsed >= 30 : elapsed >= 60;
}

bool Autosave::capture(const Sandbox& session, const Writer& write) {
    if (!active) {
        return true;
    }
    observed = session.editRevision();
    elapsed = quiet = 0;
    edited = false;
    auto bytes = session.save();
    if (bytes == baseline) {
        return true;
    }
    if (!write(active, bytes)) {
        edited = true; // Retry after a delay, retaining the last good baseline.
        return false;
    }
    baseline = std::move(bytes);
    return true;
}
} // namespace play
