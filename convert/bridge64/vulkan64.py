"""Writes vulkan64.inc: every Vulkan call that MoltenVK has, with only what its arguments weigh.

    python3 convert/bridge64/vulkan64.py <Khronos' vulkan_core.h> <libMoltenVK.dylib> > convert/bridge64/vulkan64.inc

The structures are laid out alike on Windows and the Mac, so a call only has to be told numbers from addresses: the bridge is
built without Khronos' headers, which are fetched and not part of the kit.
"""
import re
import subprocess
import sys

# These have a function of their own in bridge64_vulkan.cpp.
OWN = {'vkGetInstanceProcAddr', 'vkGetDeviceProcAddr', 'vkWaitForFences', 'vkWaitSemaphores', 'vkWaitSemaphoresKHR', 'vkCreateInstance',
       'vkCreateDebugUtilsMessengerEXT', 'vkCreateDebugReportCallbackEXT', 'vkQueuePresentKHR'}
PLAIN = {'void': 'void', 'VkResult': 'int32_t', 'VkBool32': 'uint32_t', 'uint16_t': 'uint16_t', 'uint32_t': 'uint32_t', 'int32_t': 'int32_t', 'int': 'int32_t', 'float': 'float',
         'double': 'double', 'uint64_t': 'uint64_t', 'int64_t': 'int64_t', 'size_t': 'uint64_t', 'VkDeviceSize': 'uint64_t', 'VkDeviceAddress': 'uint64_t',
         'VkFlags': 'uint32_t', 'VkFlags64': 'uint64_t', 'VkSampleMask': 'uint32_t'}

# From vulkan_win32.h: kit/src/vulkan answers them.
WINDOWS = {'vkCreateWin32SurfaceKHR': ['int32_t', 'Handle', 'Address', 'Allocator', 'Address'],
           'vkGetPhysicalDeviceWin32PresentationSupportKHR': ['uint32_t', 'Handle', 'uint32_t']}


def main():
    header, library = sys.argv[1:]
    text = open(header, encoding='utf-8').read()
    there = set(re.findall(r'\bT _(vk\w+)', subprocess.run(['nm', '-gU', library], capture_output=True, text=True, check=True).stdout))
    kinds = dict(PLAIN)
    kinds.update({name: 'int32_t' for name in re.findall(r'^typedef enum (\w+) \{', text, re.M)})
    others = re.findall(r'^typedef (\w+) (\w+);', text, re.M) # flags, and the newer names of old kinds, in any order
    for _ in range(3):
        kinds.update({new: kinds[old] for old, new in others if old in kinds})
    kinds.update({name: 'Handle' for name in re.findall(r'^VK_DEFINE(?:_NON_DISPATCHABLE)?_HANDLE\((\w+)\)', text, re.M)})

    def kind(of, name, where):
        if 'VkAllocationCallbacks' in of:
            return 'Allocator'
        if '*' in of or '[' in name:
            return 'Address'
        of = of.replace('const ', '').strip()
        if of.startswith('PFN_'):
            return 'Address'
        if of not in kinds:
            raise SystemExit(f'{where}: what is {of}?')
        return kinds[of]

    calls = dict(WINDOWS)
    for result, name, arguments in re.findall(r'^VKAPI_ATTR ([\w* ]+?) VKAPI_CALL (vk\w+)\(([^;]*?)\);', text, re.M | re.S):
        if name not in there or name in OWN:
            continue
        shape = []
        for argument in arguments.split(','):
            argument = ' '.join(argument.split())
            if argument != 'void':
                of, its_name = re.fullmatch(r'(.*?[\s*])(\w+(?:\[\w+\])?)', argument).groups()
                shape.append(kind(of, its_name, name))
        calls[name] = [kind(result, '', name), *shape]
    print('// Made by vulkan64.py from the names in Khronos\' vulkan_core.h (Apache 2.0 or MIT) and in MoltenVK.')
    for name in sorted(calls):
        print(f'VK({name}, {", ".join(calls[name])})')


main()
