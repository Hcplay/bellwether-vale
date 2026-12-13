#version 300 es
precision highp float;
in vec3 vDir;
uniform sampler2D uSkyTex;
uniform float uTime;
uniform float uValeSkyBlend;
uniform vec3 uFogColor;
uniform vec3 uFogHorizonColor;
out vec4 fragColor;
void main() {
    vec3 d = normalize(vDir);
    vec2 uv = d.xz / (max(d.y,0.)+.29);
    vec2 wind = vec2(.004,.0017)*uTime;
    float c = texture(uSkyTex, uv*.23-wind).g*.72 +
              texture(uSkyTex, uv*.67+wind*.73).g*.28;
    vec3 light = normalize(vec3(.32,.29,-1.));
    float sun = max(dot(d,light),0.);
    float high = smoothstep(-.08,.76,d.y);
    vec3 rim = mix(uFogHorizonColor*1.55,vec3(.90,.57,.36),uValeSkyBlend);
    vec3 upper = mix(uFogColor*.7,vec3(.066,.145,.22),uValeSkyBlend);
    vec3 sky = mix(rim,upper,high);
    float clouds = smoothstep(.09,.53,c);
    vec3 billow = mix(upper*.86,rim*1.16,smoothstep(.1,.65,c));
    sky = mix(sky,billow,clouds*.77);
    vec3 shine = mix(vec3(.70,.95,1),vec3(1,.69,.38),uValeSkyBlend);
    sky += shine * (.19*pow(sun,7.)+.39*pow(sun,64.)+.27*pow(sun,320.))*(1.-clouds*.7);
    sky = mix(sky,vec3(1,.94,.79),smoothstep(.9988,.9991,sun)*(1.-.45*clouds));
    sky = mix(mix(uFogColor,uFogHorizonColor,.66),sky,smoothstep(-.04,.195,d.y));
    fragColor=vec4(sky,1.);
}
