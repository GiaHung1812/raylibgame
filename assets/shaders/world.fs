#version 330

#define MAX_LIGHTS 12

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

uniform vec3 viewPos;
uniform vec3 ambientColor;
uniform float ambientStrength;

uniform vec3 sunDir;
uniform vec3 sunColor;
uniform float sunIntensity;

uniform vec3 fogColor;
uniform float fogDensity;
uniform float surfaceDetail;
uniform float wetness;
uniform float u_time;

uniform int lightCount;
uniform vec3 lightPos[MAX_LIGHTS];
uniform vec3 lightColor[MAX_LIGHTS];
uniform float lightRadius[MAX_LIGHTS];

out vec4 finalColor;

float hash21(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p)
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

float luma(vec3 c)
{
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main()
{
    vec3 geomN = normalize(fragNormal);
    vec2 sampleUV = fragTexCoord;
    if (surfaceDetail > 1.5 && surfaceDetail < 3.5)
    {
        // World-space box-projected UVs for crisp tiled pixel-art walls, floors & ceilings
        sampleUV = (abs(geomN.y) > 0.6)
                       ? (fragPosition.xz * 0.5)
                       : vec2(fragPosition.x + fragPosition.z, -fragPosition.y) * 0.5;
    }

    vec4 texelColor = texture(texture0, sampleUV);
    vec4 baseAlbedo = texelColor * colDiffuse * fragColor;

    // 3-Layer Height-Blended Outdoor Terrain (surfaceDetail == 3.0): Sea-Rock -> Wet Sand/Gravel -> Mossy Highland
    if (surfaceDetail > 2.5 && surfaceDetail < 3.5)
    {
        float hNoise = (valueNoise(fragPosition.xz * 0.25) - 0.5) * 0.16;
        float h = fragPosition.y + hNoise;
        vec3 seaRock = texelColor.rgb * vec3(0.22, 0.26, 0.30);
        vec3 wetSand = texelColor.rgb * vec3(0.56, 0.50, 0.38);
        vec3 highland = baseAlbedo.rgb;

        float tRockSand = smoothstep(-0.22, 0.14, h);
        float tSandGrass = smoothstep(0.18, 0.46, h);
        vec3 blended = mix(seaRock, wetSand, tRockSand);
        baseAlbedo.rgb = mix(blended, highland, tSandGrass);
    }

    // Subtle procedural stone/ground variation on untextured world props
    if (surfaceDetail > 0.5 && surfaceDetail <= 1.5)
    {
        vec2 uv = (abs(geomN.y) > 0.6) ? fragPosition.xz : vec2(fragPosition.x + fragPosition.z, fragPosition.y);
        float grain = valueNoise(uv * 2.4) * 0.65 + valueNoise(uv * 6.5) * 0.35;
        float shade = mix(0.88, 1.08, grain);

        vec2 tileUV = fract(uv * 0.5);
        float seamX = smoothstep(0.0, 0.03, tileUV.x) * smoothstep(0.0, 0.03, 1.0 - tileUV.x);
        float seamY = smoothstep(0.0, 0.03, tileUV.y) * smoothstep(0.0, 0.03, 1.0 - tileUV.y);
        float seam = mix(0.84, 1.0, seamX * seamY);

        baseAlbedo.rgb *= shade * seam;
    }

    vec3 N = geomN;
    vec3 V = normalize(viewPos - fragPosition);

    // Procedural normal/bump mapping derived from stone/floor height contrast!
    if (surfaceDetail > 1.5 && surfaceDetail < 3.5)
    {
        float eps = 1.0 / 64.0;
        float hC = luma(texelColor.rgb);
        float hU = luma(texture(texture0, sampleUV + vec2(eps, 0.0)).rgb);
        float hV = luma(texture(texture0, sampleUV + vec2(0.0, eps)).rgb);
        float dU = (hC - hU) * 1.45;
        float dV = (hC - hV) * 1.45;

        vec3 T = (abs(geomN.y) > 0.6) ? vec3(1.0, 0.0, 0.0)
                                      : normalize(cross(vec3(0.0, 1.0, 0.0), geomN));
        vec3 B = (abs(geomN.y) > 0.6) ? vec3(0.0, 0.0, 1.0)
                                      : vec3(0.0, -1.0, 0.0);
        N = normalize(geomN + T * dU + B * dV);
    }

    // Wet reflective floor puddles (outdoors / rain / damp stone crypts)
    float puddle = 0.0;
    float specStrength = (surfaceDetail < 0.5) ? 0.55 : 0.14;
    float shininess = (surfaceDetail < 0.5) ? 28.0 : 18.0;
    if (geomN.y > 0.7 && wetness > 0.02)
    {
        float pNoise = valueNoise(fragPosition.xz * 0.55) * 0.65 + valueNoise(fragPosition.xz * 1.65) * 0.35;
        puddle = smoothstep(0.42 - wetness * 0.28, 0.78 - wetness * 0.20, pNoise) * wetness;
        // Wet puddles darken stone slightly and flatten normal with subtle animated rain ripples
        baseAlbedo.rgb *= mix(1.0, 0.72, puddle * 0.65);
        vec3 flatWaterN = vec3(0.0, 1.0, 0.0);
        if (wetness > 0.45 && puddle > 0.15)
        {
            float rip = sin(fragPosition.x * 11.0 + u_time * 7.5) * cos(fragPosition.z * 11.0 - u_time * 6.8);
            flatWaterN = normalize(vec3(rip * 0.045 * wetness, 1.0, -rip * 0.045 * wetness));
        }
        N = normalize(mix(N, flatWaterN, puddle * 0.85));
        specStrength = mix(specStrength, 1.15, puddle);
        shininess = mix(shininess, 56.0, puddle);
    }

    // Hemisphere ambient (ground slightly cooler/darker than sky-facing surfaces)
    float hemi = 0.70 + 0.30 * clamp(N.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 lighting = ambientColor * ambientStrength * hemi;
    vec3 specularTotal = vec3(0.0);

    // Directional sun / moonlight
    vec3 Lsun = normalize(-sunDir);
    float ndlSun = max(dot(N, Lsun), 0.0);
    lighting += sunColor * (ndlSun * sunIntensity);

    vec3 Hsun = normalize(Lsun + V);
    float specSun = pow(max(dot(N, Hsun), 0.0), shininess) * specStrength * 0.55 * sunIntensity;
    specularTotal += sunColor * specSun;

    // Dynamic point lights (Braziers, Portals, Fireballs, Ash-Keeper lantern)
    float totalFireGlow = 0.0;
    int count = clamp(lightCount, 0, MAX_LIGHTS);
    for (int i = 0; i < count; ++i)
    {
        vec3 toLight = lightPos[i] - fragPosition;
        float dist = length(toLight);
        float radius = lightRadius[i];
        if (dist >= radius || radius <= 0.001)
            continue;

        vec3 L = toLight / max(dist, 0.0001);
        float falloff = 1.0 - (dist / radius);
        float atten = falloff * falloff;

        float wrapNdl = max(dot(N, L), 0.0) * 0.80 + 0.20;
        lighting += lightColor[i] * (wrapNdl * atten * 2.25);
        totalFireGlow += atten;

        vec3 H = normalize(L + V);
        float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength * atten * 1.15;
        specularTotal += lightColor[i] * spec;
    }

    vec3 litColor = baseAlbedo.rgb * lighting + specularTotal;

    // Subtle rim light on puddles catching ambient moonlight sky
    if (puddle > 0.1)
    {
        float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        litColor += fogColor * fresnel * puddle * 0.42;
    }

    // Exponential squared distance fog + subtle low-lying ground mist
    float camDist = length(viewPos - fragPosition);
    float groundMist = clamp((1.3 - fragPosition.y) * 0.12, 0.0, 0.14);
    float fogFactor = 1.0 - exp(-pow(camDist * (fogDensity + groundMist * 0.05), 2.0));
    fogFactor = clamp(fogFactor * (1.0 - clamp(totalFireGlow * 0.35, 0.0, 0.45)), 0.0, 1.0);

    vec3 result = mix(litColor, fogColor, fogFactor);
    finalColor = vec4(result, baseAlbedo.a);
}
