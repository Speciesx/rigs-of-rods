OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Ground.hlsl (main_fp); LDR selects tone mapping.
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

#ifdef LDR
OGRE_UNIFORMS(
    uniform vec3  uLightDir;
    uniform float uExposure;
)
#else
OGRE_UNIFORMS(
    uniform vec3  uLightDir;
)
#endif

MAIN_PARAMETERS
IN(vec3 vRayleighColor, TEXCOORD0)
IN(vec3 vDirection, TEXCOORD1)
MAIN_DECLARATION
{
    float fCos = dot(uLightDir, vDirection) / length(vDirection);
    float fCos2 = fCos * fCos;

    float rayleighPhase = 0.75 * (1.0 + 0.5 * fCos2);

    vec4 color = vec4(rayleighPhase * vRayleighColor, 1.0);
#ifdef LDR
    color.xyz = vec3_splat(1.0) - exp(-uExposure * color.xyz);
#endif
    gl_FragColor = color;
}
