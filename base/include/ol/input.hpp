#pragma once

#include "ol/types.hpp"

namespace ol {

/* Controller buttons, as the console reports them. Add them up with | for more than one. The pad ones are
 * the direction buttons; l3 and r3 are the sticks when pressed. */
namespace buttons {

inline constexpr uint32_t l3 = 0x00000002;
inline constexpr uint32_t r3 = 0x00000004;
inline constexpr uint32_t options = 0x00000008;
inline constexpr uint32_t padUp = 0x00000010;
inline constexpr uint32_t padRight = 0x00000020;
inline constexpr uint32_t padDown = 0x00000040;
inline constexpr uint32_t padLeft = 0x00000080;
inline constexpr uint32_t l2 = 0x00000100;
inline constexpr uint32_t r2 = 0x00000200;
inline constexpr uint32_t l1 = 0x00000400;
inline constexpr uint32_t r1 = 0x00000800;
inline constexpr uint32_t triangle = 0x00001000;
inline constexpr uint32_t circle = 0x00002000;
inline constexpr uint32_t cross = 0x00004000;
inline constexpr uint32_t square = 0x00008000;
inline constexpr uint32_t touchpad = 0x00100000;

} // namespace buttons

/* How far a stick is moved, from -128 to 127. Up and left are negative. */
struct Stick {
    int8_t x = 0;
    int8_t y = 0;
};

/* The controller in one frame. */
struct Input {
    uint32_t held = 0;
    uint32_t pressed = 0;  /* went down since the previous frame */
    uint32_t released = 0; /* went up since the previous frame */
    Stick leftStick;
    Stick rightStick;

    /* Whether any of the buttons is down now, or went down in this frame. */
    [[nodiscard]] constexpr bool isHeld(uint32_t buttons) const { return (held & buttons) != 0; }
    [[nodiscard]] constexpr bool isPressed(uint32_t buttons) const { return (pressed & buttons) != 0; }
};

/* The controller in this frame. While the menu is open, a feature does not see the buttons that the menu uses. */
const Input &padInput();

/* While `holder` is down, the game does not see `hidden`. For buttons that do something of yours together: the game
 * would do its own thing with them too. There is one such rule at a time; hideWhileHeld(0, 0) ends it. */
void hideWhileHeld(uint32_t holder, uint32_t hidden);

/* The game does not see these buttons in this frame, such as while they steer something of yours. Call it in every
 * frame in which it should be so; more calls add up. padInput() still has them. */
void hideButtons(uint32_t buttons);

/* A hidden button stays hidden until the player lets go of it. This gives it to the game before that, such as when a
 * short press is yours and a long one is not. Only for a button that you hid yourself, or the game sees the press that
 * closed the menu. Call it in every frame in which it should be so. */
void returnButtons(uint32_t buttons);

/* The game sees the right stick moved less far in this frame: `part` of the way, up to 1. Small movements stay as they
 * are, so the player can always turn. Call it in every frame in which it should be so. padInput() has the real one. */
void slowRightStick(float part);

/* The game sees the right stick there in this frame, wherever the player holds it. While a camera of yours is shown, a
 * short movement now and then keeps the game from switching to its own idle camera. */
void pretendRightStick(Stick stick);

/* The whole controller is yours in this frame, such as to steer a camera while the player stays where they are: the
 * game sees nobody touch it, except for the Options button and pretendRightStick, and the other features find nothing
 * in padInput(). This returns what is really held, without the buttons that the open menu uses. Call it in every frame
 * in which it should be so. */
const Input &takeController();

/* Buttons that something beside the menu uses when all of them are held, such as a program beside the game. */
struct UsedButtons {
    uint32_t buttons = 0;
    const char *user = ""; /* its short name */
    const char *reason = "Another program uses these buttons";
};

/* The quick wheel and the hotkeys then leave these alone: the player cannot choose them any more. The wheel stays on
 * those that it has already, but a hotkey makes room, and rests for as long. A new list takes the place of the last
 * one. There is room for eight. */
void keepButtonsFree(List<const UsedButtons> used);

} // namespace ol
