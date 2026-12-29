#pragma once
#include "Autosave.h"
#include "Frame.h"
#include <array>

namespace play {
// File I/O stays in the host. Menu requests are emitted only after the
// player has confirmed any destructive transition.
enum class MenuCommand {
    None,
    NewRoom,
    Tour,
    CityExpress,
    Resume,
    Save,
    Load,
    RestoreAuto,
    Controls,
    Title,
    Quit
};
class Sandbox;
class GameMenu {
  public:
    enum class Page { Closed, Main, Save, Load, Autosaves, Confirm };
    std::array<SlotInfo, 9> slots{};
    AutosaveHistory autosaves{};
    bool tourAvailable = false;
    bool cityAvailable = false;
    std::string error;
    bool open() const { return page != Page::Closed; }
    bool title() const { return open() && atTitle; }
    int slot() const { return target; }
    int autoIndex() const { return selectedAuto; }
    void show(bool titleScreen, int activeSlot);
    void close();
    void draw(Frame& frame, double aspect) const;
    MenuCommand press(const std::string& key);
    MenuCommand pointer(double x, double y, double aspect, bool click);
    MenuCommand quick(MenuCommand command, int number);
    int firstEmpty() const;
    bool start(Sandbox& session, MenuCommand command, const std::vector<uint8_t>& initial,
               const std::vector<uint8_t>& tour, const std::vector<uint8_t>& city);

  private:
    Page page = Page::Closed, previous = Page::Closed;
    bool atTitle = false;
    int cursor = 0, target = 1, active = 1, previousCursor = 0;
    int selectedAuto = 0;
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
