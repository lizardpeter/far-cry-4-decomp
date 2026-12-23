// Not part of the original source.
#pragma once

// On an inline function that the original has out of line, so that it is compiled, and can be tested, though nothing in
// src/ uses it yet.
#define FC4_EMIT __attribute__((used))
