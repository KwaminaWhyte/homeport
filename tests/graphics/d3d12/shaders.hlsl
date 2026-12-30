// The shaders of the Direct3D 12 tests. make_shaders.sh compiles them into shaders.h.
struct Coloured { float4 position : SV_Position; float4 colour : COLOR; };
struct Textured { float4 position : SV_Position; float2 at : TEXCOORD; };

cbuffer Place : register(b0) { float2 offset; float depth; float scale; };
cbuffer Tint : register(b1) { float4 tint; };
Texture2D<float4> picture : register(t0);
SamplerState reading : register(s0);

Coloured vs_coloured(float3 position : POSITION, float4 colour : COLOR)
{
    Coloured o;
    o.position = float4(position, 1);
    o.colour = colour;
    return o;
}
float4 ps_coloured(Coloured i) : SV_Target { return i.colour; }

Textured vs_textured(float2 position : POSITION, float2 at : TEXCOORD)
{
    Textured o;
    o.position = float4(position * scale + offset, depth, 1);
    o.at = at;
    return o;
}
float4 ps_textured(Textured i) : SV_Target { return picture.Sample(reading, i.at) * tint; }

// A square from the vertex number alone, moved by the instance number.
Coloured vs_numbered(uint vertex : SV_VertexID, uint instance : SV_InstanceID)
{
    Coloured o;
    float2 corner = float2(vertex & 1, vertex >> 1);
    o.position = float4(-1 + corner.x * 0.5 + instance, 1 - corner.y * 0.5, 0.5, 1);
    o.colour = instance ? float4(0, 0, 1, 1) : float4(1, 1, 0, 1);
    return o;
}

struct Pair { uint a, b; };
StructuredBuffer<Pair> pairs : register(t0);
Buffer<float> typed_in : register(t1);
RWStructuredBuffer<uint> sums : register(u0);
RWByteAddressBuffer raw : register(u1);
RWTexture2D<float4> painted : register(u2);
RWBuffer<uint> typed_out : register(u3);
RWStructuredBuffer<uint> counted : register(u4);
cbuffer Numbers : register(b0) { uint add; uint count; };

[numthreads(4, 1, 1)] void cs_sums(uint3 id : SV_DispatchThreadID)
{
    if (id.x < count) sums[id.x] = pairs[id.x].a * pairs[id.x].b + add;
}
[numthreads(8, 8, 1)] void cs_all(uint3 id : SV_DispatchThreadID)
{
    painted[id.xy] = float4(id.x / 8.0, id.y / 8.0, 1, 1);
    if (id.y) return;
    raw.InterlockedAdd(0, id.x);
    typed_out[id.x] = uint(typed_in[id.x] * 2);
    if (id.x < 5) counted[counted.IncrementCounter()] = 7;
}
