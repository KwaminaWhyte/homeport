/* Hierarchies of frames in the program's memory, as the program made them: each frame may have more behind what D3DX knows. A 32-bit program's
 * have pointers of 32 bits, so nothing here looks at them as the structures of the kit's own headers. */
#ifndef KIT_D3DX_FRAMES_H
#define KIT_D3DX_FRAMES_H

#include "memory.h"
#include "../d3d9/d3dx_math.h"

namespace kit_frames {

inline size_t width() { return kit_d3dx_memory.address ? 4 : sizeof(void *); }
inline void *pointer_at(const void *place)
{
    if (!kit_d3dx_memory.address) return *static_cast<void *const *>(place);
    const unsigned address = *static_cast<const unsigned *>(place);
    return address ? kit_d3dx_memory.place(address) : nullptr;
}
inline void point(void *place, const void *to)
{
    if (!kit_d3dx_memory.address) *static_cast<const void **>(place) = to;
    else *static_cast<unsigned *>(place) = to ? kit_d3dx_memory.address(to) : 0;
}
template <class I> I *object_at(const void *place)
{
    if (!kit_d3dx_memory.address) return *static_cast<I *const *>(place);
    return static_cast<I *>(kit_d3dx_memory.object(*static_cast<const unsigned *>(place)));
}

class Container {
public:
    explicit Container(const void *at) : at_(static_cast<const BYTE *>(at)) {}
    explicit operator bool() const { return at_; }
    const D3DXMESHCONTAINER *place() const { return reinterpret_cast<const D3DXMESHCONTAINER *>(at_); }
    const char *name() const { return static_cast<const char *>(pointer_at(at_)); }
    ID3DXMesh *mesh() const { return *reinterpret_cast<const DWORD *>(at_ + width()) == D3DXMESHTYPE_MESH ? object_at<ID3DXMesh>(at_ + 2 * width()) : nullptr; }
    const BYTE *materials() const { return static_cast<const BYTE *>(pointer_at(at_ + 3 * width())); }
    const BYTE *effects() const { return static_cast<const BYTE *>(pointer_at(at_ + 4 * width())); }
    DWORD count() const { return *reinterpret_cast<const DWORD *>(at_ + 5 * width()); }
    const DWORD *adjacency() const { return static_cast<const DWORD *>(pointer_at(at_ + 6 * width())); }
    ID3DXSkinInfo *skin() const { return object_at<ID3DXSkinInfo>(at_ + 7 * width()); }
    Container next() const { return Container(pointer_at(at_ + 8 * width())); }
    void set_next(const void *next) { point(const_cast<BYTE *>(at_) + 8 * width(), next); }

private:
    const BYTE *at_;
};

class Frame {
public:
    explicit Frame(const void *at) : at_(static_cast<const BYTE *>(at)) {}
    explicit operator bool() const { return at_; }
    D3DXFRAME *place() const { return reinterpret_cast<D3DXFRAME *>(const_cast<BYTE *>(at_)); }
    const char *name() const { return static_cast<const char *>(pointer_at(at_)); }
    D3DXMATRIX *matrix() const { return reinterpret_cast<D3DXMATRIX *>(const_cast<BYTE *>(at_) + width()); }
    Container container() const { return Container(pointer_at(link(0))); }
    Frame sibling() const { return Frame(pointer_at(link(1))); }
    Frame child() const { return Frame(pointer_at(link(2))); }
    void set_container(const void *to) { point(link(0), to); }
    void set_sibling(const void *to) { point(link(1), to); }
    void set_child(const void *to) { point(link(2), to); }

private:
    BYTE *link(size_t i) const { return const_cast<BYTE *>(at_) + (1 + i) * width() + sizeof(D3DXMATRIX); }
    const BYTE *at_;
};

/* Each frame, the frames beside the root too. `visit` gets the frame and the matrix from it to where the root is, and says whether to go on. */
template <class Visit> bool each(Frame frame, const D3DXMATRIX &outer, const Visit &visit)
{
    for (; frame; frame = frame.sibling()) {
        D3DXMATRIX whole;
        D3DXMatrixMultiply(&whole, frame.matrix(), &outer);
        if (!visit(frame, whole)) return false;
        if (Frame child = frame.child(); child && !each(child, whole, visit)) return false;
    }
    return true;
}
template <class Visit> bool each(const D3DXFRAME *root, const Visit &visit)
{
    D3DXMATRIX same;
    return each(Frame(root), *D3DXMatrixIdentity(&same), visit);
}

} // namespace kit_frames

#endif
