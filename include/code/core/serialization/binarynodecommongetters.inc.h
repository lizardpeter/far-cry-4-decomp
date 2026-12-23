// The getters CBinaryNode, CBinaryNodeV2 and CReadOnlyBinaryNode_Fake have in common, over their GetAttributeData.
// Included with BINARY_NODE defined as the class. Addresses are CBinaryNode's. The stored size isn't compared with the
// type's: an attribute of another type is read as this one, past its end if it is shorter.

#define NODE_GETTER(...) bool BINARY_NODE::getAttr(const CSerializationID& keyID, __VA_ARGS__& value) const
#define COPY(N, unit, ...)                                                                                             \
    NODE_GETTER(__VA_ARGS__) {                                                                                         \
        uint32 size;                                                                                                   \
        const signed char* data = GetAttributeData(keyID, size);                                                       \
        if (!data)                                                                                                     \
            return false;                                                                                              \
        for (int i = 0; i < N; i++)                                                                                    \
            ((unit*)&value)[i] = ((const unit*)data)[i];                                                               \
        return true;                                                                                                   \
    }
#define VECTOR(...)                                                                                                    \
    NODE_GETTER(ndVector<__VA_ARGS__>) {                                                                               \
        uint32 size;                                                                                                   \
        const signed char* data = GetAttributeData(keyID, size);                                                       \
        if (!data)                                                                                                     \
            return false;                                                                                              \
        uint32 count = *(const uint32*)data;                                                                           \
        const __VA_ARGS__* from = (const __VA_ARGS__*)(data + sizeof(uint32));                                         \
        value.Resize(count);                                                                                           \
        for (uint32 i = 0; i < count; i++)                                                                             \
            value[i] = from[i];                                                                                        \
        return true;                                                                                                   \
    }

COPY(1, unsigned char, bool)            // 180030360  the three folded
COPY(1, unsigned char, char)
COPY(1, unsigned char, unsigned char)
COPY(1, unsigned short, short)          // 1800303B0  the two folded
COPY(1, unsigned short, unsigned short)
COPY(1, uint32, int)                    // 180030460  code/core/serialization/binarynodecommongetters.inc.h:135
COPY(1, uint32, unsigned int)           // folded with it, like the next two, float, CStringID and CNoCaseStringID
COPY(1, uint32, long)
COPY(1, uint32, unsigned long)
COPY(1, uint64, uint64)                 // 180030410
COPY(1, uint32, float)

// 180023B70  :145
NODE_GETTER(ndAngle<float>) {
    float radians;
    if (!getAttr(keyID, radians))
        return false;
    (float&)value = radians;
    return true;
}

// 180026230  :155
NODE_GETTER(ndAngle3<float>) {
    ndVec_tpl<float, 3> radians;
    if (!getAttr(keyID, radians))
        return false;
    (ndVec_tpl<float, 3>&)value = radians;
    return true;
}

COPY(2, uint32, ndVec_tpl<float, 2>)       // 1800304B0  folded with the next
COPY(2, uint32, ndVec_tpl<int, 2>)
COPY(3, uint32, ndVec_tpl<float, 3>)       // 180030510  folded with the next
COPY(3, uint32, ndVec_tpl<int, 3>)
COPY(4, uint32, ndVec_tpl<float, 4>)       // 180030570  :171, the four folded
COPY(4, uint32, ndVec_tpl<int, 4>)
COPY(4, uint32, Gear::Quaternion4<float>)
COPY(4, uint32, CAABBox2D)
COPY(6, uint32, CAABBox)                   // 1800305E0  :175
COPY(16, uint32, Matrix44_tpl<float>)      // 180030660  :176

VECTOR(unsigned char)        // 180034F80  :180, folded by element size and Resize
VECTOR(signed char)
VECTOR(unsigned short)       // 180035040
VECTOR(short)
VECTOR(int)                  // 180035100
VECTOR(unsigned long)
VECTOR(uint64)               // 1800351C0
VECTOR(float)                // 180035280  :187
VECTOR(ndVec_tpl<float, 2>)  // 1800392B0
VECTOR(ndVec_tpl<float, 3>)  // 180035340  :189
VECTOR(ndVec_tpl<int, 2>)    // 1800392B0
VECTOR(ndVec_tpl<int, 3>)    // 180039380  :191

// 18002A910  :198  The elements in place, unaligned, and their size in bytes.
const void* BINARY_NODE::getAttrVectorRawDataPtr(const CSerializationID& keyID, const uint32 sizeOfElement,
                                                 uint32& vectorSize) const {
    uint32 size;
    const signed char* data = GetAttributeData(keyID, size);
    if (!data)
        return nullptr;
    vectorSize = *(const uint32*)data * sizeOfElement;
    return data + sizeof(uint32);
}

// 180043C10  :226  The size counts the terminator; the terminator itself isn't read.
NODE_GETTER(ndStringBase<char>) {
    uint32 size;
    const signed char* data = GetAttributeData(keyID, size);
    if (!data)
        return false;
    value.Assign((const char*)data, size - 1);
    return true;
}

// 18002A970  :239  Points into the node.
NODE_GETTER(const char*) {
    uint32 size;
    const signed char* data = GetAttributeData(keyID, size);
    if (!data)
        return false;
    value = (const char*)data;
    return true;
}

COPY(1, uint32, CStringID)        // 180030460
COPY(1, uint32, CNoCaseStringID)

// 1800306D0  :254
NODE_GETTER(CPathID) {
    uint32 size;
    const signed char* data = GetAttributeData(keyID, size);
    if (!data)
        return false;
    value = CPathID(*(const uint64*)data);
    return true;
}

#define FORWARD(name, ...)                                                                                             \
    bool BINARY_NODE::name(const CSerializationID& keyID, __VA_ARGS__& value) const { return getAttr(keyID, value); }
FORWARD(getAttrEncode64, ndVector<unsigned char>)   // 18001D710
FORWARD(getAttrEncode64, ndVector<unsigned short>)  // 18001D990
FORWARD(getAttrEncode64, ndVector<short>)           // 18001D770
FORWARD(getAttrEncode64, ndVector<int>)             // 18001D720
FORWARD(getAttrEncode64, ndVector<unsigned long>)   // 18001D640
FORWARD(getAttrEncode64, ndVector<uint64>)          // 180447A40
FORWARD(getAttrEncode64, ndVector<float>)           // 18001D780  :295

// 18002A9C0  :303
bool BINARY_NODE::getAttrEncode64(const CSerializationID& keyID, unsigned char*& data, uint32& size) const {
    const signed char* content = GetAttributeData(keyID, size);
    if (!content)
        return false;
    data = (unsigned char*)content;
    return true;
}

FORWARD(getAttrPrecise, ndVec_tpl<float, 3>)  // 18001D790
FORWARD(getAttrPrecise, CAABBox)              // 18001D650
FORWARD(getAttrPrecise, CAABBox2D)            // 18001D7A0

#undef NODE_GETTER
#undef COPY
#undef VECTOR
#undef FORWARD
