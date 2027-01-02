#include "procgen/house/HouseComponentLibrary.h"
#include "procgen/house/HouseLayout.h"

#include "common/SquirrelBinding.h"
#include "data/ByteData.h"
#include "graphics/Graphics.h"
#include "graphics/RenderSystem3D.h"
#include "graphics/Texture.h"
#include "image/Image.h"
#include "image/ImageData.h"
#include "model3d/Model3D.h"
#include "model3d/ModelData.h"

#include <assimp/material.h>
#include <assimp/matrix4x4.h>
#include <assimp/scene.h>
#include <assimp/texture.h>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <glm/mat4x4.hpp>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace eve::housegen {
namespace {

/** Assimp row-major → glm column-major for IResourceFactory::newMeshFromAssimp. */
glm::mat4 aiToGlm(const aiMatrix4x4& m) {
    return glm::mat4(m.a1, m.b1, m.c1, m.d1, m.a2, m.b2, m.c2, m.d2, m.a3, m.b3, m.c3, m.d3, m.a4, m.b4, m.c4, m.d4);
}

graphics::Texture* textureFromEmbedded(graphics::Graphics* gfx, const aiTexture* source) {
    if (!source || !source->pcData) return nullptr;
    if (source->mHeight == 0) {
        data::ByteData                    bytes(source->pcData, static_cast<size_t>(source->mWidth));
        std::unique_ptr<image::ImageData> decoded(image::Image::create()->newImageData(&bytes));
        return gfx->newTexture(decoded.get(), graphics::TextureCreateInfo::withMipmaps(true));
    }
    std::vector<uint8_t> rgba(size_t(source->mWidth) * size_t(source->mHeight) * 4);
    for (size_t pixel = 0; pixel < size_t(source->mWidth) * size_t(source->mHeight); ++pixel) {
        rgba[pixel * 4 + 0] = source->pcData[pixel].r;
        rgba[pixel * 4 + 1] = source->pcData[pixel].g;
        rgba[pixel * 4 + 2] = source->pcData[pixel].b;
        rgba[pixel * 4 + 3] = source->pcData[pixel].a;
    }
    return gfx->newTexture(int(source->mWidth), int(source->mHeight), rgba.data(),
                           graphics::TextureCreateInfo::withMipmaps(true));
}

graphics::Texture* textureFromFile(graphics::Graphics* gfx, const std::string& modelPath,
                                   const std::string& texturePath) {
    if (texturePath.empty()) return nullptr;
    std::filesystem::path resolved(texturePath);
    if (resolved.is_relative()) resolved = std::filesystem::path(modelPath).parent_path() / resolved;
    try {
        if (std::filesystem::is_regular_file(resolved)) {
            std::ifstream         input(resolved, std::ios::binary | std::ios::ate);
            const std::streamsize size = input.tellg();
            if (size <= 0) return nullptr;
            input.seekg(0, std::ios::beg);
            std::vector<uint8_t> bytes(static_cast<size_t>(size));
            if (!input.read(reinterpret_cast<char*>(bytes.data()), size)) return nullptr;
            data::ByteData                    source(bytes.data(), bytes.size());
            std::unique_ptr<image::ImageData> decoded(image::Image::create()->newImageData(&source));
            return gfx->newTexture(decoded.get(), graphics::TextureCreateInfo::withMipmaps(true));
        }
        return gfx->newTextureFromFile(resolved.lexically_normal().string());
    } catch (...) {
        return nullptr;
    }
}

graphics::Texture* assimpTexture(graphics::Graphics* gfx, const aiScene* scene, const aiMaterial* material,
                                 const std::string& modelPath, aiTextureType primary, aiTextureType fallback) {
    if (!scene || !material) return nullptr;
    aiString texturePath;
    if (material->GetTexture(primary, 0, &texturePath) != AI_SUCCESS &&
        material->GetTexture(fallback, 0, &texturePath) != AI_SUCCESS)
        return nullptr;
    const std::string path = texturePath.C_Str();
    if (path.empty()) return nullptr;
    if (path.front() == '*') {
        const int index = std::atoi(path.c_str() + 1);
        if (index < 0 || static_cast<unsigned>(index) >= scene->mNumTextures) return nullptr;
        try {
            return textureFromEmbedded(gfx, scene->mTextures[index]);
        } catch (...) {
            return nullptr;
        }
    }
    return textureFromFile(gfx, modelPath, path);
}

/**
 * @brief One layout model: either a detached decode or a pinned cache entry.
 * @ownership `owned` is the only owner when the model was decoded here; `pinned`
 *            keeps a cache-owned model alive while this layout references it.
 * @lifetime The handle must not outlive the resource cache that produced `pinned`.
 */
struct ModelHandle {
    eve::script::Owned<model3d::ModelData> owned;
    eve::ResourcePin                       pinned;

    /** @brief Borrows the held model, or null when nothing was loaded. */
    [[nodiscard]] model3d::ModelData* get() const noexcept {
        // The cache registry stores Resource, so a pinned entry needs the same explicit
        // downcast the cache's own loaders use.
        return owned ? owned.get() : static_cast<model3d::ModelData*>(pinned.get());
    }
};

ModelHandle loadModel(model3d::Model3D* models, const std::string& path) {
    if (!std::filesystem::is_regular_file(std::filesystem::path(path))) {
        // The module hands back the cache-owned resource, so pin it: this layout keeps
        // using the model after the cache entry may have been unloaded.
        model3d::ModelData* cached = models->newModelDataFromFile(path);
        if (cached == nullptr) return {};
        auto pinned = eve::ResourceManager::getInstance().pin(cached);
        if (!pinned.ok()) return {};
        ModelHandle handle;
        handle.pinned = std::move(pinned).takeValue();
        return handle;
    }
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) throw std::runtime_error("cannot open model: " + path);
    const std::streamsize size = input.tellg();
    if (size <= 0) throw std::runtime_error("model is empty: " + path);
    input.seekg(0, std::ios::beg);
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (!input.read(reinterpret_cast<char*>(bytes.data()), size))
        throw std::runtime_error("cannot read model: " + path);
    data::ByteData source(bytes.data(), bytes.size());
    ModelHandle    handle;
    handle.owned.reset(models->newModelData(&source, std::filesystem::path(path).extension().string()));
    return handle;
}
}  // namespace

eve::Result<std::vector<ecs::EntityHandle>> HouseLayout::instantiate(graphics::Graphics& gfx, model3d::Model3D& models,
                                                                     const HouseComponentLibrary& library) const {
    const auto valid = validate(library);
    if (!valid.ok()) return eve::Result<std::vector<ecs::EntityHandle>>::failure(valid.status());
    std::vector<ecs::EntityHandle> entities;
    const auto                     destroyCreated = [&entities]() noexcept {
        for (const auto& handle : entities) {
            if (auto* entity = ecs::try_get(handle)) ecs::DestroyEntity(entity);
        }
        entities.clear();
    };
    std::unordered_map<std::string, ModelHandle> data;
    struct CachedPart {
        graphics::Mesh*    mesh          = nullptr;
        graphics::Texture* texture       = nullptr;
        graphics::Texture* normalTexture = nullptr;
        graphics::Texture* heightTexture = nullptr;
        float              r = 1.f, g = 1.f, b = 1.f, a = 1.f;
        float              metallic = 0.f, roughness = 0.72f;
        float              parallaxScale = 0.f, parallaxMinLayers = 8.f, parallaxMaxLayers = 32.f;
        float              cellBombScale = 4.f, cellBombStrength = 0.f, cellBombRotation = 1.f;
    };
    std::unordered_map<std::string, std::vector<CachedPart>> parts;
    try {
        for (const auto& i : instances) {
            const auto component = library.find(i.componentId);
            if (!component) {
                destroyCreated();
                return eve::Result<std::vector<ecs::EntityHandle>>::failure(
                    eve::Diagnostic::error(eve::DiagnosticCode::NotFound, "unknown component: " + i.componentId,
                                           "componentId", {}, "housegen.layout"));
            }
            const HouseComponent& c = component->get();
            // Loads once per path: the handle either owns the decode or pins the cache entry.
            auto modelIt = data.find(c.modelPath);
            if (modelIt == data.end()) modelIt = data.emplace(c.modelPath, loadModel(&models, c.modelPath)).first;
            model3d::ModelData* model = modelIt->second.get();
            // Material overrides belong to a component, so two components may safely reuse the
            // same GLB with different architectural finishes.
            auto& cached = parts[c.id];
            if (cached.empty()) {
                const aiScene* scene = model->getScene();
                if (!scene || !scene->mRootNode) throw std::runtime_error("model has no scene root: " + c.modelPath);
                std::function<void(const aiNode*, const aiMatrix4x4&)> walk = [&](const aiNode*      node,
                                                                                  const aiMatrix4x4& parent) {
                    const aiMatrix4x4 world = parent * node->mTransformation;
                    for (unsigned ni = 0; ni < node->mNumMeshes; ++ni) {
                        const unsigned mi = node->mMeshes[ni];
                        if (mi >= scene->mNumMeshes || !scene->mMeshes[mi]) continue;
                        const aiMesh* source = scene->mMeshes[mi];
                        CachedPart    part;
                        part.mesh = gfx.newMeshFromAssimp(*source, aiToGlm(world));
                        if (scene->mMaterials && source->mMaterialIndex < scene->mNumMaterials) {
                            const aiMaterial* material = scene->mMaterials[source->mMaterialIndex];
                            aiColor4D         color(1.f, 1.f, 1.f, 1.f);
                            material->Get(AI_MATKEY_COLOR_DIFFUSE, color);
                            material->Get(AI_MATKEY_BASE_COLOR, color);
                            part.r = color.r;
                            part.g = color.g;
                            part.b = color.b;
                            part.a = color.a;
                            material->Get(AI_MATKEY_METALLIC_FACTOR, part.metallic);
                            material->Get(AI_MATKEY_ROUGHNESS_FACTOR, part.roughness);
                            part.texture = assimpTexture(&gfx, scene, material, c.modelPath, aiTextureType_BASE_COLOR,
                                                         aiTextureType_DIFFUSE);
                            part.normalTexture = assimpTexture(&gfx, scene, material, c.modelPath,
                                                               aiTextureType_NORMALS, aiTextureType_NORMAL_CAMERA);
                            part.heightTexture = assimpTexture(&gfx, scene, material, c.modelPath, aiTextureType_HEIGHT,
                                                               aiTextureType_DISPLACEMENT);
                        }
                        if (c.material.hasBaseColor) {
                            part.r = c.material.baseColorR;
                            part.g = c.material.baseColorG;
                            part.b = c.material.baseColorB;
                            part.a = c.material.baseColorA;
                        }
                        if (!c.material.baseColorTexture.empty())
                            part.texture = textureFromFile(&gfx, c.modelPath, c.material.baseColorTexture);
                        if (!c.material.normalTexture.empty())
                            part.normalTexture = textureFromFile(&gfx, c.modelPath, c.material.normalTexture);
                        if (!c.material.heightTexture.empty())
                            part.heightTexture = textureFromFile(&gfx, c.modelPath, c.material.heightTexture);
                        if (c.material.hasMetallic) part.metallic = c.material.metallic;
                        if (c.material.hasRoughness) part.roughness = c.material.roughness;
                        part.parallaxScale     = c.material.parallaxScale;
                        part.parallaxMinLayers = c.material.parallaxMinLayers;
                        part.parallaxMaxLayers = c.material.parallaxMaxLayers;
                        part.cellBombScale     = c.material.cellBombScale;
                        part.cellBombStrength  = c.material.cellBombStrength;
                        part.cellBombRotation  = c.material.cellBombRotation;
                        cached.push_back(part);
                    }
                    for (unsigned child = 0; child < node->mNumChildren; ++child) walk(node->mChildren[child], world);
                };
                walk(scene->mRootNode, aiMatrix4x4());
            }
            for (const auto& part : cached) {
                auto* e = graphics::Renderable3D::create();
                if (!e) {
                    destroyCreated();
                    return eve::Result<std::vector<ecs::EntityHandle>>::failure(
                        eve::Diagnostic::error(eve::DiagnosticCode::Failed, "failed to create Renderable3D entity", {},
                                               {}, "housegen.layout"));
                }
                e->setMesh(part.mesh);
                e->setPosition(i.x * moduleSize, i.z * floorHeight, i.y * moduleSize);
                e->setYaw(float(i.rotationDeg) * 3.14159265358979323846f / 180.f);
                e->setTint(part.r, part.g, part.b, part.a);
                if (part.texture) e->setTexture(part.texture);
                if (part.normalTexture) e->setNormalTexture(part.normalTexture);
                if (part.heightTexture) e->setHeightTexture(part.heightTexture);
                e->setMetallic(part.metallic);
                e->setRoughness(part.roughness);
                e->setTexCellBomb(part.cellBombScale, part.cellBombStrength, part.cellBombRotation);
                if (part.heightTexture && part.parallaxScale > 0.f)
                    e->setParallax(part.parallaxScale, part.parallaxMinLayers, part.parallaxMaxLayers);
                entities.push_back(ecs::handle_of(e));
            }
        }
    } catch (const std::exception& e) {
        destroyCreated();
        return eve::Result<std::vector<ecs::EntityHandle>>::failure(
            eve::Diagnostic::error(eve::DiagnosticCode::Failed, e.what(), {}, {}, "housegen.layout"));
    } catch (...) {
        destroyCreated();
        return eve::Result<std::vector<ecs::EntityHandle>>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Failed, "house layout instantiation failed", {}, {}, "housegen.layout"));
    }
    return eve::Result<std::vector<ecs::EntityHandle>>::success(std::move(entities),
                                                                eve::Status::success(eve::StatusCode::Applied));
}

}  // namespace eve::housegen
