#version 300 es
precision highp float;

in vec2 vUv;
in vec2 vUvAffine;
in float vClipW;
in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec3 vGouraudLight;
in vec4 vVertexColor;
in float vViewDist;

uniform sampler2D uDiffuseTex;
uniform sampler2D uAsh;
uniform sampler2D uPath;
uniform float uAffineStrength;
uniform vec4 uTintColor;
uniform vec3 uCameraPos;
uniform vec3 uLightAt;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform float uMetallic;
uniform float uSpecPower;
uniform vec3 uFogColor;
uniform vec3 uFogHorizonColor;
uniform float uFogStart;
uniform float uFogDensity;
uniform float uFogHeightBase;
uniform float uFogHeightFalloff;
uniform float uFogFactorScale;
uniform float uEmission;
uniform vec2 uTextureScroll;
uniform float uWorldTime;
uniform float uSpriteMode;

out vec4 fragColor;

void main() {
    if (uTintColor.a < 0.) {
        float r = length(vUv * 2. - 1.);
        fragColor=vec4(.014,.018,.032,.66*(1.-smoothstep(.20,1.,r)));
        return;
    }
    vec2 affineUv = vUvAffine / max(vClipW, 0.0001);
    vec2 uv = (uSpriteMode > 0.5)
        ? vUv
        : mix(vUv, affineUv, clamp(uAffineStrength, 0.0, 1.0));

    vec4 texel = texture(uDiffuseTex, uv + uTextureScroll);
    if (texel.a < 0.5) {
        discard;
    }

    vec3 baseRgb = texel.rgb * vVertexColor.rgb * uTintColor.rgb;
    if (uSpriteMode < 0.5 && uTintColor.a == 3.) {
        vec3 grit = texture(uAsh, uv * 1.13).rgb;
        vec3 pave = texture(uPath, uv).rgb;
        float rough = (grit.g - .43) * .6 + (texel.g - .42) * .28;
        vec2 paths = smoothstep(vec2(.17),vec2(.85),vVertexColor.rg + rough);
        vec3 meadow = texel.rgb * vec3(.76,.75,.57);
        vec3 road = mix(meadow,grit*vec3(.66,.51,.34),paths.g);
        baseRgb = mix(road,pave*vec3(.64,.67,.70),paths.r)*vVertexColor.b;
    }
    // An offset detail octave breaks the repeating pattern on tiling materials.
    if (uSpriteMode < 0.5 && uTintColor.a >= 2.) {
        vec3 detail = texture(uDiffuseTex,mat2(.8,-.6,.6,.8)*uv*2.17).rgb;
        baseRgb *= .86 + .44*detail;
        float moss = sin(vWorldPos.x*.92+sin(vWorldPos.z*.75)) * cos(vWorldPos.z*.38);
        baseRgb *= mix(vec3(.83,.97,1.03),vec3(1.1,1.04,.89),moss*.5+.5);
    } else if (uSpriteMode < 0.5 && uTintColor.a >= 0.9 && uTintColor.a < 1.5 && uMetallic < 0.05 && uEmission < 0.05) {
        // Subtle pixelated stone grain for untextured architectural props
        vec3 cell = floor(vWorldPos * 10.0);
        float grain = fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
        baseRgb *= 0.92 + 0.14 * grain;
    }

    float effectiveEmission = uEmission;
    if (uSpriteMode > 0.5 && texel.a > 0.90) {
        effectiveEmission = max(effectiveEmission, 0.92);
    }
    vec3 lit = mix(baseRgb * vGouraudLight, baseRgb, clamp(effectiveEmission, 0.0, 1.0));

    if (uSpriteMode < 0.5 && uMetallic > 0.01) {
        vec3 N = normalize(vWorldNormal);
        vec3 V = normalize(uCameraPos - vWorldPos);
        vec3 L = normalize(uLightDir);
        vec3 H = normalize(L + V);

        float ndoth = max(dot(N, H), 0.0);
        float spec = (ndoth > 0.0001) ? pow(ndoth, max(uSpecPower, 2.0)) : 0.0;
        float fresBase = max(1.0 - max(dot(N, V), 0.0), 0.0);
        float fresnel = (fresBase > 0.0001) ? pow(fresBase, 2.4) : 0.0;
        vec3 steelSpec = uLightColor * spec * 0.85 + vec3(0.54, 0.73, 1.0) * fresnel * 0.58;
        lit += steelSpec * uMetallic * (0.35 + 0.65 * texel.rgb);
    }

    if (uSpriteMode < 0.5 && uTextureScroll.y != 0. && vWorldNormal.y > .8) {
        vec2 wave = vWorldPos.xz*vec2(3.,8.);
        float crest = sin(wave.y+sin(wave.x+uWorldTime*1.7)+uWorldTime*2.3);
        float gaze = 1.-abs(normalize(uCameraPos-vWorldPos).y);
        lit=mix(vec3(.027,.14,.17),vec3(.30,.57,.62),gaze*gaze*.74+.16*crest);
        lit+=vec3(.54,.55,.39)*smoothstep(.89,1.,crest)*texel.g;
    }
    if(uFogFactorScale>0.) {
        float warmth = max(0.,1.-distance(vWorldPos,uLightAt)/6.5);
        lit += warmth*warmth * (1.+.07*sin(uWorldTime*7.)) * vec3(1.,.43,.095) * (.20+baseRgb) * (uSpriteMode > 0.5 ? 0.55 : 1.0);
        if(uSpriteMode < 0.5 && uTintColor.a>=2. && vWorldNormal.y>.6) {
            float shade = sin(dot(vWorldPos.xz,vec2(.69,.34))+sin(vWorldPos.z*1.8)+uWorldTime*.18);
            lit *= .91+.12*shade;
        }
    } else {
        lit *= vec3(.69,.78,.88);
    }
    float d = max(vViewDist - uFogStart, 0.0);
    float expFog = (d > 0.0001) ? (1.0 - exp(-pow(d * uFogDensity, 1.28))) : 0.0;
    float heightFactor = clamp(exp(-(vWorldPos.y - uFogHeightBase) * uFogHeightFalloff), 0.0, 1.0);
    vec2 mistGrid = floor(vWorldPos.xz * 2.0) * 0.5;
    float bands = 0.57 + 0.28 * sin(dot(mistGrid, vec2(0.17, 0.22)) + uWorldTime * 0.42)
                       + 0.15 * sin(dot(mistGrid, vec2(-0.37, 0.09)) - uWorldTime * 0.25);
    float nearFade = smoothstep(8.0, 42.0, vViewDist);
    float bank = heightFactor * heightFactor * nearFade * bands * 0.27;
    float fogFactor = clamp(expFog * mix(0.79, 1.06, heightFactor) + bank, 0.0, 1.0) * uFogFactorScale;

    vec3 fogRgb = mix(uFogColor, uFogHorizonColor, clamp(0.13 + vWorldPos.y / 42.0 + bank * 0.55, 0.0, 0.69));
    // Keep shadow troughs moody & atmospheric while preserving dark-fantasy readability
    vec3 graded = pow(max(lit, vec3(0.0)), vec3(0.97));
    float luma = dot(graded, vec3(0.299, 0.587, 0.114));
    graded *= mix(vec3(0.91, 0.94, 1.04), vec3(1.03, 1.00, 0.95), smoothstep(0.12, 0.65, luma));
    vec3 finalRgb = mix(graded, fogRgb, fogFactor);

    fragColor = vec4(finalRgb, 1.0);
}
