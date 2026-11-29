OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// Heat haze particle fragment shader (see heathaze.material).
// Unified shader (OgreUnifiedShader.h): GLSL (OpenGL), HLSL (D3D9/D3D11), GLSL via glslang (Vulkan).

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform float time;
    uniform float strength;
)

SAMPLER2D(sceneMap, 0);
SAMPLER2D(noiseMap, 1);

MAIN_PARAMETERS
IN(vec2 vUV, TEXCOORD0)
IN(vec4 vClip, TEXCOORD1)
IN(vec4 vColour, TEXCOORD2)
MAIN_DECLARATION
{
    // soft round particle
    vec2 c = vUV * 2.0 - 1.0;
    float fall = saturate(1.0 - dot(c, c));
    fall *= fall;

    // two scrolling noise layers -> offset in -1..1
    vec2 n = texture2D(noiseMap, vUV * 0.7 + vec2(0.0, time * 0.9)).rg
           + texture2D(noiseMap, vUV * 1.3 + vec2(time * 0.37, time * 0.6)).rg - 1.0;

    // screen position of this pixel in the scene texture
    vec2 screen = vClip.xy / vClip.w * 0.5 + 0.5;
#ifdef OGRE_HLSL
    screen.y = 1.0 - screen.y; // D3D: v goes down
#endif

    float amount = fall * vColour.a;
    vec3 scene = texture2D(sceneMap, screen + n * strength * amount).rgb;
    gl_FragColor = vec4(scene, saturate(amount * 3.0));
}
