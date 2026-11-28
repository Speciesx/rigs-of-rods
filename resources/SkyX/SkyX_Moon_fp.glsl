OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Moon.hlsl (main_fp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform vec3  uMoonPhase;
    uniform vec3  uMoonHalo1;
    uniform vec3  uMoonHalo2;
    uniform float uMoonHaloFlip;
)

SAMPLER2D(uMoon, 0);
SAMPLER2D(uMoonHalo, 1);

MAIN_PARAMETERS
IN(vec4 vUVYLength, TEXCOORD0)
MAIN_DECLARATION
{
    vec2 uv = vUVYLength.xy;
    vec4 color = texture2D(uMoon, uv);

    // Moon phase + halo
    float radius = abs(uMoonPhase.x);
    vec2 center = vec2(uMoonPhase.y, 0.5);
    float dist = length(uv - center);
    float att = saturate((radius - dist + 0.015) * 40.0);

    if (uMoonHaloFlip > 0.5)
    {
        uv.x = 1.0 - uv.x;
    }

    vec2 haloUV = vec2(uv.x / 4.0, uv.y / 2.0);
    vec2 halo1UV = vec2(uMoonHalo1.x + haloUV.x, uMoonHalo1.y + haloUV.y);
    vec2 halo2UV = vec2(uMoonHalo2.x + haloUV.x, uMoonHalo2.y + haloUV.y);

    float haloIntensity = texture2D(uMoonHalo, halo1UV).w * uMoonHalo1.z + texture2D(uMoonHalo, halo2UV).w * uMoonHalo2.z;
    haloIntensity = pow(haloIntensity, uMoonPhase.z);

    if (uMoonPhase.x > 0.0)
    {
        color.rgb *= 0.16 + (1.0 - 0.16) * (1.0 - att);
        color.rgb += saturate(haloIntensity - color.r) * (1.0 - (1.0 - att) * color.a);
    }
    else
    {
        color.rgb *= 0.16 + (1.0 - 0.16) * att;
        color.rgb += saturate(haloIntensity - color.r) * (1.0 - att * color.a);
    }

    color.rgb += (1.0 - color.a) * 1.4 * (1.0 - pow(color.a, 2.0 * haloIntensity)); // anti-alias at the moon edges
    color.rgb = saturate(color.rgb);

    color.a = max(color.a, haloIntensity);

    // Transparency at the horizon
    color.a *= saturate((vUVYLength.z / vUVYLength.w) * 10.0);
    gl_FragColor = color;
}
