#pragma once

#include "medialoader/model/ModelLoader.h"
#include "model3d/Model3D.h"

#include <string>

namespace eve::model3d {

namespace detail {
/** @brief Shared decode flags for file, memory and asynchronous loads. */
inline medialoader::LoadOptions toMedialoader(const ModelLoadOptions &opt) {
    medialoader::LoadOptions m;
    m.triangulate = opt.triangulate;
    // One index cannot hold two normals across a crease. Keep the face
    // corners separate until smoothing has classified the edges.
    m.generateNormalsIfMissing = !opt.autoSmooth && opt.generateNormalsIfMissing;
    m.joinIdenticalVertices    = !opt.autoSmooth && opt.joinIdenticalVertices;
    m.flipUVs                  = opt.flipUVs;
    m.improveCacheLocality     = opt.improveCacheLocality;
    return m;
}
}  // namespace detail

/**
 * @brief Build a deterministic ResourceManager cache key for `path` + `options`.
 * @param path VFS path of the model file.
 * @param options Decode options; each flag becomes a `?param=0|1` entry.
 * @return The cache key, e.g. "sofa.obj?triangulate=1&normals=1&...".
 */
EVENGINE_API_WORLD std::string modelCacheKey(const std::string &path, const ModelLoadOptions &options);

/**
 * @brief Parse the options back out of a model cache key (inverse of modelCacheKey).
 * @param key A key produced by modelCacheKey.
 * @return The decoded options (defaults for missing parameters).
 */
EVENGINE_API_WORLD ModelLoadOptions modelOptionsFromKey(const std::string &key);

}  // namespace eve::model3d
