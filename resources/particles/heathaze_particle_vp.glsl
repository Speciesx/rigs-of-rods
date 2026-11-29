OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// Heat haze particle vertex shader (see heathaze.material).
// Unified shader (OgreUnifiedShader.h): GLSL (OpenGL), HLSL (D3D9/D3D11), GLSL via glslang (Vulkan).

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4 worldViewProj;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
IN(vec4 colour, COLOR)
IN(vec2 uv0, TEXCOORD0)
OUT(vec2 vUV, TEXCOORD0)
OUT(vec4 vClip, TEXCOORD1)
OUT(vec4 vColour, TEXCOORD2)
MAIN_DECLARATION
{
    gl_Position = mul(worldViewProj, vertex);
    vClip = gl_Position;
    vUV = uv0;
    vColour = colour;
}
