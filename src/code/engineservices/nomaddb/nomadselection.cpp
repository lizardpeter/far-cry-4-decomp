#include "code/engineservices/nomaddb/nomadselection.h"

namespace {
const char* DEFAULT_UNLISTED_ERROR = "Unavailable selection value";
}

static __forceinline CStringID* FindValue(ndVector<CStringID>& values, const CStringID& valueId) {  // our name
    CStringID* value = values.Begin();
    CStringID* end = values.End();
    while (value != end && !(*value == valueId))
        ++value;
    return value;
}

// 1800DC590  code/engineservices/nomaddb/nomadselection.cpp:7
CNomadSelection::CNomadSelection() {}

// 1800DD630  code/engineservices/nomaddb/nomadselection.cpp:18
void CNomadSelection::RegisterSelection(const CStringID& typeId, const char* prefix) {
    if (m_selections.Find(typeId))
        return;
    SSelection& selection = m_selections[typeId];
    selection.m_prefix = prefix;
    selection.m_unlistedError = DEFAULT_UNLISTED_ERROR;
}

// 1800C3EF0  code/engineservices/nomaddb/nomadselection.cpp:35
void CNomadSelection::RegisterSelectionUnlistedError(const CStringID& typeId, const char* error) {
    if (auto found = m_selections.Find(typeId))
        found->second.m_unlistedError = error;
}

// 1800C6250  code/engineservices/nomaddb/nomadselection.cpp:52
void CNomadSelection::AddSelection(const CStringID& typeId, const CStringID& valueId) {
    if (auto found = m_selections.Find(typeId)) {
        ndVector<CStringID>& values = found->second.m_values;
        if (FindValue(values, valueId) == values.End())
            *values.Append(1) = valueId;
    }
}

// 1800C3F70  code/engineservices/nomaddb/nomadselection.cpp:76
void CNomadSelection::Clear(const CStringID& typeId) {
    if (auto found = m_selections.Find(typeId))
        found->second.m_values.ClearAndFree();
}

// 1800C3FF0  code/engineservices/nomaddb/nomadselection.cpp:88
void CNomadSelection::RemoveSelection(const CStringID& typeId, const CStringID& valueId) {
    if (auto found = m_selections.Find(typeId)) {
        ndVector<CStringID>& values = found->second.m_values;
        CStringID* value = FindValue(values, valueId);
        if (value != values.End())
            values.LessItemsCopy(value, 1);
    }
}
