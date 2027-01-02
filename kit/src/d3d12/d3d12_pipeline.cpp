// Pipeline states: Direct3D's fixed state in Vulkan's words, and the pipelines made from it.
#include "d3d12_kept.h"
#include "d3d12_objects.h"

#include <algorithm>

namespace kit12 {

static VkCompareOp compare_of(D3D12_COMPARISON_FUNC function)
{
    return function >= D3D12_COMPARISON_FUNC_NEVER && function <= D3D12_COMPARISON_FUNC_ALWAYS ? (VkCompareOp)(function - 1) : VK_COMPARE_OP_ALWAYS;
}

VkSamplerCreateInfo sampler_info(const D3D12_SAMPLER_DESC &desc)
{
    // The bits of a filter: 0 mip, 2 magnify, 4 minify, 6 anisotropic, and from 7 what is done with the texels.
    UINT filter = desc.Filter, kind = filter >> 7 & 3;
    auto address = [](D3D12_TEXTURE_ADDRESS_MODE mode) {
        switch (mode) {
        case D3D12_TEXTURE_ADDRESS_MODE_MIRROR: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
        case D3D12_TEXTURE_ADDRESS_MODE_CLAMP: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case D3D12_TEXTURE_ADDRESS_MODE_BORDER: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        case D3D12_TEXTURE_ADDRESS_MODE_MIRROR_ONCE: return VK_SAMPLER_ADDRESS_MODE_MIRROR_CLAMP_TO_EDGE;
        default: return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        }
    };
    VkSamplerCreateInfo info = {VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    info.minFilter = filter >> 4 & 1 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.magFilter = filter >> 2 & 1 ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    info.mipmapMode = filter & 1 ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
    info.addressModeU = address(desc.AddressU), info.addressModeV = address(desc.AddressV), info.addressModeW = address(desc.AddressW);
    info.mipLodBias = desc.MipLODBias, info.minLod = desc.MinLOD, info.maxLod = std::max(desc.MaxLOD, desc.MinLOD);
    info.anisotropyEnable = (filter >> 6 & 1) && desc.MaxAnisotropy > 1;
    info.maxAnisotropy = (float)std::clamp(desc.MaxAnisotropy, 1u, 16u);
    info.compareEnable = kind == 1, info.compareOp = compare_of(desc.ComparisonFunc);
    if (kind > 1) unsupported("a sampler that gives the least or the greatest texel");
    const float *colour = desc.BorderColor;
    bool uses_border = desc.AddressU == D3D12_TEXTURE_ADDRESS_MODE_BORDER || desc.AddressV == D3D12_TEXTURE_ADDRESS_MODE_BORDER || desc.AddressW == D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    bool black = colour[0] == 0 && colour[1] == 0 && colour[2] == 0, white = colour[0] == 1 && colour[1] == 1 && colour[2] == 1;
    if (uses_border && !((black && (colour[3] == 0 || colour[3] == 1)) || (white && colour[3] == 1)))
        unsupported("a sampler border that is not black, white or transparent black");
    info.borderColor = colour[0] > 0.5f ? VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE : colour[3] > 0.5f ? VK_BORDER_COLOR_FLOAT_OPAQUE_BLACK : VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
    return info;
}

static VkStencilOp stencil_of(D3D12_STENCIL_OP op)
{
    switch (op) {
    case D3D12_STENCIL_OP_ZERO: return VK_STENCIL_OP_ZERO;
    case D3D12_STENCIL_OP_REPLACE: return VK_STENCIL_OP_REPLACE;
    case D3D12_STENCIL_OP_INCR_SAT: return VK_STENCIL_OP_INCREMENT_AND_CLAMP;
    case D3D12_STENCIL_OP_DECR_SAT: return VK_STENCIL_OP_DECREMENT_AND_CLAMP;
    case D3D12_STENCIL_OP_INVERT: return VK_STENCIL_OP_INVERT;
    case D3D12_STENCIL_OP_INCR: return VK_STENCIL_OP_INCREMENT_AND_WRAP;
    case D3D12_STENCIL_OP_DECR: return VK_STENCIL_OP_DECREMENT_AND_WRAP;
    default: return VK_STENCIL_OP_KEEP;
    }
}

static VkBlendFactor factor_of(D3D12_BLEND blend, bool alpha)
{
    switch (blend) {
    case D3D12_BLEND_ONE: return VK_BLEND_FACTOR_ONE;
    case D3D12_BLEND_SRC_COLOR: return VK_BLEND_FACTOR_SRC_COLOR;
    case D3D12_BLEND_INV_SRC_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    case D3D12_BLEND_SRC_ALPHA: return VK_BLEND_FACTOR_SRC_ALPHA;
    case D3D12_BLEND_INV_SRC_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    case D3D12_BLEND_DEST_ALPHA: return VK_BLEND_FACTOR_DST_ALPHA;
    case D3D12_BLEND_INV_DEST_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
    case D3D12_BLEND_DEST_COLOR: return VK_BLEND_FACTOR_DST_COLOR;
    case D3D12_BLEND_INV_DEST_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
    case D3D12_BLEND_SRC_ALPHA_SAT: return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
    case D3D12_BLEND_BLEND_FACTOR: return alpha ? VK_BLEND_FACTOR_CONSTANT_ALPHA : VK_BLEND_FACTOR_CONSTANT_COLOR;
    case D3D12_BLEND_INV_BLEND_FACTOR: return alpha ? VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR;
    case D3D12_BLEND_SRC1_COLOR: return VK_BLEND_FACTOR_SRC1_COLOR;
    case D3D12_BLEND_INV_SRC1_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR;
    case D3D12_BLEND_SRC1_ALPHA: return VK_BLEND_FACTOR_SRC1_ALPHA;
    case D3D12_BLEND_INV_SRC1_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA;
    case D3D12_BLEND_ALPHA_FACTOR: return VK_BLEND_FACTOR_CONSTANT_ALPHA;
    case D3D12_BLEND_INV_ALPHA_FACTOR: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA;
    default: return VK_BLEND_FACTOR_ZERO;
    }
}

static VkBlendOp blend_of(D3D12_BLEND_OP op)
{
    return op >= D3D12_BLEND_OP_ADD && op <= D3D12_BLEND_OP_MAX ? (VkBlendOp)(op - 1) : VK_BLEND_OP_ADD;
}

static bool second_source(D3D12_BLEND blend) { return blend >= D3D12_BLEND_SRC1_COLOR && blend <= D3D12_BLEND_INV_SRC1_ALPHA; }

// -- Making one ---------------------------------------------------------------

HRESULT Pipeline::root_from(ID3D12RootSignature *root, const D3D12_SHADER_BYTECODE &shader, RootLayout *out)
{
    if (root) return *out = static_cast<RootSignature *>(root)->layout, S_OK;
    HRESULT hr = read_root_signature(shader.pShaderBytecode, shader.BytecodeLength, nullptr, out); // a shader can have its own inside
    return FAILED(hr) ? invalid("a pipeline state has no root signature") : hr;
}

HRESULT Pipeline::add_stage(const D3D12_SHADER_BYTECODE &code, VkShaderStageFlagBits stage, const RootLayout &root, const ShaderOptions &options,
    std::vector<VertexInput> *inputs, Stage *out)
{
    Stage made = {};
    HRESULT hr = translate_shader(device, code, stage, root, options, &made, &bindings, inputs);
    if (FAILED(hr)) return hr;
    VkShaderModuleCreateInfo info = {VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    info.codeSize = made.code.size() * 4, info.pCode = made.code.data();
    VkShaderModule module = VK_NULL_HANDLE;
    VkResult result = vkCreateShaderModule(device->vulkan, &info, nullptr, &module);
    if (result) return failed(result, "vkCreateShaderModule");
    modules.push_back({stage, module});
    if (out) *out = std::move(made);
    return S_OK;
}

HRESULT Pipeline::make_layout(const RootLayout &root)
{
    root_words = root.words;
    for (uint32_t set = 0; set < SET_COUNT; ++set) {
        std::vector<VkDescriptorSetLayoutBinding> all;
        std::deque<std::vector<VkSampler>> fixed;
        for (const Binding &binding : bindings) {
            if (binding.set != set) continue;
            VkDescriptorSetLayoutBinding entry = {binding.number, binding.type, (uint32_t)binding.sources.size(), binding.stages, nullptr};
            auto is_fixed = [](const Source &source) { return source.what == Source::fixed; };
            if (set == SAMPLER_SET && std::all_of(binding.sources.begin(), binding.sources.end(), is_fixed)) {
                fixed.emplace_back();
                for (const Source &source : binding.sources) fixed.back().push_back(source.sampler);
                entry.pImmutableSamplers = fixed.back().data();
            }
            all.push_back(entry);
        }
        set_used[set] = !all.empty();
        VkDescriptorSetLayoutCreateInfo info = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        info.bindingCount = (uint32_t)all.size(), info.pBindings = all.data();
        VkResult result = vkCreateDescriptorSetLayout(device->vulkan, &info, nullptr, &sets[set]);
        if (result) return failed(result, "vkCreateDescriptorSetLayout");
    }
    VkPushConstantRange constants = {VK_SHADER_STAGE_ALL, 0, root_words * 4};
    VkPipelineLayoutCreateInfo info = {VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    info.setLayoutCount = SET_COUNT, info.pSetLayouts = sets;
    info.pushConstantRangeCount = root_words ? 1 : 0, info.pPushConstantRanges = &constants;
    VkResult result = vkCreatePipelineLayout(device->vulkan, &info, nullptr, &layout);
    return result ? failed(result, "vkCreatePipelineLayout") : S_OK;
}

static bool same_name(const std::string &a, const char *b) { return b && a.size() == strlen(b) && !strcasecmp(a.c_str(), b); }

HRESULT Pipeline::set_graphics_state(const D3D12_GRAPHICS_PIPELINE_STATE_DESC &desc, const std::vector<VertexInput> &inputs)
{
    // The input layout. Only what the vertex shader reads is given to Vulkan.
    UINT next[D3D12_IA_VERTEX_INPUT_RESOURCE_SLOT_COUNT] = {};
    std::vector<bool> found(inputs.size());
    for (UINT i = 0; i < desc.InputLayout.NumElements; ++i) {
        const D3D12_INPUT_ELEMENT_DESC &element = desc.InputLayout.pInputElementDescs[i];
        const Format *format = format_of(element.Format);
        UINT slot = element.InputSlot;
        if (slot >= D3D12_IA_VERTEX_INPUT_RESOURCE_SLOT_COUNT || !format || !format->vulkan || format->block != 1)
            return invalid("input element %s%u has format %d in slot %u", element.SemanticName, element.SemanticIndex, (int)element.Format, slot);
        UINT align = std::min<UINT>(format->bytes, 4), offset = element.AlignedByteOffset;
        if (offset == D3D12_APPEND_ALIGNED_ELEMENT) offset = (next[slot] + align - 1) / align * align;
        next[slot] = offset + format->bytes;
        for (size_t n = 0; n < inputs.size(); ++n) {
            if (inputs[n].index != element.SemanticIndex || !same_name(inputs[n].name, element.SemanticName)) continue;
            found[n] = true;
            vertex_attributes.push_back({inputs[n].location, slot, format->vulkan, offset});
            if (vertex_slots >> slot & 1) continue;
            vertex_slots |= 1u << slot;
            bool each = element.InputSlotClass == D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA;
            vertex_bindings.push_back({slot, 0, each ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX});
            if (each && element.InstanceDataStepRate != 1) vertex_divisors.push_back({slot, element.InstanceDataStepRate});
        }
    }
    for (size_t n = 0; n < inputs.size(); ++n)
        if (!found[n]) return invalid("the vertex shader reads %s%u, which the input layout lacks", inputs[n].name.c_str(), inputs[n].index);

    topology = desc.PrimitiveTopologyType;
    if (topology < D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT || topology > D3D12_PRIMITIVE_TOPOLOGY_TYPE_PATCH) return invalid("a pipeline state without a kind of primitive");
    if ((topology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_PATCH) != (patch_corners != 0)) return invalid("a pipeline state for patches needs a hull and a domain shader, and one with these is for patches");
    restart = desc.IBStripCutValue != D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;

    const D3D12_RASTERIZER_DESC &r = desc.RasterizerState;
    if (r.ConservativeRaster != D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF) return unsupported("conservative rasterization");
    if (r.ForcedSampleCount) return unsupported("a forced sample count");
    raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    raster.depthClampEnable = !r.DepthClipEnable;
    raster.polygonMode = r.FillMode == D3D12_FILL_MODE_WIREFRAME ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
    raster.cullMode = r.CullMode == D3D12_CULL_MODE_FRONT ? VK_CULL_MODE_FRONT_BIT : r.CullMode == D3D12_CULL_MODE_BACK ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE;
    raster.frontFace = r.FrontCounterClockwise ? VK_FRONT_FACE_COUNTER_CLOCKWISE : VK_FRONT_FACE_CLOCKWISE;
    raster.depthBiasEnable = r.DepthBias != 0 || r.SlopeScaledDepthBias != 0;
    raster.depthBiasConstantFactor = (float)r.DepthBias, raster.depthBiasClamp = r.DepthBiasClamp, raster.depthBiasSlopeFactor = r.SlopeScaledDepthBias;
    raster.lineWidth = 1;

    const D3D12_DEPTH_STENCIL_DESC &d = desc.DepthStencilState;
    depth_stencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth_stencil.depthTestEnable = d.DepthEnable, depth_stencil.depthWriteEnable = d.DepthEnable && d.DepthWriteMask == D3D12_DEPTH_WRITE_MASK_ALL;
    depth_stencil.depthCompareOp = compare_of(d.DepthFunc), depth_stencil.stencilTestEnable = d.StencilEnable;
    auto face = [&](const D3D12_DEPTH_STENCILOP_DESC &from) {
        return VkStencilOpState{stencil_of(from.StencilFailOp), stencil_of(from.StencilPassOp), stencil_of(from.StencilDepthFailOp), compare_of(from.StencilFunc),
            d.StencilReadMask, d.StencilWriteMask, 0};
    };
    depth_stencil.front = face(d.FrontFace), depth_stencil.back = face(d.BackFace);
    uses_depth = d.DepthEnable || d.StencilEnable;

    target_count = desc.NumRenderTargets;
    if (target_count > D3D12_SIMULTANEOUS_RENDER_TARGET_COUNT) return invalid("a pipeline state with %u render targets", target_count);
    for (UINT i = 0; i < target_count; ++i) {
        const D3D12_RENDER_TARGET_BLEND_DESC &from = desc.BlendState.RenderTarget[desc.BlendState.IndependentBlendEnable ? i : 0];
        if (from.LogicOpEnable) return unsupported("a logic operation on a render target");
        VkPipelineColorBlendAttachmentState &to = blends[i];
        to.blendEnable = from.BlendEnable;
        to.srcColorBlendFactor = factor_of(from.SrcBlend, false), to.dstColorBlendFactor = factor_of(from.DestBlend, false), to.colorBlendOp = blend_of(from.BlendOp);
        to.srcAlphaBlendFactor = factor_of(from.SrcBlendAlpha, true), to.dstAlphaBlendFactor = factor_of(from.DestBlendAlpha, true);
        to.alphaBlendOp = blend_of(from.BlendOpAlpha), to.colorWriteMask = from.RenderTargetWriteMask;
    }
    UINT count = std::max(desc.SampleDesc.Count, 1u);
    if (!(device->limits.framebufferColorSampleCounts & count) || (count & (count - 1))) return invalid("a pipeline state with %u samples", count);
    samples = (VkSampleCountFlagBits)count, sample_mask = desc.SampleMask, alpha_to_coverage = desc.BlendState.AlphaToCoverageEnable;
    return S_OK;
}

HRESULT Pipeline::create(Device *device, const D3D12_GRAPHICS_PIPELINE_STATE_DESC &desc, Pipeline **out)
{
    if (desc.GS.pShaderBytecode) return unsupported("a geometry shader in Direct3D 12");
    const bool patches = desc.HS.pShaderBytecode;
    if (patches != (desc.DS.pShaderBytecode != nullptr)) return invalid("a pipeline state has a hull or a domain shader without the other");
    if (desc.StreamOutput.NumEntries) return unsupported("stream output in Direct3D 12");
    if (!desc.VS.pShaderBytecode) return invalid("a graphics pipeline state has no vertex shader");
    if (desc.InputLayout.NumElements && !desc.InputLayout.pInputElementDescs) return E_INVALIDARG;
    std::unique_ptr<Pipeline, void (*)(Pipeline *)> made(new Pipeline(device, false), [](Pipeline *p) { p->Release(); });
    RootLayout root;
    HRESULT hr = made->root_from(desc.pRootSignature, desc.VS, &root);
    if (FAILED(hr)) return hr;
    ShaderOptions options;
    options.samples = std::max(desc.SampleDesc.Count, 1u);
    const D3D12_RENDER_TARGET_BLEND_DESC &blend = desc.BlendState.RenderTarget[0];
    options.dual_source = blend.BlendEnable && (second_source(blend.SrcBlend) || second_source(blend.DestBlend) || second_source(blend.SrcBlendAlpha) || second_source(blend.DestBlendAlpha));
    std::vector<VertexInput> inputs;
    options.places = !patches;
    hr = made->add_stage(desc.VS, VK_SHADER_STAGE_VERTEX_BIT, root, options, &inputs);
    options.places = true;
    if (SUCCEEDED(hr) && patches) {
        Stage hull = {};
        hr = made->add_stage(desc.HS, VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT, root, options, nullptr, &hull);
        made->patch_corners = hull.patch_corners, options.patch_offset = hull.patch_offset;
        if (SUCCEEDED(hr)) hr = made->add_stage(desc.DS, VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT, root, options);
    }
    if (SUCCEEDED(hr) && desc.PS.pShaderBytecode) hr = made->add_stage(desc.PS, VK_SHADER_STAGE_FRAGMENT_BIT, root, options);
    if (SUCCEEDED(hr)) hr = made->set_graphics_state(desc, inputs);
    if (SUCCEEDED(hr)) hr = made->make_layout(root);
    if (FAILED(hr)) return hr;
    // The program says which targets it will draw to, so the pipeline can be ready before it does.
    TargetKey targets;
    targets.count = desc.NumRenderTargets;
    for (UINT i = 0; i < desc.NumRenderTargets; ++i) {
        const Format *format = format_of(desc.RTVFormats[i]);
        if (!format || (desc.RTVFormats[i] && !format->vulkan)) return invalid("a pipeline state with render target format %d", (int)desc.RTVFormats[i]);
        targets.colours[i] = format->vulkan;
    }
    const Format *depth = format_of(desc.DSVFormat);
    if (!depth || (desc.DSVFormat && !depth->depth)) return invalid("a pipeline state with depth format %d", (int)desc.DSVFormat);
    targets.depth = depth->depth;
    if (!made->for_targets(targets)) return E_FAIL;
    *out = made.release();
    return S_OK;
}

HRESULT Pipeline::create(Device *device, const D3D12_COMPUTE_PIPELINE_STATE_DESC &desc, Pipeline **out)
{
    std::unique_ptr<Pipeline, void (*)(Pipeline *)> made(new Pipeline(device, true), [](Pipeline *p) { p->Release(); });
    RootLayout root;
    HRESULT hr = made->root_from(desc.pRootSignature, desc.CS, &root);
    if (SUCCEEDED(hr)) hr = made->add_stage(desc.CS, VK_SHADER_STAGE_COMPUTE_BIT, root, {});
    if (SUCCEEDED(hr)) hr = made->make_layout(root);
    if (FAILED(hr)) return hr;
    if (!made->for_targets({})) return E_FAIL;
    *out = made.release();
    return S_OK;
}

Pipeline::~Pipeline()
{
    std::vector<VkPipeline> pipelines;
    for (auto &one : made) pipelines.push_back(one.second);
    std::vector<VkDescriptorSetLayout> old_sets(sets, sets + SET_COUNT);
    for (const Module &module : modules) vkDestroyShaderModule(device->vulkan, module.module, nullptr);
    device->retire([vulkan = device->vulkan, pipelines, old_sets, old_layout = layout] {
        for (VkPipeline pipeline : pipelines) vkDestroyPipeline(vulkan, pipeline, nullptr);
        vkDestroyPipelineLayout(vulkan, old_layout, nullptr);
        for (VkDescriptorSetLayout set : old_sets) vkDestroyDescriptorSetLayout(vulkan, set, nullptr);
    });
}

HRESULT Pipeline::GetCachedBlob(ID3DBlob **blob)
{
    // An empty cache is allowed: the program then gives it back, and the pipeline is made from its shaders.
    static const uint32_t nothing_kept = 0;
    return make_blob(&nothing_kept, sizeof nothing_kept, blob);
}

VkPipeline Pipeline::for_targets(const TargetKey &targets)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto found = made.find(targets);
    if (found != made.end()) return found->second;
    VkPipeline pipeline = VK_NULL_HANDLE;
    std::vector<VkPipelineShaderStageCreateInfo> stages;
    for (const Module &module : modules) {
        VkPipelineShaderStageCreateInfo stage = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO};
        stage.stage = module.stage, stage.module = module.module, stage.pName = "main";
        stages.push_back(stage);
    }
    VkResult result;
    if (compute) {
        VkComputePipelineCreateInfo info = {VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO};
        info.stage = stages[0], info.layout = layout;
        result = vkCreateComputePipelines(device->vulkan, device->pipeline_cache, 1, &info, nullptr, &pipeline);
    } else {
        VkPipelineVertexInputDivisorStateCreateInfo divisors = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_DIVISOR_STATE_CREATE_INFO};
        divisors.vertexBindingDivisorCount = (uint32_t)vertex_divisors.size(), divisors.pVertexBindingDivisors = vertex_divisors.data();
        VkPipelineVertexInputStateCreateInfo vertex = {VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO, vertex_divisors.empty() ? nullptr : &divisors};
        vertex.vertexBindingDescriptionCount = (uint32_t)vertex_bindings.size(), vertex.pVertexBindingDescriptions = vertex_bindings.data();
        vertex.vertexAttributeDescriptionCount = (uint32_t)vertex_attributes.size(), vertex.pVertexAttributeDescriptions = vertex_attributes.data();
        VkPipelineInputAssemblyStateCreateInfo assembly = {VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = patch_corners ? VK_PRIMITIVE_TOPOLOGY_PATCH_LIST : topology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT ? VK_PRIMITIVE_TOPOLOGY_POINT_LIST
            : topology == D3D12_PRIMITIVE_TOPOLOGY_TYPE_LINE ? (restart ? VK_PRIMITIVE_TOPOLOGY_LINE_STRIP : VK_PRIMITIVE_TOPOLOGY_LINE_LIST)
            : restart ? VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP : VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        assembly.primitiveRestartEnable = restart && !patch_corners && topology != D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
        VkPipelineTessellationStateCreateInfo patches = {VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO};
        patches.patchControlPoints = patch_corners;
        VkPipelineViewportStateCreateInfo viewport = {VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO}; // both counts are dynamic
        VkPipelineMultisampleStateCreateInfo multisample = {VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        multisample.rasterizationSamples = samples, multisample.pSampleMask = &sample_mask, multisample.alphaToCoverageEnable = alpha_to_coverage;
        VkPipelineColorBlendStateCreateInfo blend = {VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        blend.attachmentCount = targets.count, blend.pAttachments = blends;
        static const VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT_WITH_COUNT, VK_DYNAMIC_STATE_SCISSOR_WITH_COUNT, VK_DYNAMIC_STATE_BLEND_CONSTANTS,
            VK_DYNAMIC_STATE_STENCIL_REFERENCE, VK_DYNAMIC_STATE_PRIMITIVE_TOPOLOGY, VK_DYNAMIC_STATE_VERTEX_INPUT_BINDING_STRIDE};
        VkPipelineDynamicStateCreateInfo dynamic = {VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dynamic.dynamicStateCount = sizeof dynamic_states / sizeof *dynamic_states - (vertex_bindings.empty() ? 1 : 0), dynamic.pDynamicStates = dynamic_states;
        VkPipelineRenderingCreateInfo rendering = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = targets.count, rendering.pColorAttachmentFormats = targets.colours;
        rendering.depthAttachmentFormat = targets.depth;
        rendering.stencilAttachmentFormat = targets.depth == VK_FORMAT_D32_SFLOAT_S8_UINT ? targets.depth : VK_FORMAT_UNDEFINED;
        VkGraphicsPipelineCreateInfo info = {VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rendering};
        info.stageCount = (uint32_t)stages.size(), info.pStages = stages.data(), info.pVertexInputState = &vertex, info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport, info.pRasterizationState = &raster, info.pMultisampleState = &multisample, info.pDepthStencilState = &depth_stencil;
        info.pTessellationState = patch_corners ? &patches : nullptr, info.pColorBlendState = &blend, info.pDynamicState = &dynamic, info.layout = layout;
        result = vkCreateGraphicsPipelines(device->vulkan, device->pipeline_cache, 1, &info, nullptr, &pipeline);
    }
    if (result) {
        failed(result, compute ? "vkCreateComputePipelines" : "vkCreateGraphicsPipelines");
        pipeline = VK_NULL_HANDLE;
    }
    else ++device->counts.pipelines, device->kept->added();
    return made[targets] = pipeline;
}

// -- What the program calls ---------------------------------------------------

HRESULT Device::CreateGraphicsPipelineState(const D3D12_GRAPHICS_PIPELINE_STATE_DESC *desc, REFIID iid, void **out)
{
    if (!desc || !out) return E_INVALIDARG;
    *out = nullptr;
    Pipeline *made = nullptr;
    HRESULT hr = Pipeline::create(this, *desc, &made);
    return FAILED(hr) ? hr : hand_over(made, iid, out);
}

HRESULT Device::CreateComputePipelineState(const D3D12_COMPUTE_PIPELINE_STATE_DESC *desc, REFIID iid, void **out)
{
    if (!desc || !out) return E_INVALIDARG;
    *out = nullptr;
    Pipeline *made = nullptr;
    HRESULT hr = Pipeline::create(this, *desc, &made);
    return FAILED(hr) ? hr : hand_over(made, iid, out);
}

} // namespace kit12
