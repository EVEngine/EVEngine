#pragma once
#include "graphics/IResourceFactory.h"
namespace eve::graphics {
// Test-only forwarding factory: real backend resources with injected publication failures.
class VegetationTestFactory final : public IResourceFactory {
public:
    explicit VegetationTestFactory(IResourceFactory &factory) : inner(factory) {}
    IResourceFactory &inner;
    bool              failUpdate = false, failRelease = false;
    unsigned          arrays = 0, updates = 0;
    uint32_t          lastWidth = 0, lastHeight = 0;
    Result<Texture *> newTextureArrayRgba16f(uint32_t w, uint32_t h, uint32_t layers,
                                             std::span<const uint16_t> p) override {
        ++arrays;
        return inner.newTextureArrayRgba16f(w, h, layers, p);
    }
    Result<void> updateTextureArrayRgba16f(Texture &texture, uint32_t x, uint32_t y, uint32_t w, uint32_t h,
                                           std::span<const uint16_t> p) override {
        ++updates;
        lastWidth  = w;
        lastHeight = h;
        if (failUpdate)
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::Unsupported, "injected unavailable array updater"));
        return inner.updateTextureArrayRgba16f(texture, x, y, w, h, p);
    }
    Texture *newTexture(int width, int height, const uint8_t *rgba, bool repeatU, bool repeatV) override {
        return inner.newTexture(width, height, rgba, repeatU, repeatV);
    }
    Texture *newTexture(int width, int height, const uint8_t *rgba, const TextureCreateInfo &info) override {
        return inner.newTexture(width, height, rgba, info);
    }
    Texture *newCubemap(int faceSize, const uint8_t *rgbaFaces) override {
        return inner.newCubemap(faceSize, rgbaFaces);
    }
    Texture *newCubemap(int faceSize, const uint8_t *rgbaFaces, const TextureCreateInfo &info) override {
        return inner.newCubemap(faceSize, rgbaFaces, info);
    }
    Texture *newTexture(image::ImageData *data) override { return inner.newTexture(data); }
    Texture *newTexture(image::ImageData *data, const TextureCreateInfo &info) override {
        return inner.newTexture(data, info);
    }
    Texture *newTextureFromImageData(image::ImageData *data, bool repeatU, bool repeatV) override {
        return inner.newTextureFromImageData(data, repeatU, repeatV);
    }
    Texture *newTextureFromImageData(image::ImageData *data, const TextureCreateInfo &info) override {
        return inner.newTextureFromImageData(data, info);
    }
    Texture *newTextureWithSampler(image::ImageData *data, bool repeatU, bool repeatV, bool generateMipmaps,
                                   float maxAnisotropy, const std::string &filter, const std::string &mipmap,
                                   float lodBias) override {
        return inner.newTextureWithSampler(data, repeatU, repeatV, generateMipmaps, maxAnisotropy, filter, mipmap,
                                           lodBias);
    }
    void setTextureSampler(Texture *texture, const TextureSampler &sampler) override {
        inner.setTextureSampler(texture, sampler);
    }
    Texture *newTextureFromFile(const std::string &filename) override { return inner.newTextureFromFile(filename); }
    Texture *newTextureFromFileRepeated(const std::string &filename, bool repeatU, bool repeatV) override {
        return inner.newTextureFromFileRepeated(filename, repeatU, repeatV);
    }
    bool  reloadTextureFromFile(const std::string &filename) override { return inner.reloadTextureFromFile(filename); }
    float getMaxAnisotropy() const override { return inner.getMaxAnisotropy(); }
    bool  releaseTexture(Texture *texture) override {
        if (failRelease) return false;
        return inner.releaseTexture(texture);
    }
    Mesh *newMeshFromAssimp(const ::aiMesh &mesh) override { return inner.newMeshFromAssimp(mesh); }
    Mesh *newMeshFromAssimp(const ::aiMesh &mesh, const glm::mat4 &worldTransform) override {
        return inner.newMeshFromAssimp(mesh, worldTransform);
    }
    Mesh *newMeshFromArrays(const float *posXYZ, const float *nrmXYZ, const float *uvST, int vertexCount,
                            const uint32_t *indices, int indexCount) override {
        return inner.newMeshFromArrays(posXYZ, nrmXYZ, uvST, vertexCount, indices, indexCount);
    }
    Mesh *newMeshFromArraysColored(const float *posXYZ, const float *nrmXYZ, const float *uvST, const float *colorRGBA,
                                   int vertexCount, const uint32_t *indices, int indexCount) override {
        return inner.newMeshFromArraysColored(posXYZ, nrmXYZ, uvST, colorRGBA, vertexCount, indices, indexCount);
    }
    bool updateMeshVertices(Mesh *mesh, const float *posXYZ, const float *nrmXYZ, const float *uvST, int vertexCount,
                            const uint32_t *indices, int indexCount) override {
        return inner.updateMeshVertices(mesh, posXYZ, nrmXYZ, uvST, vertexCount, indices, indexCount);
    }
    bool  bakeMeshMorph(Mesh *mesh) override { return inner.bakeMeshMorph(mesh); }
    Mesh *newMeshSphere(int slices, int stacks) override { return inner.newMeshSphere(slices, stacks); }
    Mesh *newMeshCylinder(int slices, int stacks, bool caps) override {
        return inner.newMeshCylinder(slices, stacks, caps);
    }
    Mesh   *newMeshCube(float size) override { return inner.newMeshCube(size); }
    bool    releaseMesh(Mesh *mesh) override { return inner.releaseMesh(mesh); }
    Shader *newShaderFromSpv(const std::vector<uint32_t> &vertSpv, const std::vector<uint32_t> &fragSpv) override {
        return inner.newShaderFromSpv(vertSpv, fragSpv);
    }
    Shader *newShaderFromSpvFile(const std::string &vertPath, const std::string &fragPath) override {
        return inner.newShaderFromSpvFile(vertPath, fragPath);
    }
    Shader *newShader(const std::string &vertGlsl, const std::string &fragGlsl) override {
        return inner.newShader(vertGlsl, fragGlsl);
    }
    Shader *newShaderFromWgsl(const std::string &vertWgsl, const std::string &fragWgsl) override {
        return inner.newShaderFromWgsl(vertWgsl, fragWgsl);
    }
    Shader *newMeshShaderFromSpv(const std::vector<uint32_t> &vertSpv, const std::vector<uint32_t> &fragSpv) override {
        return inner.newMeshShaderFromSpv(vertSpv, fragSpv);
    }
    Shader *newMeshShaderFromWgsl(const std::string &vertWgsl, const std::string &fragWgsl) override {
        return inner.newMeshShaderFromWgsl(vertWgsl, fragWgsl);
    }
    Shader *newMeshShader(const std::string &vertGlsl, const std::string &fragGlsl) override {
        return inner.newMeshShader(vertGlsl, fragGlsl);
    }
    Shader *newHairShaderFromSpv(const std::vector<uint32_t> &vertSpv, const std::vector<uint32_t> &fragSpv) override {
        return inner.newHairShaderFromSpv(vertSpv, fragSpv);
    }
    bool    releaseShader(Shader *shader) override { return inner.releaseShader(shader); }
    Canvas *newCanvas(int width, int height) override { return inner.newCanvas(width, height); }
    Font   *newFont(font::FontData *data, std::string charset) override { return inner.newFont(data, charset); }
};
}  // namespace eve::graphics
