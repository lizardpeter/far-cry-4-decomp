"""cJSON, the revision of 19 August 2013 (UbiServices, the game's JsonNode): src/external/cJSON"""
import struct

from libfixtures import Scene, cases

STRANGE = b'{"u":"\\u0041\\u00e9\\u20AC\\ud83d\\uDE00\\ud83dx\\ud83d\\u0041\\udc00\\u0000\\uzzzz\\u1G\\u12\\u123 ","s":"\\b\\f\\n\\r\\t\\\\\\"\\/\\q"}'
NUMBERS = [b"0", b"-0", b"1", b"-12", b"2147483647", b"2147483648", b"-2147483648", b"-2147483649", b"0.5", b"-1.25e2", b"1E+3",
           b"2e-3", b"1e-7", b"123456789012", b"1.5e10", b"1e59", b"1e60", b"3.14159265", b"0.1", b"12.", b"5e", b"00012", b"7e5x"]
TEXTS = [b"null", b"true", b" \t\r\nfalse", b'""', b'"text"', b"[]", b"{}", b"[ ]", b"{ }", b"[1,2 , 3]", b'{"a":1,"b":[true,null]}',
         b'{ "Name" : "x" , "list" : [ {} , [] , {"deep":{"er":[[["end"]]]}} ] }', STRANGE, b"[" + b",".join(NUMBERS) + b"]"]
BAD = [b"", b"nul", b"[1", b"[1 2]", b"[1,", b"[,]", b"{", b'{"a"', b'{"a":', b'{"a":1', b'{"a":1 "b"', b"{1:2}", b'{"a":1,', b'{"a" 1}',
       b"'x'", b'"no end', b'{"a":x}', b'[1,{"b":}]', b"tru", b"-", b"[-]", b'{"a":1,"b":}', b'{"a":1,2']


def parsing(text, *then):
    def play(w, call):
        root = call("cJSON_Parse", [w.alloc(text + b"\0") if text is not None else 0])
        for name, *args in then:
            args = [w.cstr(a) if isinstance(a, bytes) else a for a in args]
            result = call(name, [root, *args])
            if name == "cJSON_Duplicate":
                call("cJSON_PrintUnformatted", [result])
                call("cJSON_Delete", [result])
        if root:
            call("cJSON_Print", [root])
            call("cJSON_PrintUnformatted", [root])
            call("cJSON_Duplicate", [root, 1])
            call("cJSON_Delete", [root])
    return Scene(play)


def built(w, call):
    root = call("cJSON_CreateObject", [])
    call("cJSON_InitHooks", [0])
    for name in ("cJSON_CreateNull", "cJSON_CreateTrue", "cJSON_CreateFalse", "cJSON_CreateArray", "cJSON_CreateObject"):
        call("cJSON_AddItemToObject", [root, w.cstr(name), call(name, [])])
    for i, v in enumerate((0.0, 1.0, -7.5, 2147483647.0, 1e20, 0.1 + 0.2)):
        call("cJSON_AddItemToObject", [root, w.cstr(f"n{i}"), call("cJSON_CreateNumber", [("d", v)])])
    odd = bytes(range(1, 256))
    call("cJSON_AddItemToObject", [root, w.cstr("text"), call("cJSON_CreateString", [w.cstr(odd)])])
    ints = call("cJSON_CreateIntArray", [w.alloc(struct.pack("<4i", 1, -2, 3, 1 << 30)), 4])
    texts = call("cJSON_CreateStringArray", [w.alloc(struct.pack("<2Q", w.cstr("one"), w.cstr("two"))), 2])
    call("cJSON_AddItemToObject", [root, w.cstr("ints"), ints])
    call("cJSON_AddItemToObject", [root, w.cstr("ints"), texts])
    call("cJSON_AddItemToArray", [ints, call("cJSON_CreateIntArray", [0, 0])])
    call("cJSON_AddItemToArray", [ints, 0])
    call("cJSON_CreateStringArray", [0, 0])
    for n in range(-1, 7):
        call("cJSON_GetArrayItem", [ints, n & 0xFFFFFFFF])
    call("cJSON_GetArraySize", [ints])
    call("cJSON_GetArraySize", [root])
    text = call("cJSON_Print", [root])
    call("cJSON_FreePrintBuffer", [text])
    for key in ("TEXT", "none", "cjson_createnull", "Text", "text", "ints"):
        call("cJSON_GetObjectItem", [root, w.cstr(key)])
        got = call("cJSON_DetachItemFromObject", [root, w.cstr(key)])
        if got:
            call("cJSON_Delete", [got])
    call("cJSON_DeleteItemFromObject", [root, w.cstr("n3")])
    call("cJSON_DeleteItemFromObject", [root, w.cstr("n9")])
    copy = call("cJSON_Duplicate", [root, 0])
    call("cJSON_Duplicate", [0, 1])
    call("cJSON_Print", [copy])
    call("cJSON_Print", [0])
    call("cJSON_Delete", [root])


SCENES = {"cJSON": {
    **{f"text{i}": parsing(t, ("cJSON_Duplicate", 1)) for i, t in enumerate(TEXTS)},
    **{f"bad{i}": parsing(t) for i, t in enumerate(BAD)}, "none": parsing(None), "built": Scene(built),
    **{f"number{i}": parsing(n) for i, n in enumerate(NUMBERS)},
}}


def hooks(w):
    return [w.alloc(struct.pack("<QQ", 0x1234, 0x5678))]


CASES = cases("cJSON", SCENES["cJSON"], {
    "cJSON_InitHooks": [lambda w: [0], hooks, lambda w: [w.alloc(16)], lambda w: [w.alloc(struct.pack("<QQ", 0, 9))]]}, short=6)
DATA = [{"name": "cJSON/cJSON_blob:firstByteMark", "size": 7}]
