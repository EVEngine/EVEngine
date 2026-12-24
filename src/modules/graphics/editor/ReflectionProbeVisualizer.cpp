#include "graphics/editor/ReflectionProbeVisualizer.h"

#include "graphics/ReflectionProbeCapture.h"

#include <array>
#include <sstream>

namespace eve::editor {
namespace {

constexpr std::array<std::array<int, 2>, 12> kEdges{{
    {{0, 1}},
    {{1, 3}},
    {{3, 2}},
    {{2, 0}},
    {{4, 5}},
    {{5, 7}},
    {{7, 6}},
    {{6, 4}},
    {{0, 4}},
    {{1, 5}},
    {{2, 6}},
    {{3, 7}},
}};

}  // namespace

ReflectionProbeVisualizer::ReflectionProbeVisualizer(graphics::ReflectionProbeCapture* probe)
    : probeLifetime_(probe ? probe->lifetimeWitness() : LifetimeWitness{}), probe_(probe) {}

void ReflectionProbeVisualizer::setExtents(float x, float y, float z) {
    auto* probe = liveProbe();
    if (!probe) return;
    probe->configureInfluence(x, y, z, probe->getInfluenceIntensity(), probe->getInfluenceBlendDistance(),
                              probe->getInfluencePriority());
}

float ReflectionProbeVisualizer::coordinate(int corner, int component) const {
    auto* probe = liveProbe();
    if (!probe || corner < 0 || corner >= 8 || component < 0 || component >= 3) return 0.f;
    const float center[3] = {probe->getCenterX(), probe->getCenterY(), probe->getCenterZ()};
    const float extent[3] = {probe->getInfluenceExtentX(), probe->getInfluenceExtentY(), probe->getInfluenceExtentZ()};
    return center[component] + ((corner & (1 << component)) ? extent[component] : -extent[component]);
}

float ReflectionProbeVisualizer::getLineStart(int line, int component) const {
    if (line < 0 || line >= int(kEdges.size())) return 0.f;
    return coordinate(kEdges[static_cast<size_t>(line)][0], component);
}

float ReflectionProbeVisualizer::getLineEnd(int line, int component) const {
    if (line < 0 || line >= int(kEdges.size())) return 0.f;
    return coordinate(kEdges[static_cast<size_t>(line)][1], component);
}

std::array<float, 3> ReflectionProbeVisualizer::statusColor() const {
    const auto* probe = liveProbe();
    if (!probe) return {1.f, 0.15f, 0.15f};
    if (probe->isCapturePending()) return {1.f, 0.55f, 0.1f};
    if (probe->getPublishedRevision() == probe->getRevision()) return {0.2f, 1.f, 0.35f};
    return {0.15f, 0.8f, 1.f};
}

float ReflectionProbeVisualizer::getColorR() const { return statusColor()[0]; }
float ReflectionProbeVisualizer::getColorG() const { return statusColor()[1]; }
float ReflectionProbeVisualizer::getColorB() const { return statusColor()[2]; }

float ReflectionProbeVisualizer::getCenterX() const {
    const auto* probe = liveProbe();
    return probe ? probe->getCenterX() : 0.f;
}
float ReflectionProbeVisualizer::getCenterY() const {
    const auto* probe = liveProbe();
    return probe ? probe->getCenterY() : 0.f;
}
float ReflectionProbeVisualizer::getCenterZ() const {
    const auto* probe = liveProbe();
    return probe ? probe->getCenterZ() : 0.f;
}

std::string ReflectionProbeVisualizer::getStatusLabel() const {
    auto* probe = liveProbe();
    if (!probe) return "Reflection probe: detached";
    std::ostringstream label;
    label << "Reflection probe " << probe->getRevision() << '/' << probe->getStagedRevision() << '/'
          << probe->getPublishedRevision();
    if (probe->isCapturePending())
        label << " capture " << (6 - probe->getPendingFaceCount()) << "/6";
    else if (probe->getPublishedRevision() != probe->getRevision())
        label << " filtering";
    else
        label << " ready";
    if (probe->isRecaptureQueued()) label << " +queued";
    return label.str();
}

}  // namespace eve::editor
