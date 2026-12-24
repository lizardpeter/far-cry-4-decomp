// Texels for compare_shaders.cpp: different for each pixel, sample and seed.
#version 460
layout(push_constant) uniform Push { uint seed; };
layout(location = 0) out vec4 texel;
void main()
{
    vec2 at = gl_FragCoord.xy + float(gl_SampleID) * 17.0 + float(seed) * 5.0;
    texel = fract(sin(vec4(dot(at, vec2(12.9898, 78.233)), dot(at, vec2(39.346, 11.135)), dot(at, vec2(73.156, 52.235)),
                           dot(at, vec2(27.168, 91.632)))) * 43758.5453);
}
