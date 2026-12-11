#version 330

in vec2 fragTexCoord;
in vec4 fragColor;

uniform sampler2D texture0;
uniform vec2 u_resolution;
uniform float u_time;
uniform int u_visualMode;      // 0 = Hybrid (Glow + PS1 Dither), 1 = Modern Glow, 2 = Heavy PS1 Retro
uniform float u_aberration;    // Dynamic impact / parry / lightning RGB split
uniform float u_portalWarp;    // 0..1 wavy space distortion when close to a Portal
uniform float u_lowHealth;     // 0..1 deepens crimson-dark vignette when wounded
uniform float u_lightning;     // 0..1 brief cold storm flash
uniform float u_fadeBlack;     // 0..1 smooth fade-to-black for portal/respawn transitions
uniform float u_letterbox;     // 0..0.12 cinematic top/bottom bars during Intro & Boss Intro
uniform float u_desat;         // 0..1 gradual cold grayscale drain during death scene

out vec4 finalColor;

vec3 toLinear(vec3 c) { return pow(max(c, vec3(0.0)), vec3(2.2)); }
vec3 toSRGB(vec3 c) { return pow(max(c, vec3(0.0)), vec3(1.0 / 2.2)); }

// Authentic 4x4 Bayer ordered dithering matrix (PS1 / Lunacid aesthetic)
float bayer4x4(vec2 p)
{
    int x = int(mod(p.x, 4.0));
    int y = int(mod(p.y, 4.0));
    int idx = y * 4 + x;
    const float M[16] = float[16](
         0.0/16.0,  8.0/16.0,  2.0/16.0, 10.0/16.0,
        12.0/16.0,  4.0/16.0, 14.0/16.0,  6.0/16.0,
         3.0/16.0, 11.0/16.0,  1.0/16.0,  9.0/16.0,
        15.0/16.0,  7.0/16.0, 13.0/16.0,  5.0/16.0
    );
    return M[idx] - 0.5;
}

vec3 extractBrightLin(vec3 cLin)
{
    float lum = dot(cLin, vec3(0.2126, 0.7152, 0.0722));
    float soft = smoothstep(0.22, 0.78, lum);
    return cLin * soft;
}

vec3 acesFilm(vec3 x)
{
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main()
{
    vec2 uv = fragTexCoord;
    vec2 res = max(u_resolution, vec2(1.0));

    // Heavy PS1 Retro mode quantizes UVs gently for crisp nostalgic 480x270 pixel grid
    if (u_visualMode == 2)
    {
        vec2 retroGrid = vec2(480.0, 270.0);
        uv = (floor(uv * retroGrid) + 0.5) / retroGrid;
    }

    // Subtle dreamy spatial ripple when standing near a Portal vortex
    if (u_portalWarp > 0.005)
    {
        vec2 centered = uv - 0.5;
        float dist = length(centered);
        float wave = sin(dist * 26.0 - u_time * 5.2) * cos(atan(centered.y, centered.x) * 3.0 + u_time * 2.0);
        uv += normalize(centered + vec2(0.0001)) * wave * 0.0042 * u_portalWarp * (1.0 - smoothstep(0.15, 0.65, dist));
    }

    // Chromatic aberration (radial edge fringe on hit/parry/portal/lightning)
    vec2 fromCenter = uv - 0.5;
    float edgeDist = length(fromCenter);
    float caAmt = (u_aberration * 0.0085 + u_portalWarp * 0.0022) * edgeDist;
    vec2 caDir = fromCenter * caAmt;

    vec3 baseSRGB;
    if (caAmt > 0.0002)
    {
        baseSRGB.r = texture(texture0, clamp(uv + caDir, 0.001, 0.999)).r;
        baseSRGB.g = texture(texture0, clamp(uv, 0.001, 0.999)).g;
        baseSRGB.b = texture(texture0, clamp(uv - caDir, 0.001, 0.999)).b;
    }
    else
    {
        baseSRGB = texture(texture0, uv).rgb;
    }

    vec3 baseLin = toLinear(baseSRGB);

    // Wide 24-tap multi-ring Gaussian Bloom in true Linear Color Space (Marooned-grade crisp glow!)
    vec2 px = 1.0 / res;
    vec3 bloomLin = vec3(0.0);
    const vec2 dirs[8] = vec2[8](
        vec2( 1.0,  0.0), vec2(-1.0,  0.0), vec2( 0.0,  1.0), vec2( 0.0, -1.0),
        vec2( 0.707,  0.707), vec2(-0.707,  0.707), vec2( 0.707, -0.707), vec2(-0.707, -0.707)
    );
    for (int i = 0; i < 8; ++i)
    {
        vec3 s1 = toLinear(texture(texture0, clamp(uv + dirs[i] * px * 2.5, 0.001, 0.999)).rgb);
        vec3 s2 = toLinear(texture(texture0, clamp(uv + dirs[i] * px * 6.0, 0.001, 0.999)).rgb);
        vec3 s3 = toLinear(texture(texture0, clamp(uv + dirs[i] * px * 11.5, 0.001, 0.999)).rgb);
        bloomLin += extractBrightLin(s1) * 0.070 + extractBrightLin(s2) * 0.048 + extractBrightLin(s3) * 0.028;
    }

    float bloomGain = (u_visualMode == 2) ? 0.65 : 0.88;
    vec3 litLin = baseLin + bloomLin * bloomGain;
    litLin += vec3(0.14, 0.20, 0.30) * u_lightning;

    // ACES Filmic Tone Mapping in linear space -> sRGB (moody dark-fantasy toe without crushing detail)
    vec3 col = toSRGB(acesFilm(litLin * 1.34 + vec3(0.005, 0.006, 0.009)));

    // Dark-fantasy split-tone grading (cool abyssal shadows, warm burnished amber highs)
    float lum = dot(col, vec3(0.299, 0.587, 0.114));
    vec3 shadowTint = vec3(0.92, 0.95, 1.08);
    vec3 highlightTint = vec3(1.06, 1.01, 0.93);
    col *= mix(shadowTint, highlightTint, smoothstep(0.18, 0.78, lum));

    // Atmospheric vignette (moody framing in normal play, deepens crimson when HP is critical)
    float vig = smoothstep(0.38, 1.08, edgeDist * 1.26);
    col *= mix(1.0, 0.62 - u_lowHealth * 0.24, vig);
    if (u_lowHealth > 0.05)
    {
        float pulse = 0.65 + 0.35 * sin(u_time * 5.2);
        col += vec3(0.24, 0.02, 0.03) * vig * u_lowHealth * pulse;
    }

    // Mode 0 (Hybrid): subtle tasteful Bayer dither
    // Mode 2 (Heavy PS1 Retro): full 5-bit PS1 ordered dithering
    if (u_visualMode == 0)
    {
        float d = bayer4x4(gl_FragCoord.xy * 0.5);
        col = clamp(col + d * (1.0 / 64.0), 0.0, 1.0);
    }
    else if (u_visualMode == 2)
    {
        vec2 ditherCoord = floor(fragTexCoord * vec2(480.0, 270.0));
        float d = bayer4x4(ditherCoord);
        col = floor(clamp(col + d * (1.0 / 28.0), 0.0, 1.0) * 28.0 + 0.5) / 28.0;
    }

    // Gradual cold grayscale drain during DeadScene (highlights crimson YOU DIED overlay)
    if (u_desat > 0.001)
    {
        float g = dot(col, vec3(0.299, 0.587, 0.114));
        col = mix(col, vec3(g * 0.92, g * 0.95, g * 1.04), clamp(u_desat, 0.0, 1.0));
    }

    // Smooth Fade-to-Black for zone transitions & respawns
    col = mix(col, vec3(0.0), clamp(u_fadeBlack, 0.0, 1.0));

    // Cinematic Letterbox bars (Boss Intro / Story)
    if (u_letterbox > 0.001)
    {
        float lb = clamp(u_letterbox, 0.0, 0.45);
        float mask = (1.0 - smoothstep(lb, lb + 0.006, fragTexCoord.y)) +
                     smoothstep(1.0 - lb - 0.006, 1.0 - lb, fragTexCoord.y);
        col = mix(col, vec3(0.0), clamp(mask, 0.0, 1.0));
    }

    finalColor = vec4(clamp(col, 0.0, 1.0), 1.0) * fragColor;
}
