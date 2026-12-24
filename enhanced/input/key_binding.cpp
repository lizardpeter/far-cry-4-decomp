// P0118. Right Ctrl, Shift and Alt, keypad Enter and the key next to left Shift can be bound in the options menu.
// The game's own files for these classes aren't known.
#include "code/core/containers/string.h"
#include "code/engineservices/input/hid/hidinputmapper.h"
#include "external/gear/container/rbtree.h"
#include "runtime/enhanced.h"

namespace HID {
unsigned char GetPressedTwin();  // directinputkeyboard.cpp
}

class CFCXOptionUIBase {
public:
    virtual ~CFCXOptionUIBase();
    char unk_8[0x100];
};

class CFCXOptionUI : public CFCXOptionUIBase, public HID::IInputUpdateNotification {
public:
    virtual void UpdateNotification();

private:
    void ApplyRemapping(HID::DeviceType type, unsigned char input);
};

class CInputController {
public:
    struct SParseInputXML {  // the names of all inputs, by which the action maps and the profile know them
        SParseInputXML();
        char unk_0[0xC0];
        char m_keyboard[0x30];  // an ndMap<ndString, int>
    };
};

class SignalImageDatabase {
public:
    ndWString GetImageNameForHID(unsigned long hid) const;
};

FC4_ORIGINAL(void, OriginalUpdateNotification, "?UpdateNotification@CFCXOptionUI@@UEAAXXZ", void* self);
FC4_ORIGINAL(CInputController::SParseInputXML*, OriginalParseInputXML, "??0SParseInputXML@CInputController@@QEAA@XZ",
             CInputController::SParseInputXML* self);
FC4_ORIGINAL(void*, OriginalGetImageName, "?GetImageNameForHID@SignalImageDatabase@@QEBA?AV?$ndStringBase@G@@K@Z",
             const SignalImageDatabase* self, void* result, unsigned long hid);

enum { KEYPAD_ENTER = 0x58, KEY_BACKSLASH = 0x31, KEY_OEM_102 = 0x64 };  // HID usages

// 1814AC980, called each frame while the screen waits for a key
// The original asks for each of 94 keys, and these aren't among them. It would take them for their twins.
void CFCXOptionUI::UpdateNotification() {
    if (unsigned char key = HID::GetPressedTwin())
        ApplyRemapping(HID::DEVICE_TYPE_KEYBOARD, key);
    else
        OriginalUpdateNotification(static_cast<HID::IInputUpdateNotification*>(this));
}

// 18078E960  Keypad Enter is the only one of them without a name.
CInputController::SParseInputXML::SParseInputXML() {
    OriginalParseInputXML(this);
    (*(ndMap<ndString, int>*)m_keyboard)[ndString("NUMPADENTER")] = KEYPAD_ENTER;
}

// 18107DBC0  The key next to left Shift has no picture. The backslash is what is on it on most keyboards that have it.
ndWString SignalImageDatabase::GetImageNameForHID(unsigned long hid) const {
    if (hid == ((unsigned long)HID::DEVICE_TYPE_KEYBOARD << 16 | KEY_OEM_102))
        hid = (unsigned long)HID::DEVICE_TYPE_KEYBOARD << 16 | KEY_BACKSLASH;
    ndWString name;
    name.m_container.Release();
    OriginalGetImageName(this, &name, hid);
    return name;
}
