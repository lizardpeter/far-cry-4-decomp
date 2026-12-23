# Serialization formats

As the code defines them; little-endian throughout. Checked by `tests/differential/test_core_serialization_*.py` and
`test_core_xml.py`, whose `write_file` and `binary` build such files; not yet compared with game data.

Two formats share the *packed size*: one byte below 0xFE is the size; 0xFF is followed by the size in 4 bytes. In node
files 0xFE and 4 bytes is a reference instead.

## Node files (`nbCF`, version 2)

A tree of nodes, each with a tag, attributes and children: `ISerializableNode` (`code/core/serialization`).

| Bytes | Header |
|---|---|
| 4 | 0x4643626E. Written last: 0 until the file is complete |
| 2 | version, 2 |
| 2 | flags; bit 0: debug strings |
| 4 | unique nodes |
| 4 | links to children (each parent's child count, summed over the unique nodes) |

Then the root node. A node is:

- packed size: number of children. **0xFE and n: the same node as the n-th one stored** (from 0, in file order), and
  nothing more.
- 4 bytes: the tag's CRC-32 (`CStringID`). With debug strings, the name's length in 4 bytes and the name follow, and
  the name's own CRC is used; a name of 512 bytes or more is skipped. This build's writers never set the flag.
- packed size: number of attributes. Each is its name's CRC-32, then its size (packed) and content. **0xFE and d: the
  content is that of an earlier attribute**, whose size stands d bytes before the 0xFE.
- the children, in order.

Saving (`CBinaryNode::SaveToFile`) finds equal subtrees and equal contents of 8 bytes or more by MD5.

Several such files can follow each other in one (`AppendToFileAsChild`): the later roots are further children of the
first. `CBinaryNode` reads that. `CReadOnlyBinaryNode` doesn't, except when the first root has no children (bugs).

Attribute contents carry no type; a getter reads what it expects and doesn't check the size.

| Type | Content |
|---|---|
| numbers, bool, angles (radians) | the value |
| vectors, quaternions, boxes, matrix | their floats or integers in order (box: min, max) |
| `ndVector` | count in 4 bytes, then the elements |
| string | characters and a null |
| `CStringID`, `CNoCaseStringID`; `CPathID` | the CRC: 4 bytes; 8 bytes |
| XML | a binary XML document (first byte 0) or XML text |

`Encode64`, `Precise` and `Hex` variants store the same: they differ in text nodes only.

In memory, `CBinaryNode` owns and edits a tree. `CReadOnlyBinaryNode` keeps the file as it is and builds an index over
it: per unique node a `CReadOnlyBinaryNode_Fake` (0x28 bytes), then the distances to its children. Each node remembers
where the last attribute search stopped, so reading attributes in stored order is fast, and reading one node from two
threads is not safe. `CBinaryNodeV2` has a third in-memory form and stores the same format.

## Binary XML

`CReadOnlyXmlNode` (`code/core/xml/readonlyxml.cpp`). The first byte tells it from text.

- 1 byte: 0. 1 byte: version, written as 0 and not checked.
- packed sizes: bytes of the dictionary, nodes, attributes (0xFE is read like 0xFF).
- the root node: packed sizes of tag, content, number of attributes, number of children; per attribute its type
  (always 0), name and value; then the children. Tags, contents, names and values are offsets in the dictionary.
- the dictionary: null-terminated strings, each once.

A name's offset has 24 bits, signed, in memory: a dictionary can hold names in its first 8 MB only. Tag and attribute
names compare without case. Loading makes one block: `CReadOnlyXml`, the nodes and their arrays, the dictionary. All
references to its nodes count on that block.

XML text stores binary attributes as Base64 (`code/core/xml/base64.cpp`), without white space.
