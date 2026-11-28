OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_VolClouds_Lightning.hlsl (main_vp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4  uWorldViewProj;
    uniform vec3  uCameraPosition;
    uniform float uRadius;
)

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
IN(vec3 uv0, TEXCOORD0)
IN(vec2 uv1, TEXCOORD1)
IN(float uv2, TEXCOORD2)
OUT(vec3 v3DCoord, TEXCOORD0)
OUT(vec2 vNoiseUV, TEXCOORD1)
OUT(float vOpacity, TEXCOORD2)
OUT(vec3 vEyePixel, TEXCOORD3)
OUT(float vDistance, TEXCOORD4)
OUT(vec4 vPositionAtt, TEXCOORD5)
MAIN_DECLARATION
{
    gl_Position = mul(uWorldViewProj, vertex);
    // Never clip at the far plane: Hydrax renders reflection/refraction with an oblique near clip plane,
    // which tilts the far plane and cut holes into the sky (water-coloured "black spots").
    gl_Position.z = min(gl_Position.z, gl_Position.w * 0.99999);

    v3DCoord = uv0;                                        // 3D coords
    vNoiseUV = uv1;                                        // noise coords
    vOpacity = uv2;                                        // opacity
    vEyePixel = normalize(vertex.xyz - uCameraPosition);     // eye to pixel vector
    vDistance = length(vec2(vertex.x, vertex.z)) / uRadius; // distance in [0,1]

    vPositionAtt.xyz = vertex.xyz;
    vPositionAtt.w = 225.0 / uRadius;
}
