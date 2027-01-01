#pragma once

#include "core/api_box.hpp"
#include "core/json.hpp"

/* What other programs see and change of the rows that the player added somewhere: quick access, the wheel, hotkeys and
 * pins. These may open other pages of the menu: see ShownRows. */

namespace ol {

/* All lists that the menu has, as fields of an object. */
void writeShortcuts(JsonWriter &json);

enum class ShortcutResult : uint8_t {
    Done,
    UnknownList,
    UnknownButton,
    UnknownWheelPage,
    RowGone,
    NotAddable,
    NotListed,
    Full,
    Busy,
    ButtonInUse,
};

/* Adds a row, or moves one that is there already. */
ShortcutResult addShortcut(const ApiBox::Request &request);
ShortcutResult removeShortcut(const ApiBox::Request &request);

/* Calls `visit(name)` for each list that is not the same as at the last call. */
class ShortcutWatch {
  public:
    void restart();
    template <typename Visit> void compare(Visit visit) {
        for (int32_t i = 0; i < listCount; i++) {
            if (const uint32_t now = hashOf(i); now != seen_[i] && visit(nameOf(i))) {
                seen_[i] = now;
            }
        }
    }

  private:
    static constexpr int32_t listCount = 4;
    static uint32_t hashOf(int32_t list);
    static const char *nameOf(int32_t list);

    uint32_t seen_[listCount] = {};
};

} // namespace ol
