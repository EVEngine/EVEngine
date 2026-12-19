#include "spritestack/SpriteStack.h"

#include "common/Exception.h"
#include "image/ImageData.h"
#include "model3d/ModelData.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <assimp/color4.h>
#include <assimp/mesh.h>

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace eve::spritestack {

std::vector<image::ImageData *> sliceModelToLayers(model3d::ModelData *model, const SliceOptions &opt) {
    if (!model) throw eve::Exception("SpriteStack.sliceModel: null model");
    std::vector<float>    pos, rgb;
    std::vector<uint32_t> idx;
    constexpr auto        maxCount  = static_cast<std::size_t>(std::numeric_limits<int>::max());
    bool                  hasColors = false;
    const int meshCount = model->getMeshCount();
    for (int m = 0; m < meshCount; ++m) {
        const aiMesh *am = model->getMesh(m);
        if (!am) continue;
        const auto vertexCount = pos.size() / 3;
        if (am->mNumVertices > maxCount - vertexCount)
            throw eve::Exception("SpriteStack.sliceModel: too many vertices");
        const uint32_t base = static_cast<uint32_t>(vertexCount);
        if (am->mColors[0] && !hasColors) {
            rgb.resize(pos.size(), 1.f);
            hasColors = true;
        }
        for (unsigned v = 0; v < am->mNumVertices; ++v) {
            const aiVector3D &p = am->mVertices[v];
            pos.insert(pos.end(), {p.x, p.y, p.z});
            if (am->mColors[0]) {
                const aiColor4D &c = am->mColors[0][v];
                rgb.insert(rgb.end(), {c.r, c.g, c.b});
            } else if (hasColors)
                rgb.insert(rgb.end(), {1.f, 1.f, 1.f});
        }
        for (unsigned f = 0; f < am->mNumFaces; ++f) {
            const auto &face = am->mFaces[f];
            if (face.mNumIndices != 3) continue;
            if (face.mIndices[0] >= am->mNumVertices || face.mIndices[1] >= am->mNumVertices ||
                face.mIndices[2] >= am->mNumVertices)
                continue;
            if (idx.size() > maxCount - 3) throw eve::Exception("SpriteStack.sliceModel: too many indices");
            idx.insert(idx.end(),
                       {base + face.mIndices[0], base + face.mIndices[1], base + face.mIndices[2]});
        }
    }
    SliceInput in{};
    in.posXYZ      = pos.data();
    in.rgb = rgb.empty() ? nullptr : rgb.data();
    in.vertexCount = int(pos.size() / 3);
    in.indices = idx.data();
    in.indexCount = int(idx.size());
    return sliceMeshToLayers(in, opt);
}

std::vector<image::ImageData *> SpriteStack::sliceModel(model3d::ModelData *model, int layerCount,
                                                        int imageW, int imageH, const std::string &axis,
                                                        float thickness) {
    SliceOptions options;
    options.layerCount = layerCount;
    options.imageW = imageW;
    options.imageH = imageH;
    options.axis = axis;
    options.thickness = thickness;
    return sliceModelToLayers(model, options);
}

void exposeSpriteStackModelBindings(ssq::Class &cls) {
    cls.addFunc("sliceModel", &SpriteStack::sliceModel);
}

}  // namespace eve::spritestack
