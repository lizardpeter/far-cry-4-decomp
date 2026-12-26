// How a member is described to the editor: written on its <Member> element by SaveDescription.
#pragma once
#include "code/core/xml/ixml.h"

struct UiGenericType {
    __forceinline UiGenericType() {}
    virtual ~UiGenericType() {;}  // Keep the base vtable store on destruction.
    DUNIA_NEW
    virtual void SetMemberName(const char*) {}
    virtual bool NeedUiInfo() const { return true; }
    virtual void SaveDescription(const XmlNodeRef&) {}
};
FC4_SIZE(UiGenericType, 8);

struct UiBasicType : UiGenericType {
    enum { eHidden = 1, eDisable = 2 };  // our names, from the attributes they write

    struct IMinMax {
        virtual ~IMinMax();
        virtual void SaveToXml(const XmlNodeRef& xmlNode) const = 0;
    };

    __forceinline UiBasicType() : m_UiFlags(0), m_minMax(nullptr), m_description(nullptr) {}
    void SaveDescription(const XmlNodeRef& xmlNode) override;

    uint32 m_UiFlags;
    IMinMax* m_minMax;
    const char* m_description;
};
FC4_SIZE(UiBasicType, 0x20);
