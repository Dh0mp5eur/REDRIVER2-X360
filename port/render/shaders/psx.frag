#version 450
// XV_FORMAT: 0 4-bit, 1 8-bit, 2 16-bit, 3 untextured, 4 a texture of its own instead of VRAM. XV_FILTER: 1 bilinear.
// XV_COVER: 1 for opaque draws with several samples a pixel: alpha is the share of them to draw (alpha to coverage).
// The VRAM image holds each 16-bit PSX pixel as its low byte in red, its high one in green.
// Derived from ctr360's psx.frag (GPL-3.0) and PsyCross's shaders (MIT).
layout(set=0,binding=0) uniform sampler2D vram;
layout(location=0) in vec4 rgba;
layout(location=1) in vec4 tc;
// Every variant reads the last interpolator: Xenos writes them all into the pixel's registers, and a
// variant declaring fewer lets them spill into those of the draw before (found by ctr360).
layout(location=2) in vec4 page;
layout(location=0) out vec4 result;
vec2 bytes(vec2 pos) {
    return floor(textureLod(vram, (pos + 0.5) / vec2(1024.0, 512.0), 0.0).rg * 255.0 + 0.5);
}
float word(vec2 pos) {
    vec2 rg = bytes(pos);
    return rg.x + rg.y * 256.0;
}
// 5-bit channels as PsyCross expands them, x << 3, and the semi-transparency bit.
vec4 unpackColor(float w) {
    vec4 shifted = floor(w / vec4(1.0, 32.0, 1024.0, 32768.0));
    return vec4((shifted.xyz - shifted.yzw * 32.0) * (8.0 / 255.0), shifted.w);
}
float textureWord(vec2 uv, vec4 pg) {
#if XV_FORMAT == 0
    float packedX = floor(uv.x * 0.25);
    vec2 rg = bytes(pg.xy + vec2(packedX, uv.y));
    float component = uv.x - packedX * 4.0;
    float b = mix(rg.x, rg.y, step(2.0, component));
    float high = floor(b * 0.0625);
    float odd = component - 2.0 * step(2.0, component);
    return word(pg.zw + vec2(mix(b - high * 16.0, high, step(1.0, odd)), 0.0));
#elif XV_FORMAT == 1
    float packedX = floor(uv.x * 0.5);
    vec2 rg = bytes(pg.xy + vec2(packedX, uv.y));
    return word(pg.zw + vec2(mix(rg.x, rg.y, uv.x - packedX * 2.0), 0.0));
#else
    return word(pg.xy + uv);
#endif
}
void main() {
#if XV_FORMAT == 4
    vec4 c = texture(vram, tc.zw);
    // Drawn alone, it would keep the scene off, stencil included, where nothing shows.
    if (c.a < 1.0 / 256.0) discard;
    result = vec4(c.rgb * rgba.rgb, c.a + min(page.x, 0.0));
#elif XV_FORMAT == 3
    // PsyCross samples a white texel, 0xFFFF: 248 and the semi-transparency bit.
    result = vec4(rgba.rgb * (248.0 / 255.0), 1.0 - 128.0 / 255.0 + min(page.x, 0.0) + min(tc.x + 1.0, 0.0));
#else
    vec4 pg = floor(page + 0.5);
    // The bias keeps interpolation's rounding from picking the texel before.
    vec2 uv = clamp(tc.xy + 1.0 / 4096.0, 0.0, 255.0);
    vec2 at = floor(uv);
#if XV_FILTER
    vec2 f = uv - at;
    vec2 next = min(at + 1.0, vec2(255.0));
    vec4 w = vec4(textureWord(at, pg), textureWord(vec2(next.x, at.y), pg),
                  textureWord(vec2(at.x, next.y), pg), textureWord(next, pg));
    // 0x0000 is transparent: it counts for the outline, not for the colour.
    vec4 weight = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y) * step(0.5, w);
    float cover = dot(weight, vec4(1.0));
#if XV_COVER
    // The outline stays where cover is 0.5; around it, one pixel goes from no sample to all four.
    // No more than 1: across the seam of two triangles the console may give any slope, and an empty pixel was drawn,
    // black, or a full one lost samples.
    float share = floor(clamp((cover - 0.5) / clamp(fwidth(cover), 1.0 / 256.0, 1.0) + 0.5, 0.0, 1.0) * 4.0 + 0.5);
    if (share < 0.5) discard;
#else
    if (cover < 0.5) discard;
#endif
    vec4 c = (unpackColor(w.x) * weight.x + unpackColor(w.y) * weight.y +
              unpackColor(w.z) * weight.z + unpackColor(w.w) * weight.w) / max(cover, XV_COVER == 1 ? 1.0 / 256.0 : 0.5);
#else
    float w = textureWord(at, pg);
    if (w < 0.5) discard;
    vec4 c = unpackColor(w);
#endif
#if XV_COVER
    // Quarters: the console draws n samples from alpha (4n - 2) / 16; a PC's lavapipe dithers anything between them.
    result = vec4(clamp(c.rgb * rgba.rgb, 0.0, 1.0), share * 0.25);
#else
    result = vec4(clamp(c.rgb * rgba.rgb, 0.0, 1.0), 1.0 - c.a * (128.0 / 255.0));
#endif
#endif
}
