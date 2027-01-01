#include "voxel/CubeTypeRegistry.h"

#include "common/Json.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <iterator>
#include <utility>

namespace eve::voxel {

namespace {

using eve::json::Value;

const CubeTypeRegistry &kEmptyRegistry() {
    static const CubeTypeRegistry reg;
    return reg;
}

// 把某体素在面 dir 上应显示的纹理，从“基础类型 faceTex + orientation”旋转出来。
// faceTex_variant[dir] = faceTex_base[rotateFaceY(dir, -orientation)]。
void rotateFaceTex(const uint8_t src[6], int orientation, uint8_t dst[6]) {
    for (int d = 0; d < 6; ++d) {
        const FaceDir srcDir = rotateFaceY(FaceDir(d), (4 - (orientation & 3)) & 3);
        dst[d] = src[int(srcDir)];
    }
}

void readFaceTex(Value o, uint8_t out[6]) {
    std::memset(out, 0, sizeof(uint8_t) * 6);
    const Value arr = o.get("faceTex");
    const size_t n = arr.size() < 6 ? arr.size() : 6;
    for (size_t i = 0; i < n; ++i) out[i] = uint8_t(arr.at(i).asInt(0) & 0xFF);
}

CubeType parseCubeType(Value o) {
    CubeType t;
    if (!o.isObject()) return t;
    t.name = o.getString("name");
    readFaceTex(o, t.faceTex);
    t.directional = o.getBool("directional", false);
    t.composeGroup = o.getString("composeGroup");
    t.connects = o.getBool("connects", false);
    return t;
}

}  // namespace

const CubeTypeRegistry &CubeTypeRegistry::empty() { return kEmptyRegistry(); }

uint8_t CubeTypeRegistry::add(const CubeType &type) {
    if (type.name.empty()) return 0;
    auto it = byName_.find(type.name);
    if (it != byName_.end()) return it->second;

    const int variants = type.directional ? 4 : 1;
    // 上限：id 为 uint8_t，0 保留给空气，最多 255 个类型槽位。
    if (int(types_.size()) + variants > 256) return 0;

    const uint8_t baseId = uint8_t(types_.size());
    std::array<CubeType, 4> staged;
    for (int o = 0; o < variants; ++o) {
        auto &v = staged[static_cast<std::size_t>(o)];
        v       = type;
        v.id = uint8_t(baseId + o);
        if (type.directional && o > 0) {
            rotateFaceTex(type.faceTex, o, v.faceTex);
        }
    }
    const auto needed = types_.size() + static_cast<std::size_t>(variants);
    if (needed > types_.capacity()) types_.reserve(std::max(needed, std::min(types_.capacity() * 2, std::size_t{256})));
    byName_.emplace(staged.front().name, baseId);
    std::move(staged.begin(), staged.begin() + variants, std::back_inserter(types_));
    return baseId;
}

int CubeTypeRegistry::loadFromJson(const std::string &json, std::string *error) {
    std::string err;
    const eve::json::Document doc = eve::json::Document::parse(json, &err);
    if (!doc.valid()) {
        if (error) *error = err.empty() ? "invalid json" : err;
        return 0;
    }

    const Value root = doc.root();
    if (error) error->clear();
    const auto load = [&](Value value) {
        const auto type = parseCubeType(value);
        if (type.name.empty()) return false;
        if (add(type) != 0) return true;
        if (error) *error = "cube type registry has insufficient variant slots";
        return false;
    };
    int n = 0;
    if (root.isArray()) {
        for (size_t i = 0; i < root.size(); ++i) {
            if (load(root.at(i))) ++n;
        }
    } else if (root.isObject()) {
        if (load(root)) ++n;
    }
    return n;
}

const CubeType *CubeTypeRegistry::find(const std::string &name) const {
    auto it = byName_.find(name);
    if (it == byName_.end()) return nullptr;
    return &types_[it->second];
}

const CubeType *CubeTypeRegistry::find(uint8_t id) const {
    if (id == 0 || size_t(id) >= types_.size()) return nullptr;
    return &types_[id];
}

uint8_t CubeTypeRegistry::variantId(const std::string &name, int orientation) const {
    auto it = byName_.find(name);
    if (it == byName_.end()) return 0;
    const CubeType &base = types_[it->second];
    if (!base.directional) return base.id;
    return uint8_t(base.id + (orientation & 3));
}

void CubeTypeRegistry::clear() {
    byName_.clear();
    types_.clear();
    types_.push_back(CubeType{});  // index 0 = 空气占位
}

}  // namespace eve::voxel
