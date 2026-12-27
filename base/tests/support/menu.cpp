#include "menu.hpp"

namespace ol {

const char *const accentNames[] = {"Red", "Green", "Blue", nullptr};
const Accent accents[] = {
    {.left = 0xFF0000, .right = 0x800000},
    {.left = 0x00FF00, .right = 0x008000},
    {.left = 0x0000FF, .right = 0x000080},
};

namespace test {

bool flag;
int32_t speed;
int32_t color;
float size;
uint32_t numbers[4];
char name[8];
int32_t inits;
int32_t frameCalls;
int32_t backgroundCalls;
Events events;
void (*onFrame)();
void (*onRender)();
void (*onHudGone)();

namespace {

constexpr IntRange speedRange = {.min = 0, .max = 10, .step = 1, .initial = 3};
constexpr FloatRange sizeRange = {.min = 0.5F, .max = 2.0F, .step = 0.25F, .initial = 1.0F, .decimals = 2};

constexpr Setting settings[] = {
    {"flag", flag, true},      {"speed", speed, speedRange},
    {"size", size, sizeRange}, {"color", color, accentNames, 1},
    {"numbers", numbers},      {"name", name},
};

const Feature feature = {
    .settings = settings,
    .init = [] { inits++; },
    .background = [] { backgroundCalls++; },
    .frame =
        [] {
            frameCalls++;
            if (onFrame) {
                onFrame();
            }
        },
    .events = &events,
    .render =
        [] {
            if (onRender) {
                onRender();
            }
        },
    .hudGone =
        [] {
            if (onHudGone) {
                onHudGone();
            }
        },
};
const Feature emptyFeature = {};

constexpr Item innerItems[] = {
    Toggle("Flag", flag),
    Number("Speed", speed, speedRange, "x"),
};
constexpr Page innerPage = {.title = "Inner Page", .items = innerItems};

/* The second one is square. */
constexpr Texture pictures[] = {{.name = 0xA1}, {.name = 0xB1, .square = true}, {}, {.name = 0xC1}};

constexpr Item pictureItems[] = {
    Section("Cars"),
    Info("Car A", nullptr).with(&pictures[0]),
    Info("Car B", nullptr).with(&pictures[1]),
    Info("No car", nullptr).with(&pictures[2]),
    Info("Car C", nullptr).with(&pictures[3]),
};
constexpr Page picturePage = {
    .title = "Cars",
    .items = pictureItems,
    .picture = [](const Item &item) { return item.context<Texture>(); },
};

constexpr Item mainItems[] = {
    Submenu("Inner", innerPage),
    Number("Scale", config.theme.scale, layout::scale, "%"),
    Submenu("Pictures", picturePage),
    Submenu("Wheel", quickWheelPage),
};
constexpr Page mainPage = {.title = "Main Page", .items = mainItems};

const Feature *features[] = {&emptyFeature, &feature, &emptyFeature};

} // namespace

void useQuickWheel(bool on) {
    features[2] = on ? &quickWheelFeature : &emptyFeature;
}

} // namespace test

const MenuDefinition menuDefinition = {.firstPage = test::mainPage, .features = test::features};

} // namespace ol
