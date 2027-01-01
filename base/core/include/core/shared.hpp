#pragma once

#include "core/api_box.hpp"
#include "core/code_hook_box.hpp"
#include "core/companion_box.hpp"
#include "core/external_pad.hpp"
#include "core/language_box.hpp"
#include "core/music_box.hpp"
#include "core/theme_box.hpp"
#include "core/update_box.hpp"
#include "ol/text.hpp"
#include "ol/trace.hpp"
#include "ol/types.hpp"

#if OL_TRACE >= 1
#include "core/trace_box.hpp"
#endif

namespace ol {

/* How the loader asks the core to let go of the game, so that another build can take its place. Each field is written
 * by one side only. */
struct LeaveBox {
    enum class Stage : uint32_t {
        Here,
        Leaving, /* the loader can take back that it asked until this, but not any more */
        Gone,    /* whatever the game still calls in the core does nothing */
    };

    uint32_t isAsked;
    Stage stage;
};

/*
 * The block the loader maps next to the core. The core writes log lines and saved settings into it;
 * the resident loader polls it through the debugger and does the file I/O. It tells what the
 * sensors of the console say in return.
 */
struct SharedBlock {
    static constexpr uint32_t expectedMagic = 0x4F4C5348; /* "OLSH" */
    static constexpr int32_t logLineCount = 8;
    static constexpr int32_t logLineSize = 256;
    static constexpr int32_t settingsCapacity = 0x28000;

    uint32_t magic;
    volatile uint32_t logTail; /* count of lines written; the slot is index % logLineCount */
    char logLines[logLineCount][logLineSize];
    /* Odd while the in-game core is writing, even when the buffer is stable. */
    volatile uint32_t settingsSequence;
    volatile uint32_t settingsLength;
    char settings[settingsCapacity];
    /* Written by the loader, as the game itself may not ask for them. In degrees Celsius, 0 while not known. */
    volatile int32_t cpuTemperature;
    volatile int32_t chipTemperature;
    volatile int32_t fanSpeed; /* in percent, 0 while not known */
    MusicBox music;
    CodeHookBox codeHooks;
    ApiBox api;
    LeaveBox leave;
    ThemeBox themes;
    ExternalPadBox externalPad;
    UpdateBox update;
    LanguageBox languages;
    CompanionBox companion;
#if OL_TRACE >= 1
    TraceBox trace; /* only in a build with TRACE, and the last one, so that all others are where they always are */
#endif

    void log(const char *message);
    /* `write` returns the length of what it wrote. */
    void saveSettings(size_t (*write)(TextWriter &out));
};

} // namespace ol
