#version 330

in vec3 fragLocalPos;

uniform float u_time;
uniform vec3 u_skyColor;
uniform vec3 u_sunDir;
uniform float u_isNight;
uniform float u_rain;
uniform float u_lightning;

out vec4 finalColor;

float hash21(vec2 p)
{
    p = fract(p * vec2(234.34, 435.345));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

float noise2(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p)
{
    float v = 0.0;
    float amp = 0.5;
    for (int i = 0; i < 4; ++i)
    {
        v += amp * noise2(p);
        p = p * 2.03 + vec2(17.1, 31.7);
        amp *= 0.5;
    }
    return v;
}

void main()
{
    vec3 dir = normalize(fragLocalPos);
    float h = clamp(dir.y, 0.0, 1.0);

    // Rich vertical atmospheric gradient (horizon haze -> deep zenith)
    vec3 horizonCol = u_skyColor * 1.12;
    vec3 zenithCol = mix(u_skyColor * 0.42, vec3(0.02, 0.03, 0.07), 0.55 + 0.35 * u_isNight);
    vec3 sky = mix(horizonCol, zenithCol, pow(h, 0.55));

    // Subtle cold nocturnal starfield (visible on clear nights above the horizon mist)
    if (u_isNight > 0.1 && dir.y > 0.05)
    {
        vec2 starUV = dir.xz / (dir.y + 0.18) * 32.0;
        vec2 cell = floor(starUV);
        float rnd = hash21(cell);
        if (rnd > 0.968)
        {
            vec2 local = fract(starUV) - 0.5;
            float starDot = smoothstep(0.18, 0.02, length(local));
            float twinkle = 0.65 + 0.35 * sin(u_time * (2.5 + rnd * 4.0) + rnd * 60.0);
            float starMask = u_isNight * (1.0 - u_rain * 0.85) * smoothstep(0.05, 0.30, dir.y);
            sky += vec3(0.78, 0.88, 1.0) * starDot * twinkle * starMask * 0.95;
        }
    }

    // Moon (at night) or pale veiled Sun (by day) along -u_sunDir
    vec3 bodyDir = normalize(-u_sunDir);
    float bodyDot = max(dot(dir, bodyDir), 0.0);
    float halo = pow(bodyDot, 10.0) * 0.28 + pow(bodyDot, 64.0) * 0.55;
    float disc = smoothstep(0.9965, 0.9985, bodyDot);
    vec3 bodyCol = mix(vec3(1.0, 0.86, 0.62), vec3(0.84, 0.92, 1.0), u_isNight);
    float bodyVis = (1.0 - u_rain * 0.68);
    sky += bodyCol * (halo * 0.75 + disc * 1.45) * bodyVis;

    // Multi-layer drifting storm clouds overhead
    if (dir.y > 0.02)
    {
        vec2 cloudUV = dir.xz / (dir.y + 0.24);
        float c1 = fbm(cloudUV * 1.15 + vec2(u_time * 0.018, u_time * 0.009));
        float c2 = fbm(cloudUV * 2.25 - vec2(u_time * 0.028, -u_time * 0.014));
        float cloudCover = mix(0.46, 0.24, u_rain);
        float cloud = smoothstep(cloudCover, cloudCover + 0.38, c1 * 0.68 + c2 * 0.32);
        cloud *= smoothstep(0.02, 0.26, dir.y);

        vec3 cloudBase = mix(u_skyColor * 0.68, vec3(0.06, 0.08, 0.12), u_isNight * 0.72);
        // Moonlight / sunlight silver lining on cloud edges
        float rim = pow(bodyDot, 4.0) * (1.0 - cloud * 0.5);
        cloudBase += bodyCol * rim * 0.35 * bodyVis;
        // Dramatic lightning illumination inside storm clouds
        cloudBase += vec3(0.75, 0.88, 1.0) * u_lightning * (0.45 + 0.85 * c2);

        sky = mix(sky, cloudBase, cloud * mix(0.68, 0.92, u_rain));
    }

    // Subtle horizon fog blend so sky meets the 3D distance fog seamlessly
    float horizonBlend = 1.0 - smoothstep(0.0, 0.16, abs(dir.y));
    sky = mix(sky, u_skyColor, horizonBlend * 0.88);
    sky += vec3(0.55, 0.72, 0.95) * u_lightning * 0.25;

    finalColor = vec4(sky, 1.0);
}
