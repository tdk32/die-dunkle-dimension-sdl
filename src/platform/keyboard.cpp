#include "platform/keyboard.h"

#include <SDL3/SDL_keyboard.h>

#include <map>

namespace ddd {

namespace {

// Tasten ohne eigenes Zeichen; Buchstaben, Ziffern und Satzzeichen tragen in beiden Welten ihr Zeichen als Code.
Int special_key(SDL_Keycode key) {
    static const std::map<SDL_Keycode, Int> table = {
        {SDLK_ESCAPE, KEY_ESCAPE}, {SDLK_TAB, KEY_TAB}, {SDLK_BACKSPACE, KEY_BACKSPACE}, {SDLK_RETURN, KEY_ENTER}, {SDLK_KP_ENTER, KEY_KP_ENTER},
        {SDLK_INSERT, KEY_INSERT}, {SDLK_DELETE, KEY_DELETE}, {SDLK_PAUSE, KEY_PAUSE}, {SDLK_PRINTSCREEN, KEY_PRINT}, {SDLK_HOME, KEY_HOME},
        {SDLK_END, KEY_END}, {SDLK_LEFT, KEY_LEFT}, {SDLK_UP, KEY_UP}, {SDLK_RIGHT, KEY_RIGHT}, {SDLK_DOWN, KEY_DOWN}, {SDLK_PAGEUP, KEY_PAGEUP},
        {SDLK_PAGEDOWN, KEY_PAGEDOWN}, {SDLK_LSHIFT, KEY_SHIFT}, {SDLK_RSHIFT, KEY_SHIFT}, {SDLK_LCTRL, KEY_CTRL}, {SDLK_RCTRL, KEY_CTRL},
        {SDLK_LGUI, KEY_META}, {SDLK_RGUI, KEY_META}, {SDLK_LALT, KEY_ALT}, {SDLK_RALT, KEY_ALT}, {SDLK_MODE, KEY_ALT}, {SDLK_CAPSLOCK, KEY_CAPSLOCK},
        {SDLK_NUMLOCKCLEAR, KEY_NUMLOCK}, {SDLK_SCROLLLOCK, KEY_SCROLLLOCK}, {SDLK_APPLICATION, KEY_MENU}, {SDLK_KP_MULTIPLY, KEY_KP_MULTIPLY},
        {SDLK_KP_DIVIDE, KEY_KP_DIVIDE}, {SDLK_KP_MINUS, KEY_KP_SUBTRACT}, {SDLK_KP_PLUS, KEY_KP_ADD}, {SDLK_KP_PERIOD, KEY_KP_PERIOD},
        {SDLK_KP_COMMA, KEY_KP_PERIOD}, {SDLK_KP_0, KEY_KP_0}, {SDLK_KP_1, KEY_KP_1}, {SDLK_KP_2, KEY_KP_2}, {SDLK_KP_3, KEY_KP_3},
        {SDLK_KP_4, KEY_KP_4}, {SDLK_KP_5, KEY_KP_5}, {SDLK_KP_6, KEY_KP_6}, {SDLK_KP_7, KEY_KP_7}, {SDLK_KP_8, KEY_KP_8}, {SDLK_KP_9, KEY_KP_9}};
    if (key >= SDLK_F1 && key <= SDLK_F12)
        return KEY_F1 + Int(key - SDLK_F1);
    const auto found = table.find(key);
    return found == table.end() ? KEY_NONE : found->second;
}

// Ziffernblock ohne NumLock: die Tasten steuern wie der Pfeilblock.
Int keypad_navigation(Int code) {
    static const std::map<Int, Int> table = {{KEY_KP_0, KEY_INSERT}, {KEY_KP_1, KEY_END}, {KEY_KP_2, KEY_DOWN}, {KEY_KP_3, KEY_PAGEDOWN},
        {KEY_KP_4, KEY_LEFT}, {KEY_KP_5, KEY_CLEAR}, {KEY_KP_6, KEY_RIGHT}, {KEY_KP_7, KEY_HOME}, {KEY_KP_8, KEY_UP}, {KEY_KP_9, KEY_PAGEUP},
        {KEY_KP_PERIOD, KEY_DELETE}};
    const auto found = table.find(code);
    return found == table.end() ? code : found->second;
}

Int upper(Int character) {
    const bool latin = (character >= 'a' && character <= 'z') || (character >= 0xE0 && character <= 0xFE && character != 0xF7);
    return latin ? character - 32 : character;
}

Int code_of(SDL_Keycode key, SDL_Keymod modifiers) {
    if (const Int special = special_key(key))
        return modifiers & SDL_KMOD_NUM ? special : keypad_navigation(special);
    return key & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK) ? KEY_UNKNOWN : upper(Int(key));
}

// Taste nach ihrer Lage auf einer US-Tastatur.
Int physical_code(SDL_Scancode scancode, SDL_Keymod modifiers) {
    if (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_Z)
        return KEY_A + Int(scancode - SDL_SCANCODE_A);
    if (scancode >= SDL_SCANCODE_1 && scancode <= SDL_SCANCODE_9)
        return KEY_1 + Int(scancode - SDL_SCANCODE_1);
    static const std::map<SDL_Scancode, Int> table = {{SDL_SCANCODE_0, KEY_0}, {SDL_SCANCODE_SPACE, KEY_SPACE}, {SDL_SCANCODE_MINUS, KEY_MINUS},
        {SDL_SCANCODE_EQUALS, KEY_EQUAL}, {SDL_SCANCODE_LEFTBRACKET, KEY_BRACKETLEFT}, {SDL_SCANCODE_RIGHTBRACKET, KEY_BRACKETRIGHT},
        {SDL_SCANCODE_BACKSLASH, KEY_BACKSLASH}, {SDL_SCANCODE_SEMICOLON, KEY_SEMICOLON}, {SDL_SCANCODE_APOSTROPHE, KEY_APOSTROPHE},
        {SDL_SCANCODE_GRAVE, KEY_QUOTELEFT}, {SDL_SCANCODE_COMMA, KEY_COMMA}, {SDL_SCANCODE_PERIOD, KEY_PERIOD}, {SDL_SCANCODE_SLASH, KEY_SLASH}};
    if (const auto found = table.find(scancode); found != table.end())
        return found->second;
    return code_of(SDL_GetKeyFromScancode(scancode, SDL_KMOD_NONE, false), modifiers);
}

// Zeichen, das die Taste mit den gedrueckten Umschalttasten erzeugt.
Int typed_character(const SDL_KeyboardEvent& key) {
    const SDL_Keycode typed = SDL_GetKeyFromScancode(key.scancode, key.mod, false);
    const bool command = (key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0 || (key.mod & SDL_KMOD_LALT) != 0;
    if (command || typed < 32 || typed == SDLK_DELETE || typed & (SDLK_SCANCODE_MASK | SDLK_EXTENDED_MASK))
        return 0;
    return Int(typed);
}

} // namespace

Ref<InputEventKey> key_event_from(const SDL_KeyboardEvent& key) {
    Ref<InputEventKey> event = make<InputEventKey>();
    event->pressed = key.down;
    event->echo = key.repeat;
    event->keycode = code_of(key.key, key.mod);
    event->physical_keycode = physical_code(key.scancode, key.mod);
    event->unicode = key.down ? typed_character(key) : 0;
    event->shift_pressed = (key.mod & SDL_KMOD_SHIFT) != 0;
    event->ctrl_pressed = (key.mod & SDL_KMOD_CTRL) != 0;
    event->alt_pressed = (key.mod & SDL_KMOD_ALT) != 0;
    event->meta_pressed = (key.mod & SDL_KMOD_GUI) != 0;
    return event;
}

} // namespace ddd
