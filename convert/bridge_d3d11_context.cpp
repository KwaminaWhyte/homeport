// ID3D11DeviceContext methods.
#include "bridge_d3d11.h"

#include <vector>


namespace {

template <class Fn, class... A> auto ctx_call(void *object, int slot, A... args)
{
    using Ret = decltype(std::declval<Fn>()(object, args...));
    Fn fn = vtable_slot<Fn>(object, slot);
    if constexpr (std::is_void_v<Ret>) fn(object, args...);
    else return fn(object, args...);
}

std::vector<void *> guest_objects(uint32_t address, uint32_t count)
{
    std::vector<void *> out(count ? count : 0, nullptr);
    if (!address || !count) return out;
    const uint32_t *guest = pointer<const uint32_t>(address);
    for (uint32_t i = 0; i < count; i++) out[i] = guest[i] ? native_object(guest[i]) : nullptr;
    return out;
}

void set_shader(Cpu *c, int slot)
{
    void *context = native_object(argument(c, 0));
    void *shader = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    uint32_t instances_addr = argument(c, 2), count = argument(c, 3);
    auto instances = guest_objects(instances_addr, count);
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, void *const *, uint32_t);
    ctx_call<Fn>(context, slot, shader, instances.empty() ? nullptr : instances.data(), count);
    finish_method(c, 0, 3);
}

void set_buffers(Cpu *c, int slot)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2);
    auto buffers = guest_objects(argument(c, 3), count);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void *const *);
    ctx_call<Fn>(context, slot, start, count, buffers.empty() ? nullptr : buffers.data());
    finish_method(c, 0, 3);
}

void set_resources(Cpu *c, int slot)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2);
    auto views = guest_objects(argument(c, 3), count);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void *const *);
    ctx_call<Fn>(context, slot, start, count, views.empty() ? nullptr : views.data());
    finish_method(c, 0, 3);
}

void set_samplers(Cpu *c, int slot)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2);
    auto samplers = guest_objects(argument(c, 3), count);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void *const *);
    ctx_call<Fn>(context, slot, start, count, samplers.empty() ? nullptr : samplers.data());
    finish_method(c, 0, 3);
}

void bridge_PSSetConstantBuffers(Cpu *c) { set_buffers(c, 16); }
void bridge_VSSetConstantBuffers(Cpu *c) { set_buffers(c, 7); }
void bridge_GSSetConstantBuffers(Cpu *c) { set_buffers(c, 22); }
void bridge_HSSetConstantBuffers(Cpu *c) { set_buffers(c, 62); }
void bridge_DSSetConstantBuffers(Cpu *c) { set_buffers(c, 66); }
void bridge_CSSetConstantBuffers(Cpu *c) { set_buffers(c, 71); }
void bridge_PSSetShaderResources(Cpu *c) { set_resources(c, 8); }
void bridge_VSSetShaderResources(Cpu *c) { set_resources(c, 25); }
void bridge_GSSetShaderResources(Cpu *c) { set_resources(c, 31); }
void bridge_HSSetShaderResources(Cpu *c) { set_resources(c, 59); }
void bridge_DSSetShaderResources(Cpu *c) { set_resources(c, 63); }
void bridge_CSSetShaderResources(Cpu *c) { set_resources(c, 67); }
void bridge_PSSetSamplers(Cpu *c) { set_samplers(c, 10); }
void bridge_VSSetSamplers(Cpu *c) { set_samplers(c, 26); }
void bridge_GSSetSamplers(Cpu *c) { set_samplers(c, 32); }
void bridge_HSSetSamplers(Cpu *c) { set_samplers(c, 61); }
void bridge_DSSetSamplers(Cpu *c) { set_samplers(c, 65); }
void bridge_CSSetSamplers(Cpu *c) { set_samplers(c, 70); }

void bridge_PSSetShader(Cpu *c) { set_shader(c, 9); }
void bridge_VSSetShader(Cpu *c) { set_shader(c, 11); }
void bridge_GSSetShader(Cpu *c) { set_shader(c, 23); }
void bridge_HSSetShader(Cpu *c) { set_shader(c, 60); }
void bridge_DSSetShader(Cpu *c) { set_shader(c, 64); }
void bridge_CSSetShader(Cpu *c) { set_shader(c, 69); }

void bridge_GetPrivateData(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    const GUID *guid = pointer<const GUID>(argument(c, 1));
    uint32_t size_addr = argument(c, 2), data_addr = argument(c, 3);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, UINT *, void *);
    HRESULT hr = ctx_call<Fn>(context, 4, *guid, size_addr ? pointer<UINT>(size_addr) : nullptr,
        data_addr ? pointer<void>(data_addr) : nullptr);
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_SetPrivateData(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    const GUID *guid = pointer<const GUID>(argument(c, 1));
    uint32_t size = argument(c, 2), data = argument(c, 3);
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, UINT, const void *);
    HRESULT hr = ctx_call<Fn>(context, 5, *guid, size, data ? pointer<const void>(data) : nullptr);
    finish_method(c, (uint32_t)hr, 3);
}

void bridge_SetPrivateDataInterface(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    const GUID *guid = pointer<const GUID>(argument(c, 1));
    void *unknown = argument(c, 2) ? native_object(argument(c, 2)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, const GUID &, void *);
    HRESULT hr = ctx_call<Fn>(context, 6, *guid, unknown);
    finish_method(c, (uint32_t)hr, 2);
}

void bridge_DrawIndexed(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, int32_t);
    ctx_call<Fn>(context, 12, argument(c, 1), argument(c, 2), (int32_t)argument(c, 3));
    finish_method(c, 0, 3);
}

void bridge_Draw(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t);
    ctx_call<Fn>(context, 13, argument(c, 1), argument(c, 2));
    finish_method(c, 0, 2);
}

void bridge_Map(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    HRESULT hr = d3d11_map_resource(context, argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5));
    finish_method(c, (uint32_t)hr, 5);
}

void bridge_Unmap(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    d3d11_unmap_resource(context, argument(c, 1), argument(c, 2));
    finish_method(c, 0, 2);
}

void bridge_IASetInputLayout(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *layout = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *);
    ctx_call<Fn>(context, 17, layout);
    finish_method(c, 0, 1);
}

void bridge_IASetVertexBuffers(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2);
    auto buffers = guest_objects(argument(c, 3), count);
    const uint32_t *strides = argument(c, 4) ? pointer<const uint32_t>(argument(c, 4)) : nullptr;
    const uint32_t *offsets = argument(c, 5) ? pointer<const uint32_t>(argument(c, 5)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void *const *, const uint32_t *, const uint32_t *);
    ctx_call<Fn>(context, 18, start, count, buffers.empty() ? nullptr : buffers.data(), strides, offsets);
    finish_method(c, 0, 5);
}

void bridge_IASetIndexBuffer(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *buffer = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t, uint32_t);
    ctx_call<Fn>(context, 19, buffer, argument(c, 2), argument(c, 3));
    finish_method(c, 0, 3);
}

void bridge_DrawIndexedInstanced(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);
    ctx_call<Fn>(context, 20, argument(c, 1), argument(c, 2), argument(c, 3), (int32_t)argument(c, 4), argument(c, 5));
    finish_method(c, 0, 5);
}

void bridge_DrawInstanced(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, uint32_t, uint32_t);
    ctx_call<Fn>(context, 21, argument(c, 1), argument(c, 2), argument(c, 3), argument(c, 4));
    finish_method(c, 0, 4);
}

void bridge_IASetPrimitiveTopology(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t);
    ctx_call<Fn>(context, 24, argument(c, 1));
    finish_method(c, 0, 1);
}

void bridge_Begin(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *async = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *);
    ctx_call<Fn>(context, 27, async);
    finish_method(c, 0, 1);
}

void bridge_End(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *async = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *);
    ctx_call<Fn>(context, 28, async);
    finish_method(c, 0, 1);
}

void bridge_GetData(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *async = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    void *data = argument(c, 2) ? pointer<void>(argument(c, 2)) : nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, void *, void *, uint32_t, uint32_t);
    HRESULT hr = ctx_call<Fn>(context, 29, async, data, argument(c, 3), argument(c, 4));
    finish_method(c, (uint32_t)hr, 4);
}

void bridge_SetPredication(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *predicate = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, int32_t);
    ctx_call<Fn>(context, 30, predicate, (int32_t)argument(c, 2));
    finish_method(c, 0, 2);
}

void bridge_OMSetRenderTargets(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count = argument(c, 1);
    auto views = guest_objects(argument(c, 2), count);
    void *dsv = argument(c, 3) ? native_object(argument(c, 3)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, void *const *, void *);
    ctx_call<Fn>(context, 33, count, views.empty() ? nullptr : views.data(), dsv);
    finish_method(c, 0, 3);
}

void bridge_OMSetRenderTargetsAndUnorderedAccessViews(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    // A count of all ones means "keep those that are set", and its list is not looked at.
    const uint32_t keep = 0xffffffffu;
    uint32_t rtv_count = argument(c, 1);
    auto views = guest_objects(argument(c, 2), rtv_count == keep ? 0 : rtv_count);
    void *dsv = argument(c, 3) ? native_object(argument(c, 3)) : nullptr;
    uint32_t uav_start = argument(c, 4), uav_count = argument(c, 5);
    auto uavs = guest_objects(argument(c, 6), uav_count == keep ? 0 : uav_count);
    const uint32_t *initial = argument(c, 7) ? pointer<const uint32_t>(argument(c, 7)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, void *const *, void *, uint32_t, uint32_t, void *const *, const uint32_t *);
    ctx_call<Fn>(context, 34, rtv_count, views.empty() ? nullptr : views.data(), dsv, uav_start, uav_count,
        uavs.empty() ? nullptr : uavs.data(), initial);
    finish_method(c, 0, 7);
}

void bridge_CSSetUnorderedAccessViews(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2);
    auto views = guest_objects(argument(c, 3), count);
    const uint32_t *initial = argument(c, 4) ? pointer<const uint32_t>(argument(c, 4)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void *const *, const uint32_t *);
    ctx_call<Fn>(context, 68, start, count, views.empty() ? nullptr : views.data(), initial);
    finish_method(c, 0, 4);
}

void bridge_OMSetBlendState(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *state = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    const float *factor = argument(c, 2) ? pointer<const float>(argument(c, 2)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, const float *, uint32_t);
    ctx_call<Fn>(context, 35, state, factor, argument(c, 3));
    finish_method(c, 0, 3);
}

void bridge_OMSetDepthStencilState(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *state = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t);
    ctx_call<Fn>(context, 36, state, argument(c, 2));
    finish_method(c, 0, 2);
}

void bridge_SOSetTargets(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count = argument(c, 1);
    auto buffers = guest_objects(argument(c, 2), count);
    const uint32_t *offsets = argument(c, 3) ? pointer<const uint32_t>(argument(c, 3)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, void *const *, const uint32_t *);
    ctx_call<Fn>(context, 37, count, buffers.empty() ? nullptr : buffers.data(), offsets);
    finish_method(c, 0, 3);
}

void bridge_DrawAuto(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *);
    ctx_call<Fn>(context, 38);
    finish_method(c, 0, 0);
}

void bridge_DrawIndexedInstancedIndirect(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *buffer = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t);
    ctx_call<Fn>(context, 39, buffer, argument(c, 2));
    finish_method(c, 0, 2);
}

void bridge_DrawInstancedIndirect(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *buffer = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t);
    ctx_call<Fn>(context, 40, buffer, argument(c, 2));
    finish_method(c, 0, 2);
}

void bridge_Dispatch(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, uint32_t);
    ctx_call<Fn>(context, 41, argument(c, 1), argument(c, 2), argument(c, 3));
    finish_method(c, 0, 3);
}

void bridge_DispatchIndirect(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *buffer = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t);
    ctx_call<Fn>(context, 42, buffer, argument(c, 2));
    finish_method(c, 0, 2);
}

void bridge_RSSetState(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *state = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *);
    ctx_call<Fn>(context, 43, state);
    finish_method(c, 0, 1);
}

void bridge_RSSetViewports(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count = argument(c, 1);
    const void *views = argument(c, 2) ? pointer<const void>(argument(c, 2)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, const void *);
    ctx_call<Fn>(context, 44, count, views);
    finish_method(c, 0, 2);
}

void bridge_RSSetScissorRects(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count = argument(c, 1);
    const void *rects = argument(c, 2) ? pointer<const void>(argument(c, 2)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, const void *);
    ctx_call<Fn>(context, 45, count, rects);
    finish_method(c, 0, 2);
}

void bridge_CopySubresourceRegion(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *dst = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    void *src = argument(c, 6) ? native_object(argument(c, 6)) : nullptr;
    const void *box = argument(c, 8) ? pointer<const void>(argument(c, 8)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, void *, uint32_t, const void *);
    ctx_call<Fn>(context, 46, dst, argument(c, 2), argument(c, 3), argument(c, 4), argument(c, 5), src, argument(c, 7), box);
    finish_method(c, 0, 8);
}

void bridge_CopyResource(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *dst = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    void *src = argument(c, 2) ? native_object(argument(c, 2)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, void *);
    ctx_call<Fn>(context, 47, dst, src);
    finish_method(c, 0, 2);
}

void bridge_UpdateSubresource(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *dst = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    const void *box = argument(c, 3) ? pointer<const void>(argument(c, 3)) : nullptr;
    const void *data = argument(c, 4) ? pointer<const void>(argument(c, 4)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t, const void *, const void *, uint32_t, uint32_t);
    ctx_call<Fn>(context, 48, dst, argument(c, 2), box, data, argument(c, 5), argument(c, 6));
    finish_method(c, 0, 6);
}

void bridge_CopyStructureCount(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *dst = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    void *src = argument(c, 3) ? native_object(argument(c, 3)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t, void *);
    ctx_call<Fn>(context, 49, dst, argument(c, 2), src);
    finish_method(c, 0, 3);
}

void bridge_ClearRenderTargetView(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *view = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    const float *colour = argument(c, 2) ? pointer<const float>(argument(c, 2)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, const float *);
    ctx_call<Fn>(context, 50, view, colour);
    finish_method(c, 0, 2);
}

void bridge_ClearUnorderedAccessView(Cpu *c, int slot)
{
    void *context = native_object(argument(c, 0));
    void *view = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    const void *values = argument(c, 2) ? pointer<const void>(argument(c, 2)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, const void *);
    ctx_call<Fn>(context, slot, view, values);
    finish_method(c, 0, 2);
}
void bridge_ClearUnorderedAccessViewUint(Cpu *c) { bridge_ClearUnorderedAccessView(c, 51); }
void bridge_ClearUnorderedAccessViewFloat(Cpu *c) { bridge_ClearUnorderedAccessView(c, 52); }

void bridge_ClearDepthStencilView(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *view = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    uint32_t depth_bits = argument(c, 3);
    float depth;
    memcpy(&depth, &depth_bits, sizeof depth);
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t, float, uint32_t);
    ctx_call<Fn>(context, 53, view, argument(c, 2), depth, argument(c, 4) & 0xff);
    finish_method(c, 0, 4);
}

void bridge_GenerateMips(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *view = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *);
    ctx_call<Fn>(context, 54, view);
    finish_method(c, 0, 1);
}

void bridge_SetResourceMinLOD(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *resource = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    uint32_t bits = argument(c, 2);
    float value;
    memcpy(&value, &bits, sizeof value);
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, float);
    ctx_call<Fn>(context, 55, resource, value);
    finish_method(c, 0, 2);
}

void bridge_GetResourceMinLOD(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *resource = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    using Fn = float (STDMETHODCALLTYPE *)(void *, void *);
    float value = ctx_call<Fn>(context, 56, resource);
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    finish_method(c, bits, 1);
}

void bridge_ResolveSubresource(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    void *dst = argument(c, 1) ? native_object(argument(c, 1)) : nullptr;
    void *src = argument(c, 3) ? native_object(argument(c, 3)) : nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void *, uint32_t, void *, uint32_t, uint32_t);
    ctx_call<Fn>(context, 57, dst, argument(c, 2), src, argument(c, 4), argument(c, 5));
    finish_method(c, 0, 5);
}

void bridge_ClearState(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *);
    ctx_call<Fn>(context, 110);
    finish_method(c, 0, 0);
}

void bridge_Flush(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = void (STDMETHODCALLTYPE *)(void *);
    ctx_call<Fn>(context, 111);
    finish_method(c, 0, 0);
}

void bridge_GetType(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = uint32_t (STDMETHODCALLTYPE *)(void *);
    finish_method(c, ctx_call<Fn>(context, 112), 0);
}

void bridge_GetContextFlags(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    using Fn = uint32_t (STDMETHODCALLTYPE *)(void *);
    finish_method(c, ctx_call<Fn>(context, 113), 0);
}

void write_objects(uint32_t addr, void *const *objects, uint32_t count, const char *type)
{
    if (!addr) return;
    uint32_t *guest = pointer<uint32_t>(addr);
    for (uint32_t i = 0; i < count; i++)
        guest[i] = objects && objects[i] ? wrap_com(objects[i], type) : 0;
}

void get_buffers(Cpu *c, int slot, const char *type)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), out = argument(c, 3);
    std::vector<void *> buffers(count ? count : 0);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void **);
    ctx_call<Fn>(context, slot, start, count, buffers.empty() ? nullptr : buffers.data());
    write_objects(out, buffers.data(), count, type);
    finish_method(c, 0, 3);
}

void get_resources(Cpu *c, int slot, const char *type)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), out = argument(c, 3);
    std::vector<void *> views(count ? count : 0);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void **);
    ctx_call<Fn>(context, slot, start, count, views.empty() ? nullptr : views.data());
    write_objects(out, views.data(), count, type);
    finish_method(c, 0, 3);
}

void get_samplers(Cpu *c, int slot, const char *type)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), out = argument(c, 3);
    std::vector<void *> samplers(count ? count : 0);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void **);
    ctx_call<Fn>(context, slot, start, count, samplers.empty() ? nullptr : samplers.data());
    write_objects(out, samplers.data(), count, type);
    finish_method(c, 0, 3);
}

void get_shader(Cpu *c, int slot, const char *type)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1), instances_addr = argument(c, 2), count_addr = argument(c, 3);
    uint32_t count = count_addr ? M32(count_addr) : 0;
    std::vector<void *> instances(count ? count : 0);
    if (instances_addr && count) {
        uint32_t *g = pointer<uint32_t>(instances_addr);
        for (uint32_t i = 0; i < count; i++) instances[i] = g[i] ? native_object(g[i]) : nullptr;
    }
    void *shader = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **, void **, uint32_t *);
    ctx_call<Fn>(context, slot, out ? &shader : nullptr, instances.empty() ? nullptr : instances.data(),
        count_addr ? &count : nullptr);
    if (out) M32(out) = shader ? wrap_com(shader, type) : 0;
    if (count_addr) M32(count_addr) = count;
    if (instances_addr) write_objects(instances_addr, instances.data(), count, "ID3D11ClassInstance");
    finish_method(c, 0, 3);
}

void bridge_PSGetConstantBuffers(Cpu *c) { get_buffers(c, 77, "ID3D11Buffer"); }
void bridge_VSGetConstantBuffers(Cpu *c) { get_buffers(c, 72, "ID3D11Buffer"); }
void bridge_GSGetConstantBuffers(Cpu *c) { get_buffers(c, 81, "ID3D11Buffer"); }
void bridge_HSGetConstantBuffers(Cpu *c) { get_buffers(c, 100, "ID3D11Buffer"); }
void bridge_DSGetConstantBuffers(Cpu *c) { get_buffers(c, 104, "ID3D11Buffer"); }
void bridge_CSGetConstantBuffers(Cpu *c) { get_buffers(c, 109, "ID3D11Buffer"); }
void bridge_PSGetShaderResources(Cpu *c) { get_resources(c, 73, "ID3D11ShaderResourceView"); }
void bridge_VSGetShaderResources(Cpu *c) { get_resources(c, 84, "ID3D11ShaderResourceView"); }
void bridge_GSGetShaderResources(Cpu *c) { get_resources(c, 87, "ID3D11ShaderResourceView"); }
void bridge_HSGetShaderResources(Cpu *c) { get_resources(c, 97, "ID3D11ShaderResourceView"); }
void bridge_DSGetShaderResources(Cpu *c) { get_resources(c, 101, "ID3D11ShaderResourceView"); }
void bridge_CSGetShaderResources(Cpu *c) { get_resources(c, 105, "ID3D11ShaderResourceView"); }
void bridge_PSGetSamplers(Cpu *c) { get_samplers(c, 75, "ID3D11SamplerState"); }
void bridge_VSGetSamplers(Cpu *c) { get_samplers(c, 85, "ID3D11SamplerState"); }
void bridge_GSGetSamplers(Cpu *c) { get_samplers(c, 88, "ID3D11SamplerState"); }
void bridge_HSGetSamplers(Cpu *c) { get_samplers(c, 99, "ID3D11SamplerState"); }
void bridge_DSGetSamplers(Cpu *c) { get_samplers(c, 103, "ID3D11SamplerState"); }
void bridge_CSGetUnorderedAccessViews(Cpu *c) { get_resources(c, 106, "ID3D11UnorderedAccessView"); }
void bridge_CSGetSamplers(Cpu *c) { get_samplers(c, 108, "ID3D11SamplerState"); }
void bridge_PSGetShader(Cpu *c) { get_shader(c, 74, "ID3D11PixelShader"); }
void bridge_VSGetShader(Cpu *c) { get_shader(c, 76, "ID3D11VertexShader"); }
void bridge_GSGetShader(Cpu *c) { get_shader(c, 82, "ID3D11GeometryShader"); }
void bridge_HSGetShader(Cpu *c) { get_shader(c, 98, "ID3D11HullShader"); }
void bridge_DSGetShader(Cpu *c) { get_shader(c, 102, "ID3D11DomainShader"); }
void bridge_CSGetShader(Cpu *c) { get_shader(c, 107, "ID3D11ComputeShader"); }

void bridge_IAGetInputLayout(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    void *layout = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **);
    ctx_call<Fn>(context, 78, out ? &layout : nullptr);
    if (out) M32(out) = layout ? wrap_com(layout, "ID3D11InputLayout") : 0;
    finish_method(c, 0, 1);
}

void bridge_IAGetVertexBuffers(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t start = argument(c, 1), count = argument(c, 2), out = argument(c, 3);
    uint32_t strides_addr = argument(c, 4), offsets_addr = argument(c, 5);
    std::vector<void *> buffers(count ? count : 0);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, uint32_t, void **, uint32_t *, uint32_t *);
    ctx_call<Fn>(context, 79, start, count, buffers.empty() ? nullptr : buffers.data(),
        strides_addr ? pointer<uint32_t>(strides_addr) : nullptr, offsets_addr ? pointer<uint32_t>(offsets_addr) : nullptr);
    write_objects(out, buffers.data(), count, "ID3D11Buffer");
    finish_method(c, 0, 5);
}

void bridge_IAGetIndexBuffer(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1), format_addr = argument(c, 2), offset_addr = argument(c, 3);
    void *buffer = nullptr;
    uint32_t format = 0, offset = 0;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **, uint32_t *, uint32_t *);
    ctx_call<Fn>(context, 80, out ? &buffer : nullptr, format_addr ? &format : nullptr, offset_addr ? &offset : nullptr);
    if (out) M32(out) = buffer ? wrap_com(buffer, "ID3D11Buffer") : 0;
    if (format_addr) M32(format_addr) = format;
    if (offset_addr) M32(offset_addr) = offset;
    finish_method(c, 0, 3);
}

void bridge_IAGetPrimitiveTopology(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    uint32_t topology = 0;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t *);
    ctx_call<Fn>(context, 83, out ? &topology : nullptr);
    if (out) M32(out) = topology;
    finish_method(c, 0, 1);
}

void bridge_GetPredication(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1), value_addr = argument(c, 2);
    void *predicate = nullptr;
    int32_t value = 0;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **, int32_t *);
    ctx_call<Fn>(context, 86, out ? &predicate : nullptr, value_addr ? &value : nullptr);
    if (out) M32(out) = predicate ? wrap_com(predicate, "ID3D11Predicate") : 0;
    if (value_addr) M32(value_addr) = value ? 1 : 0;
    finish_method(c, 0, 2);
}

void bridge_OMGetRenderTargets(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count = argument(c, 1), out = argument(c, 2), dsv_addr = argument(c, 3);
    std::vector<void *> views(count ? count : 0);
    void *dsv = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, void **, void **);
    ctx_call<Fn>(context, 89, count, views.empty() ? nullptr : views.data(), dsv_addr ? &dsv : nullptr);
    write_objects(out, views.data(), count, "ID3D11RenderTargetView");
    if (dsv_addr) M32(dsv_addr) = dsv ? wrap_com(dsv, "ID3D11DepthStencilView") : 0;
    finish_method(c, 0, 3);
}

void bridge_OMGetRenderTargetsAndUnorderedAccessViews(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t rtv_count = argument(c, 1), rtv_out = argument(c, 2), dsv_addr = argument(c, 3);
    uint32_t uav_count = argument(c, 5), uav_out = argument(c, 6);
    std::vector<void *> views(rtv_count ? rtv_count : 0), uavs(uav_count ? uav_count : 0);
    void *dsv = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, void **, void **, uint32_t, uint32_t, void **);
    ctx_call<Fn>(context, 90, rtv_count, views.empty() ? nullptr : views.data(), dsv_addr ? &dsv : nullptr,
        argument(c, 4), uav_count, uavs.empty() ? nullptr : uavs.data());
    write_objects(rtv_out, views.data(), rtv_count, "ID3D11RenderTargetView");
    if (dsv_addr) M32(dsv_addr) = dsv ? wrap_com(dsv, "ID3D11DepthStencilView") : 0;
    write_objects(uav_out, uavs.data(), uav_count, "ID3D11UnorderedAccessView");
    finish_method(c, 0, 6);
}

void bridge_OMGetBlendState(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1), factor_addr = argument(c, 2), mask_addr = argument(c, 3);
    void *state = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **, float *, uint32_t *);
    ctx_call<Fn>(context, 91, out ? &state : nullptr, factor_addr ? pointer<float>(factor_addr) : nullptr,
        mask_addr ? pointer<uint32_t>(mask_addr) : nullptr);
    if (out) M32(out) = state ? wrap_com(state, "ID3D11BlendState") : 0;
    finish_method(c, 0, 3);
}

void bridge_OMGetDepthStencilState(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1), ref_addr = argument(c, 2);
    void *state = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **, uint32_t *);
    ctx_call<Fn>(context, 92, out ? &state : nullptr, ref_addr ? pointer<uint32_t>(ref_addr) : nullptr);
    if (out) M32(out) = state ? wrap_com(state, "ID3D11DepthStencilState") : 0;
    finish_method(c, 0, 2);
}

void bridge_SOGetTargets(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count = argument(c, 1), out = argument(c, 2);
    std::vector<void *> buffers(count ? count : 0);
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t, void **);
    ctx_call<Fn>(context, 93, count, buffers.empty() ? nullptr : buffers.data());
    write_objects(out, buffers.data(), count, "ID3D11Buffer");
    finish_method(c, 0, 2);
}

void bridge_RSGetState(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 1);
    void *state = nullptr;
    using Fn = void (STDMETHODCALLTYPE *)(void *, void **);
    ctx_call<Fn>(context, 94, out ? &state : nullptr);
    if (out) M32(out) = state ? wrap_com(state, "ID3D11RasterizerState") : 0;
    finish_method(c, 0, 1);
}

void bridge_RSGetViewports(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count_addr = argument(c, 1), views_addr = argument(c, 2);
    uint32_t count = count_addr ? M32(count_addr) : 0;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t *, void *);
    ctx_call<Fn>(context, 95, count_addr ? &count : nullptr, views_addr ? pointer<void>(views_addr) : nullptr);
    if (count_addr) M32(count_addr) = count;
    finish_method(c, 0, 2);
}

void bridge_RSGetScissorRects(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t count_addr = argument(c, 1), rects_addr = argument(c, 2);
    uint32_t count = count_addr ? M32(count_addr) : 0;
    using Fn = void (STDMETHODCALLTYPE *)(void *, uint32_t *, void *);
    ctx_call<Fn>(context, 96, count_addr ? &count : nullptr, rects_addr ? pointer<void>(rects_addr) : nullptr);
    if (count_addr) M32(count_addr) = count;
    finish_method(c, 0, 2);
}

void bridge_FinishCommandList(Cpu *c)
{
    void *context = native_object(argument(c, 0));
    uint32_t out = argument(c, 2);
    void *command_list = nullptr;
    using Fn = HRESULT (STDMETHODCALLTYPE *)(void *, int32_t, void **);
    HRESULT hr = ctx_call<Fn>(context, 114, (int32_t)argument(c, 1), out ? &command_list : nullptr);
    if (out) M32(out) = command_list ? wrap_com(command_list, "ID3D11CommandList") : 0;
    finish_method(c, (uint32_t)hr, 2);
}

} // anonymous namespace

BRIDGE_TABLE(guest_bridge_d3d11_context) {
    {"ID3D11DeviceContext::QueryInterface", com_query}, {"ID3D11DeviceContext::AddRef", com_addref}, {"ID3D11DeviceContext::Release", com_release},
    {"ID3D11DeviceContext::GetDevice", method<3, void, Out<Name_ID3D11Device>>},
    {"ID3D11DeviceContext::GetPrivateData", bridge_GetPrivateData},
    {"ID3D11DeviceContext::SetPrivateData", bridge_SetPrivateData},
    {"ID3D11DeviceContext::SetPrivateDataInterface", bridge_SetPrivateDataInterface},
    {"ID3D11DeviceContext::VSSetConstantBuffers", bridge_VSSetConstantBuffers},
    {"ID3D11DeviceContext::PSSetShaderResources", bridge_PSSetShaderResources},
    {"ID3D11DeviceContext::PSSetShader", bridge_PSSetShader},
    {"ID3D11DeviceContext::PSSetSamplers", bridge_PSSetSamplers},
    {"ID3D11DeviceContext::VSSetShader", bridge_VSSetShader},
    {"ID3D11DeviceContext::DrawIndexed", bridge_DrawIndexed},
    {"ID3D11DeviceContext::Draw", bridge_Draw},
    {"ID3D11DeviceContext::Map", bridge_Map},
    {"ID3D11DeviceContext::Unmap", bridge_Unmap},
    {"ID3D11DeviceContext::PSSetConstantBuffers", bridge_PSSetConstantBuffers},
    {"ID3D11DeviceContext::IASetInputLayout", bridge_IASetInputLayout},
    {"ID3D11DeviceContext::IASetVertexBuffers", bridge_IASetVertexBuffers},
    {"ID3D11DeviceContext::IASetIndexBuffer", bridge_IASetIndexBuffer},
    {"ID3D11DeviceContext::DrawIndexedInstanced", bridge_DrawIndexedInstanced},
    {"ID3D11DeviceContext::DrawInstanced", bridge_DrawInstanced},
    {"ID3D11DeviceContext::GSSetConstantBuffers", bridge_GSSetConstantBuffers},
    {"ID3D11DeviceContext::GSSetShader", bridge_GSSetShader},
    {"ID3D11DeviceContext::IASetPrimitiveTopology", bridge_IASetPrimitiveTopology},
    {"ID3D11DeviceContext::VSSetShaderResources", bridge_VSSetShaderResources},
    {"ID3D11DeviceContext::VSSetSamplers", bridge_VSSetSamplers},
    {"ID3D11DeviceContext::Begin", bridge_Begin},
    {"ID3D11DeviceContext::End", bridge_End},
    {"ID3D11DeviceContext::GetData", bridge_GetData},
    {"ID3D11DeviceContext::SetPredication", bridge_SetPredication},
    {"ID3D11DeviceContext::GSSetShaderResources", bridge_GSSetShaderResources},
    {"ID3D11DeviceContext::GSSetSamplers", bridge_GSSetSamplers},
    {"ID3D11DeviceContext::OMSetRenderTargets", bridge_OMSetRenderTargets},
    {"ID3D11DeviceContext::OMSetRenderTargetsAndUnorderedAccessViews", bridge_OMSetRenderTargetsAndUnorderedAccessViews},
    {"ID3D11DeviceContext::OMSetBlendState", bridge_OMSetBlendState},
    {"ID3D11DeviceContext::OMSetDepthStencilState", bridge_OMSetDepthStencilState},
    {"ID3D11DeviceContext::SOSetTargets", bridge_SOSetTargets},
    {"ID3D11DeviceContext::DrawAuto", bridge_DrawAuto},
    {"ID3D11DeviceContext::DrawIndexedInstancedIndirect", bridge_DrawIndexedInstancedIndirect},
    {"ID3D11DeviceContext::DrawInstancedIndirect", bridge_DrawInstancedIndirect},
    {"ID3D11DeviceContext::Dispatch", bridge_Dispatch},
    {"ID3D11DeviceContext::DispatchIndirect", bridge_DispatchIndirect},
    {"ID3D11DeviceContext::RSSetState", bridge_RSSetState},
    {"ID3D11DeviceContext::RSSetViewports", bridge_RSSetViewports},
    {"ID3D11DeviceContext::RSSetScissorRects", bridge_RSSetScissorRects},
    {"ID3D11DeviceContext::CopySubresourceRegion", bridge_CopySubresourceRegion},
    {"ID3D11DeviceContext::CopyResource", bridge_CopyResource},
    {"ID3D11DeviceContext::UpdateSubresource", bridge_UpdateSubresource},
    {"ID3D11DeviceContext::CopyStructureCount", bridge_CopyStructureCount},
    {"ID3D11DeviceContext::ClearRenderTargetView", bridge_ClearRenderTargetView},
    {"ID3D11DeviceContext::ClearUnorderedAccessViewUint", bridge_ClearUnorderedAccessViewUint},
    {"ID3D11DeviceContext::ClearUnorderedAccessViewFloat", bridge_ClearUnorderedAccessViewFloat},
    {"ID3D11DeviceContext::ClearDepthStencilView", bridge_ClearDepthStencilView},
    {"ID3D11DeviceContext::GenerateMips", bridge_GenerateMips},
    {"ID3D11DeviceContext::SetResourceMinLOD", bridge_SetResourceMinLOD},
    {"ID3D11DeviceContext::GetResourceMinLOD", bridge_GetResourceMinLOD},
    {"ID3D11DeviceContext::ResolveSubresource", bridge_ResolveSubresource},
    {"ID3D11DeviceContext::ExecuteCommandList", method<58, void, Object, int32_t>},
    {"ID3D11DeviceContext::HSSetShaderResources", bridge_HSSetShaderResources},
    {"ID3D11DeviceContext::HSSetShader", bridge_HSSetShader},
    {"ID3D11DeviceContext::HSSetSamplers", bridge_HSSetSamplers},
    {"ID3D11DeviceContext::HSSetConstantBuffers", bridge_HSSetConstantBuffers},
    {"ID3D11DeviceContext::DSSetShaderResources", bridge_DSSetShaderResources},
    {"ID3D11DeviceContext::DSSetShader", bridge_DSSetShader},
    {"ID3D11DeviceContext::DSSetSamplers", bridge_DSSetSamplers},
    {"ID3D11DeviceContext::DSSetConstantBuffers", bridge_DSSetConstantBuffers},
    {"ID3D11DeviceContext::CSSetShaderResources", bridge_CSSetShaderResources},
    {"ID3D11DeviceContext::CSSetUnorderedAccessViews", bridge_CSSetUnorderedAccessViews},
    {"ID3D11DeviceContext::CSSetShader", bridge_CSSetShader},
    {"ID3D11DeviceContext::CSSetSamplers", bridge_CSSetSamplers},
    {"ID3D11DeviceContext::CSSetConstantBuffers", bridge_CSSetConstantBuffers},
    {"ID3D11DeviceContext::VSGetConstantBuffers", bridge_VSGetConstantBuffers},
    {"ID3D11DeviceContext::PSGetShaderResources", bridge_PSGetShaderResources},
    {"ID3D11DeviceContext::PSGetShader", bridge_PSGetShader},
    {"ID3D11DeviceContext::PSGetSamplers", bridge_PSGetSamplers},
    {"ID3D11DeviceContext::VSGetShader", bridge_VSGetShader},
    {"ID3D11DeviceContext::PSGetConstantBuffers", bridge_PSGetConstantBuffers},
    {"ID3D11DeviceContext::IAGetInputLayout", bridge_IAGetInputLayout},
    {"ID3D11DeviceContext::IAGetVertexBuffers", bridge_IAGetVertexBuffers},
    {"ID3D11DeviceContext::IAGetIndexBuffer", bridge_IAGetIndexBuffer},
    {"ID3D11DeviceContext::GSGetConstantBuffers", bridge_GSGetConstantBuffers},
    {"ID3D11DeviceContext::GSGetShader", bridge_GSGetShader},
    {"ID3D11DeviceContext::IAGetPrimitiveTopology", bridge_IAGetPrimitiveTopology},
    {"ID3D11DeviceContext::VSGetShaderResources", bridge_VSGetShaderResources},
    {"ID3D11DeviceContext::VSGetSamplers", bridge_VSGetSamplers},
    {"ID3D11DeviceContext::GetPredication", bridge_GetPredication},
    {"ID3D11DeviceContext::GSGetShaderResources", bridge_GSGetShaderResources},
    {"ID3D11DeviceContext::GSGetSamplers", bridge_GSGetSamplers},
    {"ID3D11DeviceContext::OMGetRenderTargets", bridge_OMGetRenderTargets},
    {"ID3D11DeviceContext::OMGetRenderTargetsAndUnorderedAccessViews", bridge_OMGetRenderTargetsAndUnorderedAccessViews},
    {"ID3D11DeviceContext::OMGetBlendState", bridge_OMGetBlendState},
    {"ID3D11DeviceContext::OMGetDepthStencilState", bridge_OMGetDepthStencilState},
    {"ID3D11DeviceContext::SOGetTargets", bridge_SOGetTargets},
    {"ID3D11DeviceContext::RSGetState", bridge_RSGetState},
    {"ID3D11DeviceContext::RSGetViewports", bridge_RSGetViewports},
    {"ID3D11DeviceContext::RSGetScissorRects", bridge_RSGetScissorRects},
    {"ID3D11DeviceContext::HSGetShaderResources", bridge_HSGetShaderResources},
    {"ID3D11DeviceContext::HSGetShader", bridge_HSGetShader},
    {"ID3D11DeviceContext::HSGetSamplers", bridge_HSGetSamplers},
    {"ID3D11DeviceContext::HSGetConstantBuffers", bridge_HSGetConstantBuffers},
    {"ID3D11DeviceContext::DSGetShaderResources", bridge_DSGetShaderResources},
    {"ID3D11DeviceContext::DSGetShader", bridge_DSGetShader},
    {"ID3D11DeviceContext::DSGetSamplers", bridge_DSGetSamplers},
    {"ID3D11DeviceContext::DSGetConstantBuffers", bridge_DSGetConstantBuffers},
    {"ID3D11DeviceContext::CSGetShaderResources", bridge_CSGetShaderResources},
    {"ID3D11DeviceContext::CSGetUnorderedAccessViews", bridge_CSGetUnorderedAccessViews},
    {"ID3D11DeviceContext::CSGetShader", bridge_CSGetShader},
    {"ID3D11DeviceContext::CSGetSamplers", bridge_CSGetSamplers},
    {"ID3D11DeviceContext::CSGetConstantBuffers", bridge_CSGetConstantBuffers},
    {"ID3D11DeviceContext::ClearState", bridge_ClearState},
    {"ID3D11DeviceContext::Flush", bridge_Flush},
    {"ID3D11DeviceContext::GetType", bridge_GetType},
    {"ID3D11DeviceContext::GetContextFlags", bridge_GetContextFlags},
    {"ID3D11DeviceContext::FinishCommandList", bridge_FinishCommandList},
    {nullptr, nullptr}
};
