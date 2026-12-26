// CNomadSelection: lists of allowed values, for members that hold one of them.
#pragma once
#include "code/core/containers/hashmap.h"
#include "code/core/containers/vector.h"
#include "code/core/strings/stringid.h"

class CNomadSelection {
public:
    DUNIA_NEW

    struct SSelection {
        const char* m_prefix;
        const char* m_unlistedError;
        ndVector<CStringID> m_values;
    };

    void RegisterSelection(const CStringID& typeId, const char* prefix);
    void RegisterSelectionUnlistedError(const CStringID& typeId, const char* error);
    void AddSelection(const CStringID& typeId, const CStringID& valueId);
    void RemoveSelection(const CStringID& typeId, const CStringID& valueId);
    void Clear(const CStringID& typeId);

protected:
    CNomadSelection();
    virtual ~CNomadSelection() {;}  // Keep the vtable store on destruction.

private:
    ndHashMap<CStringID, SSelection> m_selections;
};
FC4_SIZE(CNomadSelection, 0x28);
