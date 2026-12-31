#include "physics/cloth/LayeredClothGPU.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <utility>
#include "common/Exception.h"
#include "gpgpu/ComputeShader.h"
#include "gpgpu/Gpgpu.h"
#include "gpgpu/GpuBuffer.h"
#include "gpgpu/Sequence.h"
#include "graphics/Graphics.h"
#include "graphics/Mesh.h"
#include "physics/cloth/LayeredClothGpuKernel.inc"
namespace eve::physics {
namespace {
void finite3(float x, float y, float z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        throw Exception("LayeredClothGPU: nonfinite vector");
}
}  // namespace
struct LayeredClothGPU::Impl {
    gpgpu::Gpgpu&                                    compute;
    graphics::Graphics&                              graphics;
    std::array<std::unique_ptr<gpgpu::GpuBuffer>, 8> buffers;
    std::unique_ptr<gpgpu::ComputeShader>            kernel;
    std::unique_ptr<gpgpu::Sequence>                 sequence;
    graphics::Mesh*       mesh = nullptr;  // Borrowed Graphics-owned; released during teardown.
    std::vector<float>    initial, adjacency;
    std::array<float, 32> params{};
    // Translation + yaw, then at most eight pairs of endpoint/radius vectors.
    std::array<float, 84> pose{};
    bool                  poseDirty = false;
    int                   count = 0, triangles = 0, buckets = 1, capacity = 0, substeps = 2, iterations = 8;
    bool                  lastContactOnly = false;
    bool                  contacts = true, self = false, failed = false;
    Impl(gpgpu::Gpgpu& c, graphics::Graphics& g) : compute(c), graphics(g) {}
    void allocate(bool indexed) {
        while (buckets < count * 2) buckets *= 2;
        capacity                       = (count + triangles) * 32;
        const std::array<int, 8> bytes = {count * 16,  count * 16,    count * 16, int(adjacency.size() * sizeof(float)),
                                          buckets * 4, capacity * 32, 32,         count * 2 * 88};
        // Refuse huge per-buffer allocations before touching the device.
        for (int size : bytes)
            if (size > 128 * 1024 * 1024) throw Exception("LayeredClothGPU: mesh exceeds resident budget");
        for (int i = 0; i < 8; ++i)
            buffers[size_t(i)].reset(compute.newBuffer(bytes[size_t(i)], i == 7 ? "storage_vertex" : "storage"));
        if (buffers[7]->residentView().backend != GpuResidentBackend::Vulkan)
            throw Exception("LayeredClothGPU: resident drawing requires Vulkan");
        kernel.reset(compute.newShader(detail::layeredClothKernel(indexed)));
        sequence.reset(compute.newSequence());
    }
    void bind() {
        for (int i = 0; i < 8; ++i) kernel->bindBuffer(i, buffers[static_cast<size_t>(i)].get());
        for (int i = 0; i < 32; ++i) kernel->setFloat(i, params[static_cast<size_t>(i)]);
    }
    void dispatch(int mode, int work, bool swap = false) {
        kernel->setFloat(7, float(mode));
        sequence->recordDispatch(kernel.get(), (work + 63) / 64);
        if (swap) {
            std::swap(buffers[0], buffers[1]);
            kernel->bindBuffer(0, buffers[0].get());
            kernel->bindBuffer(1, buffers[1].get());
        }
    }
    // Packing is also a graphics-queue retirement point. No readback is recorded.
    void packSubmit() {
        bind();
        sequence->begin();
        dispatch(5, count);
        sequence->submit();
    }
    ~Impl() {
        // Teardown synchronization is resource retirement, not a simulation step.
        // Providers/device must still be alive (public lifetime contract).
        try {
            if (kernel && sequence && buffers[7]) packSubmit();
        } catch (...) {
        }
        if (mesh) {
            try {
                if (graphics.releaseMesh(mesh)) delete mesh;
            } catch (...) {
            }
            mesh = nullptr;
        }
        sequence.reset();
        kernel.reset();
    }
};
LayeredClothGPU::LayeredClothGPU(gpgpu::Gpgpu& compute, graphics::Graphics& graphics, int layers, int cols, int rows,
                                 float spacing, float gap, float x, float y, float z) {
    finite3(x, y, z);
    if (layers < 1 || layers > 8 || cols < 2 || rows < 2 || cols > 128 || rows > 128 || !std::isfinite(spacing) ||
        spacing <= 0 || !std::isfinite(gap) || gap <= 0 || !std::isfinite(x + float(cols) * spacing) ||
        !std::isfinite(y + float(layers) * gap) || !std::isfinite(z + float(rows) * spacing))
        throw Exception("LayeredClothGPU: invalid grid or coordinates");
    if (!compute.isAvailable()) throw Exception("LayeredClothGPU: Vulkan compute is unavailable");
    auto p       = std::make_unique<Impl>(compute, graphics);
    p->count     = layers * cols * rows;
    p->triangles = layers * (cols - 1) * (rows - 1) * 2;
    p->initial.resize(size_t(p->count) * 4);
    p->adjacency.assign(size_t(p->count) * 12 * 4, 0.f);
    std::vector<float>    positions(size_t(p->count) * 2 * 3, 0.f);
    std::vector<uint32_t> indices;
    const int             dr[12] = {0, 0, 1, -1, 1, 1, -1, -1, 0, 0, 2, -2};
    const int             dc[12] = {1, -1, 0, 0, 1, -1, 1, -1, 2, -2, 0, 0};
    for (int l = 0; l < layers; ++l)
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c) {
                int    i             = (l * rows + r) * cols + c;
                size_t base          = size_t(i) * 4;
                p->initial[base]     = x + float(c) * spacing;
                p->initial[base + 1] = y + float(l) * gap;
                p->initial[base + 2] = z + float(r) * spacing;
                p->initial[base + 3] = r == 0 ? 0.f : 1.f;
                for (int side = 0; side < 2; ++side)
                    for (int k = 0; k < 3; ++k)
                        positions[size_t(i + side * p->count) * 3 + size_t(k)] = p->initial[base + size_t(k)];
                for (int k = 0; k < 12; ++k) {
                    int    rr = r + dr[k], cc = c + dc[k];
                    size_t edge        = (size_t(i) * 12 + size_t(k)) * 4;
                    p->adjacency[edge] = -1;
                    if (rr < 0 || cc < 0 || rr >= rows || cc >= cols) continue;
                    p->adjacency[edge]     = float((l * rows + rr) * cols + cc);
                    p->adjacency[edge + 1] = spacing * std::sqrt(float(dr[k] * dr[k] + dc[k] * dc[k]));
                    p->adjacency[edge + 2] = k < 8 ? 1e-7f : 1e-4f;
                }
                if (r + 1 < rows && c + 1 < cols)
                    for (const auto& tri :
                         {std::array<int, 3>{i, i + cols, i + 1}, std::array<int, 3>{i + cols, i + cols + 1, i + 1}}) {
                        for (int v : tri) indices.push_back(uint32_t(v));
                        for (auto it = tri.rbegin(); it != tri.rend(); ++it)
                            indices.push_back(uint32_t(*it + p->count));
                    }
            }
    p->allocate(false);
    p->mesh       = graphics.newMeshFromArrays(positions.data(), nullptr, nullptr, p->count * 2, indices.data(),
                                               int(indices.size()));
    p->params[1]  = float(p->count);
    p->params[2]  = float(cols);
    p->params[3]  = float(rows);
    p->params[4]  = float(layers);
    p->params[5]  = spacing;
    p->params[6]  = std::min(gap * 0.8f, spacing * 0.3f);
    p->params[10] = -9.8f;
    p->params[15] = 0.005f;
    p->params[17] = 0.2f;
    p->params[19] = float(p->buckets);
    p->params[20] = float(p->capacity);
    p->params[21] = float(p->triangles);
    p->params[22] = 1;
    p->params[23] = 0.2f;
    p->params[24] = spacing * 2;
    p->params[27] = -3;
    impl_         = std::move(p);
    reset();
}

void LayeredClothGPU::setTriangleMesh(const std::string& data) {
    auto               p = std::make_unique<Impl>(impl_->compute, impl_->graphics);
    std::istringstream in(data);
    in.imbue(std::locale::classic());
    auto require = [](bool ok) {
        if (!ok) throw Exception("LayeredClothGPU: invalid indexed triangle mesh");
    };
    int n = 0, t = 0;
    require(bool(in >> n >> t) && n >= 3 && t > 0 && n <= 131072 && t <= 131072 && n + t <= 131072);
    p->count     = n;
    p->triangles = t;
    // SSBO 3: two vec4 headers per vertex, indexed faces with ownership masks,
    // then variable-size directed XPBD links and incidence lists. Offsets are vec4 units.
    p->adjacency.resize(size_t(2 * n + t) * 4);
    auto& db  = p->adjacency;
    auto& pos = p->initial;
    pos.resize(size_t(n) * 4);
    std::vector<float> render(size_t(n) * 6);
    int                layers = 0;
    for (int i = 0; i < n; i++) {
        int   l;
        float u, v;
        auto* a = pos.data() + 4 * i;
        require(bool(in >> a[0] >> a[1] >> a[2] >> a[3] >> l >> u >> v));
        finite3(a[0], a[1], a[2]);
        finite3(a[3], u, v);
        require(a[3] >= 0 && l >= 0 && l < 8);
        db[8 * i + 2] = float(l);
        db[8 * i + 5] = u;
        db[8 * i + 6] = v;
        layers        = std::max(layers, l + 1);
        for (int k = 0; k < 3; k++) render[3 * i + k] = render[3 * (i + n) + k] = a[k];
    }
    std::vector<std::vector<int>>      incidence(n);
    std::vector<std::map<int, float>>  constraints(n);
    std::map<std::pair<int, int>, int> opposite;
    std::set<std::array<int, 3>>       seen;
    std::vector<uint32_t>              indices;
    auto                               length = [&](int a, int b) {
        return std::hypot(pos[4 * a] - pos[4 * b], pos[4 * a + 1] - pos[4 * b + 1], pos[4 * a + 2] - pos[4 * b + 2]);
    };
    std::map<std::pair<int, int>, int> second;
    float                              maxEdge = 0;
    for (int j = 0; j < t; j++) {
        std::array<int, 3> face{};
        for (auto& i : face) require(bool(in >> i) && i >= 0 && i < n);
        auto key = face;
        std::sort(key.begin(), key.end());
        require(seen.insert(key).second);
        int   base = 4 * (2 * n + j), mask = 0;
        float area2 = 0;
        for (int k = 0; k < 3; k++) {
            int a = face[k], b = face[(k + 1) % 3], d = face[(k + 2) % 3];
            require(db[8 * a + 2] == db[8 * b + 2]);
            float len = length(a, b);
            require(std::isfinite(len) && len > 1e-7f);
            maxEdge = std::max(maxEdge, len);
            int   x = (k + 1) % 3, y = (k + 2) % 3;
            float cross = (pos[4 * b + x] - pos[4 * a + x]) * (pos[4 * d + y] - pos[4 * a + y]) -
                          (pos[4 * b + y] - pos[4 * a + y]) * (pos[4 * d + x] - pos[4 * a + x]);
            area2 += cross * cross;
            incidence[a].push_back(j);
            db[base + k]      = float(a);
            constraints[a][b] = constraints[b][a] = 1e-7f;
            auto [it, first]                      = opposite.emplace(std::minmax(a, b), d);
            if (first)
                mask |= 1 << k;
            else {
                auto [other, fresh] = second.emplace(std::minmax(a, b), d);
                if (!fresh) other->second = -1;  // No unique hinge on nonmanifold edges.
            }
            if (!first && length(it->second, d) > 1e-7f) {
                constraints[it->second].emplace(d, 1e-4f);
                constraints[d].emplace(it->second, 1e-4f);
            }
            indices.push_back(uint32_t(a));
        }
        require(std::isfinite(area2) && area2 > 1e-24f);
        db[base + 3] = float(mask);
        for (auto it = face.rbegin(); it != face.rend(); ++it) indices.push_back(uint32_t(*it + n));
    }
    in >> std::ws;
    std::vector<float> colors;
    if (!in.eof()) {
        std::string tag;
        in >> tag;
        require(tag == "RGB");
        colors.resize(4 * n, 1.f);
        for (int i = 0; i < n; i++)
            for (int k = 0; k < 3; k++) {
                auto& value = colors[4 * i + k];
                require(bool(in >> value) && value >= 0 && value <= 1);
            }
        in >> std::ws;
        require(in.eof());
    }
    for (int i = 0; i < n; i++) {
        require(!incidence[i].empty());
        db[8 * i] = float(db.size() / 4);
        for (auto [j, compliance] : constraints[i]) db.insert(db.end(), {float(j), length(i, j), compliance, 0.f});
        db[8 * i + 1] = float(db.size() / 4);
        db[8 * i + 3] = float(db.size() / 4);
        for (int j : incidence[i]) db.insert(db.end(), {float(j), 0.f, 0.f, 0.f});
        db[8 * i + 4] = float(db.size() / 4);
    }
    // Per hinge: four indices, rest angle and lambda, four disjoint Jacobi outputs.
    std::vector<std::vector<int>> gather(n);
    p->pose[80] = float(db.size() / 4);
    for (const auto& [edge, d] : second) {
        if (d < 0) continue;
        const auto [a, b] = edge;
        const int c       = opposite.at(edge);
        const int base    = int(db.size() / 4);
        int       lane    = 0;
        for (int v : {a, b, c, d}) {
            gather[v].push_back(base + 2 + lane++);
            db.push_back(float(v));
        }
        db.resize(db.size() + 20, 0.f);
        p->pose[81] += 1.f;
    }
    for (int i = 0; i < n; ++i) {
        db[8 * i + 7] = float(db.size() / 4);
        db.insert(db.end(), {float(gather[i].size()), 0.f, 0.f, 0.f});
        for (int k : gather[i]) db.insert(db.end(), {float(k), 0.f, 0.f, 0.f});
    }
    // Immutable rest pose after topology. Its offset is in vec4 units.
    const float restOffset = float(db.size() / 4);
    db.insert(db.end(), pos.begin(), pos.end());
    db.insert(db.end(), colors.begin(), colors.end());
    const auto poseOffset = db.size() / 4;
    db.resize(db.size() + p->pose.size(), 0.f);
    require(maxEdge < 1e12f);
    for (float v : pos) require(std::abs(v) < 1e8f);
    p->allocate(true);
    p->mesh =
        p->graphics.newMeshFromArrays(render.data(), nullptr, nullptr, 2 * n, indices.data(), int(indices.size()));
    p->params          = impl_->params;
    p->lastContactOnly = impl_->lastContactOnly;
    p->contacts        = impl_->contacts;
    p->self            = impl_->self;
    p->iterations      = impl_->iterations;
    p->substeps        = impl_->substeps;
    p->params[1]       = float(n);
    p->params[2] = p->params[3] = 2;
    p->params[4]                = float(layers);
    p->params[19]               = float(p->buckets);
    p->params[20]               = float(p->capacity);
    p->params[21]               = float(t);
    p->params[24]               = maxEdge * 0.40f;
    p->params[28]               = colors.empty() ? -1.f : -2.f;
    p->params[25]               = float(poseOffset);
    p->params[29]               = restOffset;
    impl_.swap(p);
    try {
        reset();
    } catch (...) {
        impl_.swap(p);
        throw;
    }
}
void LayeredClothGPU::setDihedralBending(bool enabled, float compliance) {
    auto& p = *impl_;
    if (p.params[28] >= 0 || !std::isfinite(compliance) || compliance < 0) throw Exception("Invalid dihedral settings");
    p.pose[82]  = compliance;
    p.pose[83]  = enabled ? 1.f : 0.f;
    p.poseDirty = true;
}
void LayeredClothGPU::setFabricResponse(float bend, float drag, float clearance) {
    finite3(bend, drag, clearance);
    auto& p = *impl_;
    if (p.params[28] >= 0 || bend < 0 || drag < 0 || clearance < 0 || clearance > 1)
        throw Exception("Invalid fabric settings");
    const int layers = int(p.params[4]);
    if (clearance > 0) {
        if (p.count % layers != 0) throw Exception("Equal shell sizes required");
        for (int i = 0; i < p.count; ++i)
            if (int(p.adjacency[8 * i + 2]) != i / (p.count / layers)) throw Exception("Expected ordered shell blocks");
    }
    p.pose[76]  = bend;
    p.pose[77]  = drag;
    p.pose[78]  = clearance;
    p.pose[79]  = 1;
    p.poseDirty = true;
}
void LayeredClothGPU::setSkirtGuide(float waist, float length, float opening, float torsion, float slack) {
    finite3(waist, length, opening);
    finite3(torsion, slack, 0);
    auto& p = *impl_;
    if (p.params[28] >= 0 || length < 0 || slack < 0 || std::abs(torsion) > 1.57f || std::abs(opening) > 1.2f)
        throw Exception("Invalid skirt guide");
    p.pose[68]  = waist;
    p.pose[69]  = length;
    p.pose[70]  = opening;
    p.pose[71]  = torsion;
    p.pose[72]  = slack;
    p.poseDirty = true;
}
void LayeredClothGPU::setMeshRoot(float x, float y, float z, float yaw) {
    finite3(x, y, z);
    auto& p = *impl_;
    if (!std::isfinite(yaw) || p.params[28] >= 0) throw Exception("Indexed mesh and finite yaw required");
    p.pose[0]   = x;
    p.pose[1]   = y;
    p.pose[2]   = z;
    p.pose[3]   = yaw;
    p.poseDirty = true;
}
void LayeredClothGPU::clearCapsules() { impl_->params[8] = 0; }
void LayeredClothGPU::addCapsule(float ax, float ay, float az, float bx, float by, float bz, float radius) {
    finite3(ax, ay, az);
    finite3(bx, by, bz);
    auto& p = *impl_;
    if (p.params[28] >= 0 || p.params[8] >= 8 || !std::isfinite(radius) || radius <= 0)
        throw Exception("Invalid indexed cloth capsule or capacity exceeded");
    const std::array<float, 8> capsule{ax, ay, az, radius, bx, by, bz, 0};
    std::copy(capsule.begin(), capsule.end(), p.pose.begin() + 4 + int(p.params[8]) * 8);
    p.params[8] += 1;
    p.poseDirty = true;
}
int LayeredClothGPU::readBodyContacts() {
    auto& p   = *impl_;
    auto  buf = std::unique_ptr<gpgpu::GpuBuffer>(p.compute.newBuffer(4, "staging"));
    p.bind();
    p.sequence->begin();
    p.dispatch(5, p.count);
    p.sequence->recordDownload(p.buffers[6].get(), buf.get(), 4, 20);
    p.sequence->submit();
    unsigned count = 0;
    buf->downloadBytes(&count, 4);
    return int(count);
}
void LayeredClothGPU::setContactLastOnly(bool enabled) { impl_->lastContactOnly = enabled; }
void LayeredClothGPU::setMeshMotion(float radius, float stiffness, float damping) {
    finite3(radius, stiffness, damping);
    if (impl_->params[28] >= 0 || radius < 0 || stiffness < 0 || damping < 0 || damping > 1)
        throw Exception("LayeredClothGPU: invalid mesh motion settings or missing mesh");
    impl_->params[30] = radius;
    impl_->params[31] = stiffness;
    impl_->params[15] = damping;
}
LayeredClothGPU::~LayeredClothGPU() = default;
void LayeredClothGPU::reset() {
    auto& p = *impl_;
    std::fill_n(p.pose.begin(), 76, 0.f);
    p.params[8] = 0;
    p.poseDirty = p.pose[79] > 0 || p.pose[83] > 0;
    p.bind();
    p.sequence->begin();
    for (int i = 0; i < 3; ++i)
        p.sequence->recordUpload(p.buffers[size_t(i)].get(), p.initial.data(), p.initial.size() * 4);
    p.sequence->recordUpload(p.buffers[3].get(), p.adjacency.data(), p.adjacency.size() * 4);
    const std::array<unsigned, 8> zeros{};
    p.sequence->recordUpload(p.buffers[6].get(), zeros.data(), 32);
    p.dispatch(5, p.count);
    p.sequence->submit();
    p.failed = false;
}
Result<void> LayeredClothGPU::update(float dt) {
    auto& p = *impl_;
    if (!std::isfinite(dt) || dt < 0 || dt > 0.05f || (dt > 0 && dt < 1e-6f))
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "dt must be zero or finite in [1e-6,0.05]", "physics.layeredGpu.update"));
    if (p.failed)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "GPU solver requires reset after failure",
                                                       "physics.layeredGpu.update"));
    if (dt == 0) return Result<void>::success();
    try {
        p.params[0]  = dt / float(p.substeps);
        p.params[18] = p.self ? 1.f : 0.f;
        p.bind();
        p.sequence->begin();
        if (p.poseDirty) {
            p.sequence->recordUpload(p.buffers[3].get(), p.pose.data(), sizeof(p.pose), uint64_t(p.params[25]) * 16);
            p.poseDirty = false;
        }
        p.kernel->setFloat(26, 1.f);
        p.dispatch(2, p.buckets);
        p.kernel->setFloat(26, 0.f);
        for (int s = 0; s < p.substeps; ++s) {
            p.dispatch(0, p.count, true);
            for (int it = 0; it < p.iterations; ++it) {
                if (p.pose[83] > 0 && p.pose[81] > 0) {
                    p.kernel->setFloat(26, it == 0 ? 1.f : 0.f);
                    p.dispatch(7, int(p.pose[81]));
                    p.kernel->setFloat(26, 0.f);
                }
                p.dispatch(1, p.count, true);
                if ((p.contacts || p.self) && (!p.lastContactOnly || it + 1 == p.iterations)) {
                    // contact() distinguishes self/inter through this parameter.
                    p.kernel->setFloat(16, p.contacts ? 1.f : 0.f);
                    p.kernel->setFloat(26, 0.f);
                    p.dispatch(2, p.buckets);
                    p.dispatch(3, std::max(p.count, p.triangles));
                    p.dispatch(6, p.count);
                    p.dispatch(4, p.count, true);
                }
            }
        }
        p.dispatch(5, p.count);
        p.sequence->submit();
        return Result<void>::success();
    } catch (const std::exception& e) {
        p.failed = true;
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::Failed, e.what(), "physics.layeredGpu.update"));
    }
}
Result<void> LayeredClothGPU::draw() {
    auto& p = *impl_;
    if (p.failed)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "GPU solver requires reset after failure",
                                                       "physics.layeredGpu.draw"));
    auto view        = p.buffers[7]->residentView();
    view.strideBytes = 88;
    return p.graphics.drawMeshResidentVertices(*p.mesh, view);
}
void LayeredClothGPU::setSolver(int substeps, int iterations) {
    if (substeps < 1 || substeps > 16 || iterations < 1 || iterations > 64)
        throw Exception("LayeredClothGPU: invalid solver budget");
    impl_->substeps   = substeps;
    impl_->iterations = iterations;
}
void LayeredClothGPU::setGravity(float x, float y, float z) {
    finite3(x, y, z);
    impl_->params[9]  = x;
    impl_->params[10] = y;
    impl_->params[11] = z;
}
void LayeredClothGPU::setWind(float x, float y, float z) {
    finite3(x, y, z);
    impl_->params[12] = x;
    impl_->params[13] = y;
    impl_->params[14] = z;
}
void LayeredClothGPU::setInterCollision(bool on) { impl_->contacts = on; }
void LayeredClothGPU::setSelfCollision(bool on) { impl_->self = on; }
void LayeredClothGPU::setContact(float thickness, float friction) {
    if (!std::isfinite(thickness) || thickness <= 0 || !std::isfinite(friction) || friction < 0 || friction > 1)
        throw Exception("LayeredClothGPU: invalid contact material");
    impl_->params[6]  = thickness;
    impl_->params[17] = friction;
}
void LayeredClothGPU::setFloor(float y) {
    if (!std::isfinite(y)) throw Exception("LayeredClothGPU: invalid floor");
    impl_->params[27] = y;
}
void LayeredClothGPU::setParticleInverseMass(int index, float mass) {
    auto& p = *impl_;
    if (index < 0 || index >= p.count || !std::isfinite(mass) || mass < 0)
        throw Exception("LayeredClothGPU: invalid particle mass");
    p.bind();
    p.sequence->begin();
    p.sequence->recordUpload(p.buffers[2].get(), &mass, 4, uint64_t(index) * 16 + 12);
    p.dispatch(5, p.count);
    p.sequence->submit();
}
int                LayeredClothGPU::getParticleCount() const { return impl_->count; }
std::vector<float> LayeredClothGPU::readPositions() {
    auto& p       = *impl_;
    auto  staging = std::unique_ptr<gpgpu::GpuBuffer>(p.compute.newBuffer(p.count * 16, "staging"));
    p.bind();
    p.sequence->begin();
    p.dispatch(5, p.count);
    p.sequence->recordDownload(p.buffers[0].get(), staging.get(), uint64_t(p.count) * 16);
    p.sequence->submit();
    std::vector<float> result(size_t(p.count) * 4);
    staging->downloadBytes(result.data(), result.size() * 4);
    return result;
}
std::array<unsigned, 4> LayeredClothGPU::readDiagnostics() {
    auto& p       = *impl_;
    auto  staging = std::unique_ptr<gpgpu::GpuBuffer>(p.compute.newBuffer(16, "staging"));
    p.bind();
    p.sequence->begin();
    p.dispatch(5, p.count);
    p.sequence->recordDownload(p.buffers[6].get(), staging.get(), 16);
    p.sequence->submit();
    std::array<unsigned, 4> result{};
    staging->downloadBytes(result.data(), 16);
    return result;
}
}  // namespace eve::physics
