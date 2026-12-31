/* What the parts of D3DX that read and write .x files share. */
#ifndef KIT_D3DX_X_DATA_H
#define KIT_D3DX_X_DATA_H

#include "../d3dxof/x_file.h"
#include "mesh.h"

#include <memory>
#include <string>

namespace kit_x {

const xfile::Templates &known_templates(); /* those of meshes, materials, frames, skins and animations */
HRESULT code(xfile::Problem problem); /* a D3DXFERR */

/* The file's objects, whose data lies where the program can look at it. */
struct Source {
    explicit Source(const xfile::Templates &templates);
    xfile::File file;
};
HRESULT open(const xfile::Templates &templates, std::vector<uint8_t> bytes, std::shared_ptr<Source> &out);
HRESULT read_file(const char *name, std::vector<uint8_t> &out);
HRESULT read_file(const WCHAR *name, std::vector<uint8_t> &out);
HRESULT write_file(HANDLE file, const std::vector<uint8_t> &bytes); /* and closes it */

/* The kit's own object behind an ID3DXFileData, which stays as long as that one does. */
struct Place { std::shared_ptr<Source> source; const xfile::Object *object; };
bool place_of(ID3DXFileData *data, Place &out);
ID3DXFileData *data_of(const std::shared_ptr<Source> &source, const xfile::Object *object);

const xfile::Object *target(xfile::File &file, const xfile::Child &child); /* the object there or the one that it names; null when there is none */

bool is(const xfile::Object &object, const char *type); /* by the number of the known template of that name, or by the name */

/* Goes through an object's data. After its end it gives zeros and `good` is false. */
class Data {
public:
    explicit Data(const xfile::Object &object) : object_(object) {}
    template <class T> T next()
    {
        T value = {};
        if (good && object_.size - at_ >= sizeof value) memcpy(&value, object_.data + at_, sizeof value), at_ += sizeof value;
        else good = false;
        return value;
    }
    bool has(uint64_t count, size_t size) { return good = good && count * size <= object_.size - at_; } /* before memory for so many is taken */
    std::string text();
    bool good = true;

private:
    const xfile::Object &object_;
    uint32_t at_ = 0;
};

struct Material { D3DMATERIAL9 colours = {}; std::string texture; };
struct Default { std::string name; DWORD type = 0; std::vector<BYTE> value; };
struct Effect { std::string file; std::vector<Default> defaults; };
struct Bone { std::string name; std::vector<DWORD> vertices; std::vector<float> weights; D3DXMATRIX offset; };
struct Mesh {
    kit_mesh::Data data;
    std::vector<DWORD> same; /* for each vertex the first one that is the same corner of the model */
    std::vector<Material> materials;
    std::vector<Effect> effects; /* as many */
    std::vector<Bone> bones;
    bool skinned = false;
};
HRESULT mesh_from(xfile::File &file, const xfile::Object &object, Mesh &out);
HRESULT give(const Mesh &from, DWORD options, IDirect3DDevice9 *device, ID3DXBuffer **adjacency, ID3DXBuffer **materials, ID3DXBuffer **effects, DWORD *count, ID3DXSkinInfo **skin, ID3DXMesh **mesh);
HRESULT pack(const std::vector<Material> &materials, ID3DXBuffer **out);
HRESULT pack(const std::vector<Effect> &effects, ID3DXBuffer **out);

/* Objects to be written. */
std::shared_ptr<xfile::Object> make(const char *type, const std::string &name = {});
HRESULT object_of(ID3DXBaseMesh *mesh, const DWORD *numbers, const DWORD *adjacency, const D3DXMATERIAL *materials, const D3DXEFFECTINSTANCE *effects, DWORD count, ID3DXSkinInfo *skin,
                  const std::string &name, std::shared_ptr<xfile::Object> &out);
HRESULT file_of(const std::vector<std::shared_ptr<xfile::Object>> &objects, DWORD format, std::vector<uint8_t> &out); /* with the templates that they need */

/* ID3DXFile's objects for what the kit puts into a file and the program adds to. */
ID3DXFile *file_api(); /* one that knows the known templates */
ID3DXFileSaveData *save_data(ID3DXFileSaveObject *file, const std::shared_ptr<xfile::Object> &object); /* for one that is, or will be, in it */
void put_on_top(ID3DXFileSaveObject *file, const std::shared_ptr<xfile::Object> &object);

} // namespace kit_x

#endif
