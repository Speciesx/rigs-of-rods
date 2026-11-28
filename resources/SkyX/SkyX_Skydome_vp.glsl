// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Skydome.hlsl (main_vp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4  uWorldViewProj;
    uniform vec3  uLightDir;
    uniform vec3  uCameraPos;
    uniform vec3  uInvWaveLength;
    uniform float uInnerRadius;
    uniform float uKrESun;              // Kr * ESun
    uniform float uKmESun;              // Km * ESun
    uniform float uKr4PI;               // Kr * 4 * PI
    uniform float uKm4PI;               // Km * 4 * PI
    uniform float uScale;               // 1 / (outerRadius - innerRadius)
    uniform float uScaleDepth;          // where the average atmosphere density is found
    uniform float uScaleOverScaleDepth; // scale / scaleDepth
    uniform float uSamples;             // number of samples, at most SKYX_MAX_SAMPLES
)

float scaleFunc(float fCos, float scaleDepth)
{
    float x = 1.0 - fCos;
    return scaleDepth * exp(-0.00287 + x * (0.459 + x * (3.83 + x * (-6.80 + x * 5.25))));
}

#define SKYX_MAX_SAMPLES 8

MAIN_PARAMETERS
IN(vec4 iPosition, POSITION)
IN(vec3 iNPosition, TEXCOORD0)
IN(vec2 iUV, TEXCOORD1)
IN(float iOpacity, TEXCOORD2)
OUT(vec2 vUV, TEXCOORD0)
OUT(vec3 vRayleighColor, TEXCOORD1)
OUT(vec3 vMieColor, TEXCOORD2)
OUT(vec3 vDirection, TEXCOORD3)
OUT(float vOpacity, TEXCOORD4)
OUT(float vHeight, TEXCOORD5)
MAIN_DECLARATION
{
    gl_Position = mul(uWorldViewProj, iPosition);
    // Never clip at the far plane: Hydrax renders reflection/refraction with an oblique near clip plane,
    // which tilts the far plane and cut holes into the sky (water-coloured "black spots").
    gl_Position.z = min(gl_Position.z, gl_Position.w * 0.99999);

    vec3 v3Pos = iNPosition;
    v3Pos.y += uInnerRadius;

    vec3 v3Ray = v3Pos - uCameraPos;
    float fFar = length(v3Ray);
    v3Ray /= fFar;

    // Ray start and its scattering offset
    vec3 v3Start = uCameraPos;
    float fCamHeight = uCameraPos.y;
    float fStartAngle = dot(v3Ray, v3Start) / fCamHeight;
    float fStartDepth = exp(uScaleOverScaleDepth * (uInnerRadius - uCameraPos.y));
    float fStartOffset = fStartDepth * scaleFunc(fStartAngle, uScaleDepth);

    float fSampleLength = fFar / uSamples;
    float fScaledLength = fSampleLength * uScale;
    vec3 v3SampleRay = v3Ray * fSampleLength;
    vec3 v3SamplePoint = v3Start + v3SampleRay * 0.5;

    // Fixed trip count (a loop bounded by a uniform is not reliable on every target);
    // samples beyond uSamples are masked out.
    vec3 color = vec3(0.0, 0.0, 0.0);
    for (int i = 0; i < SKYX_MAX_SAMPLES; i++)
    {
        float fMask = (float(i) < uSamples) ? 1.0 : 0.0;
        float fHeight = length(v3SamplePoint);
        float fDepth = exp(uScaleOverScaleDepth * (uInnerRadius - fHeight));

        float fLightAngle = dot(uLightDir, v3SamplePoint) / fHeight;
        float fCameraAngle = dot(v3Ray, v3SamplePoint) / fHeight;

        float fScatter = fStartOffset + fDepth * (scaleFunc(fLightAngle, uScaleDepth) - scaleFunc(fCameraAngle, uScaleDepth));
        vec3 v3Attenuate = exp(-fScatter * (uInvWaveLength * uKr4PI + uKm4PI));

        color += v3Attenuate * (fDepth * fScaledLength * fMask);
        v3SamplePoint += v3SampleRay;
    }

    vRayleighColor = color * (uInvWaveLength * uKrESun);
    vMieColor      = color * uKmESun;
    vDirection     = uCameraPos - v3Pos;
    vUV = iUV;
    vOpacity = iOpacity;
    vHeight = 1.0 - iNPosition.y;
}
