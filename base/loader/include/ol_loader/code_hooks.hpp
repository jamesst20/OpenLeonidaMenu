#pragma once

#include "core/code_hook_box.hpp"
#include "ol_loader/process.hpp"

namespace ol::loader {

/* Puts the hooks in place that the core asks for while the game runs, through the CodeHookBox in the game. */
class CodeHooks {
  public:
    static constexpr size_t trampolineSize = 0x100;
    static constexpr size_t roomSize = trampolineSize * CodeHookBox::capacity;

    /* `room` is memory in the game for the trampolines, which its code can reach with a jump. */
    CodeHooks(const Process &process, uint64_t box, uint64_t room) : process_(process), box_(box), room_(room) {}

    void poll() const;

    /* Refuses them all, where code cannot be changed. The options that need them do nothing then. */
    void refuse() const;

  private:
    [[nodiscard]] bool install(const CodeHookBox::Request &request, uint64_t trampoline) const;

    Process process_;
    uint64_t box_;
    uint64_t room_;
};

} // namespace ol::loader
