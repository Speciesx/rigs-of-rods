OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Lightning.hlsl (main_vp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4 uWorldViewProj;
    uniform vec3 uData;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
IN(vec4 colour, COLOR)
IN(vec2 uv0, TEXCOORD0)
OUT(vec3 vUV, TEXCOORD0)
OUT(vec4 vData, TEXCOORD1)
MAIN_DECLARATION
{
    gl_Position = mul(uWorldViewProj, vertex);
    vUV.xy = uv0;

    // Alpha
    vUV.z = uData.x;

    if (colour.x > 0.5)
    {
        // Reverse the y coord and mark it
        vUV.y = 2.0 + (1.0 - vUV.y);
    }

    vData.xy = colour.yz;
    vData.zw = uData.yz;
}
