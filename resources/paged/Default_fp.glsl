OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// PagedGeometry pixel shader: texture * vertex colour, alpha test (also for the distance fading), linear fog.
// Unified shader (OgreUnifiedShader.h): GLSL (OpenGL 3+), HLSL and GLSL via glslang (Vulkan).

#include <OgreUnifiedShader.h>

#ifdef USE_FOG
OGRE_UNIFORMS_BEGIN
    uniform vec4 fogColour;
    uniform vec4 fogParams;
OGRE_UNIFORMS_END
#endif

SAMPLER2D(texMap, 0);

MAIN_PARAMETERS
IN(vec4 oUV, TEXCOORD0)
IN(vec4 oColour, TEXCOORD1)
IN(float oFogCoord, TEXCOORD2)
MAIN_DECLARATION
{
    vec4 texColour = texture2D(texMap, oUV.xy);
#ifdef ALPHA_TEST
    // texture and fading (vertex alpha) separately: their product would cut the grass blades too early
    if (texColour.a < 0.5 || oColour.a < 0.5)
        discard;
#endif
    vec4 colour = texColour * saturate(oColour);
#ifdef USE_FOG
    float fogf = saturate((fogParams.z - abs(oFogCoord)) * fogParams.w);
    colour.rgb = mix(fogColour.rgb, colour.rgb, fogf);
#endif
    gl_FragColor = colour;
}
