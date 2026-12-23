// The setters CBinaryNode and CBinaryNodeV2 have in common, over their setAttrSizeof, setAttrIntrinsic, setAttrVector
// and setAttrCRC. Included with BINARY_NODE defined as the class. Addresses are CBinaryNode's.

#define NODE_SETTER(call, ...)                                                                                         \
    void BINARY_NODE::setAttr(const CSerializationID& keyID, __VA_ARGS__ value) { call; }
#define SIZEOF(...) NODE_SETTER(setAttrSizeof(keyID, value), __VA_ARGS__)
#define VECTOR(...) NODE_SETTER(setAttrVector(keyID, value), const ndVector<__VA_ARGS__>&)
#define RAW(N, ...) NODE_SETTER(setAttrSizeof(keyID, (const RawAttribute<N>&)value), const __VA_ARGS__&)

SIZEOF(bool)            // 180039530  code/core/serialization/binarynodecommonsetters.inc.h:27, the three folded
SIZEOF(char)
SIZEOF(unsigned char)
SIZEOF(short)           // 180039540  :30, the two folded
SIZEOF(unsigned short)
SIZEOF(int)             // 180039550  :32, the four folded
SIZEOF(unsigned int)
SIZEOF(long)
SIZEOF(unsigned long)
SIZEOF(uint64)          // 180039560
SIZEOF(float)           // 180039570  :37
NODE_SETTER(setAttr(keyID, (const float&)value), const ndAngle<float>&)                // 180023670  :41
NODE_SETTER(setAttr(keyID, (const ndVec_tpl<float, 3>&)value), const ndAngle3<float>&) // 180023810  :42
SIZEOF(const ndVec_tpl<float, 2>&)  // 180039580  :46
SIZEOF(const ndVec_tpl<int, 2>&)    // 1800395B0  :47
SIZEOF(const ndVec_tpl<float, 3>&)  // 1800395E0  :48
SIZEOF(const ndVec_tpl<int, 3>&)    // 180039620  :49
NODE_SETTER(setAttrIntrinsic(keyID, value), const ndVec_tpl<float, 4>&)       // 180039650  folded with Quaternion4
RAW(4, ndVec_tpl<int, 4>)           // 180039660  :51
NODE_SETTER(setAttrIntrinsic(keyID, value), const Gear::Quaternion4<float>&)  // 180039650
RAW(4, CAABBox2D)                   // 1800396A0  :53
RAW(6, CAABBox)                     // 1800396F0  :54
NODE_SETTER(setAttrIntrinsic(keyID, value), const Matrix44_tpl<float>&)            // 180039750  :55
VECTOR(unsigned char)               // 180039760  :59, folded by element size
VECTOR(signed char)
VECTOR(unsigned short)              // 180039770  :61
VECTOR(short)
VECTOR(int)                         // 180039780  :63
VECTOR(unsigned long)
VECTOR(uint64)                      // 180039790  :65
VECTOR(float)                       // 1800397A0  :66
VECTOR(ndVec_tpl<float, 2>)         // 1800397B0  :67
VECTOR(ndVec_tpl<float, 3>)         // 1800397C0  :68
VECTOR(ndVec_tpl<int, 2>)           // 1800397D0  :69
VECTOR(ndVec_tpl<int, 3>)           // 1800397E0  :70
NODE_SETTER(setAttrCRC(keyID, value), const CStringID&)        // 1800397F0  :79, folded with the next
NODE_SETTER(setAttrCRC(keyID, value), const CNoCaseStringID&)
NODE_SETTER(setAttrCRC(keyID, value), const CPathID&)          // 180039800  :81

// Binary data has nothing to encode and floats keep every bit, so these are the plain setters.
#define FORWARD(name, ...)                                                                                             \
    void BINARY_NODE::name(const CSerializationID& keyID, const __VA_ARGS__& value) { setAttr(keyID, value); }
FORWARD(setAttrEncode64, ndVector<unsigned char>)   // 180DFF000  :100
FORWARD(setAttrEncode64, ndVector<unsigned short>)  // 18001D660  :101
FORWARD(setAttrEncode64, ndVector<short>)           // 18001D730  :102
FORWARD(setAttrEncode64, ndVector<int>)             // 18001D670  :103
FORWARD(setAttrEncode64, ndVector<unsigned long>)   // 180636E20  :104
FORWARD(setAttrEncode64, ndVector<uint64>)          // 18001D740  :105
FORWARD(setAttrEncode64, ndVector<float>)           // 18001D680  :106
FORWARD(setAttrPrecise, ndVec_tpl<float, 3>)        // 18001D690
FORWARD(setAttrPrecise, CAABBox)                    // 18001D750  :109
FORWARD(setAttrPrecise, CAABBox2D)                  // 18001D6A0  :110

#undef NODE_SETTER
#undef SIZEOF
#undef VECTOR
#undef RAW
#undef FORWARD
