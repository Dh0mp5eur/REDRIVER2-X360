#version 450
// XV_MODE: 0 copy, 1 pack a picture into 16-bit PSX pixels (red low byte, green high byte), 2 smooth edges.
layout(set=0,binding=0) uniform sampler2D image;
layout(location=0) in vec2 uv;
layout(location=0) out vec4 result;
void main() {
    vec4 c = textureLod(image, uv, 0.0);
#if XV_MODE == 1
    vec3 v = floor(floor(clamp(c.rgb, 0.0, 1.0) * 255.0 + 0.5) / 8.0);
    // Black is 0x0000, transparent when sampled back; the rest has the semi-transparency bit.
    float green = floor(v.g / 8.0);
    result = vec4(v.r + (v.g - green * 8.0) * 32.0,
                  green + v.b * 4.0 + 128.0 * step(0.5, v.r + v.g + v.b), 0.0, 255.0) / 255.0;
#elif XV_MODE == 2
    // ctr360's edge smoothing (GPL-3.0), platform/xsdk/shaders/quad.frag. The image needs a linear sampler.
    vec2 p = vec2(1.0 / 1280.0, 1.0 / 720.0);
    vec3 nw = textureLod(image, uv + vec2(-p.x, -p.y), 0.0).rgb, ne = textureLod(image, uv + vec2(p.x, -p.y), 0.0).rgb;
    vec3 sw = textureLod(image, uv + vec2(-p.x, p.y), 0.0).rgb, se = textureLod(image, uv + vec2(p.x, p.y), 0.0).rgb;
    vec3 l = vec3(0.299, 0.587, 0.114);
    float m = dot(c.rgb, l), a = dot(nw, l), b = dot(ne, l), d = dot(sw, l), e = dot(se, l);
    float lo = min(m, min(min(a, b), min(d, e))), hi = max(m, max(max(a, b), max(d, e)));
    vec2 dir = vec2(-((a + b) - (d + e)), (a + d) - (b + e));
    float reduce = max((a + b + d + e) * 0.03125, 0.0078125);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + reduce), -8.0, 8.0) * p;
    vec3 A = 0.5 * (textureLod(image, uv - dir / 6.0, 0.0).rgb + textureLod(image, uv + dir / 6.0, 0.0).rgb);
    vec3 B = A * 0.5 + 0.25 * (textureLod(image, uv - dir * 0.5, 0.0).rgb + textureLod(image, uv + dir * 0.5, 0.0).rgb);
    float bl = dot(B, l); vec3 smoothColor = (bl < lo || bl > hi) ? A : B;
    result = vec4((hi - lo < max(0.03125, hi * 0.125)) ? c.rgb : smoothColor, 1.0);
#else
    result = c;
#endif
}
