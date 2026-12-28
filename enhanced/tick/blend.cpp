#include "tick/blend.h"
#include "code/core/math/matrix.h"
#include "code/graphicsdatabase/scenegraph/scenecamera.h"
#include "code/graphicsdatabase/scenegraph/scenerendererconfig.h"
#include "tick/tick.h"

extern "C" __declspec(dllimport) void* GetProcessHeap();
extern "C" __declspec(dllimport) void* HeapAlloc(void* heap, uint32 flags, uint64 size);
extern "C" __declspec(dllimport) int HeapFree(void* heap, uint32 flags, void* memory);
FC4_CRT float sqrtf(float x);
FC4_CRT float sinf(float x);
FC4_CRT float cosf(float x);
FC4_CRT float acosf(float x);
FC4_CRT float asinf(float x);
FC4_CRT float atan2f(float y, float x);

// --- the scene objects that can move (code/graphicsdatabase/scenetransform.h, scenegraph/sceneskeleton.h; partial)
class CSceneTransform : public CSceneObject {
public:
    FC4_EXTERN_MEMBER CSceneObjectTypeInfo<CSceneTransform> ms_typeInfo;

    alignas(16) float m_matrix[16];  // our names: rows, the last one the place
    float m_offset[3];               // what the place lost to rounding
};
FC4_OFFSET(CSceneTransform, m_offset, 0x50);

class CSceneSkeleton : public CSceneObject {
public:
    FC4_EXTERN_MEMBER CSceneObjectTypeInfo<CSceneSkeleton> ms_typeInfo;

    float* m_bones;  // 16 for each
    uint32 m_boneCount;
};
struct RendererConfig {  // CSceneRendererConfig as the times in it need it
    FC4_EXTERN_MEMBER CSceneObjectTypeInfo<CSceneRendererConfig> ms_typeInfo
        __asm__("?ms_typeInfo@CSceneRendererConfig@@2V?$CSceneObjectTypeInfo@VCSceneRendererConfig@@@@A");
};

namespace Blend {
// CSceneObjectContainer's bookkeeping, one for each index (partial; our names)
struct Slot {
    void* spare;
    uint32 time : 24;
    uint32 isHandedOver : 1;  // nobody has written to the original since
    uint32 isDestroyed : 1;
    uint32 isUsed : 1;
    uint32 unk_3 : 5;
};
template <class T> struct Nodes {
    T** nodes;
    uint32 count, unk_C;
    unsigned char* generations;
};
template <class T> struct Container {
    char unk_00[0x10];
    Nodes<T>* originals;
    Nodes<T>* copies;
    char unk_20[0x48 - 0x20];
    Slot* slots;
    uint32 slotCount;
};

static void* Allocate(uint64 size) { return HeapAlloc(GetProcessHeap(), 0, size); }
static void Free(void* memory) {
    if (memory)
        HeapFree(GetProcessHeap(), 0, memory);
}

static float Mix(float a, float b, float share) { return a + (b - a) * share; }

static float LengthOf(const float* v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }

// From one direction to the other along the shortest way, evenly
static void MixDirection(const float* a, const float* b, float share, float* out) {
    float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    float left = 1.0f - share, done = share;
    if (dot < 0.9999f && dot > -0.99f) {
        const float angle = acosf(dot), scale = 1.0f / sinf(angle);
        left = sinf(left * angle) * scale;
        done = sinf(done * angle) * scale;
    }
    for (int i = 0; i < 3; ++i)
        out[i] = a[i] * left + b[i] * done;
    const float length = LengthOf(out);
    if (length > 0.0f)
        for (int i = 0; i < 3; ++i)
            out[i] /= length;
}

static float MixAngle(float a, float b, float share) {
    constexpr float ROUND = 2.0f * 3.14159265f;
    float turn = b - a;
    turn += turn > 0.5f * ROUND ? -ROUND : turn < -0.5f * ROUND ? ROUND : 0.0f;
    return a + turn * share;
}

// A view as what turns it: yaw about the world's z, then pitch, then roll. A hand on a mouse moves the first two evenly, not
// the direction along the shortest way.
struct View {
    float yaw, pitch, roll;

    static bool Take(const float* front, const float* up, View& out) {
        if (!(front[2] > -0.9998f && front[2] < 0.9998f))
            return false;  // straight up or down there is no yaw
        out.yaw = atan2f(-front[0], front[1]);
        out.pitch = asinf(front[2]);
        const float c = cosf(out.yaw), s = sinf(out.yaw), upright = cosf(out.pitch), back = sinf(out.pitch);
        out.roll = atan2f(up[0] * c + up[1] * s, up[0] * s * back - up[1] * c * back + up[2] * upright);
        return true;
    }
    void Give(float* front, float* up) const {
        const float c = cosf(yaw), s = sinf(yaw), upright = cosf(pitch), back = sinf(pitch), lean = sinf(roll), stand = cosf(roll);
        front[0] = -s * upright;
        front[1] = c * upright;
        front[2] = back;
        up[0] = c * lean + s * back * stand;
        up[1] = s * lean - c * back * stand;
        up[2] = upright * stand;
    }
};

static bool IsFar(const float* a, const float* b, float speed) {  // metres a second
    const float way[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    return !(LengthOf(way) <= speed * (float)Ticks::GetLength());
}

// Each kind: what of it is blended, as so many floats, and what is a jump instead of a movement.
struct Transforms {
    using Object = CSceneTransform;
    static CSceneObjectContainer<Object>& List() { return Object::ms_typeInfo.m_objectList; }
    static uint32 Count(const Object&) { return 19; }
    static void Read(const Object& object, float* to) {
        memcpy(to, object.m_matrix, sizeof(object.m_matrix));
        memcpy(to + 16, object.m_offset, sizeof(object.m_offset));
    }
    static void Write(Object& object, const float* from) {
        memcpy(object.m_matrix, from, sizeof(object.m_matrix));
        memcpy(object.m_offset, from + 16, sizeof(object.m_offset));
    }
    // The axes keep their lengths, which are the object's size, while they turn.
    static void Between(const float* a, const float* b, uint32, float share, float* out) {
        for (int row = 0; row < 3; ++row) {
            const float *from = a + 4 * row, *to = b + 4 * row;
            float* axis = out + 4 * row;
            for (int i = 0; i < 4; ++i)
                axis[i] = Mix(from[i], to[i], share);
            const float length = LengthOf(axis), wanted = Mix(LengthOf(from), LengthOf(to), share);
            if (length > 0.0f)
                for (int i = 0; i < 3; ++i)
                    axis[i] *= wanted / length;
        }
        for (int i = 12; i < 19; ++i)
            out[i] = Mix(a[i], b[i], share);
    }
    static bool IsJump(const float* a, const float* b, uint32) { return IsFar(a + 12, b + 12, 600.0f); }
};

struct Skeletons {
    using Object = CSceneSkeleton;
    static CSceneObjectContainer<Object>& List() { return Object::ms_typeInfo.m_objectList; }
    static uint32 Count(const Object& object) { return object.m_boneCount * 16; }
    static void Read(const Object& object, float* to) { memcpy(to, object.m_bones, Count(object) * 4ull); }
    static void Write(Object& object, const float* from) { memcpy(object.m_bones, from, Count(object) * 4ull); }
    static void Between(const float* a, const float* b, uint32 count, float share, float* out) {
        for (uint32 i = 0; i < count; ++i)
            out[i] = Mix(a[i], b[i], share);
    }
    static bool IsJump(const float* a, const float* b, uint32) { return IsFar(a + 12, b + 12, 600.0f); }
};

struct Cameras {
    using Object = CSceneCamera;
    enum { FOVS = 0, PLACE = 6, FRACTIONS = 9, FRONT = 12, UP = 15, RIGHT = 18, ANGLES = 21, COUNT = 24 };
    static CSceneObjectContainer<Object>& List() { return Object::ms_typeInfo.m_objectList; }
    static uint32 Count(const Object&) { return COUNT; }
    static void Read(const Object& object, float* to) {
        memcpy(to + FOVS, &object.m_currentFOV, 6 * 4);  // and the two after it
        memcpy(to + PLACE, &object.m_position, 18 * 4);  // to the angles
    }
    static void Write(Object& object, const float* from) {
        memcpy(&object.m_currentFOV, from + FOVS, 6 * 4);
        memcpy(&object.m_position, from + PLACE, 18 * 4);
    }
    static void Between(const float* a, const float* b, uint32, float share, float* out) {
        for (int i = 0; i < FRONT; ++i)
            out[i] = Mix(a[i], b[i], share);
        View from, to;
        if (memcmp(a + FRONT, b + FRONT, 9 * 4) == 0) {
            memcpy(out + FRONT, b + FRONT, 9 * 4);
        } else if (View::Take(a + FRONT, a + UP, from) && View::Take(b + FRONT, b + UP, to)) {
            View({MixAngle(from.yaw, to.yaw, share), MixAngle(from.pitch, to.pitch, share), MixAngle(from.roll, to.roll, share)})
                .Give(out + FRONT, out + UP);
            const float *f = out + FRONT, *u = out + UP;
            const float side[3] = {f[1] * u[2] - f[2] * u[1], f[2] * u[0] - f[0] * u[2], f[0] * u[1] - f[1] * u[0]};
            const float sign = side[0] * b[RIGHT] + side[1] * b[RIGHT + 1] + side[2] * b[RIGHT + 2] < 0.0f ? -1.0f : 1.0f;
            for (int i = 0; i < 3; ++i)
                out[RIGHT + i] = side[i] * sign;
        } else {
            for (int i = FRONT; i < ANGLES; i += 3)
                MixDirection(a + i, b + i, share, out + i);
        }
        for (int i = ANGLES; i < COUNT; ++i)
            out[i] = MixAngle(a[i], b[i], share);
    }
    // A cut to another place or another direction. A hand on a mouse doesn't get to a quarter turn in a tick.
    static bool IsJump(const float* a, const float* b, uint32) {
        return IsFar(a + PLACE, b + PLACE, 300.0f) || a[FRONT] * b[FRONT] + a[FRONT + 1] * b[FRONT + 1] + a[FRONT + 2] * b[FRONT + 2] < 0.0f;
    }
};
FC4_OFFSET(CSceneCamera, m_currentFOV, 0x14);
FC4_OFFSET(CSceneCamera, m_angles, 0x90);

// The times that the shaders animate water, plants and materials by
struct Times {
    using Object = CSceneRendererConfig;
    static CSceneObjectContainer<Object>& List() { return RendererConfig::ms_typeInfo.m_objectList; }
    static uint32 Count(const Object&) { return 4; }
    static void Read(const Object& object, float* to) { memcpy(to, &object.m_synchedGameTime, 16); }
    static void Write(Object& object, const float* from) { memcpy(&object.m_synchedGameTime, from, 16); }
    static void Between(const float* a, const float* b, uint32 count, float share, float* out) {
        for (uint32 i = 0; i < count; ++i)
            out[i] = Mix(a[i], b[i], share);
    }
    static bool IsJump(const float* a, const float* b, uint32) { return !(b[0] >= a[0] && b[0] - a[0] < 1.0f); }
};

template <class Kind> class Movers {
public:
    using Object = typename Kind::Object;

    // What was written to since the last tick is looked at. The first time that an object moves, the renderer's copy still says
    // where it was.
    void EndTick() {
        Container<Object>& list = reinterpret_cast<Container<Object>&>(Kind::List());
        for (uint32 i = 0; i < m_count; ++i) {
            Mover& mover = m_movers[i];
            memcpy(mover.before, mover.now, mover.count * 4ull);
            mover.isJump = false;
        }
        if (!list.originals || !list.slots)
            return;
        Reserve(list.slotCount);
        for (uint32 index = 0; index < list.slotCount; ++index) {
            const Slot& slot = list.slots[index];
            if (!slot.isUsed || slot.isHandedOver || slot.isDestroyed || !list.originals->nodes[index])
                continue;
            const Object& object = *list.originals->nodes[index];
            const uint32 count = Kind::Count(object);
            Mover* mover = Find(index);
            if (mover && (mover->generation != list.originals->generations[index] || mover->count != count)) {
                Drop(mover);
                mover = nullptr;
            }
            if (!count)
                continue;
            float* now = Scratch(count);
            Kind::Read(object, now);
            if (!mover) {
                const Object* old = index < list.copies->count ? list.copies->nodes[index] : nullptr;
                if (!old || old == &object || list.copies->generations[index] != list.originals->generations[index] ||
                    Kind::Count(*old) != count)
                    continue;  // new
                float* before = Scratch(2 * count) + count;
                Kind::Read(*old, before);
                if (memcmp(before, before - count, count * 4ull) == 0)
                    continue;
                mover = Add(index, list.originals->generations[index], count);
                memcpy(mover->before, before, count * 4ull);
                now = before - count;
            }
            memcpy(mover->now, now, count * 4ull);
            mover->isJump = Kind::IsJump(mover->before, mover->now, count);
        }
    }

    void Show(float share) {
        for (uint32 i = 0; i < m_count;) {
            Mover& mover = m_movers[i];
            Object* object = Write(mover);
            if (!object) {
                Drop(&mover);  // the last one is here now
                continue;
            }
            const bool rests = memcmp(mover.before, mover.now, mover.count * 4ull) == 0;
            if (mover.isJump || rests) {
                Kind::Write(*object, mover.now);
            } else {
                float* between = Scratch(mover.count);
                Kind::Between(mover.before, mover.now, mover.count, share, between);
                Kind::Write(*object, between);
            }
            if (rests) {
                Drop(&mover);
                continue;
            }
            mover.isShown = true;
            ++i;
        }
    }

    void Restore() {
        for (uint32 i = 0; i < m_count; ++i) {
            Mover& mover = m_movers[i];
            if (!mover.isShown)
                continue;
            mover.isShown = false;
            if (Object* object = Write(mover))
                Kind::Write(*object, mover.now);
        }
    }

    void Forget() {
        Restore();
        while (m_count)
            Drop(&m_movers[m_count - 1]);
    }

    const float* IsMoving(uint32 index, bool& isJump) {
        const Mover* mover = Find(index);
        isJump = mover && mover->isJump;
        return mover ? mover->now : nullptr;
    }

private:
    struct Mover {
        float *before, *now;  // one block
        uint32 index, count;
        unsigned char generation;
        bool isJump, isShown;
    };
    Mover* m_movers;
    uint32 m_count, m_room;
    uint32* m_ofIndex;  // the number of an index's mover, and 1; 0 for none
    uint32 m_indexRoom;
    float* m_scratch;
    uint32 m_scratchRoom;

    float* Scratch(uint32 count) {  // what is in it stays
        if (count > m_scratchRoom) {
            float* more = (float*)Allocate(count * 2 * 4ull);
            if (m_scratch)
                memcpy(more, m_scratch, m_scratchRoom * 4ull);
            Free(m_scratch);
            m_scratch = more;
            m_scratchRoom = count * 2;
        }
        return m_scratch;
    }
    void Reserve(uint32 indices) {
        if (indices <= m_indexRoom)
            return;
        uint32* more = (uint32*)Allocate(indices * 2 * 4ull);
        memset(more, 0, indices * 2 * 4ull);
        if (m_ofIndex)
            memcpy(more, m_ofIndex, m_indexRoom * 4ull);
        Free(m_ofIndex);
        m_ofIndex = more;
        m_indexRoom = indices * 2;
    }
    Mover* Find(uint32 index) { return index < m_indexRoom && m_ofIndex[index] ? &m_movers[m_ofIndex[index] - 1] : nullptr; }
    Mover* Add(uint32 index, unsigned char generation, uint32 count) {
        if (m_count == m_room) {
            const uint32 room = m_room ? m_room * 2 : 256;
            Mover* more = (Mover*)Allocate(room * sizeof(Mover));
            if (m_movers)
                memcpy(more, m_movers, m_count * sizeof(Mover));
            Free(m_movers);
            m_movers = more;
            m_room = room;
        }
        Mover& mover = m_movers[m_count++];
        mover.before = (float*)Allocate(count * 2 * 4ull);
        mover.now = mover.before + count;
        mover.index = index;
        mover.count = count;
        mover.generation = generation;
        mover.isJump = mover.isShown = false;
        m_ofIndex[index] = m_count;
        return &mover;
    }
    void Drop(Mover* mover) {
        Free(mover->before);
        m_ofIndex[mover->index] = 0;
        Mover& last = m_movers[--m_count];
        if (mover != &last) {
            *mover = last;
            m_ofIndex[mover->index] = (uint32)(mover - m_movers) + 1;
        }
    }
    // The object to write to, or null if it is gone. Everything in it is what it was, but for what is blended.
    Object* Write(const Mover& mover) {
        const Container<Object>& list = reinterpret_cast<const Container<Object>&>(Kind::List());
        if (!list.originals || mover.index >= list.slotCount || !list.slots[mover.index].isUsed || list.slots[mover.index].isDestroyed ||
            !list.originals->nodes[mover.index] || list.originals->generations[mover.index] != mover.generation)
            return nullptr;
        const CSceneObjectHandle<Object> handle = {mover.index | (uint32)mover.generation << 24};
        Object& object = Kind::List().ModifyOriginal(handle, true);
        return Kind::Count(object) == mover.count ? &object : nullptr;
    }
};

// Zeroed before anything runs: no constructors
static Movers<Transforms> s_transforms;
static Movers<Skeletons> s_skeletons;
static Movers<Cameras> s_cameras;
static Movers<Times> s_times;
static float s_share;

void EndTick() {
    s_transforms.EndTick();
    s_skeletons.EndTick();
    s_cameras.EndTick();
    s_times.EndTick();
}

void Show(float share) {
    s_share = share;
    s_transforms.Show(share);
    s_skeletons.Show(share);
    s_cameras.Show(share);
    s_times.Show(share);
}

void Restore() {
    s_transforms.Restore();
    s_skeletons.Restore();
    s_cameras.Restore();
    s_times.Restore();
}

void Forget() {
    s_transforms.Forget();
    s_skeletons.Forget();
    s_cameras.Forget();
    s_times.Forget();
}

unsigned int GetCameraIndex(const CSceneCamera* original) {
    const Container<CSceneCamera>& list = reinterpret_cast<const Container<CSceneCamera>&>(Cameras::List());
    for (uint32 i = 0; list.originals && i < list.originals->count; ++i)
        if (list.originals->nodes[i] == original)
            return i;
    return ~0u;
}

const CSceneCamera* GetCamera(unsigned int index, float& share) {
    const Container<CSceneCamera>& list = reinterpret_cast<const Container<CSceneCamera>&>(Cameras::List());
    if (!list.copies || index >= list.copies->count)
        return nullptr;
    bool isJump;
    s_cameras.IsMoving(index, isJump);
    share = isJump ? 1.0f : s_share;
    return list.copies->nodes[index];
}
}  // namespace Blend
