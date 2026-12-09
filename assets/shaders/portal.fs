#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform float u_time;
uniform vec3 u_colorA;
uniform vec3 u_colorB;
uniform float u_openAmount;

out vec4 finalColor;

float mistWave(vec2 p, float t)
{
    float n = 0.0;
    n += sin(p.x * 5.2 + t * 1.4 + sin(p.y * 4.1 - t * 1.1));
    n += 0.65 * cos(p.y * 6.8 - t * 1.9 + cos(p.x * 5.5 + t * 1.3));
    n += 0.35 * sin((p.x - p.y) * 9.0 + t * 2.4);
    return n * 0.25 + 0.5;
}

void main()
{
    // Uniform radial breathing scale (never squashes or clips the vortex into a flat strip!)
    float open = clamp(u_openAmount, 0.78, 1.05);
    vec2 uv = (fragTexCoord * 2.0 - 1.0) / open;
    // Soft oval vortex silhouette
    vec2 p = vec2(uv.x * 1.06, uv.y * 0.96);
    float r = length(p);

    // Subtle organic breathing mist distortion along the portal boundary
    float angle = atan(p.y, p.x);
    float edgeWobble = 0.055 * sin(angle * 5.0 - u_time * 1.8) +
                       0.035 * cos(angle * 3.0 + u_time * 1.3);
    float rDistorted = r + edgeWobble;
    if (rDistorted > 1.0) discard;

    // Ethereal swirling vortex + drifting spectral mist wisps
    float swirl1 = sin(angle * 3.0 - u_time * 2.1 + r * 7.2);
    float swirl2 = cos(angle * 2.0 + u_time * 1.4 - r * 5.0);
    float mist = mistWave(p * 1.35 + vec2(swirl1 * 0.12, swirl2 * 0.12), u_time);
    float rings = 0.5 + 0.5 * sin(r * 11.0 - u_time * 2.6);

    float pattern = clamp(0.45 * mist + 0.28 * (0.5 + 0.5 * swirl1) + 0.15 * (0.5 + 0.5 * swirl2) + 0.12 * rings, 0.0, 1.0);

    // Very soft feathery falloff at edges + airy translucent core for a dreamy misty 3D look
    float edgeMask = 1.0 - smoothstep(0.48, 0.99, rDistorted);
    float coreGlow = exp(-r * r * 4.2);
    float rimGlow = smoothstep(0.55, 0.80, rDistorted) * (1.0 - smoothstep(0.80, 0.99, rDistorted));

    vec3 col = mix(u_colorA, u_colorB, clamp(pattern * 0.80 + coreGlow * 0.55, 0.0, 1.0));
    col += u_colorB * rimGlow * 0.78;
    col += vec3(0.86, 0.95, 1.0) * coreGlow * 0.58;

    float alpha = clamp(edgeMask * (0.34 + 0.42 * pattern) + rimGlow * 0.36 + coreGlow * 0.24, 0.0, 0.86);
    if (alpha < 0.03) discard;

    finalColor = vec4(col, alpha) * fragColor;
}
