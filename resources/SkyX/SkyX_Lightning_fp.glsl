OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Lightning.hlsl (main_fp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform vec3 uColor;
)

MAIN_PARAMETERS
IN(vec3 vUV, TEXCOORD0)
IN(vec4 vData, TEXCOORD1)
MAIN_DECLARATION
{
    vec3 uv = vUV;
    float intensity = 0.0;
    float mult = 1.0;
    float smoothAvance = 16.0;

    float along = vData.x + uv.y * (vData.y - vData.x);
    if (along > vData.z)
    {
        uv.z *= 1.0 - saturate(abs(along - vData.z) * smoothAvance);
    }

    if (uv.y > 2.0)
    {
        uv.y -= 2.0; // get back the y coord
        intensity = saturate(1.0 - 2.0 * length(vec2(0.5, 0.0) - uv.xy)) * mult;
    }
    else
    {
        intensity = (1.0 - 2.0 * abs(0.5 - uv.x)) * mult;
    }

    intensity = pow(intensity, 1.0 / (0.1 + uv.z));

    // Falling effect (uses the y coord after the correction above, like the original)
    smoothAvance = 6.0;
    uv.z *= 1.0 - vData.w * saturate(abs(vData.x + uv.y * (vData.y - vData.x) - vData.z) * smoothAvance);

    gl_FragColor = vec4(uColor * uv.z * intensity, 1.0);
}
