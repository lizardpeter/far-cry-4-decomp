"""Each XML implementation creates one sentinel, to be released once at exit."""
from test_core_xml import DOCUMENTS, in_memory
from test_core_xml_node import HEAP, LEAF, make


def sentinels(cls, access):
    getter = f"?getInvalidNode@{cls}@@{access}EBAAEBVXmlConstNodeRef@@XZ"
    local = f"?s_invalidNode@?1?{getter}@4V3@B"
    destroy = f"??__Fs_invalidNode@?1?{getter}@YAXXZ"

    def node(w, refs):
        return make(w, LEAF, refs) if cls == "CXmlNode" else in_memory(w, DOCUMENTS[0], refs)

    def get(again):
        def setup(w):
            obj = node(w, 1)
            if again:
                w.m.call(w.here(getter), [obj], "ptr")
            return [obj]
        return setup

    def release(refs):
        def setup(w):
            w.u64(w.va(local), node(w, refs) if refs else 0)
            return []
        return setup

    return [
        {"name": getter, "ret": "ptr", "fakes": {**HEAP, "atexit": lambda r: 0},
         "observe": {"atexit": 1}, "inputs": [get(False), get(True)]},
        {"name": destroy, "ret": "void", "fakes": HEAP, "observe": {f"?Release@{cls}@@UEBAXXZ": 1},
         "inputs": [release(n) for n in (0, 1, 2)]},
    ]


CASES = sentinels("CXmlNode", "Q") + sentinels("CReadOnlyXmlNode", "A")
