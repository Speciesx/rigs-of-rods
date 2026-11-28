OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_VolClouds_Lightning.hlsl (main_fp).
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform float uInterpolation;
    uniform vec3  uSunDirection;
    uniform vec3  uAmbientColor;
    uniform vec3  uSunColor;
    uniform vec4  uLightResponse;   // x: sun light power, y: sun beta multiplier, z: ambient multiplier, w: distance attenuation
    uniform vec4  uAmbientFactors;  // x: constant, y: linear, z: quadratic, w: cubic
    uniform vec4  uLightning0;
    uniform vec4  uLightning1;
    uniform vec4  uLightning2;
    uniform vec3  uLightningColor;
)

SAMPLER3D(uDensity0, 0);
SAMPLER3D(uDensity1, 1);
SAMPLER2D(uNoise, 2);

MAIN_PARAMETERS
IN(vec3 v3DCoord, TEXCOORD0)
IN(vec2 vNoiseUV, TEXCOORD1)
IN(float vOpacity, TEXCOORD2)
IN(vec3 vEyePixel, TEXCOORD3)
IN(float vDistance, TEXCOORD4)
IN(vec4 vPositionAtt, TEXCOORD5)
MAIN_DECLARATION
{
    vec3 Noise = texture2D(uNoise, vNoiseUV * 5.0).rgb;
    vec3 Final3DCoord = v3DCoord + 0.002575 * (Noise - 0.5) * 2.0;
    Final3DCoord.z = saturate(Final3DCoord.z);

    vec3 Density0 = texture3D(uDensity0, Final3DCoord).rgb;
    vec3 Density1 = texture3D(uDensity1, Final3DCoord).rgb;
    vec3 Density  = Density0 * (1.0 - uInterpolation) + Density1 * uInterpolation;

    vec3 finalcolor = vec3(0.0, 0.0, 0.0);
    float Opacity = 0.0;

    if (Density.x > 0.0)
    {
        float cos0 = saturate(dot(uSunDirection, vEyePixel));
        float c2 = cos0 * cos0;

        float Beta = c2 * uLightResponse.y * (0.5 + 2.5 * saturate(1.0 - 2.0 * uSunDirection.y) * Density.y);

        float sunaccumulation = max(0.2, saturate(Beta + Density.y * uLightResponse.x + pow(vDistance, 1.5) * uLightResponse.w));
        float z = v3DCoord.z;
        float ambientaccumulation =
            saturate(uAmbientFactors.x + uAmbientFactors.y * z + uAmbientFactors.z * z * z + uAmbientFactors.w * z * z * z) * uLightResponse.z;

        finalcolor = uAmbientColor * ambientaccumulation + uSunColor * sunaccumulation;
        Opacity = (1.0 - exp(-Density.x * (7.5 - 6.5 * z))) * vOpacity;

        vec3 lightningColor = uLightningColor * 2.0 * (vec3_splat(1.0) - saturate(finalcolor));

        finalcolor += lightningColor * uLightning0.w / (0.85 + vPositionAtt.w * length(uLightning0.xyz - vPositionAtt.xyz));
        finalcolor += lightningColor * uLightning1.w / (0.85 + vPositionAtt.w * length(uLightning1.xyz - vPositionAtt.xyz));
        finalcolor += lightningColor * uLightning2.w / (0.85 + vPositionAtt.w * length(uLightning2.xyz - vPositionAtt.xyz));
    }

    gl_FragColor = vec4(finalcolor, Opacity);
}
