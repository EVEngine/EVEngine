#include "physics/rope/Rope3D.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace eve::physics {
eve::Result<std::vector<std::uint32_t>> Rope3D::captureSegmentIndices() const {
    std::vector<std::uint32_t> indices;
    indices.reserve(elements_.size() * 2);
    for (const auto& element : elements_) {
        if (!element.active) continue;
        indices.push_back(static_cast<std::uint32_t>(element.a));
        indices.push_back(static_cast<std::uint32_t>(element.b));
    }
    return eve::Result<std::vector<std::uint32_t>>::success(std::move(indices));
}

eve::Result<RopeTopologyChange> Rope3D::changeLength(float requested, float spacing, bool fromEnd) {
    if (!std::isfinite(requested) || requested <= 0.f || !std::isfinite(spacing) || spacing <= 0.f)
        return eve::Result<RopeTopologyChange>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::InvalidArgument, "Length and particle spacing must be finite and positive",
            "physics.rope3d.changeLength"));
    if (std::any_of(elements_.begin(), elements_.end(), [](const Element& element) { return !element.active; }))
        return eve::Result<RopeTopologyChange>::failure(eve::Diagnostic::error(
            eve::DiagnosticCode::Conflict, "A torn rope must be repaired before cursor topology changes",
            "physics.rope3d.changeLength"));
    const float original = getRestLength();
    if (std::abs(requested - original) <= 1e-6f)
        return eve::Result<RopeTopologyChange>::success(RopeTopologyChange::Unchanged);

    if (requested > original) {
        const double remaining  = static_cast<double>(requested) - original;
        const double additional = std::ceil((remaining - 1e-6) / spacing);
        if (additional > static_cast<double>(kMaximumRopeParticles - particles_.size()))
            return eve::Result<RopeTopologyChange>::failure(
                eve::Diagnostic::error(eve::DiagnosticCode::PreconditionViolation, "Rope particle limit reached",
                                       "physics.rope3d.changeLength"));
        const auto   count = static_cast<std::size_t>(additional);
        const auto   first = fromEnd ? particles_.back().position : particles_.front().position;
        const auto   next  = fromEnd ? particles_[particles_.size() - 2].position : particles_[1].position;
        double       x = double(first.x) - next.x, y = double(first.y) - next.y, z = double(first.z) - next.z;
        const double length = std::hypot(x, y, z);
        if (length > 1e-6) {
            x /= length;
            y /= length;
            z /= length;
        } else {
            x = 1.;
            y = z = 0.;
        }

        std::vector<Particle> addedParticles(count);
        std::vector<Element>  addedElements(count);
        const auto            oldSize         = static_cast<int>(particles_.size());
        constexpr double      coordinateLimit = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < count; ++i) {
            const double traversed = static_cast<double>(i) * spacing;
            const double distance  = std::min(remaining, traversed + spacing);
            const double px = first.x + x * distance, py = first.y + y * distance, pz = first.z + z * distance;
            if (!(std::abs(px) <= coordinateLimit && std::abs(py) <= coordinateLimit &&
                  std::abs(pz) <= coordinateLimit))
                return eve::Result<RopeTopologyChange>::failure(eve::Diagnostic::error(
                    eve::DiagnosticCode::InvalidArgument, "Rope extension is outside the solver coordinate range",
                    "physics.rope3d.changeLength"));
            const auto index    = fromEnd ? i : count - i - 1;
            auto&      particle = addedParticles[index];
            particle.position   = particle.previous =
                Vec3{static_cast<float>(px), static_cast<float>(py), static_cast<float>(pz)};
            auto& element      = addedElements[index];
            element.a          = static_cast<int>(index) + (fromEnd ? oldSize - 1 : 0);
            element.b          = element.a + 1;
            element.restLength = static_cast<float>(distance - traversed);
        }

        particles_.reserve(particles_.size() + count);
        elements_.reserve(elements_.size() + count);
        bendPlasticity_.reserve(bendPlasticity_.size() + count);
        if (!fromEnd) {
            for (auto& element : elements_) {
                element.a += static_cast<int>(count);
                element.b += static_cast<int>(count);
            }
        }
        particles_.insert(fromEnd ? particles_.end() : particles_.begin(), addedParticles.begin(),
                          addedParticles.end());
        elements_.insert(fromEnd ? elements_.end() : elements_.begin(), addedElements.begin(), addedElements.end());
        bendPlasticity_.insert(fromEnd ? bendPlasticity_.end() : bendPlasticity_.begin(), count, 0.f);
    } else {
        double              remaining = static_cast<double>(original) - requested;
        std::size_t         count     = 0;
        std::optional<Vec3> attachment;
        while (count + 1 < elements_.size()) {
            const auto& edge = elements_[fromEnd ? elements_.size() - count - 1 : count];
            if (remaining + 1e-6 < edge.restLength) break;
            remaining -= edge.restLength;
            const auto& particle = particles_[fromEnd ? particles_.size() - count - 1 : count];
            if (!attachment && particle.attached) attachment = particle.attachment;
            ++count;
        }
        const auto offset = static_cast<std::ptrdiff_t>(count);
        if (fromEnd) {
            particles_.resize(particles_.size() - count);
            elements_.resize(elements_.size() - count);
            bendPlasticity_.resize(bendPlasticity_.size() - count);
        } else if (count != 0) {
            particles_.erase(particles_.begin(), particles_.begin() + offset);
            elements_.erase(elements_.begin(), elements_.begin() + offset);
            bendPlasticity_.erase(bendPlasticity_.begin(), bendPlasticity_.begin() + offset);
            for (auto& element : elements_) {
                element.a -= static_cast<int>(count);
                element.b -= static_cast<int>(count);
            }
        }
        if (attachment) {
            auto& endpoint      = fromEnd ? particles_.back() : particles_.front();
            endpoint.attached   = true;
            endpoint.attachment = endpoint.position = endpoint.previous = *attachment;
        }
        auto& edge      = fromEnd ? elements_.back() : elements_.front();
        edge.restLength = static_cast<float>(std::max(1e-6, edge.restLength - remaining));
    }
    ++topologyRevision_;
    return eve::Result<RopeTopologyChange>::success(RopeTopologyChange::Changed);
}

int Rope3D::getLastTornElement(int eventIndex) const {
    return eventIndex >= 0 && eventIndex < getLastTornElementCount()
               ? lastTornElements_[static_cast<std::size_t>(eventIndex)]
               : -1;
}

}  // namespace eve::physics
