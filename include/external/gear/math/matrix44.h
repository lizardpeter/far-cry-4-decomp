// Gear's 4x4 matrix (partial).
#pragma once
#include <xmmintrin.h>

namespace Gear {
// The inverse of the 16 floats at `matrix` (Intel's AP-928: cofactors, then the determinant's reciprocal by an estimate
// and two Newton steps). `inverse` needs no alignment.
__forceinline void InvertMatrix44(const float* matrix, float* inverse) {
#define SHUFFLE(v, order) _mm_shuffle_ps(v, v, order)
    __m128 a = _mm_load_ps(matrix), b = _mm_load_ps(matrix + 4);
    __m128 c = _mm_load_ps(matrix + 8), d = _mm_load_ps(matrix + 12);
    __m128 lowAB = _mm_shuffle_ps(a, b, 0x44), highAB = _mm_shuffle_ps(a, b, 0xEE);
    __m128 lowCD = _mm_shuffle_ps(c, d, 0x44), highCD = _mm_shuffle_ps(c, d, 0xEE);
    // Columns; the second and fourth with their halves swapped.
    __m128 row0 = _mm_shuffle_ps(lowAB, lowCD, 0x88), row1 = _mm_shuffle_ps(lowCD, lowAB, 0xDD);
    __m128 row2 = _mm_shuffle_ps(highAB, highCD, 0x88), row3 = _mm_shuffle_ps(highCD, highAB, 0xDD);

    __m128 t = _mm_mul_ps(row2, row3);
    t = SHUFFLE(t, 0xB1);
    __m128 minor0 = _mm_mul_ps(row1, t);
    __m128 minor1 = _mm_mul_ps(row0, t);
    t = SHUFFLE(t, 0x4E);
    minor0 = _mm_sub_ps(_mm_mul_ps(row1, t), minor0);
    minor1 = _mm_sub_ps(_mm_mul_ps(row0, t), minor1);
    minor1 = SHUFFLE(minor1, 0x4E);

    t = _mm_mul_ps(row1, row2);
    t = SHUFFLE(t, 0xB1);
    minor0 = _mm_add_ps(_mm_mul_ps(row3, t), minor0);
    __m128 minor3 = _mm_mul_ps(row0, t);
    t = SHUFFLE(t, 0x4E);
    minor0 = _mm_sub_ps(minor0, _mm_mul_ps(row3, t));
    minor3 = _mm_sub_ps(_mm_mul_ps(row0, t), minor3);
    minor3 = SHUFFLE(minor3, 0x4E);

    t = _mm_mul_ps(SHUFFLE(row1, 0x4E), row3);
    t = SHUFFLE(t, 0xB1);
    row2 = SHUFFLE(row2, 0x4E);
    minor0 = _mm_add_ps(_mm_mul_ps(row2, t), minor0);
    __m128 minor2 = _mm_mul_ps(row0, t);
    t = SHUFFLE(t, 0x4E);
    minor0 = _mm_sub_ps(minor0, _mm_mul_ps(row2, t));
    minor2 = _mm_sub_ps(_mm_mul_ps(row0, t), minor2);
    minor2 = SHUFFLE(minor2, 0x4E);

    t = _mm_mul_ps(row0, row1);
    t = SHUFFLE(t, 0xB1);
    minor2 = _mm_add_ps(_mm_mul_ps(row3, t), minor2);
    minor3 = _mm_sub_ps(_mm_mul_ps(row2, t), minor3);
    t = SHUFFLE(t, 0x4E);
    minor2 = _mm_sub_ps(_mm_mul_ps(row3, t), minor2);
    minor3 = _mm_sub_ps(minor3, _mm_mul_ps(row2, t));

    t = _mm_mul_ps(row0, row3);
    t = SHUFFLE(t, 0xB1);
    minor1 = _mm_sub_ps(minor1, _mm_mul_ps(row2, t));
    minor2 = _mm_add_ps(_mm_mul_ps(row1, t), minor2);
    t = SHUFFLE(t, 0x4E);
    minor1 = _mm_add_ps(_mm_mul_ps(row2, t), minor1);
    minor2 = _mm_sub_ps(minor2, _mm_mul_ps(row1, t));

    t = _mm_mul_ps(row0, row2);
    t = SHUFFLE(t, 0xB1);
    minor1 = _mm_add_ps(_mm_mul_ps(row3, t), minor1);
    minor3 = _mm_sub_ps(minor3, _mm_mul_ps(row1, t));
    t = SHUFFLE(t, 0x4E);
    minor1 = _mm_sub_ps(minor1, _mm_mul_ps(row3, t));
    minor3 = _mm_add_ps(_mm_mul_ps(row1, t), minor3);

    __m128 det = _mm_mul_ps(row0, minor0);
    det = _mm_add_ps(SHUFFLE(det, 0x4E), det);
    det = _mm_add_ps(SHUFFLE(det, 0xB1), det);
    __m128 e = _mm_rcp_ps(det);
    e = _mm_sub_ps(_mm_add_ps(e, e), _mm_mul_ps(_mm_mul_ps(det, e), e));
    e = _mm_sub_ps(_mm_add_ps(e, e), _mm_mul_ps(_mm_mul_ps(e, e), det));
    _mm_storeu_ps(inverse, _mm_mul_ps(e, minor0));
    _mm_storeu_ps(inverse + 4, _mm_mul_ps(e, minor1));
    _mm_storeu_ps(inverse + 8, _mm_mul_ps(e, minor2));
    _mm_storeu_ps(inverse + 12, _mm_mul_ps(e, minor3));
#undef SHUFFLE
}
}
