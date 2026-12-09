#version 330

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

uniform float u_time;
uniform vec3 viewPos;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform float sunIntensity;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float u_isNight;

out vec4 finalColor;

float waveHeight(vec2 p, float t)
{
    float w = 0.0;
    w += sin(p.x * 0.55 + t * 1.45) * cos(p.y * 0.42 - t * 1.15) * 0.45;
    w += sin(p.x * 1.35 - p.y * 1.10 + t * 2.20) * 0.25;
    w += cos(p.x * 2.75 + p.y * 2.35 - t * 3.10) * 0.14;
    return w;
}

void main()
{
    vec2 p = fragPosition.xz;
    float eps = 0.12;
    float h0 = waveHeight(p, u_time);
    float hx = waveHeight(p + vec2(eps, 0.0), u_time);
    float hz = waveHeight(p + vec2(0.0, eps), u_time);

    vec3 N = normalize(vec3((h0 - hx) * 1.35, 1.0, (h0 - hz) * 1.35));
    vec3 V = normalize(viewPos - fragPosition);
    vec3 L = normalize(-sunDir);

    // Deep abyssal Nighttide ocean palette (dark sea-teal troughs -> stormy slate crests)
    vec3 deepCol = mix(vec3(0.04, 0.14, 0.18), vec3(0.015, 0.04, 0.08), u_isNight);
    vec3 crestCol = mix(vec3(0.12, 0.28, 0.32), vec3(0.05, 0.11, 0.18), u_isNight);
    vec3 col = mix(deepCol, crestCol, smoothstep(-0.5, 0.6, h0));

    // Fresnel sky reflection + shimmering moonlight/sunlight wave glints
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.2);
    col = mix(col, fogColor * 1.15, fresnel * 0.65);

    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 64.0) * (0.45 + sunIntensity * 1.15);
    col += sunColor * spec;

    // Subtle churning white sea-foam on steep wave peaks & near shoreline edge (within ~25..34m of island)
    float rad = max(abs(p.x), abs(p.y));
    float shoreFoam = smoothstep(28.0, 22.5, rad) * (0.55 + 0.45 * sin(rad * 2.2 - u_time * 3.4));
    float peakFoam = smoothstep(0.42, 0.72, h0) * 0.32;
    float foam = clamp(shoreFoam * 0.45 + peakFoam, 0.0, 0.85);
    col = mix(col, vec3(0.70, 0.82, 0.88), foam * 0.55);

    // Distance fog blending seamlessly into the horizon
    float camDist = length(viewPos - fragPosition);
    float fogFactor = 1.0 - exp(-pow(camDist * fogDensity * 0.85, 2.0));
    col = mix(col, fogColor, clamp(fogFactor, 0.0, 0.96));

    finalColor = vec4(col, 0.88);
}
