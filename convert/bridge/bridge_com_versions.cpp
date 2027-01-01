// DirectDraw's objects have an interface of their own for each version, each with its own address, and Direct3D 3 to 7 hang
// theirs on them. Where such interfaces share one count, the last Release through any of them ends them all.
#include "bridge.h"

#include <map>
#include <memory>
#include <set>

using Versions = std::set<IUnknown *>;
static std::map<IUnknown *, std::shared_ptr<Versions>> versions_of;

bool com_has_versions(const char *type) // DirectDraw's, Direct3D's before version 8, a sound with its place, and the parts of WASAPI and Media Foundation
{
    return !strncmp(type, "IDirectDraw", 11) || !strncmp(type, "IDirectSound", 12) || !strncmp(type, "IMM", 3) || !strncmp(type, "IMF", 3) || (!strncmp(type, "IDirect3D", 9) && !strpbrk(type + 9, "89"));
}

static bool share_count(IUnknown *one, IUnknown *other)
{
    ULONG before = other->AddRef();
    one->AddRef();
    ULONG after = other->AddRef();
    other->Release(), one->Release(), other->Release();
    return after != before + 1;
}

void com_same_object(IUnknown *one, IUnknown *other)
{
    if (one == other || !share_count(one, other)) return;
    auto &a = versions_of[one], &b = versions_of[other];
    if (!a) a = std::make_shared<Versions>(Versions{one});
    if (!b) b = std::make_shared<Versions>(Versions{other});
    if (a == b) return;
    auto all = a;
    for (IUnknown *version : *b) all->insert(version);
    for (IUnknown *version : *all) versions_of[version] = all;
}

std::vector<IUnknown *> com_versions(IUnknown *object)
{
    auto found = versions_of.find(object);
    if (found == versions_of.end()) return {object};
    return {found->second->begin(), found->second->end()};
}

void com_ended(IUnknown *object, bool gone)
{
    for (IUnknown *version : com_versions(object)) {
        versions_of.erase(version);
        com_forget(version, gone);
    }
}
