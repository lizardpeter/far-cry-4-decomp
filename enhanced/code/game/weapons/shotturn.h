// P0102: the turn of GetShotTurn on a direction.
#pragma once
#include "code/game/pawn/pawn.h"
#include "input/shot_view.h"

FC4_CRT float cosf(float);
FC4_CRT float sinf(float);

// Turns like the view: up about the horizontal axis to the right of `yaw`, the view's direction before, then about the world's z.
__forceinline void Turn(ndVec_tpl<float, 3>& v, float yaw, const ShotTurn& turn) {
    float rightX = cosf(yaw), rightY = sinf(yaw), c = cosf(turn.pitch), s = sinf(turn.pitch);
    float forward = rightX * v.y - rightY * v.x, right = rightX * v.x + rightY * v.y;
    float up = v.z * c + forward * s;
    forward = forward * c - v.z * s;
    float x = right * rightX - forward * rightY, y = right * rightY + forward * rightX;
    c = cosf(turn.yaw);
    s = sinf(turn.yaw);
    v = ndVec_tpl<float, 3>(x * c - y * s, x * s + y * c, up);
}
