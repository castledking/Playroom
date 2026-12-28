#pragma once
#include "Frame.h"
#include <array>

namespace play {
// File I/O stays in the host. Menu requests are emitted only after the
// player has confirmed any destructive transition.
enum class MenuCommand { None, NewRoom, Tour, Resume, Save, Load, Controls, Title, Quit };
struct SlotInfo {
    bool occupied = false;
    std::string stamp;
    int64_t ticks = 0;
};
class GameMenu {
  public:
    enum class Page { Closed, Main, Save, Load, Confirm };
    std::array<SlotInfo, 9> slots{};
    bool tourAvailable = false;
    std::string error;
    bool open() const { return page != Page::Closed; }
    bool title() const { return open() && atTitle; }
    int slot() const { return target; }
    void show(bool titleScreen, int activeSlot);
    void close();
    void draw(Frame& frame, double aspect) const;
    MenuCommand press(const std::string& key);
    MenuCommand pointer(double x, double y, double aspect, bool click);
    MenuCommand quick(MenuCommand command, int number);
    int firstEmpty() const;

  private:
    Page page = Page::Closed, previous = Page::Closed;
    bool atTitle = false;
    int cursor = 0, target = 1, active = 1, previousCursor = 0;
    MenuCommand pending = MenuCommand::None;
    struct Entry {
        MenuCommand command;
        std::string label;
    };
    std::vector<Entry> entries() const;
    int latest() const;
    void back();
    MenuCommand choose();
    MenuCommand request(MenuCommand command);
};
} // namespace play
