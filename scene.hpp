#pragma once

// The same scene function runs either per pixel or once per character.
constexpr char vertex[] = R"(
#version 330 core
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

constexpr char fragment[] = R"(
uniform vec2 size;
uniform vec2 tile;
uniform vec2 mouse;
uniform float time;
uniform float cpu;
uniform sampler2D atlas;
uniform usampler2D grid;
#ifdef MAKE_GRID
out uint level;
#else
out vec4 color;
#endif

float scene(vec2 p) {
    vec2 q = (p - size * 0.5) / min(size.x, size.y);
    float t = time * 0.55;
    float wave = 0.23 * sin(4.0*q.x + t) + 0.12 * cos(7.0*q.x - t);
    float d = q.y - wave;
    float bands = sin(45.0*d + 4.0*sin(6.0*q.x + t) - 3.0*t);
    float light = exp(-8.0*abs(d)) * (0.73 + 0.27*bands);
    float r = length(p - mouse);
    light += exp(-r/90.0) * (0.6 + 0.4*cos(0.13*r - 6.0*time));
    return clamp(light * (1.0 + cpu), 0.0, 1.0);
}

void main() {
#ifdef MAKE_GRID
    float v = scene(gl_FragCoord.xy * tile);
    level = uint(roundEven(v * 255.0));
#else
    ivec2 cell = ivec2(gl_FragCoord.xy / tile);
#ifdef READ_GRID
    float v = float(texelFetch(grid, cell, 0).r) / 255.0;
#else
    float v = roundEven(scene((vec2(cell) + 0.5) * tile) * 255.0) / 255.0;
#endif
    int count = textureSize(atlas, 0).x / int(tile.x);
    int index = int(v * float(count - 1) + 0.5);
    ivec2 offset = ivec2(gl_FragCoord.xy) - cell * ivec2(tile);
    offset.x += index * int(tile.x);
    float ink = texelFetch(atlas, offset, 0).r;
    vec3 cyan = vec3(0.09, 0.8, 0.92);
    vec3 gold = vec3(1.0, 0.68, 0.30);
    vec3 paper = vec3(0.014, 0.035, 0.07);
    vec3 tint = mix(cyan, gold, smoothstep(0.36, 0.94, v));
    color = vec4(paper + ink * tint * (0.46 + v), 1.0);
#endif
}
)";
