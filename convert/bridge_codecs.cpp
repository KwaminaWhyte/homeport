// The audio codecs of msacm32: kit/src/platform/posix/acm.c. Their structures hold handles and addresses.
#include "bridge.h"

#include <msacm.h>

#include <algorithm>

SAME_LAYOUT(WAVEFORMATEX, 18);
SAME_LAYOUT(WAVEFILTER, 32);

namespace {

enum : uint32_t { HEADER = 84, DETAILS_BEFORE_ICON = 36, DETAILS = 920 };

struct Caller { uint32_t callback, instance; };
BOOL CALLBACK codec_found(HACMDRIVERID id, DWORD_PTR instance, DWORD support)
{
    auto caller = reinterpret_cast<const Caller *>(instance);
    const uint32_t arguments[] = {number_of(id), caller->instance, support};
    return guest_callback(caller->callback, arguments, 3) != 0;
}
void bridge_acmDriverEnum(Cpu *c)
{
    Caller caller = {argument(c, 0), argument(c, 1)};
    finish(c, caller.callback ? acmDriverEnum(codec_found, reinterpret_cast<DWORD_PTR>(&caller), argument(c, 2)) : MMSYSERR_INVALPARAM, 3);
}
void bridge_acmDriverDetailsA(Cpu *c)
{
    const uint32_t at = argument(c, 1), size = at ? std::min(M32(at) + 0, DETAILS + 0) : 0;
    ACMDRIVERDETAILSA details = {};
    details.cbStruct = sizeof details;
    MMRESULT result = size < 4 ? MMSYSERR_INVALPARAM : acmDriverDetailsA(take<HACMDRIVERID>(argument(c, 0)), &details, argument(c, 2));
    if (result == MMSYSERR_NOERROR) {
        uint8_t out[DETAILS] = {};
        details.cbStruct = size;
        std::memcpy(out, &details, DETAILS_BEFORE_ICON);
        std::memcpy(out + DETAILS_BEFORE_ICON + 4, details.szShortName, DETAILS - DETAILS_BEFORE_ICON - 4);
        std::memcpy(&M8(at), out, size);
    }
    finish(c, result, 3);
}

// Everything is done before the call returns, so a header needs no copy that lasts.
template <MMRESULT (WINAPI *Call)(HACMSTREAM, LPACMSTREAMHEADER, DWORD)> void with_header(Cpu *c)
{
    const uint32_t at = argument(c, 1);
    if (!at || M32(at) < HEADER) return finish(c, MMSYSERR_INVALPARAM, 3);
    ACMSTREAMHEADER header = {};
    header.cbStruct = sizeof header, header.fdwStatus = M32(at + 4);
    header.pbSrc = pointer<BYTE>(M32(at + 12)), header.cbSrcLength = M32(at + 16), header.cbSrcLengthUsed = M32(at + 20);
    header.pbDst = pointer<BYTE>(M32(at + 28)), header.cbDstLength = M32(at + 32), header.cbDstLengthUsed = M32(at + 36);
    MMRESULT result = Call(take<HACMSTREAM>(argument(c, 0)), &header, argument(c, 2));
    M32(at + 4) = header.fdwStatus, M32(at + 20) = header.cbSrcLengthUsed, M32(at + 36) = header.cbDstLengthUsed;
    finish(c, result, 3);
}

} // namespace

BRIDGE_TABLE(guest_bridge_codecs) {
    BUFFERS(acmMetrics, 4), OWN(acmDriverEnum), OWN(acmDriverDetailsA), CALL(acmDriverOpen), CALL(acmDriverClose), CALL(acmFormatSuggest), CALL(acmStreamOpen),
    CALL(acmStreamClose), CALL(acmStreamReset), CALL(acmStreamSize), {"acmStreamPrepareHeader", with_header<acmStreamPrepareHeader>},
    {"acmStreamUnprepareHeader", with_header<acmStreamUnprepareHeader>}, {"acmStreamConvert", with_header<acmStreamConvert>},
    {nullptr, nullptr}};
