OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Moon.hlsl (main_vp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4 uWorldViewProj;
    uniform mat4 uWorld;
    uniform vec3 uSkydomeCenter;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
IN(vec2 uv0, TEXCOORD0)
OUT(vec4 vUVYLength, TEXCOORD0)
MAIN_DECLARATION
{
    gl_Position = mul(uWorldViewProj, vertex);
    // Never clip at the far plane: Hydrax renders reflection/refraction with an oblique near clip plane,
    // which tilts the far plane and cut holes into the sky (water-coloured "black spots").
    gl_Position.z = min(gl_Position.z, gl_Position.w * 0.99999);

    vec3 ObjectSpacePosition = mul(uWorld, vertex).xyz - uSkydomeCenter;

    vUVYLength.xy = uv0;                            // UV
    vUVYLength.z  = ObjectSpacePosition.y;          // Y
    vUVYLength.w  = length(ObjectSpacePosition);    // length
}
