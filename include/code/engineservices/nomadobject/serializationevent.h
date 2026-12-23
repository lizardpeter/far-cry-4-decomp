// CSerializationEvent: a function of the object to call at this point of the member list, such as to finish loading.
#pragma once
#include "code/engineservices/nomadobject/member.h"

template <class Class, uint32 PropertyFlags> class CSerializationEvent : public CMemberBase {
public:
    using Function = void (Class::*)();

    __forceinline CSerializationEvent(Function function)
        : CMemberBase("SerializationEvent", PropertyFlags), m_function(function) {}

    void Load(CNomadObject* parent, const ISerializableNode*) override {  // line 31
        if constexpr (PropertyFlags & ePropertyLoad)
            (static_cast<Class*>(parent)->*m_function)();
    }
    void Save(const CNomadObject* parent, ISerializableNode*) override {  // line 40
        if constexpr (PropertyFlags & ePropertySave)
            ((Class*)static_cast<const Class*>(parent)->*m_function)();
    }
    void LoadState(CNomadObject* parent, const ISerializableNode*) override {
        if constexpr (PropertyFlags & ePropertyLoadState)
            (static_cast<Class*>(parent)->*m_function)();
    }
    void SaveState(const CNomadObject* parent, ISerializableNode*) override {
        if constexpr (PropertyFlags & ePropertySaveState)
            ((Class*)static_cast<const Class*>(parent)->*m_function)();
    }
    void GetUiInfo(const CNomadObject* parent, const XmlNodeRef&) override {  // line 67
        if constexpr (PropertyFlags & ePropertyUiInfo)
            ((Class*)static_cast<const Class*>(parent)->*m_function)();
    }

private:
    Function m_function;  // the Xbox 360 build also has a name for its profiler
};
