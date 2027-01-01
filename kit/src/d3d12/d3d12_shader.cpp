// Shaders: dxil-spirv turns DXBC and DXIL into SPIR-V, and this file tells it where each register's data will be.
#include "d3d12_objects.h"

#include <dxil_spirv_c.h>

#include <algorithm>

namespace kit12 {

namespace {
struct Translation {
    Device *device;
    VkShaderStageFlagBits stage;
    const RootLayout *root;
    std::vector<Binding> *bindings;
    std::vector<VertexInput> *inputs;
    std::string problem;
    bool sure = false; // the problem stays, whatever is asked for afterwards
};
constexpr UINT MOST_IN_ARRAY = 4096; // descriptors that one array in a shader may have

const char *letter_of(D3D12_DESCRIPTOR_RANGE_TYPE type)
{
    static const char *const letters[] = {"t", "u", "b", "s"};
    return letters[type];
}
} // namespace

static bool sees(D3D12_SHADER_VISIBILITY visibility, VkShaderStageFlagBits stage)
{
    switch (visibility) {
    case D3D12_SHADER_VISIBILITY_ALL: return true;
    case D3D12_SHADER_VISIBILITY_VERTEX: return stage == VK_SHADER_STAGE_VERTEX_BIT;
    case D3D12_SHADER_VISIBILITY_HULL: return stage == VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT;
    case D3D12_SHADER_VISIBILITY_DOMAIN: return stage == VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT;
    case D3D12_SHADER_VISIBILITY_PIXEL: return stage == VK_SHADER_STAGE_FRAGMENT_BIT;
    default: return false;
    }
}

static D3D12_ROOT_PARAMETER_TYPE root_type_of(D3D12_DESCRIPTOR_RANGE_TYPE type)
{
    return type == D3D12_DESCRIPTOR_RANGE_TYPE_CBV ? D3D12_ROOT_PARAMETER_TYPE_CBV
        : type == D3D12_DESCRIPTOR_RANGE_TYPE_SRV ? D3D12_ROOT_PARAMETER_TYPE_SRV : D3D12_ROOT_PARAMETER_TYPE_UAV;
}

// Where the root signature puts one register.
static Source find_source(const Translation &t, D3D12_DESCRIPTOR_RANGE_TYPE type, UINT space, UINT number)
{
    Source source;
    for (size_t i = 0; i < t.root->parameters.size(); ++i) {
        const RootParameter &parameter = t.root->parameters[i];
        if (!sees(parameter.visibility, t.stage)) continue;
        source.parameter = (UINT)i;
        if (parameter.type == D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE) {
            for (const RootRange &range : parameter.ranges) {
                if (range.type != type || range.space != space || number < range.base || number - range.base >= range.count) continue;
                source.what = Source::table, source.offset = range.offset + (number - range.base);
                return source;
            }
        } else if (type != D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER && parameter.type == root_type_of(type) && parameter.space == space && parameter.base == number) {
            source.what = Source::root;
            return source;
        }
    }
    if (type != D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER) return source;
    for (const D3D12_STATIC_SAMPLER_DESC &from : t.root->samplers) {
        if (from.ShaderRegister != number || from.RegisterSpace != space || !sees(from.ShaderVisibility, t.stage)) continue;
        D3D12_SAMPLER_DESC desc = {from.Filter, from.AddressU, from.AddressV, from.AddressW, from.MipLODBias, from.MaxAnisotropy, from.ComparisonFunc, {},
            from.MinLOD, from.MaxLOD};
        float colour = from.BorderColor == D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE ? 1.f : 0.f;
        desc.BorderColor[0] = desc.BorderColor[1] = desc.BorderColor[2] = colour;
        desc.BorderColor[3] = from.BorderColor == D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK ? 0.f : 1.f;
        source.what = Source::fixed, source.sampler = t.device->sampler(sampler_info(desc));
        return source;
    }
    return source;
}

// How many descriptors an array without a bound has: what the root signature has from its first register on.
static UINT count_from(const Translation &t, const Source &first, D3D12_DESCRIPTOR_RANGE_TYPE type, UINT space, UINT number)
{
    if (first.what != Source::table) return 1;
    for (const RootRange &range : t.root->parameters[first.parameter].ranges) {
        if (range.type != type || range.space != space || number < range.base || number - range.base >= range.count) continue;
        return range.count == UINT_MAX ? UINT_MAX : range.count - (number - range.base);
    }
    return 1;
}

// Adds a binding for a register, or an array of them. Null when the root signature lacks it.
static Binding *add_binding(Translation *t, const dxil_spv_d3d_binding *from, D3D12_DESCRIPTOR_RANGE_TYPE type, VkDescriptorType vulkan_type)
{
    char text[200];
    if (t->sure) return nullptr;
    t->problem.clear();
    UINT count = from->range_size;
    Source first = find_source(*t, type, from->register_space, from->register_index);
    if (first.what == Source::missing) {
        snprintf(text, sizeof text, "the root signature has no %s%u in space %u, which the shader uses", letter_of(type), from->register_index, from->register_space);
        t->problem = text;
        return nullptr;
    }
    if (count == UINT_MAX) {
        count = count_from(*t, first, type, from->register_space, from->register_index);
        if (count == 1) return nullptr; // the translator asks once more, for a single descriptor
    }
    if (count == UINT_MAX || count == 0 || count > MOST_IN_ARRAY) {
        snprintf(text, sizeof text, "an array of descriptors at %s%u in space %u without a size in the shader or the root signature, or with more than %u, is not implemented",
            letter_of(type), from->register_index, from->register_space, MOST_IN_ARRAY);
        t->problem = text, t->sure = true;
        return nullptr;
    }
    Binding binding = {};
    binding.type = vulkan_type, binding.stages = t->stage;
    for (UINT i = 0; i < count; ++i) binding.sources.push_back(i ? find_source(*t, type, from->register_space, from->register_index + i) : first);
    binding.set = type == D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER ? SAMPLER_SET : first.what == Source::root ? ROOT_SET : TABLE_SET;
    binding.view = VK_IMAGE_VIEW_TYPE_2D;
    switch (from->kind) {
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_1D: binding.view = VK_IMAGE_VIEW_TYPE_1D; break;
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_1D_ARRAY: binding.view = VK_IMAGE_VIEW_TYPE_1D_ARRAY; break;
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_2DMS: binding.multisampled = true; break;
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_2D_MS_ARRAY: binding.multisampled = true; // fall through
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_2D_ARRAY: binding.view = VK_IMAGE_VIEW_TYPE_2D_ARRAY; break;
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_3D: binding.view = VK_IMAGE_VIEW_TYPE_3D; break;
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_CUBE: binding.view = VK_IMAGE_VIEW_TYPE_CUBE; break;
    case DXIL_SPV_RESOURCE_KIND_TEXTURE_CUBE_ARRAY: binding.view = VK_IMAGE_VIEW_TYPE_CUBE_ARRAY; break;
    default: break;
    }
    for (const Binding &other : *t->bindings)
        if (other.set == binding.set) binding.number = std::max(binding.number, other.number + 1);
    t->bindings->push_back(std::move(binding));
    return &t->bindings->back();
}

static bool is_buffer(dxil_spv_resource_kind kind)
{
    return kind == DXIL_SPV_RESOURCE_KIND_RAW_BUFFER || kind == DXIL_SPV_RESOURCE_KIND_STRUCTURED_BUFFER;
}

static dxil_spv_bool map_srv(void *user, const dxil_spv_d3d_binding *from, dxil_spv_srv_vulkan_binding *to)
{
    Translation *t = static_cast<Translation *>(user);
    if (from->kind == DXIL_SPV_RESOURCE_KIND_RT_ACCELERATION_STRUCTURE) return t->problem = "ray tracing is not implemented", DXIL_SPV_FALSE;
    bool plain = is_buffer(from->kind), texels = from->kind == DXIL_SPV_RESOURCE_KIND_TYPED_BUFFER;
    Binding *binding = add_binding(t, from, D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
        plain ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : texels ? VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    if (!binding) return DXIL_SPV_FALSE;
    *to = {};
    to->buffer_binding.set = binding->set, to->buffer_binding.binding = binding->number;
    if (plain) to->buffer_binding.descriptor_type = DXIL_SPV_VULKAN_DESCRIPTOR_TYPE_SSBO;
    return DXIL_SPV_TRUE;
}

static dxil_spv_bool map_uav(void *user, const dxil_spv_uav_d3d_binding *from, dxil_spv_uav_vulkan_binding *to)
{
    Translation *t = static_cast<Translation *>(user);
    dxil_spv_resource_kind kind = from->d3d_binding.kind;
    bool plain = is_buffer(kind), texels = kind == DXIL_SPV_RESOURCE_KIND_TYPED_BUFFER;
    Binding *binding = add_binding(t, &from->d3d_binding, D3D12_DESCRIPTOR_RANGE_TYPE_UAV,
        plain ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER : texels ? VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
    if (!binding) return DXIL_SPV_FALSE;
    *to = {};
    to->buffer_binding.set = binding->set, to->buffer_binding.binding = binding->number;
    if (plain) to->buffer_binding.descriptor_type = DXIL_SPV_VULKAN_DESCRIPTOR_TYPE_SSBO;
    if (from->has_counter) {
        Binding counter = *binding;
        counter.counter = true, ++counter.number;
        t->bindings->push_back(counter);
        to->counter_binding.set = counter.set, to->counter_binding.binding = counter.number;
        to->counter_binding.descriptor_type = DXIL_SPV_VULKAN_DESCRIPTOR_TYPE_SSBO;
    }
    return DXIL_SPV_TRUE;
}

static dxil_spv_bool map_cbv(void *user, const dxil_spv_d3d_binding *from, dxil_spv_cbv_vulkan_binding *to)
{
    Translation *t = static_cast<Translation *>(user);
    *to = {};
    for (const RootParameter &parameter : t->root->parameters) {
        if (parameter.type != D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS || !sees(parameter.visibility, t->stage) ||
            parameter.base != from->register_index || parameter.space != from->register_space)
            continue;
        to->push_constant = DXIL_SPV_TRUE, to->vulkan.push_constant.offset_in_words = parameter.first_word;
        return DXIL_SPV_TRUE;
    }
    Binding *binding = add_binding(t, from, D3D12_DESCRIPTOR_RANGE_TYPE_CBV, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
    if (!binding) return DXIL_SPV_FALSE;
    to->vulkan.uniform_binding.set = binding->set, to->vulkan.uniform_binding.binding = binding->number;
    return DXIL_SPV_TRUE;
}

static dxil_spv_bool map_sampler(void *user, const dxil_spv_d3d_binding *from, dxil_spv_vulkan_binding *to)
{
    Binding *binding = add_binding(static_cast<Translation *>(user), from, D3D12_DESCRIPTOR_RANGE_TYPE_SAMPLER, VK_DESCRIPTOR_TYPE_SAMPLER);
    if (!binding) return DXIL_SPV_FALSE;
    *to = {};
    to->set = binding->set, to->binding = binding->number;
    return DXIL_SPV_TRUE;
}

static dxil_spv_bool map_input(void *user, const dxil_spv_d3d_vertex_input *from, dxil_spv_vulkan_vertex_input *to)
{
    Translation *t = static_cast<Translation *>(user);
    to->location = from->start_row;
    // A matrix takes a location for each row, and the program's layout has an element for each.
    for (unsigned row = 0; row < std::max(from->rows, 1u); ++row) t->inputs->push_back({from->semantic, from->semantic_index + row, from->start_row + row});
    return DXIL_SPV_TRUE;
}

static void log_line(void *, dxil_spv_log_level level, const char *text)
{
    if (level != DXIL_SPV_LOG_LEVEL_ERROR) return;
    std::string line = text;
    while (!line.empty() && line.back() == '\n') line.pop_back();
    report("dxil-spirv: %s", line.c_str());
}

template <class Option> static void set_option(dxil_spv_converter converter, dxil_spv_option type, Option option)
{
    option.base.type = type;
    dxil_spv_converter_add_option(converter, &option.base);
}

HRESULT translate_shader(Device *device, const D3D12_SHADER_BYTECODE &code, VkShaderStageFlagBits stage, const RootLayout &root,
    const ShaderOptions &options, Stage *out, std::vector<Binding> *bindings, std::vector<VertexInput> *inputs)
{
    if (!code.pShaderBytecode || !code.BytecodeLength) return invalid("a shader is empty");
    Translation t = {device, stage, &root, bindings, inputs, {}};
    dxil_spv_set_thread_log_callback(log_line, nullptr);
    dxil_spv_parsed_blob blob = nullptr;
    if (dxil_spv_parse_dxil_blob(code.pShaderBytecode, code.BytecodeLength, &blob) != DXIL_SPV_SUCCESS) return invalid("a shader is neither DXBC nor DXIL that this layer reads");
    std::unique_ptr<struct dxil_spv_parsed_blob_s, void (*)(dxil_spv_parsed_blob)> free_blob(blob, dxil_spv_parsed_blob_free);
    dxil_spv_shader_stage wanted = stage == VK_SHADER_STAGE_VERTEX_BIT ? DXIL_SPV_STAGE_VERTEX : stage == VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT ? DXIL_SPV_STAGE_HULL
        : stage == VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT ? DXIL_SPV_STAGE_DOMAIN : stage == VK_SHADER_STAGE_FRAGMENT_BIT ? DXIL_SPV_STAGE_PIXEL : DXIL_SPV_STAGE_COMPUTE;
    if (dxil_spv_parsed_blob_get_shader_stage(blob) != wanted) return invalid("a shader is of another kind than its place in the pipeline");
    dxil_spv_converter converter = nullptr;
    if (dxil_spv_create_converter(blob, &converter) != DXIL_SPV_SUCCESS) return E_OUTOFMEMORY;
    std::unique_ptr<struct dxil_spv_converter_s, void (*)(dxil_spv_converter)> free_converter(converter, dxil_spv_converter_free);
    dxil_spv_converter_set_srv_remapper(converter, map_srv, &t);
    dxil_spv_converter_set_uav_remapper(converter, map_uav, &t);
    dxil_spv_converter_set_cbv_remapper(converter, map_cbv, &t);
    dxil_spv_converter_set_sampler_remapper(converter, map_sampler, &t);
    dxil_spv_converter_set_root_constant_word_count(converter, root.words);
    if (stage == VK_SHADER_STAGE_VERTEX_BIT) dxil_spv_converter_set_vertex_input_remapper(converter, map_input, &t);
    set_option(converter, DXIL_SPV_OPTION_SHADER_DEMOTE_TO_HELPER, dxil_spv_option_shader_demote_to_helper{{}, DXIL_SPV_TRUE});
    set_option(converter, DXIL_SPV_OPTION_TYPED_UAV_READ_WITHOUT_FORMAT, dxil_spv_option_typed_uav_read_without_format{{}, DXIL_SPV_TRUE});
    // Direct3D lets a view start at any element. Metal takes every offset of whole words, though MoltenVK's limit says 16.
    set_option(converter, DXIL_SPV_OPTION_SSBO_ALIGNMENT, dxil_spv_option_ssbo_alignment{{}, 4});
    set_option(converter, DXIL_SPV_OPTION_DUAL_SOURCE_BLENDING, dxil_spv_option_dual_source_blending{{}, options.dual_source});
    set_option(converter, DXIL_SPV_OPTION_RASTERIZER_SAMPLE_COUNT, dxil_spv_option_rasterizer_sample_count{{}, options.samples, DXIL_SPV_FALSE});
    // Games draw the same shape again with another shader and expect it at exactly the same depth. Metal promises that only when asked.
    if (stage == VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT) dxil_spv_converter_set_patch_location_offset(converter, options.patch_offset);
    if (!options.places) dxil_spv_converter_set_can_feed_rasterizer(converter, DXIL_SPV_FALSE);
    if (stage == VK_SHADER_STAGE_VERTEX_BIT || stage == VK_SHADER_STAGE_TESSELLATION_EVALUATION_BIT) set_option(converter, DXIL_SPV_OPTION_INVARIANT_POSITION, dxil_spv_option_invariant_position{{}, DXIL_SPV_TRUE});
    dxil_spv_result result = dxil_spv_converter_run(converter);
    dxil_spv_compiled_spirv compiled = {};
    if (result == DXIL_SPV_SUCCESS) result = dxil_spv_converter_get_compiled_spirv(converter, &compiled);
    if (!t.problem.empty()) return report("%s", t.problem.c_str()), E_INVALIDARG;
    if (result != DXIL_SPV_SUCCESS) return invalid("a shader could not be translated (dxil-spirv error %d)", (int)result);
    if (stage == VK_SHADER_STAGE_TESSELLATION_CONTROL_BIT && (dxil_spv_converter_get_patch_vertex_count(converter, &out->patch_corners) != DXIL_SPV_SUCCESS
            || dxil_spv_converter_get_patch_location_offset(converter, &out->patch_offset) != DXIL_SPV_SUCCESS)) return invalid("a hull shader without control points");
    out->stage = stage; // its entry point is always "main"
    const uint32_t *words = static_cast<const uint32_t *>(compiled.data);
    out->code.assign(words, words + compiled.size / 4);
    return S_OK;
}

} // namespace kit12
