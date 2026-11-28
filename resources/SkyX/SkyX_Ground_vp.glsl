OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Ground.hlsl (main_vp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform mat4  uWorldViewProj;
    uniform mat4  uWorld;
    uniform vec3  uLightDir;
    uniform vec3  uCameraPos;
    uniform vec3  uCameraPos_;
    uniform vec3  uInvWaveLength;
    uniform float uInnerRadius;
    uniform float uKrESun;              // Kr * ESun
    uniform float uKr4PI;               // Kr * 4 * PI
    uniform float uKm4PI;               // Km * 4 * PI
    uniform float uScale;               // 1 / (outerRadius - innerRadius)
    uniform float uScaleDepth;          // where the average atmosphere density is found
    uniform float uScaleOverScaleDepth; // scale / scaleDepth
    uniform float uSkydomeRadius;
    uniform float uSamples;             // number of samples, at most SKYX_MAX_SAMPLES
)

float scaleFunc(float fCos, float scaleDepth)
{
    float x = 1.0 - fCos;
    return scaleDepth * exp(-0.00287 + x * (0.459 + x * (3.83 + x * (-6.80 + x * 5.25))));
}

#define SKYX_MAX_SAMPLES 8

MAIN_PARAMETERS
IN(vec4 vertex, POSITION)
OUT(vec3 vRayleighColor, TEXCOORD0)
OUT(vec3 vDirection, TEXCOORD1)
MAIN_DECLARATION
{
    gl_Position = mul(uWorldViewProj, vertex);

    vec3 vertexWorldPos = mul(uWorld, vertex).xyz;

    // Ray from the camera to the vertex; its length is the far point of the ray through the atmosphere
    vec3 v3Pos;
    v3Pos.xz = (vertexWorldPos.xz - uCameraPos_.xz) / uSkydomeRadius;
    v3Pos.y = uCameraPos.y + vertexWorldPos.y / uSkydomeRadius;

    vec3 v3Ray = v3Pos - uCameraPos;
    float fFar = length(v3Ray);
    v3Ray /= fFar;

    vec3 v3Start = uCameraPos;
    float fStartDepth = exp((uInnerRadius - uCameraPos.y) / uScaleDepth);
    float fCameraAngle = dot(v3Ray, uCameraPos) / length(v3Pos);
    float fLightAngle = dot(normalize(uLightDir), v3Pos) / length(v3Pos);
    float fCameraScale = scaleFunc(fCameraAngle, uScaleDepth);
    float fLightScale = scaleFunc(fLightAngle, uScaleDepth);
    float fCameraOffset = fStartDepth * fCameraScale;
    float fTemp = fLightScale + fCameraScale;

    float fSampleLength = fFar / uSamples;
    float fScaledLength = fSampleLength * uScale;
    vec3 v3SampleRay = v3Ray * fSampleLength;
    vec3 v3SamplePoint = v3Start + v3SampleRay * 0.5;

    // Fixed trip count, samples beyond uSamples are masked out (see SkyX_Skydome_vp.glsl)
    vec3 color = vec3(0.0, 0.0, 0.0);
    for (int i = 0; i < SKYX_MAX_SAMPLES; i++)
    {
        float fMask = (float(i) < uSamples) ? 1.0 : 0.0;
        float fHeight = length(v3SamplePoint);
        float fDepth = exp(uScaleOverScaleDepth * (uInnerRadius - fHeight));
        float fScatter = fDepth * fTemp - fCameraOffset;
        vec3 v3Attenuate = exp(-fScatter * (uInvWaveLength * uKr4PI + uKm4PI));

        color += v3Attenuate * (fDepth * fScaledLength * fMask);
        v3SamplePoint += v3SampleRay;
    }

    vRayleighColor = color * (uInvWaveLength * uKrESun);
    vDirection     = uCameraPos - v3Pos;
}
