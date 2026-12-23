// CEngineServices::Update. The rest of code/engineservices/engineservices.cpp isn't here yet.
#include "code/engineservices/engineservices.h"
#include "code/engineservices/timer/timer.h"

class CInput {
    FC4_SINGLETON(CInput)
    void Update();
};
class CScriptSystem {
    FC4_SINGLETON(CScriptSystem)
    void Update(float gameTime, float frameTime, int unk_2);
};
class CRequestManager {
    FC4_SINGLETON(CRequestManager)
    void Update(bool unk_0);
};
class CDirectoryChangeNotifier {
public:
    static CDirectoryChangeNotifier& GetInstance();
    void Update();
};

// 1800E7040  code/engineservices/engineservices.cpp:244
void CEngineServices::Update(bool updateScripts) {
    CTimer::GetInstance()->Update();
    CInput::GetInstance()->Update();
    if (updateScripts) {
        CScriptSystem::GetInstance()->Update(CTimer::GetInstance()->GetGameTime(),
                                             CTimer::GetInstance()->GetFrameGameTime(), 0);
    }
    CRequestManager::GetInstance()->Update(false);
    CDirectoryChangeNotifier::GetInstance().Update();
}
