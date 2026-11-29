/*
    This source file is part of Rigs of Rods
    Copyright 2005-2012 Pierre-Michel Ricordel
    Copyright 2007-2012 Thomas Fischer

    For more information, see http://www.rigsofrods.org/

    Rigs of Rods is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License version 3, as
    published by the Free Software Foundation.

    Rigs of Rods is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with Rigs of Rods. If not, see <http://www.gnu.org/licenses/>.
*/

#include "RTSSManager.h"

#include "Actor.h"
#include "CameraManager.h"
#include "GfxScene.h"
#include "AppContext.h"

#include <Ogre.h>
#include <Terrain/OgreTerrain.h>
#include <Overlay/OgreOverlayContainer.h>
#include <OgreMaterialManager.h>
#include <RTShaderSystem/OgreRTShaderSystem.h>

using namespace Ogre;
using namespace RoR;

namespace {

const char* NO_SHADOW_CASTER_MAT = "RoR/NoShadowCaster";
const char* SHADOW_CASTER_MAT = "RoR/ShadowCaster";
const char* ALPHA_CASTER_SUFFIX = "/RoRShadowCaster";

/// Shadow caster that draws nothing (writes neither colour nor depth)
MaterialPtr GetNoShadowCaster()
{
    MaterialPtr mat = MaterialManager::getSingleton().getByName(NO_SHADOW_CASTER_MAT, RGN_DEFAULT);
    if (!mat)
    {
        mat = MaterialManager::getSingleton().create(NO_SHADOW_CASTER_MAT, RGN_DEFAULT);
        mat->setReceiveShadows(false);
        Pass* pass = mat->getTechnique(0)->getPass(0);
        pass->setLightingEnabled(false);
        pass->setColourWriteEnabled(false);
        pass->setDepthWriteEnabled(false);
    }
    return mat;
}

bool IsShadowCasterMaterial(const Material& mat)
{
    const String& name = mat.getName();
    return name == SHADOW_CASTER_MAT || name == NO_SHADOW_CASTER_MAT
        || StringUtil::endsWith(name, ALPHA_CASTER_SUFFIX, false)
        || StringUtil::endsWith(name, "/ShadowCaster", false)
        || StringUtil::endsWith(name, "/D3D11ShadowCaster", false);
}

/// Shared caster for everything without an own caster: depth only, with depth bias. Shaded by the RTSS
/// (technique resolver) like OGRE's default caster.
MaterialPtr GetSharedShadowCaster()
{
    MaterialPtr mat = MaterialManager::getSingleton().getByName(SHADOW_CASTER_MAT, RGN_DEFAULT);
    if (!mat)
    {
        mat = MaterialManager::getSingleton().create(SHADOW_CASTER_MAT, RGN_DEFAULT);
        mat->setReceiveShadows(false);
        Pass* pass = mat->getTechnique(0)->getPass(0);
        // The caster only writes depth - no lighting (RTSS would add per-pixel lighting, reading NORMAL;
        // D3D11 fails on meshes without normals, e.g. terrain)
        pass->setLightingEnabled(false);
        pass->setDepthBias(RTSSManager::CASTER_DEPTH_BIAS, RTSSManager::CASTER_SLOPE_SCALE_BIAS);
    }
    return mat;
}

/// Caster of an alpha tested material: its first texture + alpha test, no shaders (the RTSS adds them). OGRE would
/// otherwise copy texture and alpha test into a fixed function pass per object, which GL3+, D3D11 and Vulkan can't
/// draw: the leaves cast solid quads.
MaterialPtr GetAlphaTestedCaster(const Material& mat, const Pass& src)
{
    const String name = mat.getName() + ALPHA_CASTER_SUFFIX;
    MaterialPtr caster = MaterialManager::getSingleton().getByName(name, mat.getGroup());
    if (caster)
        return caster;

    caster = MaterialManager::getSingleton().create(name, mat.getGroup());
    caster->setReceiveShadows(false);
    Pass* pass = caster->getTechnique(0)->getPass(0);
    pass->setLightingEnabled(false);
    pass->setAlphaRejectSettings(src.getAlphaRejectFunction(), src.getAlphaRejectValue());
    pass->setCullingMode(src.getCullingMode());
    pass->setManualCullingMode(src.getManualCullingMode());
    pass->setDepthBias(RTSSManager::CASTER_DEPTH_BIAS, RTSSManager::CASTER_SLOPE_SCALE_BIAS);
    if (src.getNumTextureUnitStates() > 0) // copy constructor with the new parent (operator= keeps the source pass)
        pass->addTextureUnitState(OGRE_NEW TextureUnitState(pass, *src.getTextureUnitState(0)));
    return caster;
}

void ApplyShadowCasterRules(const String& groupName)
{
    int changed = 0;
    auto it = MaterialManager::getSingleton().getResourceIterator();
    while (it.hasMoreElements())
    {
        MaterialPtr mat = static_pointer_cast<Material>(it.getNext());
        if (!groupName.empty() && mat->getGroup() != groupName)
            continue;
        if (RTSSManager::SetupShadowCaster(*mat))
            changed++;
    }
    if (changed > 0)
        LOG(fmt::format("[RoR|Gfx] Shadow casters: {} materials in {} set up", changed,
            groupName.empty() ? String("all groups") : "group '" + groupName + "'"));
}

class ShadowCasterRulesListener: public ResourceGroupListener
{
public:
    void resourceGroupScriptingEnded(const String& groupName) override
    {
        if (App::gfx_shadow_type->getEnum<GfxShadowType>() == GfxShadowType::PSSM)
            ApplyShadowCasterRules(groupName);
    }
};

} // namespace

RTSSManager::RTSSManager()
{
}

RTSSManager::~RTSSManager()
{
    // Remove the shadow stage from the RTSS scheme again, otherwise every terrain load adds another one
    auto* shaderGen = RTShader::ShaderGenerator::getSingletonPtr();
    if (m_shadow_srs && shaderGen)
    {
        shaderGen->getRenderState(MSN_SHADERGEN)->removeSubRenderState(m_shadow_srs);
        shaderGen->invalidateScheme(MSN_SHADERGEN);
        m_shadow_srs = nullptr;
    }
    Ogre::SceneManager* sm = App::GetGfxScene() ? App::GetGfxScene()->GetSceneManager() : nullptr;
    if (pssmSetup && sm)
    {
        sm->setShadowTechnique(SHADOWTYPE_NONE);
        sm->setShadowCameraSetup(ShadowCameraSetupPtr()); // deletes `pssmSetup`
        pssmSetup = nullptr;
    }
}

bool RTSSManager::SetupShadowCaster(Material& mat)
{
    if (IsShadowCasterMaterial(mat))
        return false;

    bool changed = false;
    for (Technique* tech : mat.getTechniques())
    {
        if (tech->getSchemeName() != MaterialManager::DEFAULT_SCHEME_NAME || tech->getNumPasses() == 0)
            continue;

        // Keep the author's shadow_caster_material and the D3D11 PagedGeometry casters
        const MaterialPtr& cur = tech->getShadowCasterMaterial();
        if (cur && !StringUtil::endsWith(cur->getName(), ALPHA_CASTER_SUFFIX, false))
            continue;

        bool invisible = true;
        for (const Pass* pass : tech->getPasses())
            invisible = invisible && !pass->getColourWriteEnabled();

        const Pass* first = tech->getPass(0);
        const bool seeThrough = first->isTransparent() && !first->getDepthWriteEnabled()
            && first->getAlphaRejectFunction() == CMPF_ALWAYS_PASS;

        if (invisible || seeThrough)
        {
            if (cur != GetNoShadowCaster())
            {
                tech->setShadowCasterMaterial(GetNoShadowCaster());
                changed = true;
            }
        }
        else if (first->getAlphaRejectFunction() != CMPF_ALWAYS_PASS && !cur)
        {
            tech->setShadowCasterMaterial(GetAlphaTestedCaster(mat, *first));
            changed = true;
        }
    }
    return changed;
}

void RTSSManager::InstallShadowCasterRules()
{
    static ShadowCasterRulesListener listener;
    static bool installed = false;
    if (!installed)
    {
        installed = true;
        ResourceGroupManager::getSingleton().addResourceGroupListener(&listener);
    }
    ApplyShadowCasterRules(""); // materials parsed before (RoR's resource packs, this terrain)
}

void RTSSManager::SetupRTSS()
{
    // Per-pixel lighting: the RTSS default is per-vertex, which lights whole (large) tree/leaf quads
    // as blocks when a spotlight (headlights) only touches some of their vertices.
    static bool perPixelAdded = false; // ShaderGenerator outlives terrains - add the template only once
    if (!perPixelAdded)
    {
        perPixelAdded = true;
        auto* shaderGen = Ogre::RTShader::ShaderGenerator::getSingletonPtr();
        auto* renderState = shaderGen->getRenderState(Ogre::MSN_SHADERGEN);
        renderState->addTemplateSubRenderState(shaderGen->createSubRenderState(RTShader::SRS_PER_PIXEL_LIGHTING));
    }

    // RTSS PSSM3
    if(App::gfx_shadow_type->getEnum<GfxShadowType>() == GfxShadowType::PSSM)
    {
        // The shadow caster only writes depth - it needs no lighting. The default material has lighting on,
        // which makes RTSS add per-pixel lighting (reads NORMAL); D3D11 fails on meshes without normals (terrain).
        Ogre::MaterialPtr casterMat = Ogre::MaterialManager::getSingleton().getByName("Ogre/TextureShadowCaster");
        if (casterMat)
        {
            casterMat->setLightingEnabled(false);
        }

        // Quality presets (gfx_shadow_quality): shadow map size, number of PSSM splits, shadow distance, PCF filter
        struct ShadowPreset { unsigned short tex_size; size_t splits; float far_dist; const char* filter; };
        static const ShadowPreset PRESETS[] =
        {
            { 1024, 2, 150.f, "pcf4"  }, // Low
            { 1024, 3, 250.f, "pcf4"  }, // Medium
            { 2048, 3, 400.f, "pcf4"  }, // High (previous fixed setup: 2048, 3 splits)
            { 4096, 4, 600.f, "pcf16" }, // Ultra
        };
        const int quality = Ogre::Math::Clamp(App::gfx_shadow_quality->getInt(), 0, 3);
        const ShadowPreset& preset = PRESETS[quality];

        Ogre::SceneManager* sm = App::GetGfxScene()->GetSceneManager();
        sm->setShadowTechnique(SHADOWTYPE_TEXTURE_MODULATIVE_INTEGRATED);
        sm->setShadowFarDistance(preset.far_dist); // same as the last split - no casters beyond it
        sm->setShadowTextureCountPerLightType(Ogre::Light::LT_DIRECTIONAL, preset.splits);
        sm->setShadowTextureSettings(preset.tex_size, preset.splits, PF_DEPTH16); // 16 bit depth: half the memory/bandwidth of 32 bit
        sm->setShadowTextureSelfShadow(true);

        // Shared caster with depth bias; alpha tested materials (leaves) and invisible ones get their own
        sm->setShadowTextureCasterMaterial(GetSharedShadowCaster());
        InstallShadowCasterRules();

        // Stable cascades (see StableCSMShadowCameraSetup). Split distances mostly logarithmic (lambda 0.9: more
        // resolution near the camera), from 1 m - the camera's near clip would make the first cascade tiny.
        pssmSetup = new StableCSMShadowCameraSetup();
        pssmSetup->calculateSplitPoints(preset.splits, 1.f, preset.far_dist, 0.9f);
        pssmSetup->setSplitPadding(1.f);

        auto* mShaderGenerator = Ogre::RTShader::ShaderGenerator::getSingletonPtr();
        auto* schemRenderState = mShaderGenerator->getRenderState(Ogre::MSN_SHADERGEN);

        sm->setShadowCameraSetup(ShadowCameraSetupPtr(pssmSetup));
        auto subRenderState = mShaderGenerator->createSubRenderState(RTShader::SRS_INTEGRATED_PSSM3);
        // The shader must know the splits - without them it samples only the first shadow map,
        // while the other splits are still rendered every frame (wasted) and distant shadows are missing.
        subRenderState->setParameter("split_points", pssmSetup->getSplitPoints());
        subRenderState->setParameter("filter", Ogre::String(preset.filter));
        schemRenderState->addTemplateSubRenderState(subRenderState);
        m_shadow_srs = subRenderState; // removed again by the destructor (terrain reload)
        mShaderGenerator->invalidateScheme(Ogre::MSN_SHADERGEN);

        LOG(fmt::format("[RoR|Gfx] Shadows: quality {}, {}x{} x{} splits, distance {:.0f} m, {}",
            quality, preset.tex_size, preset.tex_size, preset.splits, preset.far_dist, preset.filter));
    }

    // PBR
    //auto subRenderStateNP = mShaderGenerator->createSubRenderState(Ogre::RTShader::SRS_NORMALMAP);
    //schemRenderState->addTemplateSubRenderState(subRenderStateNP);
    //subRenderStateNP->setParameter("texture", "Grass004_1K_NormalGL.jpg");

    //auto subRenderStateMR = mShaderGenerator->createSubRenderState(Ogre::RTShader::SRS_COOK_TORRANCE_LIGHTING);
    //schemRenderState->addTemplateSubRenderState(subRenderStateMR);
    //subRenderStateMR->setParameter("texture", "Grass004_1K_Roughness.jpg");
}

void RTSSManager::EnableRTSS(const MaterialPtr& mat)
{
    Ogre::RTShader::ShaderGenerator* mShaderGenerator = Ogre::RTShader::ShaderGenerator::getSingletonPtr();
    mShaderGenerator->createShaderBasedTechnique(*mat, Ogre::MaterialManager::DEFAULT_SCHEME_NAME, Ogre::RTShader::ShaderGenerator::DEFAULT_SCHEME_NAME);
}void StableCSMShadowCameraSetup::getShadowCamera(const SceneManager* sm, const Camera* cam, const Viewport* vp,
                                                 const Light* light, Camera* texCam, size_t iteration) const
{
    // Ogre::PSSMShadowCameraSetup::getShadowCamera(), changed to fixed-size cascades snapped to whole texels
    if (light->getType() != Light::LT_DIRECTIONAL)
    {
        DefaultShadowCameraSetup::getShadowCamera(sm, cam, vp, light, texCam, iteration);
        return;
    }

    // This cascade's slice of the view frustum (padded, neighbouring cascades overlap a little)
    const SplitPointList& splits = this->getSplitPoints();
    Real nearDist = splits[iteration];
    Real farDist = splits[iteration + 1];
    if (iteration > 0)
        nearDist -= this->getSplitPadding();
    if (iteration < this->getSplitCount() - 1)
        farDist += this->getSplitPadding();

    // Bounding sphere of the slice. Its radius only depends on FOV, aspect and split distances: the shadow map
    // covers the same world area whichever way the camera turns.
    const Real tanY = Math::Tan(cam->getFOVy() * 0.5f);
    const Real tanX = tanY * cam->getAspectRatio();
    const Real kNear = (tanX * tanX + tanY * tanY) * nearDist * nearDist;
    const Real kFar = (tanX * tanX + tanY * tanY) * farDist * farDist;
    // Centre on the view axis, at the distance that gives the smallest sphere
    Real z = (farDist * farDist - nearDist * nearDist + kFar - kNear) / (2.f * (farDist - nearDist));
    z = Math::Clamp(z, nearDist, farDist);
    Real radius = Math::Sqrt(std::max((farDist - z) * (farDist - z) + kFar, (z - nearDist) * (z - nearDist) + kNear));
    radius = Math::Ceil(radius * 16.f) / 16.f; // quantized against float noise

    Vector3 center = cam->getDerivedPosition() + cam->getDerivedDirection() * z;

    // Light space; the shadow camera looks along the light direction
    const Vector3 dir = light->getDerivedDirection().normalisedCopy();
    const Vector3 up = (Math::Abs(dir.dotProduct(Vector3::UNIT_Y)) > 0.99f) ? Vector3::UNIT_Z : Vector3::UNIT_Y;
    const Matrix3 rot = Math::lookRotation(-dir, up);

    // Snap the centre to whole shadow texels in light space: texels don't crawl over the ground as the camera moves
    const auto& configs = sm->getShadowTextureConfigList();
    const Real texSize = (iteration < configs.size()) ? (Real)configs[iteration].width : 1024.f;
    const Real texel = (2.f * radius) / texSize;
    Vector3 ls = rot.transpose() * center;
    ls.x = Math::Floor(ls.x / texel) * texel;
    ls.y = Math::Floor(ls.y / texel) * texel;
    center = rot * ls;

    // Move the camera back towards the light, so casters outside the slice (hills, buildings) still cast into it
    const Real backoff = radius + 500.f;

    texCam->setCustomViewMatrix(false);
    texCam->setCustomProjectionMatrix(false);
    texCam->setProjectionType(PT_ORTHOGRAPHIC);
    texCam->setOrthoWindow(2.f * radius, 2.f * radius);
    texCam->setNearClipDistance(1.f);
    texCam->setFarClipDistance(backoff + radius);
    texCam->getParentNode()->setPosition(center - dir * backoff);
    texCam->getParentNode()->setOrientation(rot);

    // OGRE finds the casters with a separate culling camera sharing texCam's node. DefaultShadowCameraSetup gives it
    // a box of twice the shadow far distance, the same for every cascade - each cascade drew every caster in range.
    if (Camera* cullCam = dynamic_cast<Camera*>(texCam->getCullingFrustum()))
    {
        cullCam->setCustomViewMatrix(false);
        cullCam->setCustomProjectionMatrix(false);
        cullCam->setProjectionType(PT_ORTHOGRAPHIC);
        cullCam->setOrthoWindow(2.f * radius, 2.f * radius);
        cullCam->setNearClipDistance(1.f);
        cullCam->setFarClipDistance(backoff + radius);
    }
}
