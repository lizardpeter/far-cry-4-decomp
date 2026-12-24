#include "code/engineservices/input/hid/hidinputmanager.h"

namespace HID {
// P0022 (B0024). 180096A70  hidinputmanager.cpp:1013  A character that isn't kept no longer pushes the oldest one out.
void InputManager::AddKeyboardCharacter(WCHAR character) {
    if (character < ' ' && character != '\b' && character != '\r' && character != '\n' && character != '\t')
        return;
    if (m_KeyboardCharacterCount >= KEYBOARD_CHARACTERS_MAX_COUNT) {
        memmove(m_KeyboardCharacter, m_KeyboardCharacter + 1, sizeof(m_KeyboardCharacter) - sizeof(WCHAR));
        --m_KeyboardCharacterCount;
    }
    m_KeyboardCharacter[m_KeyboardCharacterCount++] = character == '\n' ? '\r' : character;
}
}  // namespace HID
