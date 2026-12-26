"""Resolve aligned type name literals that follow binary data in the PC executable."""
import re


def identifier_offset(data, rdata, text):
    """Accept only a unique, complete identifier in .rdata, never a suffix of another name."""
    if not re.fullmatch(rb"[A-Za-z_]\w{3,}", text):
        return None
    start, end = rdata
    literal = text + b"\0"
    at = data.find(literal, start, end)
    if at < 0 or at % 8 or data.find(literal, at + 1, end) >= 0:
        return None
    # The executable packs strings after float and integer constants. Avoid a match inside a
    # longer run of printable text even if a word starts there on an eight-byte boundary.
    if at != start:
        before = data[max(start, at - 4):at]
        if re.search(rb"\w$", before) or all(32 <= c < 127 for c in before):
            return None
    return at
