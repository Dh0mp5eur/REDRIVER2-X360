#version 450
// PlayStation primitives with PGXP vertices: PsyCross's GTE_VERTEX_SHADER, for Vulkan's clip space.
layout(location=0) in vec4 position; // x, y from -0.5 to 0.5 (0 to 1 before - 0.5), texture page, CLUT
layout(location=1) in vec4 zw;       // z, projection distance (0: a 2D primitive), geometry offset x, y
layout(location=2) in vec4 texcoord; // u, v, brightness, dither (unused)
layout(location=3) in vec4 color;
layout(location=4) in vec4 extra;    // u, v offsets in half texels
layout(push_constant) uniform Push { vec4 ortho; vec4 persp; } p;
layout(location=0) out vec4 rgba;
layout(location=1) out vec4 tc;
layout(location=2) out vec4 page;
void main() {
    vec2 at = (position.xy + 0.5) * zw.y;
    vec4 flat2D = vec4(position.xy * p.ortho.xy, 0.25, 1.0);
    vec4 gte3D = vec4(p.persp.x * at.x + zw.z * zw.x, p.persp.y * at.y + zw.w * zw.x,
                      p.persp.z * zw.x + p.persp.w, zw.x);
    gl_Position = zw.y > 100.0 ? gte3D : flat2D;
    rgba = vec4(color.rgb * texcoord.z, 1.0);
    vec2 uv = texcoord.xy + extra.xy * 0.5;
    tc = vec4(uv, (uv + 0.5) * p.ortho.zw); // zw: in a texture of its own, one over its size in units of u, v; else 0
    // x = tpage bits 0-3, y = bit 4; bits 0-5 and 6-14 of the CLUT
    page = vec4(fract(position.z / 16.0) * 1024.0, floor(fract(position.z / 32.0) * 2.0) * 256.0,
                fract(position.w / 64.0) * 1024.0, floor(position.w / 64.0));
}
