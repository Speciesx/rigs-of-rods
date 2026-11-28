OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Skydome.hlsl (main_fp); defines: LDR (tone mapping), STARFIELD.
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

#ifdef STARFIELD
OGRE_UNIFORMS(
    uniform float uTime;
    uniform vec3  uLightDir;
    uniform float uG;
    uniform float uG2;
    uniform float uExposure;
)
SAMPLER2D(uStarfield, 0);
#else
OGRE_UNIFORMS(
    uniform vec3  uLightDir;
    uniform float uG;
    uniform float uG2;
    uniform float uExposure;
)
#endif

MAIN_PARAMETERS
IN(vec2 vUV, TEXCOORD0)
IN(vec3 vRayleighColor, TEXCOORD1)
IN(vec3 vMieColor, TEXCOORD2)
IN(vec3 vDirection, TEXCOORD3)
IN(float vOpacity, TEXCOORD4)
IN(float vHeight, TEXCOORD5)
MAIN_DECLARATION
{
    float fCos = dot(uLightDir, vDirection) / length(vDirection);
    float fCos2 = fCos * fCos;

    float rayleighPhase = 0.75 * (1.0 + 0.5 * fCos2);
    float miePhase = 1.5 * ((1.0 - uG2) / (2.0 + uG2)) * (1.0 + fCos2) / pow(1.0 + uG2 - 2.0 * uG * fCos, 1.5);

    vec3 scattering = rayleighPhase * vRayleighColor + miePhase * vMieColor;
#ifdef LDR
    vec4 color = vec4(vec3_splat(1.0) - exp(-uExposure * scattering), vOpacity);
#else // HDR
    vec4 color = vec4(uExposure * scattering, vOpacity);
#endif

    // Night rendering
    float nightmult = saturate(1.0 - max(color.x, max(color.y, color.z)) * 10.0);
    vec3 night = vec3(0.05, 0.05, 0.1) * (2.0 - 0.75 * saturate(-uLightDir.y)) * pow(vHeight, 3.0);
#ifndef LDR
    night = pow(night, vec3_splat(2.2)); // HDR: linear pipeline -> gamma correction
#endif
#ifdef STARFIELD
    night += texture2D(uStarfield, vUV + uTime).rgb * (0.35 + saturate(-uLightDir.y * 0.45));
#endif
    color.xyz += nightmult * night;

    gl_FragColor = color;
}
