// No blur: motion blur and depth of field are off unless fc4_enhanced.ini turns them on again. Then the game's own option
// for motion blur decides, as before. Both are asked for in each frame, so nothing of them is drawn at all.
#include "runtime/settings.h"

// --- P0097: asked by the pass itself (1802A2EA0) and by the one that resolves the picture with it (180344230). The
// options menu sets it (180F31550).
static int g_optionOff;
void SetMotionBlurOff(int off) __asm__("?GFX_SetForceDisableMotionBlur@@YAXH@Z");
void SetMotionBlurOff(int off) { g_optionOff = off; }
int MotionBlurOff() __asm__("?GFX_GetForceDisableMotionBlur@@YAHXZ");
int MotionBlurOff() { return !g_settings.motion_blur || g_optionOff; }

// --- P0098: asked by CPostFxDepthOfFieldRenderer::GetDisableDepthOfField (18027EE30). Nothing in the game sets it.
int DepthOfFieldOff() __asm__("?GFX_GetForceDisableDepthOfField@@YAHXZ");
int DepthOfFieldOff() { return !g_settings.depth_of_field; }
