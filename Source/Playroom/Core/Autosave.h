#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace play {
class Sandbox;
struct SlotInfo {
    bool occupied = false;
    std::string stamp;
    int64_t ticks = 0;
};

inline constexpr int autosaveCount = 3;
struct AutosaveEntry {
    int slot;
    int index;
    SlotInfo file;
};
using AutosaveHistory = std::vector<AutosaveEntry>;
using AutosaveReader = std::function<SlotInfo(int slot, int index)>;
AutosaveHistory recentAutosaves(const AutosaveReader& read);
bool rotateAutosaves(int slot, const AutosaveReader& read,
                     const std::function<bool(int index, const SlotInfo& latest)>& write,
                     const std::function<void(int slot, int index)>& remove);

// Cycling the manual save target with [ or ] does not change the source
// slot shown next to this layout in the shared recovery list.
class Autosave {
  public:
    using Writer = std::function<bool(int, const std::vector<uint8_t>&)>;
    void start(const Sandbox& session);
    void stop();
    int slot() const { return active; }
    bool due(const Sandbox& session, double seconds);
    bool capture(const Sandbox& session, const Writer& write);

  private:
    int active = 0;
    unsigned observed = 0;
    double elapsed = 0, quiet = 0;
    bool edited = false;
    std::vector<uint8_t> baseline;
};
} // namespace play
