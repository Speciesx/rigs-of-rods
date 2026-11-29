OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// Fullscreen copy for the heat haze compositor (see heathaze.material).
// Unified shader (OgreUnifiedShader.h): GLSL (OpenGL), HLSL (D3D9/D3D11), GLSL via glslang (Vulkan).

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4 worldViewProj;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
IN(vec2 uv0, TEXCOORD0)
OUT(vec2 vUV, TEXCOORD0)
MAIN_DECLARATION
{
    gl_Position = mul(worldViewProj, vertex);
    vUV = uv0;
}
