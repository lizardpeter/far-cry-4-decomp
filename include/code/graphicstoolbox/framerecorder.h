// CFrameRecorder's interface: it saves frames to a file (partial).
#pragma once
#include "code/core/containers/string.h"
#include "code/graphicstoolbox/device3d/surface.h"

class CFrameRecorderBase {
public:
    enum ECaptureMode : int;

    virtual bool StartCapture();
    virtual void StopCapture();
    virtual void CopyBuffer(Device3D::CTexture* texture, const ndStringBase<char>& name);  // +018
    virtual void CopyBuffer(CSmartPtr<Device3D::CSurface> surface, const ndStringBase<char>& name, bool unused,
                            ECaptureMode mode);  // +010: overloads are in reverse order
    virtual bool IsCapturing();
};

class CFrameRecorder : public CFrameRecorderBase {
public:
    __forceinline static CFrameRecorder* GetInstance() { return ms_instance; }

protected:
    FC4_EXTERN_MEMBER CFrameRecorder* ms_instance;
};
