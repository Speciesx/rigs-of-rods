/*
    This source file is part of Rigs of Rods
    Copyright 2005-2012 Pierre-Michel Ricordel
    Copyright 2007-2012 Thomas Fischer
    Copyright 2013-2024 Petr Ohlidal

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

#pragma once

// Helpers to run the PagedGeometry vertex shaders (written in D3D9-style HLSL) on Direct3D11:
//  * uniforms must be globals (not entry point parameters)
//  * the position output must be SV_Position, shader model must be 4.0
//  * there is no fixed function pipeline: a pixel shader is required (texture * colour + alpha test)

#include <Ogre.h>

namespace PagedD3D11
{

inline bool IsActive()
{
    Ogre::RenderSystem* rs = Ogre::Root::getSingleton().getRenderSystem();
    return rs && rs->getName().find("Direct3D11") != Ogre::String::npos;
}

/// True if the render system can compile the vertex shaders PagedGeometry generates (HLSL, legacy GLSL or Cg).
/// Vulkan has none of them (only GLSL via the GLSLang plugin, in another dialect): BatchPage and the grass then
/// run without their own shaders - the materials get theirs from the RTSS, without distance fading.
/// The same goes for every other render system without fixed function pipeline except D3D11 (OpenGL 3+):
/// only the vertex stage is generated, the pixel stage would be missing ("RenderSystem does not support
/// FixedFunction, but technique ... has no Fragment Shader").
inline bool CanGenerateShaders()
{
    Ogre::RenderSystem* rs = Ogre::Root::getSingleton().getRenderSystem();
    if (!rs || rs->getName().find("Vulkan") != Ogre::String::npos)
        return false;
    if (!IsActive() && !rs->getCapabilities()->hasCapability(Ogre::RSC_FIXED_FUNCTION))
        return false;
    Ogre::HighLevelGpuProgramManager& mgr = Ogre::HighLevelGpuProgramManager::getSingleton();
    return mgr.isLanguageSupported("hlsl") || mgr.isLanguageSupported("glsl") || mgr.isLanguageSupported("cg");
}

/// Render systems whose default shadow caster ignores the alpha test of PagedGeometry foliage (solid leaf quads).
/// OpenGL 3+ and Vulkan get their alpha tested casters from RTSSManager::SetupShadowCaster() (RTSS shaded) - the
/// legacy GLSL 1.20 caster below does not compile in the core profile.
inline bool NeedsAlphaShadowCaster()
{
    Ogre::RenderSystem* rs = Ogre::Root::getSingleton().getRenderSystem();
    if (!rs)
        return false;
    const Ogre::String& n = rs->getName();
    return n.find("Direct3D11") != Ogre::String::npos
        || (n.find("OpenGL") != Ogre::String::npos && n.find("3+") == Ogre::String::npos);
}

inline const char* VsTarget() { return IsActive() ? "vs_4_0" : "vs_1_1"; }

inline Ogre::String Trim(const Ogre::String& s)
{
    const char* ws = " \t\r\n";
    const size_t b = s.find_first_not_of(ws);
    if (b == Ogre::String::npos)
        return Ogre::String();
    return s.substr(b, s.find_last_not_of(ws) - b + 1);
}

/// Converts the D3D9-style HLSL vertex program source (single entry function 'void name(...) {...}').
inline Ogre::String ConvertVertexSource(const Ogre::String& src)
{
    const size_t fn = src.find("void ");
    if (fn == Ogre::String::npos) return src;
    const size_t open = src.find('(', fn);
    if (open == Ogre::String::npos) return src;
    const size_t brace = src.find('{', open);
    if (brace == Ogre::String::npos) return src;
    const size_t close = src.rfind(')', brace);
    if (close == Ogre::String::npos || close < open) return src;

    const Ogre::String list = src.substr(open + 1, close - open - 1);
    Ogre::String globals, params;
    size_t pos = 0;
    while (pos <= list.size())
    {
        size_t comma = list.find(',', pos);
        if (comma == Ogre::String::npos) comma = list.size();
        Ogre::String p = Trim(list.substr(pos, comma - pos));
        pos = comma + 1;
        if (p.empty())
            continue;
        if (p.compare(0, 8, "uniform ") == 0)
        {
            Ogre::String decl = Trim(p.substr(8));
            // OGRE writes vector auto constants (camera_position_object_space, ...) as 4 floats. D3D11 packs a
            // following scalar into the free .w of a float3 -> it gets overwritten (e.g. fadeGap := 1).
            if (decl.compare(0, 7, "float3 ") == 0)
                decl.replace(0, 6, "float4");
            globals += decl + ";\n";
        }
        else
        {
            const Ogre::String sem = "POSITION";
            if (p.compare(0, 4, "out ") == 0 && p.size() > sem.size()
                && p.compare(p.size() - sem.size(), sem.size(), sem) == 0)
            {
                p = p.substr(0, p.size() - sem.size()) + "SV_Position";
            }
            params += (params.empty() ? "" : ",\n") + p;
        }
    }

    Ogre::String body = src.substr(brace);
    // float array index: D3D11 wants an integer
    const Ogre::String idx = "[normal.z]";
    for (size_t at = body.find(idx); at != Ogre::String::npos; at = body.find(idx, at))
    {
        body.replace(at, idx.size(), "[(int)normal.z]");
        at += 5;
    }

    return src.substr(0, fn) + globals + src.substr(fn, open + 1 - fn) + params + ")\n" + body;
}

/// Builds a pixel shader whose inputs match the vertex shader outputs exactly (same order, same semantics).
/// D3D11 links VS and PS by register: a PS declaring its inputs in another order reads the wrong values.
inline Ogre::String BuildFragmentSource(const Ogre::String& vsSrc)
{
    const size_t fn = vsSrc.find("void ");
    const size_t open = (fn == Ogre::String::npos) ? fn : vsSrc.find('(', fn);
    const size_t brace = (open == Ogre::String::npos) ? open : vsSrc.find('{', open);
    const size_t close = (brace == Ogre::String::npos) ? brace : vsSrc.rfind(')', brace);
    if (close == Ogre::String::npos || close < open)
        return Ogre::String();

    const Ogre::String list = vsSrc.substr(open + 1, close - open - 1);
    Ogre::String params, colorName, uvName;
    size_t pos = 0;
    while (pos <= list.size())
    {
        size_t comma = list.find(',', pos);
        if (comma == Ogre::String::npos) comma = list.size();
        Ogre::String p = Trim(list.substr(pos, comma - pos));
        pos = comma + 1;
        if (p.compare(0, 4, "out ") != 0)
            continue;
        p = Trim(p.substr(4)); // "float4 oColor : COLOR"
        const size_t colon = p.find(':');
        if (colon == Ogre::String::npos)
            continue;
        const Ogre::String decl = Trim(p.substr(0, colon));      // "float4 oColor"
        const Ogre::String sem = Trim(p.substr(colon + 1));      // "COLOR"
        const Ogre::String name = Trim(decl.substr(decl.find_last_of(" \t") + 1));
        if (sem == "COLOR" || sem == "COLOR0") colorName = name;
        if (sem == "TEXCOORD0") uvName = name;
        params += (params.empty() ? "" : ",\n") + Ogre::String("\tin ") + decl + " : " + sem;
    }
    if (uvName.empty())
        return Ogre::String();

    return
        "Texture2D diffuseMap : register(t0); \n"
        "SamplerState diffuseSampler : register(s0); \n"
        "float alphaRef; \n"
        "float4 main(\n" + params + ") : SV_Target \n"
        "{ \n"
        "\tfloat4 c = diffuseMap.Sample(diffuseSampler, " + uvName + ".xy)" + (colorName.empty() ? Ogre::String() : " * " + colorName) + "; \n"
        "\tclip(c.a - alphaRef); \n"
        "\treturn c; \n"
        "}";
}

/// Sets a pixel shader on the pass (texture unit 0 * vertex colour, alpha test from the pass),
/// generated from the pass's vertex program so the VS/PS signatures match.
inline void ApplyFragmentProgram(Ogre::Pass* pass)
{
    using namespace Ogre;
    if (!pass->hasVertexProgram())
        return;
    const String psSource = BuildFragmentSource(pass->getVertexProgram()->getSource());
    if (psSource.empty())
        return;
    const String psName = "Paged_PS_d3d11_" + StringConverter::toString((uint32)FastHash(psSource.c_str(), psSource.size()));
    if (!HighLevelGpuProgramManager::getSingleton().getByName(psName))
    {
        HighLevelGpuProgramPtr ps = HighLevelGpuProgramManager::getSingleton().createProgram(
            psName, ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, "hlsl", GPT_FRAGMENT_PROGRAM);
        ps->setSource(psSource);
        ps->setParameter("target", "ps_4_0");
        ps->setParameter("entry_point", "main");
        ps->load();
    }
    pass->setFragmentProgram(psName);
    const float alphaRef = (pass->getAlphaRejectFunction() == CMPF_ALWAYS_PASS) ? 0.f : pass->getAlphaRejectValue() / 255.f;
    pass->getFragmentProgramParameters()->setNamedConstant("alphaRef", alphaRef);
}

/// D3D11: the default shadow caster has no alpha test, so alpha-tested foliage casts solid quads.
/// Gives the technique its own caster material: texture alpha + alpha test, nothing else (depth only).
inline void ApplyAlphaShadowCaster(Ogre::Technique* tech)
{
    using namespace Ogre;
    try
    {
    if (tech->getNumPasses() == 0)
        return;
    Pass* src = tech->getPass(0);
    if (src->getAlphaRejectFunction() == CMPF_ALWAYS_PASS || src->getNumTextureUnitStates() == 0)
        return;

    const bool glsl = !IsActive(); // OpenGL: legacy-style GLSL, like the BatchPage vertex shaders
    const String vsName = glsl ? "Paged_ShadowCaster_VS_glsl" : "Paged_ShadowCaster_VS_d3d11";
    const String psName = glsl ? "Paged_ShadowCaster_PS_glsl" : "Paged_ShadowCaster_PS_d3d11";
    HighLevelGpuProgramManager& hmgr = HighLevelGpuProgramManager::getSingleton();
    if (glsl && !hmgr.getByName(vsName))
    {
        HighLevelGpuProgramPtr vs = hmgr.createProgram(vsName, ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, "glsl", GPT_VERTEX_PROGRAM);
        vs->setSource(
            "#version 120 \n"
            "uniform mat4 worldViewProj; \n"
            "varying vec2 uv; \n"
            "void main() \n"
            "{ \n"
            "\tgl_Position = worldViewProj * gl_Vertex; \n"
            "\tuv = gl_MultiTexCoord0.xy; \n"
            "}");
        vs->load();

        HighLevelGpuProgramPtr ps = hmgr.createProgram(psName, ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, "glsl", GPT_FRAGMENT_PROGRAM);
        ps->setSource(
            "#version 120 \n"
            "uniform sampler2D diffuseMap; \n"
            "uniform float alphaRef; \n"
            "varying vec2 uv; \n"
            "void main() \n"
            "{ \n"
            "\tif (texture2D(diffuseMap, uv).a < alphaRef) discard; \n"
            "\tgl_FragColor = vec4(0.0, 0.0, 0.0, 1.0); \n"
            "}");
        ps->load();
    }
    else if (!glsl && !hmgr.getByName(vsName))
    {
        HighLevelGpuProgramPtr vs = hmgr.createProgram(vsName, ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, "hlsl", GPT_VERTEX_PROGRAM);
        vs->setSource(
            "float4x4 worldViewProj; \n"
            "void main(float4 iPos : POSITION, float2 iUv : TEXCOORD0, \n"
            "\tout float4 oPos : SV_Position, out float2 oUv : TEXCOORD0) \n"
            "{ \n"
            "\toPos = mul(worldViewProj, iPos); \n"
            "\toUv = iUv; \n"
            "}");
        vs->setParameter("target", "vs_4_0");
        vs->setParameter("entry_point", "main");
        vs->load();

        HighLevelGpuProgramPtr ps = hmgr.createProgram(psName, ResourceGroupManager::DEFAULT_RESOURCE_GROUP_NAME, "hlsl", GPT_FRAGMENT_PROGRAM);
        ps->setSource(
            "Texture2D diffuseMap : register(t0); \n"
            "SamplerState diffuseSampler : register(s0); \n"
            "float alphaRef; \n"
            "float4 main(float4 pos : SV_Position, float2 uv : TEXCOORD0) : SV_Target \n"
            "{ \n"
            "\tclip(diffuseMap.Sample(diffuseSampler, uv).a - alphaRef); \n"
            "\treturn float4(0, 0, 0, 1); \n"
            "}");
        ps->setParameter("target", "ps_4_0");
        ps->setParameter("entry_point", "main");
        ps->load();
    }

    const String casterName = tech->getParent()->getName() + "/D3D11ShadowCaster";
    MaterialPtr caster = MaterialManager::getSingleton().getByName(casterName);
    const bool created = !caster;
    if (!caster)
    {
        caster = MaterialManager::getSingleton().create(casterName, tech->getParent()->getGroup());
        Pass* p = caster->getTechnique(0)->getPass(0);
        p->setLightingEnabled(false);
        p->setCullingMode(src->getCullingMode());
        p->setAlphaRejectSettings(src->getAlphaRejectFunction(), src->getAlphaRejectValue());
        p->createTextureUnitState(src->getTextureUnitState(0)->getTextureName());
        p->setVertexProgram(vsName);
        p->setFragmentProgram(psName);
        p->getVertexProgramParameters()->setNamedAutoConstant("worldViewProj", GpuProgramParameters::ACT_WORLDVIEWPROJ_MATRIX);
        p->getFragmentProgramParameters()->setNamedConstant("alphaRef", src->getAlphaRejectValue() / 255.f);
        if (glsl)
            p->getFragmentProgramParameters()->setNamedConstant("diffuseMap", 0);
    }
    // Must be loaded (compiled) - the shadow renderer uses its best technique directly, an unloaded material has none.
    caster->load();
    if (!caster->getBestTechnique())
    {
        LogManager::getSingleton().logMessage("[RoR|D3D11] alpha shadow caster '" + casterName + "' has no usable technique - skipped");
        return;
    }
    tech->setShadowCasterMaterial(caster);
    if (created)
        LogManager::getSingleton().logMessage("[RoR|D3D11] alpha shadow caster created: " + casterName);
    }
    catch (Ogre::Exception& e)
    {
        LogManager::getSingleton().logMessage("[RoR|D3D11] alpha shadow caster failed: " + e.getFullDescription());
    }
}

/// OpenGL 3+ / Vulkan: language of the unified PagedGeometry shaders (resources/paged/*.glsl, OgreUnifiedShader.h),
/// "" if not applicable (D3D9/D3D11 keep the generated HLSL, see CanGenerateShaders()).
inline Ogre::String UnifiedShaderLanguage()
{
    Ogre::RenderSystem* rs = Ogre::Root::getSingleton().getRenderSystem();
    if (!rs)
        return Ogre::String();
    Ogre::HighLevelGpuProgramManager& mgr = Ogre::HighLevelGpuProgramManager::getSingleton();
    const Ogre::String& name = rs->getName();
    if (name.find("Vulkan") != Ogre::String::npos)
        return mgr.isLanguageSupported("glslang") ? "glslang" : "";
    if (name.find("OpenGL 3+") != Ogre::String::npos)
        return mgr.isLanguageSupported("glsl") ? "glsl" : "";
    return Ogre::String();
}

/// Creates (once) a program from a unified shader file of resources/paged with the given preprocessor defines.
/// Returns null if it does not compile.
inline Ogre::HighLevelGpuProgramPtr GetUnifiedProgram(const Ogre::String& name, const Ogre::String& file,
    const Ogre::String& defines, Ogre::GpuProgramType type)
{
    using namespace Ogre;
    HighLevelGpuProgramManager& mgr = HighLevelGpuProgramManager::getSingleton();
    HighLevelGpuProgramPtr prog = static_pointer_cast<HighLevelGpuProgram>(mgr.getByName(name, RGN_AUTODETECT));
    if (!prog)
    {
        const String& group = ResourceGroupManager::getSingleton().findGroupContainingResource(file);
        prog = mgr.createProgram(name, group, UnifiedShaderLanguage(), type);
        prog->setSourceFile(file);
        prog->setParameter("preprocessor_defines", defines);
        prog->load();
    }
    if (prog->hasCompileError() || !prog->isSupported())
        return HighLevelGpuProgramPtr();
    return prog;
}

/// OpenGL 3+ / Vulkan: the unified pixel shader (texture * vertex colour, alpha test, fog) for a PagedGeometry pass.
/// `defines`: ALPHA_TEST, TEX_ALPHA_TEST, DITHER (see Default_fp.glsl); USE_FOG is added if the scene has fog.
inline bool ApplyUnifiedFragmentProgram(Ogre::Pass* pass, Ogre::SceneManager* sceneMgr, Ogre::String defines)
{
    using namespace Ogre;
    const bool fog = sceneMgr && sceneMgr->getFogMode() != FOG_NONE;
    if (fog)
        defines += "USE_FOG,";
    HighLevelGpuProgramPtr fp = GetUnifiedProgram("Paged_Unified_fp_" + defines, "Default_fp.glsl", defines, GPT_FRAGMENT_PROGRAM);
    if (!fp)
        return false;
    pass->setFragmentProgram(fp->getName());
    if (fog)
    {
        GpuProgramParametersSharedPtr params = pass->getFragmentProgramParameters();
        params->setNamedAutoConstant("fogColour", GpuProgramParameters::ACT_FOG_COLOUR);
        params->setNamedAutoConstant("fogParams", GpuProgramParameters::ACT_FOG_PARAMS);
    }
    return true;
}

} // namespace PagedD3D11
