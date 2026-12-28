// The enhanced build's settings: [settings] of fc4_enhanced.ini, read once before any game code runs. A missing or
// unreadable value keeps the default here. A new setting is one line in ENHANCED_SETTINGS; the file written at the first
// start lists them all with their descriptions.
#pragma once

//  type   name                default  lowest  highest  description
#define ENHANCED_SETTINGS(X)                                                                                            \
    X(float, sensitivity,      1.5,    0.01,  100.0,  "Mouse sensitivity in Modern Warfare 2019's unit: degrees a count = 0.0066 x this. 1.5 at 3200 DPI is 28.9 cm for a full turn") \
    X(float, ads_sensitivity,  1.0,    0.01,  10.0,   "Multiplies sensitivity while aiming down sights. 1 keeps the same cm for a full turn at every zoom") \
    X(float, fov,              120.0,  60.0,  120.0,  "Field of view in Modern Warfare 2019's unit: degrees, horizontal, of a 16:9 picture") \
    X(int,   ads_fov_affected, 1,       0,      1,       "1: aiming down sights widens with fov, as MW2019's Affected. 0: the game's own zooms") \
    X(int,   max_fps,          0,       0,      1000,    "Frame rate limit. 0 is none") \
    X(int,   tick_rate,        120,     0,      240,     "Game updates a second, whatever the frame rate; what is drawn lies between the last two. Everybody in a match should have the same. 0: one update a frame") \
    X(int,   max_fps_unfocused, 30,     0,      1000,    "Frame rate limit while another window has the focus. 0 is none") \
    X(int,   refresh_rate,     0,       0,      1000,    "Refresh rate in exclusive full screen, in Hz. 0 is the highest the monitor offers at the chosen resolution") \
    X(int,   vsync,            0,       0,      1,       "Vertical synchronisation") \
    X(int,   late_latch,       1,       0,      1,       "Turn the view by the newest mouse movement just before the frame is drawn") \
    X(int,   motion_blur,      0,       0,      1,       "0: never. 1: as the game's own option says") \
    X(int,   depth_of_field,   0,       0,      1,       "Blurring what is out of focus. 0: never. 1: as the game does it") \
    X(int,   run_jobs_while_waiting, 0, 0,    1,       "1: a thread that waits for jobs runs some of them meanwhile. Not tried in play yet") \
    X(int,   reflex,           1,       0,      2,       "NVIDIA Reflex: 0 off, 1 on, 2 on with boost") \
    X(int,   renderer,         0,       0,      1,       "0: Direct3D 11. 1: Vulkan, not finished yet") \
    X(int,   commands,         0,       0,      1,       "For testing. 1: run the commands in fc4_command.txt")

struct EnhancedSettings {
#define X(type, name, initial, lowest, highest, text) type name;
    ENHANCED_SETTINGS(X)
#undef X
};
extern EnhancedSettings g_settings;

void LoadEnhancedSettings(const wchar_t* path);  // writes the file first if there is none
