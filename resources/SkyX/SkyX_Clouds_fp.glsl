OGRE_NATIVE_GLSL_VERSION_DIRECTIVE
// --------------------------------------------------------------------------------
// This source file is part of SkyX.
// Copyright (C) 2009-2012 Xavier Verguin Gonzalez <xavyiy@gmail.com>
// Licensed under the GNU Lesser General Public License, version 2 or later.
//
// Unified shader (OgreUnifiedShader.h): one source for GLSL (OpenGL), HLSL (D3D9/D3D11)
// and GLSL via glslang (Vulkan). Port of SkyX_Clouds.hlsl (main_fp); LDR selects tone mapping.
// --------------------------------------------------------------------------------

#include <OgreUnifiedShader.h>

OGRE_UNIFORMS(
    uniform float uExposure;
    uniform vec3  uSunColor;
    uniform float uHeight;
    uniform float uTime;
    uniform float uScale;
    uniform vec2  uWindDirection;
    uniform float uCloudLayerHeightVolume;
    uniform float uCloudLayerVolumetricDisplacement;
    uniform vec3  uAmbientLuminosity;
    uniform float uDetailAttenuation;
    uniform float uDistanceAttenuation;
)

SAMPLER2D(uClouds, 0);
SAMPLER2D(uCloudsNormal, 1);
SAMPLER2D(uCloudsTile, 2);

MAIN_PARAMETERS
IN(vec3 vDirection, TEXCOORD0)
MAIN_DECLARATION
{
    vec2 wind = uTime * uWindDirection * 0.25;

    // Cloud pixel length on the projected plane, and its 3D position
    float vh = uHeight / vDirection.y;
    vec3 CloudPosition = vDirection * vh;

    vec2 TexCoord = CloudPosition.xz * uScale;
    float Density = texture2D(uClouds, TexCoord + wind).r;
    vec3 Normal = -(2.0 * texture2D(uCloudsNormal, TexCoord + wind).xyz - 1.0);
    Normal.zy = Normal.yz;

    // Volumetric effect
    float CloudLayerHeightVolume = uCloudLayerHeightVolume * vDirection.y;
    float CloudLayerVolumetricDisplacement = uCloudLayerVolumetricDisplacement * vDirection.y;
    vec3 iNewPosition = normalize(vDirection + CloudLayerVolumetricDisplacement * vec3(Normal.x, 0.0, Normal.z));
    vh = (uHeight + uHeight * (1.0 - Density) * CloudLayerHeightVolume) / iNewPosition.y;
    CloudPosition = iNewPosition * vh;
    TexCoord = CloudPosition.xz * uScale;
    Density = texture2D(uClouds, TexCoord + wind + vec2(0.2, 0.6)).r; // little offset

    float CloudTile = texture2D(uCloudsTile, TexCoord - wind).r;

    vec3 PixelColor = uAmbientLuminosity + uSunColor * Density;

    float Alpha = Density * saturate(10.0 * saturate(-uDistanceAttenuation + vDirection.y));

    vec4 color = vec4(PixelColor * (1.0 - Density * 0.35), Alpha * saturate(1.0 - CloudTile * uDetailAttenuation));

#ifdef LDR
    color.xyz = vec3_splat(1.0) - exp(-uExposure * color.xyz);
#else // HDR
    color.xyz *= pow(uExposure, 0.5);
#endif
    gl_FragColor = color;
}
