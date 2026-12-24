#include "code/graphicsrenderer/helpers/camerahelper.h"
#include "runtime/enhanced.h"

FC4_ORIGINAL(void, OriginalGetFovXY, "?GetFovXY@@YAXMMAEAM0@Z", float cameraFOV, float aspectRatio, float& fovX,
             float& fovY);

// P0081. 180164930
// Its one caller fits the sun's shadow cascades (18031DB00) to the scene camera's typical field of view, which is of a
// 16:9 picture. As everywhere else, a wider picture shows more at the sides, and the shadows have to reach there.
void GetFovXY(float cameraFOV, float aspectRatio, float& fovX, float& fovY) {
    OriginalGetFovXY(CCameraHelper::GetAspectAdjustedFOVFromWidescreenFOV(cameraFOV, aspectRatio), aspectRatio, fovX,
                     fovY);
}
