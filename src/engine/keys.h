// Tastencodes mit den Werten aus Godot, damit gespeicherte und geskriptete Eingaben gleich bleiben.
#pragma once

#include "engine/core.h"

namespace ddd {

inline constexpr Int KEY_NONE = 0;
inline constexpr Int KEY_SPECIAL = 4194304;
inline constexpr Int KEY_ESCAPE = 4194305;
inline constexpr Int KEY_TAB = 4194306;
inline constexpr Int KEY_BACKTAB = 4194307;
inline constexpr Int KEY_BACKSPACE = 4194308;
inline constexpr Int KEY_ENTER = 4194309;
inline constexpr Int KEY_KP_ENTER = 4194310;
inline constexpr Int KEY_INSERT = 4194311;
inline constexpr Int KEY_DELETE = 4194312;
inline constexpr Int KEY_PAUSE = 4194313;
inline constexpr Int KEY_PRINT = 4194314;
inline constexpr Int KEY_SYSREQ = 4194315;
inline constexpr Int KEY_CLEAR = 4194316;
inline constexpr Int KEY_HOME = 4194317;
inline constexpr Int KEY_END = 4194318;
inline constexpr Int KEY_LEFT = 4194319;
inline constexpr Int KEY_UP = 4194320;
inline constexpr Int KEY_RIGHT = 4194321;
inline constexpr Int KEY_DOWN = 4194322;
inline constexpr Int KEY_PAGEUP = 4194323;
inline constexpr Int KEY_PAGEDOWN = 4194324;
inline constexpr Int KEY_SHIFT = 4194325;
inline constexpr Int KEY_CTRL = 4194326;
inline constexpr Int KEY_META = 4194327;
inline constexpr Int KEY_ALT = 4194328;
inline constexpr Int KEY_CAPSLOCK = 4194329;
inline constexpr Int KEY_NUMLOCK = 4194330;
inline constexpr Int KEY_SCROLLLOCK = 4194331;
inline constexpr Int KEY_F1 = 4194332;
inline constexpr Int KEY_F2 = 4194333;
inline constexpr Int KEY_F3 = 4194334;
inline constexpr Int KEY_F4 = 4194335;
inline constexpr Int KEY_F5 = 4194336;
inline constexpr Int KEY_F6 = 4194337;
inline constexpr Int KEY_F7 = 4194338;
inline constexpr Int KEY_F8 = 4194339;
inline constexpr Int KEY_F9 = 4194340;
inline constexpr Int KEY_F10 = 4194341;
inline constexpr Int KEY_F11 = 4194342;
inline constexpr Int KEY_F12 = 4194343;
inline constexpr Int KEY_F13 = 4194344;
inline constexpr Int KEY_F14 = 4194345;
inline constexpr Int KEY_F15 = 4194346;
inline constexpr Int KEY_F16 = 4194347;
inline constexpr Int KEY_F17 = 4194348;
inline constexpr Int KEY_F18 = 4194349;
inline constexpr Int KEY_F19 = 4194350;
inline constexpr Int KEY_F20 = 4194351;
inline constexpr Int KEY_F21 = 4194352;
inline constexpr Int KEY_F22 = 4194353;
inline constexpr Int KEY_F23 = 4194354;
inline constexpr Int KEY_F24 = 4194355;
inline constexpr Int KEY_F25 = 4194356;
inline constexpr Int KEY_F26 = 4194357;
inline constexpr Int KEY_F27 = 4194358;
inline constexpr Int KEY_F28 = 4194359;
inline constexpr Int KEY_F29 = 4194360;
inline constexpr Int KEY_F30 = 4194361;
inline constexpr Int KEY_F31 = 4194362;
inline constexpr Int KEY_F32 = 4194363;
inline constexpr Int KEY_F33 = 4194364;
inline constexpr Int KEY_F34 = 4194365;
inline constexpr Int KEY_F35 = 4194366;
inline constexpr Int KEY_KP_MULTIPLY = 4194433;
inline constexpr Int KEY_KP_DIVIDE = 4194434;
inline constexpr Int KEY_KP_SUBTRACT = 4194435;
inline constexpr Int KEY_KP_PERIOD = 4194436;
inline constexpr Int KEY_KP_ADD = 4194437;
inline constexpr Int KEY_KP_0 = 4194438;
inline constexpr Int KEY_KP_1 = 4194439;
inline constexpr Int KEY_KP_2 = 4194440;
inline constexpr Int KEY_KP_3 = 4194441;
inline constexpr Int KEY_KP_4 = 4194442;
inline constexpr Int KEY_KP_5 = 4194443;
inline constexpr Int KEY_KP_6 = 4194444;
inline constexpr Int KEY_KP_7 = 4194445;
inline constexpr Int KEY_KP_8 = 4194446;
inline constexpr Int KEY_KP_9 = 4194447;
inline constexpr Int KEY_MENU = 4194370;
inline constexpr Int KEY_HYPER = 4194371;
inline constexpr Int KEY_HELP = 4194373;
inline constexpr Int KEY_BACK = 4194376;
inline constexpr Int KEY_FORWARD = 4194377;
inline constexpr Int KEY_STOP = 4194378;
inline constexpr Int KEY_REFRESH = 4194379;
inline constexpr Int KEY_VOLUMEDOWN = 4194380;
inline constexpr Int KEY_VOLUMEMUTE = 4194381;
inline constexpr Int KEY_VOLUMEUP = 4194382;
inline constexpr Int KEY_MEDIAPLAY = 4194388;
inline constexpr Int KEY_MEDIASTOP = 4194389;
inline constexpr Int KEY_MEDIAPREVIOUS = 4194390;
inline constexpr Int KEY_MEDIANEXT = 4194391;
inline constexpr Int KEY_MEDIARECORD = 4194392;
inline constexpr Int KEY_HOMEPAGE = 4194393;
inline constexpr Int KEY_FAVORITES = 4194394;
inline constexpr Int KEY_SEARCH = 4194395;
inline constexpr Int KEY_STANDBY = 4194396;
inline constexpr Int KEY_OPENURL = 4194397;
inline constexpr Int KEY_LAUNCHMAIL = 4194398;
inline constexpr Int KEY_LAUNCHMEDIA = 4194399;
inline constexpr Int KEY_LAUNCH0 = 4194400;
inline constexpr Int KEY_LAUNCH1 = 4194401;
inline constexpr Int KEY_LAUNCH2 = 4194402;
inline constexpr Int KEY_LAUNCH3 = 4194403;
inline constexpr Int KEY_LAUNCH4 = 4194404;
inline constexpr Int KEY_LAUNCH5 = 4194405;
inline constexpr Int KEY_LAUNCH6 = 4194406;
inline constexpr Int KEY_LAUNCH7 = 4194407;
inline constexpr Int KEY_LAUNCH8 = 4194408;
inline constexpr Int KEY_LAUNCH9 = 4194409;
inline constexpr Int KEY_LAUNCHA = 4194410;
inline constexpr Int KEY_LAUNCHB = 4194411;
inline constexpr Int KEY_LAUNCHC = 4194412;
inline constexpr Int KEY_LAUNCHD = 4194413;
inline constexpr Int KEY_LAUNCHE = 4194414;
inline constexpr Int KEY_LAUNCHF = 4194415;
inline constexpr Int KEY_GLOBE = 4194416;
inline constexpr Int KEY_KEYBOARD = 4194417;
inline constexpr Int KEY_JIS_EISU = 4194418;
inline constexpr Int KEY_JIS_KANA = 4194419;
inline constexpr Int KEY_UNKNOWN = 8388607;
inline constexpr Int KEY_SPACE = 32;
inline constexpr Int KEY_EXCLAM = 33;
inline constexpr Int KEY_QUOTEDBL = 34;
inline constexpr Int KEY_NUMBERSIGN = 35;
inline constexpr Int KEY_DOLLAR = 36;
inline constexpr Int KEY_PERCENT = 37;
inline constexpr Int KEY_AMPERSAND = 38;
inline constexpr Int KEY_APOSTROPHE = 39;
inline constexpr Int KEY_PARENLEFT = 40;
inline constexpr Int KEY_PARENRIGHT = 41;
inline constexpr Int KEY_ASTERISK = 42;
inline constexpr Int KEY_PLUS = 43;
inline constexpr Int KEY_COMMA = 44;
inline constexpr Int KEY_MINUS = 45;
inline constexpr Int KEY_PERIOD = 46;
inline constexpr Int KEY_SLASH = 47;
inline constexpr Int KEY_0 = 48;
inline constexpr Int KEY_1 = 49;
inline constexpr Int KEY_2 = 50;
inline constexpr Int KEY_3 = 51;
inline constexpr Int KEY_4 = 52;
inline constexpr Int KEY_5 = 53;
inline constexpr Int KEY_6 = 54;
inline constexpr Int KEY_7 = 55;
inline constexpr Int KEY_8 = 56;
inline constexpr Int KEY_9 = 57;
inline constexpr Int KEY_COLON = 58;
inline constexpr Int KEY_SEMICOLON = 59;
inline constexpr Int KEY_LESS = 60;
inline constexpr Int KEY_EQUAL = 61;
inline constexpr Int KEY_GREATER = 62;
inline constexpr Int KEY_QUESTION = 63;
inline constexpr Int KEY_AT = 64;
inline constexpr Int KEY_A = 65;
inline constexpr Int KEY_B = 66;
inline constexpr Int KEY_C = 67;
inline constexpr Int KEY_D = 68;
inline constexpr Int KEY_E = 69;
inline constexpr Int KEY_F = 70;
inline constexpr Int KEY_G = 71;
inline constexpr Int KEY_H = 72;
inline constexpr Int KEY_I = 73;
inline constexpr Int KEY_J = 74;
inline constexpr Int KEY_K = 75;
inline constexpr Int KEY_L = 76;
inline constexpr Int KEY_M = 77;
inline constexpr Int KEY_N = 78;
inline constexpr Int KEY_O = 79;
inline constexpr Int KEY_P = 80;
inline constexpr Int KEY_Q = 81;
inline constexpr Int KEY_R = 82;
inline constexpr Int KEY_S = 83;
inline constexpr Int KEY_T = 84;
inline constexpr Int KEY_U = 85;
inline constexpr Int KEY_V = 86;
inline constexpr Int KEY_W = 87;
inline constexpr Int KEY_X = 88;
inline constexpr Int KEY_Y = 89;
inline constexpr Int KEY_Z = 90;
inline constexpr Int KEY_BRACKETLEFT = 91;
inline constexpr Int KEY_BACKSLASH = 92;
inline constexpr Int KEY_BRACKETRIGHT = 93;
inline constexpr Int KEY_ASCIICIRCUM = 94;
inline constexpr Int KEY_UNDERSCORE = 95;
inline constexpr Int KEY_QUOTELEFT = 96;
inline constexpr Int KEY_BRACELEFT = 123;
inline constexpr Int KEY_BAR = 124;
inline constexpr Int KEY_BRACERIGHT = 125;
inline constexpr Int KEY_ASCIITILDE = 126;
inline constexpr Int KEY_YEN = 165;
inline constexpr Int KEY_SECTION = 167;

inline constexpr Int OK = 0;
inline constexpr Int FAILED = 1;
inline constexpr Int ERR_FILE_NOT_FOUND = 7;
inline constexpr Int ERR_FILE_CANT_OPEN = 12;
inline constexpr Int ERR_CANT_CREATE = 20;
inline constexpr Int ERR_PARSE_ERROR = 43;

struct KeyName {
    Int code;
    const char* name;
};
inline constexpr KeyName KEY_NAMES[] = {
    {KEY_SPECIAL, "Special"},
    {KEY_ESCAPE, "Escape"},
    {KEY_TAB, "Tab"},
    {KEY_BACKTAB, "Backtab"},
    {KEY_BACKSPACE, "Backspace"},
    {KEY_ENTER, "Enter"},
    {KEY_KP_ENTER, "Kp Enter"},
    {KEY_INSERT, "Insert"},
    {KEY_DELETE, "Delete"},
    {KEY_PAUSE, "Pause"},
    {KEY_PRINT, "Print"},
    {KEY_SYSREQ, "Sysreq"},
    {KEY_CLEAR, "Clear"},
    {KEY_HOME, "Home"},
    {KEY_END, "End"},
    {KEY_LEFT, "Left"},
    {KEY_UP, "Up"},
    {KEY_RIGHT, "Right"},
    {KEY_DOWN, "Down"},
    {KEY_PAGEUP, "PageUp"},
    {KEY_PAGEDOWN, "PageDown"},
    {KEY_SHIFT, "Shift"},
    {KEY_CTRL, "Ctrl"},
    {KEY_META, "Meta"},
    {KEY_ALT, "Alt"},
    {KEY_CAPSLOCK, "CapsLock"},
    {KEY_NUMLOCK, "NumLock"},
    {KEY_SCROLLLOCK, "ScrollLock"},
    {KEY_F1, "F1"},
    {KEY_F2, "F2"},
    {KEY_F3, "F3"},
    {KEY_F4, "F4"},
    {KEY_F5, "F5"},
    {KEY_F6, "F6"},
    {KEY_F7, "F7"},
    {KEY_F8, "F8"},
    {KEY_F9, "F9"},
    {KEY_F10, "F10"},
    {KEY_F11, "F11"},
    {KEY_F12, "F12"},
    {KEY_F13, "F13"},
    {KEY_F14, "F14"},
    {KEY_F15, "F15"},
    {KEY_F16, "F16"},
    {KEY_F17, "F17"},
    {KEY_F18, "F18"},
    {KEY_F19, "F19"},
    {KEY_F20, "F20"},
    {KEY_F21, "F21"},
    {KEY_F22, "F22"},
    {KEY_F23, "F23"},
    {KEY_F24, "F24"},
    {KEY_F25, "F25"},
    {KEY_F26, "F26"},
    {KEY_F27, "F27"},
    {KEY_F28, "F28"},
    {KEY_F29, "F29"},
    {KEY_F30, "F30"},
    {KEY_F31, "F31"},
    {KEY_F32, "F32"},
    {KEY_F33, "F33"},
    {KEY_F34, "F34"},
    {KEY_F35, "F35"},
    {KEY_KP_MULTIPLY, "Kp Multiply"},
    {KEY_KP_DIVIDE, "Kp Divide"},
    {KEY_KP_SUBTRACT, "Kp Subtract"},
    {KEY_KP_PERIOD, "Kp Period"},
    {KEY_KP_ADD, "Kp Add"},
    {KEY_KP_0, "Kp 0"},
    {KEY_KP_1, "Kp 1"},
    {KEY_KP_2, "Kp 2"},
    {KEY_KP_3, "Kp 3"},
    {KEY_KP_4, "Kp 4"},
    {KEY_KP_5, "Kp 5"},
    {KEY_KP_6, "Kp 6"},
    {KEY_KP_7, "Kp 7"},
    {KEY_KP_8, "Kp 8"},
    {KEY_KP_9, "Kp 9"},
    {KEY_MENU, "Menu"},
    {KEY_HYPER, "Hyper"},
    {KEY_HELP, "Help"},
    {KEY_BACK, "Back"},
    {KEY_FORWARD, "Forward"},
    {KEY_STOP, "Stop"},
    {KEY_REFRESH, "Refresh"},
    {KEY_VOLUMEDOWN, "Volumedown"},
    {KEY_VOLUMEMUTE, "Volumemute"},
    {KEY_VOLUMEUP, "Volumeup"},
    {KEY_MEDIAPLAY, "Mediaplay"},
    {KEY_MEDIASTOP, "Mediastop"},
    {KEY_MEDIAPREVIOUS, "Mediaprevious"},
    {KEY_MEDIANEXT, "Medianext"},
    {KEY_MEDIARECORD, "Mediarecord"},
    {KEY_HOMEPAGE, "Homepage"},
    {KEY_FAVORITES, "Favorites"},
    {KEY_SEARCH, "Search"},
    {KEY_STANDBY, "Standby"},
    {KEY_OPENURL, "Openurl"},
    {KEY_LAUNCHMAIL, "Launchmail"},
    {KEY_LAUNCHMEDIA, "Launchmedia"},
    {KEY_LAUNCH0, "Launch0"},
    {KEY_LAUNCH1, "Launch1"},
    {KEY_LAUNCH2, "Launch2"},
    {KEY_LAUNCH3, "Launch3"},
    {KEY_LAUNCH4, "Launch4"},
    {KEY_LAUNCH5, "Launch5"},
    {KEY_LAUNCH6, "Launch6"},
    {KEY_LAUNCH7, "Launch7"},
    {KEY_LAUNCH8, "Launch8"},
    {KEY_LAUNCH9, "Launch9"},
    {KEY_LAUNCHA, "Launcha"},
    {KEY_LAUNCHB, "Launchb"},
    {KEY_LAUNCHC, "Launchc"},
    {KEY_LAUNCHD, "Launchd"},
    {KEY_LAUNCHE, "Launche"},
    {KEY_LAUNCHF, "Launchf"},
    {KEY_GLOBE, "Globe"},
    {KEY_KEYBOARD, "Keyboard"},
    {KEY_JIS_EISU, "Jis Eisu"},
    {KEY_JIS_KANA, "Jis Kana"},
    {KEY_UNKNOWN, "Unknown"},
    {KEY_SPACE, "Space"},
    {KEY_EXCLAM, "Exclam"},
    {KEY_QUOTEDBL, "Quotedbl"},
    {KEY_NUMBERSIGN, "Numbersign"},
    {KEY_DOLLAR, "Dollar"},
    {KEY_PERCENT, "Percent"},
    {KEY_AMPERSAND, "Ampersand"},
    {KEY_APOSTROPHE, "Apostrophe"},
    {KEY_PARENLEFT, "Parenleft"},
    {KEY_PARENRIGHT, "Parenright"},
    {KEY_ASTERISK, "Asterisk"},
    {KEY_PLUS, "Plus"},
    {KEY_COMMA, "Comma"},
    {KEY_MINUS, "Minus"},
    {KEY_PERIOD, "Period"},
    {KEY_SLASH, "Slash"},
    {KEY_0, "0"},
    {KEY_1, "1"},
    {KEY_2, "2"},
    {KEY_3, "3"},
    {KEY_4, "4"},
    {KEY_5, "5"},
    {KEY_6, "6"},
    {KEY_7, "7"},
    {KEY_8, "8"},
    {KEY_9, "9"},
    {KEY_COLON, "Colon"},
    {KEY_SEMICOLON, "Semicolon"},
    {KEY_LESS, "Less"},
    {KEY_EQUAL, "Equal"},
    {KEY_GREATER, "Greater"},
    {KEY_QUESTION, "Question"},
    {KEY_AT, "At"},
    {KEY_A, "A"},
    {KEY_B, "B"},
    {KEY_C, "C"},
    {KEY_D, "D"},
    {KEY_E, "E"},
    {KEY_F, "F"},
    {KEY_G, "G"},
    {KEY_H, "H"},
    {KEY_I, "I"},
    {KEY_J, "J"},
    {KEY_K, "K"},
    {KEY_L, "L"},
    {KEY_M, "M"},
    {KEY_N, "N"},
    {KEY_O, "O"},
    {KEY_P, "P"},
    {KEY_Q, "Q"},
    {KEY_R, "R"},
    {KEY_S, "S"},
    {KEY_T, "T"},
    {KEY_U, "U"},
    {KEY_V, "V"},
    {KEY_W, "W"},
    {KEY_X, "X"},
    {KEY_Y, "Y"},
    {KEY_Z, "Z"},
    {KEY_BRACKETLEFT, "Bracketleft"},
    {KEY_BACKSLASH, "Backslash"},
    {KEY_BRACKETRIGHT, "Bracketright"},
    {KEY_ASCIICIRCUM, "Asciicircum"},
    {KEY_UNDERSCORE, "Underscore"},
    {KEY_QUOTELEFT, "Quoteleft"},
    {KEY_BRACELEFT, "Braceleft"},
    {KEY_BAR, "Bar"},
    {KEY_BRACERIGHT, "Braceright"},
    {KEY_ASCIITILDE, "Asciitilde"},
    {KEY_YEN, "Yen"},
    {KEY_SECTION, "Section"},
};

} // namespace ddd
