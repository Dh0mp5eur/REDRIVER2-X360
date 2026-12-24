#version 450
// XV_MODE: 0 copy, 1 pack a picture into 16-bit PSX pixels (red low byte, green high byte).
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
#else
    result = c;
#endif
}
