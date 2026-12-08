#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform float u_time;
uniform vec3 u_colorA;
uniform vec3 u_colorB;

out vec4 finalColor;

void main()
{
    vec2 uv = fragTexCoord * 2.0 - 1.0;
    vec2 p = vec2(uv.x * 1.06, uv.y * 0.96);
    float r = length(p);
    if (r > 1.0) discard;

    float angle = atan(p.y, p.x);

    // Dual counter-rotating arcane vortex arms + pulsing concentric rings
    float swirl1 = sin(angle * 4.0 - u_time * 3.4 + r * 9.5);
    float swirl2 = sin(angle * 3.0 + u_time * 2.2 - r * 6.0);
    float rings  = sin(r * 16.0 - u_time * 4.8);

    float pattern = 0.5 + 0.25 * swirl1 + 0.15 * swirl2 + 0.10 * rings;
    float edgeMask = 1.0 - smoothstep(0.66, 0.98, r);
    float coreGlow = exp(-r * r * 5.0);
    float rimGlow  = smoothstep(0.56, 0.82, r) * (1.0 - smoothstep(0.82, 0.99, r));

    vec3 col = mix(u_colorA, u_colorB, clamp(pattern * 0.85 + coreGlow * 0.65, 0.0, 1.0));
    col += u_colorB * rimGlow * 0.95;
    col += vec3(0.90, 0.97, 1.0) * coreGlow * 0.72;

    float alpha = clamp(edgeMask * (0.80 + 0.20 * pattern) + rimGlow * 0.45, 0.0, 1.0);
    if (alpha < 0.08) discard;

    finalColor = vec4(col, alpha) * fragColor;
}
