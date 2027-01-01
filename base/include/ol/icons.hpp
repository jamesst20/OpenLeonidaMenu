#pragma once

#include "ol/hash.hpp"
#include "ol/types.hpp"

/*
 * Icons for menu rows, named after what they show. These are pictures the game has for its map. It has about 1200 of
 * them, and those that are not here work too, by the name that the game has for them:
 *
 *     Submenu("Tattoos", tattooPage).icon(icons::named("blip_store_tattoo"))
 */
namespace ol::icons {

constexpr uint32_t named(const char *name) {
    return textKeyOf(name);
}

inline constexpr uint32_t none = 0;
inline constexpr uint32_t arrowDown = 0x86c04821;
inline constexpr uint32_t arrowUp = 0x7c030a11;
inline constexpr uint32_t bolt = 0x34b3d19c;
inline constexpr uint32_t check = 0x8aa8d617;
inline constexpr uint32_t clock = 0xfcb21626;
inline constexpr uint32_t cross = 0xec2090b1;
inline constexpr uint32_t crosshair = 0x0261bde7;
inline constexpr uint32_t eye = 0x9705a34b;
inline constexpr uint32_t heart = 0x030615b8; /* with a dark edge */
inline constexpr uint32_t heartPlain = 0x4f4d22fa;
inline constexpr uint32_t letterJ = 0x7fb93cf1;
inline constexpr uint32_t letterL = 0xd5c8a0cc;
inline constexpr uint32_t lettersJl = 0xaee1aee3;
inline constexpr uint32_t lock = 0x13184d2b;
inline constexpr uint32_t pin = 0x9d9cbba2;
inline constexpr uint32_t plus = 0xb0ef0394;
inline constexpr uint32_t raceFlag = 0x9f8843e2;
inline constexpr uint32_t skull = 0x9fce4b73;
inline constexpr uint32_t star = 0x17ce5de0;
inline constexpr uint32_t starOutline = 0xcdc80484;
inline constexpr uint32_t starWrench = 0x4022e8bc;
inline constexpr uint32_t trophy = 0xad2b7e4e;
inline constexpr uint32_t mask = 0x944e8c34;
inline constexpr uint32_t people = 0xdd7c69a9;
inline constexpr uint32_t person = 0x5cf5f375;
inline constexpr uint32_t personSitting = 0x5fd0bcd5;
inline constexpr uint32_t backpack = 0xe698271c;
inline constexpr uint32_t brush = 0x850dc90e;
inline constexpr uint32_t cards = 0x9ada7cc9;
inline constexpr uint32_t cctv = 0xc3f44390;
inline constexpr uint32_t cctvOff = 0xad5bdf4f;
inline constexpr uint32_t chest = 0xb1cf5b6c;
inline constexpr uint32_t gear = named("menu_gear"); /* the menu draws it */
inline constexpr uint32_t dumbbell = 0x656468a7;
inline constexpr uint32_t golf = 0xde3f6b57;
inline constexpr uint32_t hanger = 0x0985827f;
inline constexpr uint32_t joystick = 0x167c1e61;
inline constexpr uint32_t laptop = 0x9922b867;
inline constexpr uint32_t moneyBox = 0xc7b47821;
inline constexpr uint32_t policeStation = 0xecda47b5;
inline constexpr uint32_t rock = 0x4a9bc367;
inline constexpr uint32_t screen = 0x0334bb5e;
inline constexpr uint32_t toolbox = 0x4c61354b;
inline constexpr uint32_t umbrella = 0x6f6326bb;
inline constexpr uint32_t weights = 0xd337c4a6;
inline constexpr uint32_t wrench = 0xc01281e5;
inline constexpr uint32_t wrenchDouble = 0x1ed31c24;

/* Vehicles */
inline constexpr uint32_t ambulance = 0x41588838;
inline constexpr uint32_t battery = 0x010bda73;
inline constexpr uint32_t bicycle = 0x64b67c65;
inline constexpr uint32_t boat = 0x525cc367;
inline constexpr uint32_t bus = 0x4ea3b8ed;
inline constexpr uint32_t car = 0x682549aa;
inline constexpr uint32_t carGear = 0x97bd3c29; /* in a gear wheel */
inline constexpr uint32_t carKey = 0x4e30fbc1;
inline constexpr uint32_t carSide = 0xaa3cbdc0;
inline constexpr uint32_t carSport = 0xa23926b0;
inline constexpr uint32_t engine = 0x1e34ff8f;
inline constexpr uint32_t helicopter = 0xf41efbb0;
inline constexpr uint32_t motorcycle = 0xac87dca2;
inline constexpr uint32_t pickup = 0x7cdd0595;
inline constexpr uint32_t plane = 0x41a03275;
inline constexpr uint32_t train = 0xc55bd936;
inline constexpr uint32_t truck = 0x27bfd3e2;
inline constexpr uint32_t van = 0xe3c9fc15;

/* Weapons */
inline constexpr uint32_t blade = 0x70327748;
inline constexpr uint32_t bomb = 0xc49e00ea;
inline constexpr uint32_t gun = 0xef7fa428;
inline constexpr uint32_t gunCabinet = 0x4fb2e1ee;
inline constexpr uint32_t gunMoney = 0x8ef77bce;
inline constexpr uint32_t gunSmall = 0x8bd7c8fb;
inline constexpr uint32_t gunSwap = 0x001b782a;

/* For `iconBack`: plain shapes that go behind another icon */
inline constexpr uint32_t disc = 0x7f23a799;
inline constexpr uint32_t discDark = 0x1f3e1660;
inline constexpr uint32_t octagon = 0x5dab3933;
inline constexpr uint32_t square = 0xc46b8f19;

} // namespace ol::icons

/* Colors for `iconColor`. */
namespace ol::colors {

inline constexpr uint32_t green = 0x3cc85a;
inline constexpr uint32_t pink = 0xff6ea0;
inline constexpr uint32_t red = 0xd8303a;
inline constexpr uint32_t teal = 0x46ebaf;
inline constexpr uint32_t violet = 0xa578ff;

} // namespace ol::colors
