OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// This file is part of the Caelum project.
// It is subject to the license terms in the LICENSE file found in the top-level directory
// of this distribution.
//
// Unified shader (OgreUnifiedShader.h): GLSL (OpenGL), HLSL (D3D9/D3D11), GLSL via glslang (Vulkan).
// Port of Precipitation.hlsl (MainVP).

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4 worldviewproj_matrix;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
OUT(vec2 scr_pos, TEXCOORD0)
MAIN_DECLARATION
{
    // Use standard transform.
    gl_Position = mul(worldviewproj_matrix, vertex);

    // Convert to image-space
    vec2 corner = sign(vertex.xy);
    scr_pos = (vec2(corner.x, -corner.y) + 1.0) * 0.5;
}
