#include "math/Math.h"
#include "math/Vec2.h"
#include "math/Vec3.h"
#include "math/Mat4.h"
#include "math/Steering.h"

#include "common/Exception.h"

#include <simplesquirrel/simplesquirrel.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/noise.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace eve::math {
namespace {

float clamp01(float t) { return std::clamp(t, 0.f, 1.f); }

float noiseToUnit(float n) {
    // glm::simplex / perlin is roughly [-1, 1]; map to [0, 1] like LÖVE.
    return clamp01(n * 0.5f + 0.5f);
}

float hash11(float p) {
    p = p - std::floor(p);
    p *= 0.1031f;
    p = p - std::floor(p);
    p *= p + 33.33f;
    p *= p + p;
    return p - std::floor(p);
}

float hash21(float x, float y) {
    glm::vec3 p3 = glm::fract(glm::vec3(x, y, x) * 0.1031f);
    p3 += glm::dot(p3, glm::vec3(p3.y + 33.33f, p3.z + 33.33f, p3.x + 33.33f));
    return glm::fract((p3.x + p3.y) * p3.z);
}

float hash31(float x, float y, float z) {
    glm::vec3 p3 = glm::fract(glm::vec3(x, y, z) * 0.1031f);
    p3 += glm::dot(p3, glm::vec3(p3.y + 33.33f, p3.z + 33.33f, p3.x + 33.33f));
    return glm::fract((p3.x + p3.y) * p3.z);
}

bool parseSteeringCoordinate(std::string_view field, float &value) {
    std::string input(field);
    std::size_t consumed = 0;
    try {
        value = std::stof(input, &consumed);
    } catch (...) {
        return false;
    }
    while (consumed < input.size() &&
           std::isspace(static_cast<unsigned char>(input[consumed])) != 0)
        ++consumed;
    return consumed == input.size() && std::isfinite(value);
}

std::vector<steering::Vector2> parseSteeringPoints2(const std::string &text) {
    std::vector<steering::Vector2> result;
    std::stringstream              input(text);
    std::string                    point;
    while (std::getline(input, point, ',')) {
        const auto separator = point.find(':');
        if (separator == std::string::npos || point.find(':', separator + 1) != std::string::npos)
            continue;
        steering::Vector2 value;
        if (parseSteeringCoordinate(std::string_view(point).substr(0, separator), value.x) &&
            parseSteeringCoordinate(std::string_view(point).substr(separator + 1), value.y))
            result.push_back(value);
    }
    return result;
}

std::vector<steering::Vector3> parseSteeringPoints3(const std::string &text) {
    std::vector<steering::Vector3> result;
    std::stringstream              input(text);
    std::string                    point;
    while (std::getline(input, point, ',')) {
        const auto first  = point.find(':');
        const auto second = first == std::string::npos ? first : point.find(':', first + 1);
        if (first == std::string::npos || second == std::string::npos ||
            point.find(':', second + 1) != std::string::npos)
            continue;
        steering::Vector3 value;
        if (parseSteeringCoordinate(std::string_view(point).substr(0, first), value.x) &&
            parseSteeringCoordinate(
                std::string_view(point).substr(first + 1, second - first - 1), value.y) &&
            parseSteeringCoordinate(std::string_view(point).substr(second + 1), value.z))
            result.push_back(value);
    }
    return result;
}

int latticeCell(float coordinate) {
    const double cell = std::floor(double(coordinate));
    // Cellular samplers inspect both neighbors of the center cell.
    if (!(cell > std::numeric_limits<int>::min() && cell < std::numeric_limits<int>::max()))
        throw eve::Exception("Math lattice coordinates must be finite and leave room for neighboring cells");
    return static_cast<int>(cell);
}

glm::vec2 voronoiPoint(int ix, int iy) {
    float hx = hash21(float(ix), float(iy));
    float hy = hash21(float(ix) + 19.19f, float(iy) + 47.47f);
    return glm::vec2(float(ix) + hx, float(iy) + hy);
}

template <class Visit>
void forEachVoronoiOffset(float x, float y, Visit visit) {
    const int ix = latticeCell(x);
    const int iy = latticeCell(y);
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            visit(glm::vec2(x, y) - voronoiPoint(ix + i, iy + j));
        }
    }
}

void voronoiF1F2(float x, float y, float& f1, float& f2) {
    f1 = 1e9f;
    f2 = 1e9f;
    forEachVoronoiOffset(x, y, [&](glm::vec2 offset) {
        const float d = glm::length(offset);
        if (d < f1) {
            f2 = f1;
            f1 = d;
        } else if (d < f2) {
            f2 = d;
        }
    });
}

}  // namespace

Module_IMPL(Math, new Math());

Math::Math() : seed_(1), rng_(1) {}

Vec2 *Math::newVec2(float x, float y) { return new Vec2(x, y); }
Vec3 *Math::newVec3(float x, float y, float z) { return new Vec3(x, y, z); }

Mat4 *Math::newMat4() { return new Mat4(); }

Mat4 *Math::newMat4Translation(float x, float y, float z) {
    auto *m = new Mat4();
    m->translate(x, y, z);
    return m;
}

Mat4 *Math::newMat4Scale(float sx, float sy, float sz) {
    auto *m = new Mat4();
    m->scale(sx, sy, sz);
    return m;
}

Mat4 *Math::newMat4RotationZ(float radians) {
    auto *m = new Mat4();
    m->rotateZ(radians);
    return m;
}

float Math::clamp(float x, float lo, float hi) const {
    if (lo > hi) std::swap(lo, hi);
    return std::clamp(x, lo, hi);
}

float Math::lerp(float a, float b, float t) const { return a + (b - a) * t; }

float Math::smoothstep(float edge0, float edge1, float x) const {
    if (edge0 == edge1) return x < edge0 ? 0.f : 1.f;
    float t = clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.f - 2.f * t);
}

float Math::remap(float x, float inMin, float inMax, float outMin, float outMax) const {
    if (inMin == inMax) return outMin;
    float t = (x - inMin) / (inMax - inMin);
    return outMin + (outMax - outMin) * t;
}

float Math::degToRad(float deg) const { return deg * float(M_PI) / 180.f; }
float Math::radToDeg(float rad) const { return rad * 180.f / float(M_PI); }

float Math::sign(float x) const {
    if (x > 0.f) return 1.f;
    if (x < 0.f) return -1.f;
    return 0.f;
}

float Math::fract(float x) const { return x - std::floor(x); }

float Math::approach(float current, float target, float maxDelta) const {
    float d = target - current;
    if (std::fabs(d) <= maxDelta) return target;
    return current + sign(d) * maxDelta;
}

float Math::wrap(float x, float lo, float hi) const {
    if (lo == hi) return lo;
    if (lo > hi) std::swap(lo, hi);
    float range = hi - lo;
    float t     = std::fmod(x - lo, range);
    if (t < 0.f) t += range;
    return lo + t;
}

float Math::pingPong(float t, float length) const {
    if (length <= 0.f) return 0.f;
    t = wrap(t, 0.f, length * 2.f);
    return length - std::fabs(t - length);
}

Vec2 *Math::steeringSeek2(float x, float y, float targetX, float targetY, float maxSpeed) const {
    const auto value = steering::seek(steering::Vector2{x, y},
                                      steering::Vector2{targetX, targetY}, maxSpeed);
    return new Vec2(value.x, value.y);
}

Vec3 *Math::steeringSeek3(float x, float y, float z, float targetX, float targetY, float targetZ,
                          float maxSpeed) const {
    const auto value = steering::seek({x, y, z}, {targetX, targetY, targetZ}, maxSpeed);
    return new Vec3(value.x, value.y, value.z);
}

Vec2 *Math::steeringFlee2(float x, float y, float targetX, float targetY, float maxSpeed) const {
    const auto value = steering::flee(steering::Vector2{x, y},
                                      steering::Vector2{targetX, targetY}, maxSpeed);
    return new Vec2(value.x, value.y);
}

Vec3 *Math::steeringFlee3(float x, float y, float z, float targetX, float targetY, float targetZ,
                          float maxSpeed) const {
    const auto value = steering::flee({x, y, z}, {targetX, targetY, targetZ}, maxSpeed);
    return new Vec3(value.x, value.y, value.z);
}

Vec2 *Math::steeringArrive2(float x, float y, float targetX, float targetY, float maxSpeed,
                            float slowRadius, float stopRadius) const {
    const auto value =
        steering::arrive(steering::Vector2{x, y}, steering::Vector2{targetX, targetY}, maxSpeed,
                         slowRadius, stopRadius);
    return new Vec2(value.x, value.y);
}

Vec3 *Math::steeringArrive3(float x, float y, float z, float targetX, float targetY, float targetZ,
                            float maxSpeed, float slowRadius, float stopRadius) const {
    const auto value = steering::arrive({x, y, z}, {targetX, targetY, targetZ}, maxSpeed,
                                        slowRadius, stopRadius);
    return new Vec3(value.x, value.y, value.z);
}

Vec2 *Math::steeringSeparation2(float x, float y, const std::string &neighbors, float radius,
                                float maxAcceleration) const {
    const auto parsed = parseSteeringPoints2(neighbors);
    const auto value =
        steering::separation(steering::Vector2{x, y}, parsed, radius, maxAcceleration);
    return new Vec2(value.x, value.y);
}

Vec3 *Math::steeringSeparation3(float x, float y, float z, const std::string &neighbors,
                                float radius, float maxAcceleration) const {
    const auto parsed = parseSteeringPoints3(neighbors);
    const auto value  = steering::separation({x, y, z}, parsed, radius, maxAcceleration);
    return new Vec3(value.x, value.y, value.z);
}

int Math::steeringPathTarget2(float x, float y, const std::string &points, int current,
                              float tolerance) const {
    const auto parsed = parseSteeringPoints2(points);
    return steering::pathTarget(steering::Vector2{x, y}, parsed, current, tolerance);
}

int Math::steeringPathTarget3(float x, float y, float z, const std::string &points, int current,
                              float tolerance) const {
    const auto parsed = parseSteeringPoints3(points);
    return steering::pathTarget({x, y, z}, parsed, current, tolerance);
}

Vec2 *Math::steeringAvoid2(float x, float y, float velocityX, float velocityY, float obstacleX,
                           float obstacleY, float obstacleRadius, float lookAhead,
                           float maxAcceleration) const {
    const auto value =
        steering::avoid(steering::Vector2{x, y}, steering::Vector2{velocityX, velocityY},
                        steering::Vector2{obstacleX, obstacleY}, obstacleRadius, lookAhead,
                        maxAcceleration);
    return new Vec2(value.x, value.y);
}

Vec3 *Math::steeringAvoid3(float x, float y, float z, float velocityX, float velocityY,
                           float velocityZ, float obstacleX, float obstacleY, float obstacleZ,
                           float obstacleRadius, float lookAhead, float maxAcceleration) const {
    const auto value = steering::avoid({x, y, z}, {velocityX, velocityY, velocityZ},
                                       {obstacleX, obstacleY, obstacleZ}, obstacleRadius, lookAhead,
                                       maxAcceleration);
    return new Vec3(value.x, value.y, value.z);
}

float Math::inverseLerp(float a, float b, float x) const {
    if (a == b) return 0.f;
    return (x - a) / (b - a);
}

float Math::smootherstep(float edge0, float edge1, float x) const {
    if (edge0 == edge1) return x < edge0 ? 0.f : 1.f;
    float t = clamp01((x - edge0) / (edge1 - edge0));
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}

float Math::bias(float t, float b) const {
    t = clamp01(t);
    if (b <= 0.f) return 0.f;
    if (b >= 1.f) return 1.f;
    return t / ((1.f / b - 2.f) * (1.f - t) + 1.f);
}

float Math::gain(float t, float g) const {
    t = clamp01(t);
    if (t < 0.5f) return bias(t * 2.f, g) * 0.5f;
    return bias(t * 2.f - 1.f, 1.f - g) * 0.5f + 0.5f;
}

float Math::ease(float t, const std::string &kind) const {
    t = clamp01(t);
    if (kind == "linear" || kind.empty()) return t;
    if (kind == "inQuad") return t * t;
    if (kind == "outQuad") return 1.f - (1.f - t) * (1.f - t);
    if (kind == "inOutQuad")
        return t < 0.5f ? 2.f * t * t : 1.f - std::pow(-2.f * t + 2.f, 2.f) * 0.5f;
    if (kind == "inCubic") return t * t * t;
    if (kind == "outCubic") return 1.f - std::pow(1.f - t, 3.f);
    if (kind == "inOutCubic")
        return t < 0.5f ? 4.f * t * t * t : 1.f - std::pow(-2.f * t + 2.f, 3.f) * 0.5f;
    if (kind == "inSine") return 1.f - std::cos(t * float(M_PI) * 0.5f);
    if (kind == "outSine") return std::sin(t * float(M_PI) * 0.5f);
    if (kind == "inOutSine") return -(std::cos(float(M_PI) * t) - 1.f) * 0.5f;
    if (kind == "inExpo") return t <= 0.f ? 0.f : std::pow(2.f, 10.f * t - 10.f);
    if (kind == "outExpo") return t >= 1.f ? 1.f : 1.f - std::pow(2.f, -10.f * t);
    if (kind == "inOutExpo") {
        if (t <= 0.f) return 0.f;
        if (t >= 1.f) return 1.f;
        return t < 0.5f ? std::pow(2.f, 20.f * t - 10.f) * 0.5f
                        : (2.f - std::pow(2.f, -20.f * t + 10.f)) * 0.5f;
    }
    throw Exception("Math.ease: unknown kind '%s'", kind.c_str());
}

float Math::step(float edge, float x) const { return x < edge ? 0.f : 1.f; }

float Math::quantize(float x, float stepSize) const {
    if (stepSize == 0.f) return x;
    return std::floor(x / stepSize) * stepSize;
}

float Math::snap(float x, float grid) const {
    if (grid == 0.f) return x;
    return std::round(x / grid) * grid;
}

float Math::length2(float x, float y) const { return detail::magnitudeAsFloat(detail::vectorMagnitude(x, y)); }
float Math::length3(float x, float y, float z) const {
    return detail::magnitudeAsFloat(detail::vectorMagnitude(x, y, z));
}

float Math::distance2(float x1, float y1, float x2, float y2) const {
    return detail::magnitudeAsFloat(detail::vectorMagnitude(double(x2) - x1, double(y2) - y1));
}

float Math::distance3(float x1, float y1, float z1, float x2, float y2, float z2) const {
    return detail::magnitudeAsFloat(detail::vectorMagnitude(double(x2) - x1, double(y2) - y1, double(z2) - z1));
}

float Math::dot2(float x1, float y1, float x2, float y2) const { return x1 * x2 + y1 * y2; }
float Math::dot3(float x1, float y1, float z1, float x2, float y2, float z2) const {
    return x1 * x2 + y1 * y2 + z1 * z2;
}

float Math::cross2(float x1, float y1, float x2, float y2) const { return x1 * y2 - y1 * x2; }
float Math::angle2(float x, float y) const { return std::atan2(y, x); }

float Math::angleBetween2(float x1, float y1, float x2, float y2) const {
    return std::atan2(y2, x2) - std::atan2(y1, x1);
}

float Math::lerpAngle(float a, float b, float t) const {
    float twoPi = float(M_PI) * 2.f;
    float diff  = std::fmod(b - a + float(M_PI), twoPi);
    if (diff < 0.f) diff += twoPi;
    diff -= float(M_PI);
    return a + diff * t;
}

float Math::normalize2X(float x, float y) const {
    const double len = detail::vectorMagnitude(x, y);
    return len > 0.0 ? static_cast<float>(x / len) : 0.f;
}
float Math::normalize2Y(float x, float y) const {
    const double len = detail::vectorMagnitude(x, y);
    return len > 0.0 ? static_cast<float>(y / len) : 0.f;
}
float Math::normalize3X(float x, float y, float z) const {
    const double len = detail::vectorMagnitude(x, y, z);
    return len > 0.0 ? static_cast<float>(x / len) : 0.f;
}
float Math::normalize3Y(float x, float y, float z) const {
    const double len = detail::vectorMagnitude(x, y, z);
    return len > 0.0 ? static_cast<float>(y / len) : 0.f;
}
float Math::normalize3Z(float x, float y, float z) const {
    const double len = detail::vectorMagnitude(x, y, z);
    return len > 0.0 ? static_cast<float>(z / len) : 0.f;
}

float Math::rotate2X(float x, float y, float radians) const {
    float c = std::cos(radians), s = std::sin(radians);
    return x * c - y * s;
}
float Math::rotate2Y(float x, float y, float radians) const {
    float c = std::cos(radians), s = std::sin(radians);
    return x * s + y * c;
}

float Math::polarX(float radius, float radians) const { return radius * std::cos(radians); }
float Math::polarY(float radius, float radians) const { return radius * std::sin(radians); }
float Math::cartesianRadius(float x, float y) const { return length2(x, y); }
float Math::cartesianAngle(float x, float y) const { return angle2(x, y); }

bool Math::pointInCircle(float px, float py, float cx, float cy, float radius) const {
    if (radius < 0.f) return false;
    return distance2(px, py, cx, cy) <= radius;
}

bool Math::pointInRect(float px, float py, float rx, float ry, float rw, float rh) const {
    return px >= rx && py >= ry && px <= rx + rw && py <= ry + rh;
}

bool Math::circlesOverlap(float x1, float y1, float r1, float x2, float y2, float r2) const {
    if (r1 < 0.f || r2 < 0.f) return false;
    float rr = r1 + r2;
    float dx = x2 - x1, dy = y2 - y1;
    return dx * dx + dy * dy <= rr * rr;
}

bool Math::rectsOverlap(float x1, float y1, float w1, float h1, float x2, float y2, float w2,
                        float h2) const {
    return x1 <= x2 + w2 && x1 + w1 >= x2 && y1 <= y2 + h2 && y1 + h1 >= y2;
}

bool Math::circleRectOverlap(float cx, float cy, float radius, float rx, float ry, float rw,
                             float rh) const {
    if (radius < 0.f) return false;
    float nearestX = std::clamp(cx, rx, rx + rw);
    float nearestY = std::clamp(cy, ry, ry + rh);
    float dx = cx - nearestX, dy = cy - nearestY;
    return dx * dx + dy * dy <= radius * radius;
}

bool Math::segmentsIntersect(float ax, float ay, float bx, float by, float cx, float cy, float dx,
                             float dy) const {
    auto orient = [](float px, float py, float qx, float qy, float rx, float ry) {
        return (qy - py) * (rx - qx) - (qx - px) * (ry - qy);
    };
    auto onSeg = [](float px, float py, float qx, float qy, float rx, float ry) {
        return std::min(px, rx) <= qx && qx <= std::max(px, rx) && std::min(py, ry) <= qy &&
               qy <= std::max(py, ry);
    };
    float o1 = orient(ax, ay, bx, by, cx, cy);
    float o2 = orient(ax, ay, bx, by, dx, dy);
    float o3 = orient(cx, cy, dx, dy, ax, ay);
    float o4 = orient(cx, cy, dx, dy, bx, by);
    if (o1 * o2 < 0.f && o3 * o4 < 0.f) return true;
    constexpr float eps = 1e-6f;
    if (std::fabs(o1) <= eps && onSeg(ax, ay, cx, cy, bx, by)) return true;
    if (std::fabs(o2) <= eps && onSeg(ax, ay, dx, dy, bx, by)) return true;
    if (std::fabs(o3) <= eps && onSeg(cx, cy, ax, ay, dx, dy)) return true;
    if (std::fabs(o4) <= eps && onSeg(cx, cy, bx, by, dx, dy)) return true;
    return false;
}

float Math::raycastCircle2(float ox, float oy, float dx, float dy, float cx, float cy,
                           float radius) const {
    if (radius < 0.f) return -1.f;
    float fx = ox - cx, fy = oy - cy;
    float a = dx * dx + dy * dy;
    if (a <= 1e-12f) return -1.f;
    float b = 2.f * (fx * dx + fy * dy);
    float c = fx * fx + fy * fy - radius * radius;
    float disc = b * b - 4.f * a * c;
    if (disc < 0.f) return -1.f;
    float s = std::sqrt(disc);
    float t0 = (-b - s) / (2.f * a);
    float t1 = (-b + s) / (2.f * a);
    if (t0 >= 0.f) return t0;
    if (t1 >= 0.f) return t1;
    return -1.f;
}

float Math::raycastRect2(float ox, float oy, float dx, float dy, float rx, float ry, float rw,
                         float rh) const {
    constexpr float inf = 1e30f;
    float tMin = 0.f;
    float tMax = inf;
    auto slab = [&](float o, float d, float minV, float maxV) -> bool {
        if (std::fabs(d) < 1e-12f) {
            return o >= minV && o <= maxV;
        }
        float inv = 1.f / d;
        float t1 = (minV - o) * inv;
        float t2 = (maxV - o) * inv;
        if (t1 > t2) std::swap(t1, t2);
        tMin = std::max(tMin, t1);
        tMax = std::min(tMax, t2);
        return tMin <= tMax;
    };
    if (!slab(ox, dx, rx, rx + rw)) return -1.f;
    if (!slab(oy, dy, ry, ry + rh)) return -1.f;
    if (tMax < 0.f) return -1.f;
    return tMin >= 0.f ? tMin : 0.f;
}

namespace {
float closestSegmentT(float px, float py, float ax, float ay, float bx, float by) {
    float abx = bx - ax, aby = by - ay;
    float denom = abx * abx + aby * aby;
    if (denom <= 1e-12f) return 0.f;
    float t = ((px - ax) * abx + (py - ay) * aby) / denom;
    return std::clamp(t, 0.f, 1.f);
}
float closestSegmentT3(float px, float py, float pz, float ax, float ay, float az, float bx,
                       float by, float bz) {
    float abx = bx - ax, aby = by - ay, abz = bz - az;
    float denom = abx * abx + aby * aby + abz * abz;
    if (denom <= 1e-12f) return 0.f;
    float t = ((px - ax) * abx + (py - ay) * aby + (pz - az) * abz) / denom;
    return std::clamp(t, 0.f, 1.f);
}
}  // namespace

float Math::closestPointOnSegment2X(float px, float py, float ax, float ay, float bx,
                                    float by) const {
    float t = closestSegmentT(px, py, ax, ay, bx, by);
    return ax + (bx - ax) * t;
}
float Math::closestPointOnSegment2Y(float px, float py, float ax, float ay, float bx,
                                    float by) const {
    float t = closestSegmentT(px, py, ax, ay, bx, by);
    return ay + (by - ay) * t;
}

bool Math::pointInSphere(float px, float py, float pz, float cx, float cy, float cz,
                         float radius) const {
    if (radius < 0.f) return false;
    return distance3(px, py, pz, cx, cy, cz) <= radius;
}

bool Math::pointInBox(float px, float py, float pz, float minX, float minY, float minZ, float maxX,
                      float maxY, float maxZ) const {
    return px >= minX && px <= maxX && py >= minY && py <= maxY && pz >= minZ && pz <= maxZ;
}

bool Math::spheresOverlap(float x1, float y1, float z1, float r1, float x2, float y2, float z2,
                          float r2) const {
    if (r1 < 0.f || r2 < 0.f) return false;
    float rr = r1 + r2;
    float dx = x2 - x1, dy = y2 - y1, dz = z2 - z1;
    return dx * dx + dy * dy + dz * dz <= rr * rr;
}

bool Math::boxesOverlap(float minAx, float minAy, float minAz, float maxAx, float maxAy,
                        float maxAz, float minBx, float minBy, float minBz, float maxBx,
                        float maxBy, float maxBz) const {
    return minAx <= maxBx && maxAx >= minBx && minAy <= maxBy && maxAy >= minBy &&
           minAz <= maxBz && maxAz >= minBz;
}

float Math::raycastSphere(float ox, float oy, float oz, float dx, float dy, float dz, float cx,
                          float cy, float cz, float radius) const {
    if (radius < 0.f) return -1.f;
    float fx = ox - cx, fy = oy - cy, fz = oz - cz;
    float a = dx * dx + dy * dy + dz * dz;
    if (a <= 1e-12f) return -1.f;
    float b = 2.f * (fx * dx + fy * dy + fz * dz);
    float c = fx * fx + fy * fy + fz * fz - radius * radius;
    float disc = b * b - 4.f * a * c;
    if (disc < 0.f) return -1.f;
    float s = std::sqrt(disc);
    float t0 = (-b - s) / (2.f * a);
    float t1 = (-b + s) / (2.f * a);
    if (t0 >= 0.f) return t0;
    if (t1 >= 0.f) return t1;
    return -1.f;
}

float Math::raycastBox(float ox, float oy, float oz, float dx, float dy, float dz, float minX,
                       float minY, float minZ, float maxX, float maxY, float maxZ) const {
    constexpr float inf = 1e30f;
    float tMin = 0.f;
    float tMax = inf;
    auto slab = [&](float o, float d, float minV, float maxV) -> bool {
        if (std::fabs(d) < 1e-12f) {
            return o >= minV && o <= maxV;
        }
        float inv = 1.f / d;
        float t1 = (minV - o) * inv;
        float t2 = (maxV - o) * inv;
        if (t1 > t2) std::swap(t1, t2);
        tMin = std::max(tMin, t1);
        tMax = std::min(tMax, t2);
        return tMin <= tMax;
    };
    if (!slab(ox, dx, minX, maxX)) return -1.f;
    if (!slab(oy, dy, minY, maxY)) return -1.f;
    if (!slab(oz, dz, minZ, maxZ)) return -1.f;
    if (tMax < 0.f) return -1.f;
    return tMin >= 0.f ? tMin : 0.f;
}

float Math::raycastPlane(float ox, float oy, float oz, float dx, float dy, float dz, float px,
                         float py, float pz, float nx, float ny, float nz) const {
    float denom = nx * dx + ny * dy + nz * dz;
    if (std::fabs(denom) < 1e-12f) return -1.f;
    float t = (nx * (px - ox) + ny * (py - oy) + nz * (pz - oz)) / denom;
    return t >= 0.f ? t : -1.f;
}

float Math::closestPointOnSegment3X(float px, float py, float pz, float ax, float ay, float az,
                                    float bx, float by, float bz) const {
    float t = closestSegmentT3(px, py, pz, ax, ay, az, bx, by, bz);
    return ax + (bx - ax) * t;
}
float Math::closestPointOnSegment3Y(float px, float py, float pz, float ax, float ay, float az,
                                    float bx, float by, float bz) const {
    float t = closestSegmentT3(px, py, pz, ax, ay, az, bx, by, bz);
    return ay + (by - ay) * t;
}
float Math::closestPointOnSegment3Z(float px, float py, float pz, float ax, float ay, float az,
                                    float bx, float by, float bz) const {
    float t = closestSegmentT3(px, py, pz, ax, ay, az, bx, by, bz);
    return az + (bz - az) * t;
}

float Math::bilinear(float v00, float v10, float v01, float v11, float u, float v) const {
    float a = lerp(v00, v10, u);
    float b = lerp(v01, v11, u);
    return lerp(a, b, v);
}

void Math::setRandomSeed(uint32_t seed) {
    seed_ = seed == 0 ? 1u : seed;
    rng_.seed(seed_);
}

void Math::setRandomSeedFromTime() {
    auto us = std::chrono::duration_cast<std::chrono::microseconds>(
                  std::chrono::steady_clock::now().time_since_epoch())
                  .count();
    setRandomSeed(static_cast<uint32_t>(us) ^ 0xA5A5A5A5u);
}

uint32_t Math::getRandomSeed() const { return seed_; }

float Math::random() { return randomRange(0.f, 1.f); }

float Math::randomRange(float min, float max) {
    if (!std::isfinite(min) || !std::isfinite(max)) throw eve::Exception("Math.randomRange: bounds must be finite");
    if (min > max) std::swap(min, max);

    // Keep the existing float distribution for its supported span. Wider
    // intervals need double to represent the range without an overflowing span.
    const float sample = double(max) - min <= std::numeric_limits<float>::max()
                             ? std::uniform_real_distribution<float>(min, max)(rng_)
                             : static_cast<float>(std::uniform_real_distribution<double>(min, max)(rng_));
    return min < max && sample >= max ? std::nextafter(max, min) : sample;
}

int Math::randomInt(int min, int maxInclusive) {
    if (min > maxInclusive) std::swap(min, maxInclusive);
    std::uniform_int_distribution<int> dist(min, maxInclusive);
    return dist(rng_);
}

float Math::randomGaussian(float mean, float stddev) {
    if (!std::isfinite(mean) || !std::isfinite(stddev) || stddev <= 0.f)
        throw eve::Exception(
            "Math.randomGaussian: mean must be finite and standard deviation must be finite and positive");
    std::normal_distribution<float> dist(mean, stddev);
    return dist(rng_);
}

float Math::hash1(float x) const { return hash11(x); }
float Math::hash2(float x, float y) const { return hash21(x, y); }
float Math::hash3(float x, float y, float z) const { return hash31(x, y, z); }

float Math::noise1(float x) const { return noiseToUnit(glm::simplex(glm::vec2(x, 0.f))); }
float Math::noise2(float x, float y) const { return noiseToUnit(glm::simplex(glm::vec2(x, y))); }
float Math::noise3(float x, float y, float z) const {
    return noiseToUnit(glm::simplex(glm::vec3(x, y, z)));
}

float Math::simplex1(float x) const { return noise1(x); }
float Math::simplex2(float x, float y) const { return noise2(x, y); }
float Math::simplex3(float x, float y, float z) const { return noise3(x, y, z); }

float Math::perlin2(float x, float y) const { return noiseToUnit(glm::perlin(glm::vec2(x, y))); }
float Math::perlin3(float x, float y, float z) const {
    return noiseToUnit(glm::perlin(glm::vec3(x, y, z)));
}

float Math::white2(float x, float y) const { return hash21(std::floor(x), std::floor(y)); }

float Math::value2(float x, float y) const {
    const float x0  = std::floor(x);
    const float y0  = std::floor(y);
    const float fx  = x - x0;
    const float fy  = y - y0;
    const float u   = fx * fx * (3.f - 2.f * fx);
    const float v   = fy * fy * (3.f - 2.f * fy);
    const float n00 = hash21(x0, y0);
    const float n10 = hash21(x0 + 1.f, y0);
    const float n01 = hash21(x0, y0 + 1.f);
    const float n11 = hash21(x0 + 1.f, y0 + 1.f);
    const float nx0 = n00 + (n10 - n00) * u;
    const float nx1 = n01 + (n11 - n01) * u;
    return nx0 + (nx1 - nx0) * v;
}

float Math::fbm2(float x, float y, int octaves, float lacunarity, float gain) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float sum = 0.f, amp = 1.f, freq = 1.f, norm = 0.f;
    for (int i = 0; i < octaves; ++i) {
        sum += noise2(x * freq, y * freq) * amp;
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.f ? sum / norm : 0.f;
}

float Math::fbm3(float x, float y, float z, int octaves, float lacunarity, float gain) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float sum = 0.f, amp = 1.f, freq = 1.f, norm = 0.f;
    for (int i = 0; i < octaves; ++i) {
        sum += noise3(x * freq, y * freq, z * freq) * amp;
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.f ? sum / norm : 0.f;
}

float Math::ridged2(float x, float y, int octaves, float lacunarity, float gain) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float sum = 0.f, amp = 0.5f, freq = 1.f, prev = 1.f;
    for (int i = 0; i < octaves; ++i) {
        float n = noise2(x * freq, y * freq);
        n       = 1.f - std::fabs(n * 2.f - 1.f);
        n       = n * n;
        sum += n * amp * prev;
        prev = n;
        freq *= lacunarity;
        amp *= gain;
    }
    return clamp01(sum);
}

float Math::ridged3(float x, float y, float z, int octaves, float lacunarity, float gain) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float sum = 0.f, amp = 0.5f, freq = 1.f, prev = 1.f;
    for (int i = 0; i < octaves; ++i) {
        float n = noise3(x * freq, y * freq, z * freq);
        n       = 1.f - std::fabs(n * 2.f - 1.f);
        n       = n * n;
        sum += n * amp * prev;
        prev = n;
        freq *= lacunarity;
        amp *= gain;
    }
    return clamp01(sum);
}

float Math::turbulence2(float x, float y, int octaves, float lacunarity, float gain) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float sum = 0.f, amp = 1.f, freq = 1.f, norm = 0.f;
    for (int i = 0; i < octaves; ++i) {
        sum += std::fabs(noise2(x * freq, y * freq) * 2.f - 1.f) * amp;
        norm += amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.f ? clamp01(sum / norm) : 0.f;
}

float Math::billow2(float x, float y, int octaves, float lacunarity, float gain) const {
    return turbulence2(x, y, octaves, lacunarity, gain);
}

float Math::voronoi2(float x, float y) const {
    float f1, f2;
    voronoiF1F2(x, y, f1, f2);
    return f1;
}

float Math::voronoiEdge2(float x, float y) const {
    float f1, f2;
    voronoiF1F2(x, y, f1, f2);
    return f2 - f1;
}

float Math::worley2(float x, float y) const { return clamp01(1.f - voronoi2(x, y)); }

float Math::warpNoise2(float x, float y, float warpAmp) const {
    float wx = noise2(x, y) - 0.5f;
    float wy = noise2(x + 5.2f, y + 1.3f) - 0.5f;
    return noise2(x + wx * warpAmp, y + wy * warpAmp);
}

float Math::warpNoise2Deep(float x, float y, float warpAmp) const {
    const float qx = noise2(x, y) - 0.5f;
    const float qy = noise2(x + 5.2f, y + 1.3f) - 0.5f;
    const float rx = noise2(x + warpAmp * qx + 1.7f, y + warpAmp * qy + 9.2f) - 0.5f;
    const float ry = noise2(x + warpAmp * qx + 8.3f, y + warpAmp * qy + 2.8f) - 0.5f;
    return noise2(x + warpAmp * rx, y + warpAmp * ry);
}

float Math::voronoiF2_2(float x, float y) const {
    float f1, f2;
    voronoiF1F2(x, y, f1, f2);
    return f2;
}

float Math::worleyManhattan2(float x, float y) const {
    float f1 = 1e9f;
    forEachVoronoiOffset(x, y, [&](glm::vec2 offset) { f1 = std::min(f1, std::fabs(offset.x) + std::fabs(offset.y)); });
    return f1;
}

float Math::worleyChebyshev2(float x, float y) const {
    float f1 = 1e9f;
    forEachVoronoiOffset(
        x, y, [&](glm::vec2 offset) { f1 = std::min(f1, std::max(std::fabs(offset.x), std::fabs(offset.y))); });
    return f1;
}

float Math::worleySmooth2(float x, float y, float smoothness) const {
    smoothness = std::max(1e-4f, smoothness);
    float acc  = 0.f;
    forEachVoronoiOffset(
        x, y, [&](glm::vec2 offset) { acc += std::exp(-glm::dot(offset, offset) / (smoothness * smoothness)); });
    return clamp01(1.f - std::exp(-acc));
}

float Math::curlNoise2X(float x, float y, float eps) const {
    eps = std::max(eps, 1e-6f);
    return (value2(x, y + eps) - value2(x, y - eps)) / (2.f * eps);
}

float Math::curlNoise2Y(float x, float y, float eps) const {
    eps = std::max(eps, 1e-6f);
    return -(value2(x + eps, y) - value2(x - eps, y)) / (2.f * eps);
}

float Math::hexDistance2(float x, float y) const {
    constexpr float hexFactor = 0.86602540378f;
    auto            posMod    = [](float v, float m) {
        float r = std::fmod(v, m);
        return r < 0.f ? r + m : r;
    };
    const float gposX = x / hexFactor;
    float       hx    = std::floor(gposX);
    float       hy    = std::floor(y);
    const float sy    = (posMod(hx + 1.f, 4.f) >= 2.f) ? 1.f : 0.f;
    hx += posMod(hx, 2.f);
    hy += posMod(hy + sy, 2.f);
    float gdx = gposX - hx;
    float gdy = y - hy;
    if (std::fabs(gdx) * (hexFactor * hexFactor) + std::fabs(gdy) * 0.5f > 1.f) {
        hx += (gdx >= 0.f ? 1.f : -1.f) * 2.f;
        hy += (gdy >= 0.f ? 1.f : -1.f);
    }
    float px = std::fabs(x - hx * hexFactor);
    float py = std::fabs(y - hy);
    return std::fabs(std::max(px * hexFactor + py * 0.5f, py) - 1.f);
}

float Math::hexEdge2(float x, float y, float width, float soft) const {
    const float d    = hexDistance2(x, y);
    const float band = std::max(soft, 1e-4f);
    const float t    = clamp01((d - width) / band);
    return 1.f - (t * t * (3.f - 2.f * t));
}

float Math::gyroid3(float x, float y, float z) const {
    const float g = std::sin(x) * std::cos(y) + std::sin(y) * std::cos(z) + std::sin(z) * std::cos(x);
    return clamp01(g / 3.f * 0.5f + 0.5f);
}

float Math::gyroidFbm3(float x, float y, float z, int octaves) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 8) octaves = 8;
    float result = 0.f, a = 0.5f, seedZ = z, norm = 0.f;
    for (int i = 0; i < octaves; ++i) {
        seedZ += result * 0.5f;
        const float g = std::sin(x / a) * std::cos(y / a) + std::sin(y / a) * std::cos(seedZ / a) +
                        std::sin(seedZ / a) * std::cos(x / a);
        result += std::fabs(g) * a;
        norm += a;
        a *= 0.5f;
    }
    return norm > 0.f ? clamp01(result / (norm * 1.5f)) : 0.f;
}

float Math::swiss2(float x, float y, int octaves, float lacunarity, float gain, float warpStrength) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float sum = 0.f, amp = 1.f, norm = 0.f, freq = 1.f;
    float px = x, py = y;
    for (int i = 0; i < octaves; ++i) {
        const float n = value2(px, py) * 2.f - 1.f;
        sum += n * amp;
        norm += amp;
        freq *= lacunarity;
        px = x * freq + sum * warpStrength;
        py = y * freq + sum * warpStrength;
        amp *= gain;
    }
    return norm > 0.f ? clamp01(sum / norm * 0.5f + 0.5f) : 0.5f;
}

float Math::hybrid2(float x, float y, int octaves, float lacunarity, float gain, float offset) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float freq   = 1.f;
    float signal = (value2(x, y) + offset) * gain;
    float result = signal;
    float weight = clamp01(signal);
    float amp    = gain;
    float norm   = 1.f;
    for (int i = 1; i < octaves; ++i) {
        freq *= lacunarity;
        amp *= gain;
        signal = (value2(x * freq, y * freq) + offset) * gain;
        result += weight * signal * amp;
        norm += amp;
        weight = clamp01(weight * signal);
    }
    return norm > 0.f ? clamp01(result / (norm * (1.f + offset))) : 0.f;
}

float Math::jordan2(float x, float y, int octaves, float lacunarity, float gain, float warpStrength) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 16) octaves = 16;
    float           sum = 0.f, amp = 1.f, norm = 0.f, freq = 1.f;
    float           dx = 0.f, dy = 0.f;
    constexpr float kEps = 1e-3f;
    for (int i = 0; i < octaves; ++i) {
        const float px  = x * freq + dx * warpStrength;
        const float py  = y * freq + dy * warpStrength;
        const float n   = value2(px, py) * 2.f - 1.f;
        const float dnx = (value2(px + kEps, py) - value2(px - kEps, py)) / (2.f * kEps);
        const float dny = (value2(px, py + kEps) - value2(px, py - kEps)) / (2.f * kEps);
        sum += n * amp;
        norm += amp;
        dx += dnx * amp;
        dy += dny * amp;
        amp *= gain;
        freq *= lacunarity;
    }
    return norm > 0.f ? clamp01(sum / norm * 0.5f + 0.5f) : 0.5f;
}

float Math::gabor2(float x, float y, float dirX, float dirY, float frequency) const {
    const int       ix       = latticeCell(x);
    const int       iy       = latticeCell(y);
    const float     fx       = x - float(ix);
    const float     fy       = y - float(iy);
    constexpr float kCellVar = 0.8f;
    constexpr float kDirVar  = 0.4f;
    float           va       = 0.f;
    float           wt       = 0.f;
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            const float cx  = float(ix + i);
            const float cy  = float(iy + j);
            const float hx  = hash21(cx, cy) - 0.5f;
            const float hy  = hash21(cx * 3.f + 11.f, cy * 7.f + 5.f) - 0.5f;
            const float ox  = float(i) - 0.5f;
            const float oy  = float(j) - 0.5f;
            const float ppx = fx + ox - hx;
            const float ppy = fy + oy - hy;
            const float d2  = ppx * ppx + ppy * ppy;
            const float w   = std::exp(-d2 * 4.f);
            const float dx  = kDirVar * hx + dirX;
            const float dy  = kDirVar * hy + dirY;
            wt += w;
            va += std::cos((ppx * dx + ppy * dy) * frequency / kCellVar) * w;
        }
    }
    return wt > 0.f ? clamp01(va / wt * 0.5f + 0.5f) : 0.5f;
}

float Math::gaborFbm2(float x, float y, int octaves, float dirX, float dirY) const {
    if (octaves < 1) octaves = 1;
    if (octaves > 8) octaves = 8;
    float sum = 0.f, freq = 1.f, norm = 0.f, amp = 1.f;
    float px = x, py = y;
    for (int i = 0; i < octaves; ++i) {
        const float n = gabor2(px * freq, py * freq, dirX, dirY, 6.2831853f) * 2.f - 1.f;
        sum += std::fabs(n) * amp;
        norm += amp;
        px += -0.01f * sum;
        py += 0.07f * sum;
        amp *= 0.5f;
        freq *= 2.2f;
    }
    return norm > 0.f ? clamp01(sum / norm) : 0.f;
}

float Math::valueDx2(float x, float y, float eps) const {
    eps = std::max(eps, 1e-6f);
    return (value2(x + eps, y) - value2(x - eps, y)) / (2.f * eps);
}

float Math::valueDy2(float x, float y, float eps) const {
    eps = std::max(eps, 1e-6f);
    return (value2(x, y + eps) - value2(x, y - eps)) / (2.f * eps);
}

float Math::valueSlope2(float x, float y, float eps) const {
    const float dx = valueDx2(x, y, eps);
    const float dy = valueDy2(x, y, eps);
    return std::sqrt(dx * dx + dy * dy);
}

float Math::isoLine2(float x, float y, int levels, float width) const {
    if (levels < 1) levels = 1;
    width              = std::max(1e-4f, width);
    const float n      = value2(x, y);
    const float scaled = n * float(levels);
    const float v      = std::fabs(std::fmod(scaled + 0.5f, 1.f) - 0.5f);
    const float t      = clamp01(v / width);
    return 1.f - (t * t * (3.f - 2.f * t));
}

float Math::banding2(float x, float y, int bands) const {
    if (bands < 1) bands = 1;
    const float n = value2(x, y);
    return std::floor(n * float(bands)) / float(bands);
}

float Math::fbmColor2(float x, float y, int channel, int octaves, float lacunarity, float gain) const {
    channel                      = ((channel % 3) + 3) % 3;
    static constexpr float ox[3] = {0.f, 19.1f, 5.2f};
    static constexpr float oy[3] = {0.f, 7.3f, 31.7f};
    return fbm2(x + ox[channel], y + oy[channel], octaves, lacunarity, gain);
}

float Math::white3(float x, float y, float z) const { return hash31(std::floor(x), std::floor(y), std::floor(z)); }

float Math::value3(float x, float y, float z) const {
    const float x0   = std::floor(x);
    const float y0   = std::floor(y);
    const float z0   = std::floor(z);
    const float fx   = x - x0;
    const float fy   = y - y0;
    const float fz   = z - z0;
    const float u    = fx * fx * (3.f - 2.f * fx);
    const float v    = fy * fy * (3.f - 2.f * fy);
    const float w    = fz * fz * (3.f - 2.f * fz);
    const float n000 = hash31(x0, y0, z0);
    const float n100 = hash31(x0 + 1.f, y0, z0);
    const float n010 = hash31(x0, y0 + 1.f, z0);
    const float n110 = hash31(x0 + 1.f, y0 + 1.f, z0);
    const float n001 = hash31(x0, y0, z0 + 1.f);
    const float n101 = hash31(x0 + 1.f, y0, z0 + 1.f);
    const float n011 = hash31(x0, y0 + 1.f, z0 + 1.f);
    const float n111 = hash31(x0 + 1.f, y0 + 1.f, z0 + 1.f);
    const float nx00 = n000 + (n100 - n000) * u;
    const float nx10 = n010 + (n110 - n010) * u;
    const float nx01 = n001 + (n101 - n001) * u;
    const float nx11 = n011 + (n111 - n011) * u;
    const float nxy0 = nx00 + (nx10 - nx00) * v;
    const float nxy1 = nx01 + (nx11 - nx01) * v;
    return nxy0 + (nxy1 - nxy0) * w;
}

float Math::worley3(float x, float y, float z) const {
    const int ix = latticeCell(x);
    const int iy = latticeCell(y);
    const int iz = latticeCell(z);
    float     f1 = 1e9f;
    for (int k = -1; k <= 1; ++k) {
        for (int j = -1; j <= 1; ++j) {
            for (int i = -1; i <= 1; ++i) {
                const float cx = float(ix + i);
                const float cy = float(iy + j);
                const float cz = float(iz + k);
                const float px = cx + hash31(cx, cy, cz);
                const float py = cy + hash31(cx + 19.f, cy + 47.f, cz + 3.f);
                const float pz = cz + hash31(cx + 7.f, cy + 13.f, cz + 29.f);
                const float dx = x - px;
                const float dy = y - py;
                const float dz = z - pz;
                f1             = std::min(f1, std::sqrt(dx * dx + dy * dy + dz * dz));
            }
        }
    }
    return clamp01(1.f - f1);
}

float Math::bezierQuadratic(float t, float p0, float p1, float p2) const {
    t       = clamp01(t);
    float u = 1.f - t;
    return u * u * p0 + 2.f * u * t * p1 + t * t * p2;
}

float Math::bezierCubic(float t, float p0, float p1, float p2, float p3) const {
    t        = clamp01(t);
    float u  = 1.f - t;
    float uu = u * u;
    float tt = t * t;
    return uu * u * p0 + 3.f * uu * t * p1 + 3.f * u * tt * p2 + tt * t * p3;
}

float Math::bezierQuadratic2X(float t, float x0, float /*y0*/, float x1, float /*y1*/, float x2,
                              float /*y2*/) const {
    return bezierQuadratic(t, x0, x1, x2);
}

float Math::bezierQuadratic2Y(float t, float /*x0*/, float y0, float /*x1*/, float y1, float /*x2*/,
                              float y2) const {
    return bezierQuadratic(t, y0, y1, y2);
}

float Math::bezierCubic2X(float t, float x0, float /*y0*/, float x1, float /*y1*/, float x2,
                          float /*y2*/, float x3, float /*y3*/) const {
    return bezierCubic(t, x0, x1, x2, x3);
}

float Math::bezierCubic2Y(float t, float /*x0*/, float y0, float /*x1*/, float y1, float /*x2*/,
                          float y2, float /*x3*/, float y3) const {
    return bezierCubic(t, y0, y1, y2, y3);
}

void Math::expose(ssq::Table &table) {
    auto cls = table.addClass(name, Math::create, false);
    expose(cls);

    auto v2 = table.addClass<Vec2>(
        "Vec2", std::function<Vec2 *()>([]() -> Vec2 * { return nullptr; }), true);
    v2.addFunc("getX", &Vec2::getX);
    v2.addFunc("getY", &Vec2::getY);
    v2.addFunc("setX", &Vec2::setX);
    v2.addFunc("setY", &Vec2::setY);
    v2.addFunc("set", &Vec2::set);
    v2.addFunc("length", &Vec2::length);
    v2.addFunc("lengthSquared", &Vec2::lengthSquared);
    v2.addFunc("normalize", &Vec2::normalize);
    v2.addFunc("normalized", &Vec2::normalized);
    v2.addFunc("dot", &Vec2::dot);
    v2.addFunc("cross", &Vec2::cross);
    v2.addFunc("distanceTo", &Vec2::distanceTo);
    v2.addFunc("angle", &Vec2::angle);
    v2.addFunc("add", &Vec2::add);
    v2.addFunc("sub", &Vec2::sub);
    v2.addFunc("scale", &Vec2::scale);
    v2.addFunc("lerpTo", &Vec2::lerpTo);
    v2.addFunc("clone", &Vec2::clone);

    auto v3 = table.addClass<Vec3>(
        "Vec3", std::function<Vec3 *()>([]() -> Vec3 * { return nullptr; }), true);
    v3.addFunc("getX", &Vec3::getX);
    v3.addFunc("getY", &Vec3::getY);
    v3.addFunc("getZ", &Vec3::getZ);
    v3.addFunc("setX", &Vec3::setX);
    v3.addFunc("setY", &Vec3::setY);
    v3.addFunc("setZ", &Vec3::setZ);
    v3.addFunc("set", &Vec3::set);
    v3.addFunc("length", &Vec3::length);
    v3.addFunc("lengthSquared", &Vec3::lengthSquared);
    v3.addFunc("normalize", &Vec3::normalize);
    v3.addFunc("normalized", &Vec3::normalized);
    v3.addFunc("dot", &Vec3::dot);
    v3.addFunc("cross", &Vec3::cross);
    v3.addFunc("distanceTo", &Vec3::distanceTo);
    v3.addFunc("add", &Vec3::add);
    v3.addFunc("sub", &Vec3::sub);
    v3.addFunc("scale", &Vec3::scale);
    v3.addFunc("lerpTo", &Vec3::lerpTo);
    v3.addFunc("clone", &Vec3::clone);

    auto m4 = table.addClass<Mat4>(
        "Mat4", std::function<Mat4 *()>([]() -> Mat4 * { return nullptr; }), true);
    m4.addFunc("identity", &Mat4::identity);
    m4.addFunc("translate", &Mat4::translate);
    m4.addFunc("rotateX", &Mat4::rotateX);
    m4.addFunc("rotateY", &Mat4::rotateY);
    m4.addFunc("rotateZ", &Mat4::rotateZ);
    m4.addFunc("scale", &Mat4::scale);
    m4.addFunc("multiply", &Mat4::multiply);
    m4.addFunc("multiplied", &Mat4::multiplied);
    m4.addFunc("transformVec3", &Mat4::transformVec3);
    m4.addFunc("transformPoint2", &Mat4::transformPoint2);
    m4.addFunc("get", &Mat4::get);
    m4.addFunc("set", &Mat4::set);
    m4.addFunc("clone", &Mat4::clone);
}

void Math::expose(ssq::Class &cls) {
    cls.addFunc("getName", &Math::getName);
    cls.addFunc("newVec2", &Math::newVec2);
    cls.addFunc("newVec3", &Math::newVec3);
    cls.addFunc("newMat4", &Math::newMat4);
    cls.addFunc("newMat4Translation", &Math::newMat4Translation);
    cls.addFunc("newMat4Scale", &Math::newMat4Scale);
    cls.addFunc("newMat4RotationZ", &Math::newMat4RotationZ);

    cls.addFunc("clamp", &Math::clamp);
    cls.addFunc("lerp", &Math::lerp);
    cls.addFunc("smoothstep", &Math::smoothstep);
    cls.addFunc("smoothMax", &Math::smoothMax);
    cls.addFunc("remap", &Math::remap);
    cls.addFunc("degToRad", &Math::degToRad);
    cls.addFunc("radToDeg", &Math::radToDeg);
    cls.addFunc("sign", &Math::sign);
    cls.addFunc("fract", &Math::fract);
    cls.addFunc("approach", &Math::approach);
    cls.addFunc("wrap", &Math::wrap);
    cls.addFunc("pingPong", &Math::pingPong);
    cls.addFunc("inverseLerp", &Math::inverseLerp);
    cls.addFunc("smootherstep", &Math::smootherstep);
    cls.addFunc("bias", &Math::bias);
    cls.addFunc("gain", &Math::gain);
    cls.addFunc("ease", &Math::ease);
    cls.addFunc("step", &Math::step);
    cls.addFunc("quantize", &Math::quantize);
    cls.addFunc("snap", &Math::snap);

    cls.addFunc("length2", &Math::length2);
    cls.addFunc("length3", &Math::length3);
    cls.addFunc("distance2", &Math::distance2);
    cls.addFunc("distance3", &Math::distance3);
    cls.addFunc("dot2", &Math::dot2);
    cls.addFunc("dot3", &Math::dot3);
    cls.addFunc("cross2", &Math::cross2);
    cls.addFunc("angle2", &Math::angle2);
    cls.addFunc("angleBetween2", &Math::angleBetween2);
    cls.addFunc("lerpAngle", &Math::lerpAngle);
    cls.addFunc("normalize2X", &Math::normalize2X);
    cls.addFunc("normalize2Y", &Math::normalize2Y);
    cls.addFunc("normalize3X", &Math::normalize3X);
    cls.addFunc("normalize3Y", &Math::normalize3Y);
    cls.addFunc("normalize3Z", &Math::normalize3Z);
    cls.addFunc("steeringSeek2", &Math::steeringSeek2);
    cls.addFunc("steeringSeek3", &Math::steeringSeek3);
    cls.addFunc("steeringFlee2", &Math::steeringFlee2);
    cls.addFunc("steeringFlee3", &Math::steeringFlee3);
    cls.addFunc("steeringArrive2", &Math::steeringArrive2);
    cls.addFunc("steeringArrive3", &Math::steeringArrive3);
    cls.addFunc("steeringSeparation2", &Math::steeringSeparation2);
    cls.addFunc("steeringSeparation3", &Math::steeringSeparation3);
    cls.addFunc("steeringPathTarget2", &Math::steeringPathTarget2);
    cls.addFunc("steeringPathTarget3", &Math::steeringPathTarget3);
    cls.addFunc("steeringAvoid2", &Math::steeringAvoid2);
    cls.addFunc("steeringAvoid3", &Math::steeringAvoid3);
    cls.addFunc("rotate2X", &Math::rotate2X);
    cls.addFunc("rotate2Y", &Math::rotate2Y);
    cls.addFunc("polarX", &Math::polarX);
    cls.addFunc("polarY", &Math::polarY);
    cls.addFunc("cartesianRadius", &Math::cartesianRadius);
    cls.addFunc("cartesianAngle", &Math::cartesianAngle);
    cls.addFunc("pointInCircle", &Math::pointInCircle);
    cls.addFunc("pointInRect", &Math::pointInRect);
    cls.addFunc("circlesOverlap", &Math::circlesOverlap);
    cls.addFunc("rectsOverlap", &Math::rectsOverlap);
    cls.addFunc("circleRectOverlap", &Math::circleRectOverlap);
    cls.addFunc("segmentsIntersect", &Math::segmentsIntersect);
    cls.addFunc("raycastCircle2", &Math::raycastCircle2);
    cls.addFunc("raycastRect2", &Math::raycastRect2);
    cls.addFunc("closestPointOnSegment2X", &Math::closestPointOnSegment2X);
    cls.addFunc("closestPointOnSegment2Y", &Math::closestPointOnSegment2Y);
    cls.addFunc("pointInSphere", &Math::pointInSphere);
    cls.addFunc("pointInBox", &Math::pointInBox);
    cls.addFunc("spheresOverlap", &Math::spheresOverlap);
    cls.addFunc("boxesOverlap", &Math::boxesOverlap);
    cls.addFunc("raycastSphere", &Math::raycastSphere);
    cls.addFunc("raycastBox", &Math::raycastBox);
    cls.addFunc("raycastPlane", &Math::raycastPlane);
    cls.addFunc("closestPointOnSegment3X", &Math::closestPointOnSegment3X);
    cls.addFunc("closestPointOnSegment3Y", &Math::closestPointOnSegment3Y);
    cls.addFunc("closestPointOnSegment3Z", &Math::closestPointOnSegment3Z);
    cls.addFunc("bilinear", &Math::bilinear);

    cls.addFunc("setRandomSeed", &Math::setRandomSeed);
    cls.addFunc("setRandomSeedFromTime", &Math::setRandomSeedFromTime);
    cls.addFunc("getRandomSeed", &Math::getRandomSeed);
    cls.addFunc("random", &Math::random);
    cls.addFunc("randomRange", &Math::randomRange);
    cls.addFunc("randomInt", &Math::randomInt);
    cls.addFunc("randomGaussian", &Math::randomGaussian);

    cls.addFunc("hash1", &Math::hash1);
    cls.addFunc("hash2", &Math::hash2);
    cls.addFunc("hash3", &Math::hash3);

    cls.addFunc("noise1", &Math::noise1);
    cls.addFunc("noise2", &Math::noise2);
    cls.addFunc("noise3", &Math::noise3);
    cls.addFunc("simplex1", &Math::simplex1);
    cls.addFunc("simplex2", &Math::simplex2);
    cls.addFunc("simplex3", &Math::simplex3);
    cls.addFunc("perlin2", &Math::perlin2);
    cls.addFunc("perlin3", &Math::perlin3);
    cls.addFunc("white2", &Math::white2);
    cls.addFunc("value2", &Math::value2);
    cls.addFunc("fbm2", &Math::fbm2);
    cls.addFunc("fbm3", &Math::fbm3);
    cls.addFunc("ridged2", &Math::ridged2);
    cls.addFunc("ridged3", &Math::ridged3);
    cls.addFunc("turbulence2", &Math::turbulence2);
    cls.addFunc("billow2", &Math::billow2);
    cls.addFunc("voronoi2", &Math::voronoi2);
    cls.addFunc("voronoiEdge2", &Math::voronoiEdge2);
    cls.addFunc("worley2", &Math::worley2);
    cls.addFunc("warpNoise2", &Math::warpNoise2);
    cls.addFunc("warpNoise2Deep", &Math::warpNoise2Deep);
    cls.addFunc("voronoiF2_2", &Math::voronoiF2_2);
    cls.addFunc("worleyManhattan2", &Math::worleyManhattan2);
    cls.addFunc("worleyChebyshev2", &Math::worleyChebyshev2);
    cls.addFunc("worleySmooth2", &Math::worleySmooth2);
    cls.addFunc("curlNoise2X", &Math::curlNoise2X);
    cls.addFunc("curlNoise2Y", &Math::curlNoise2Y);
    cls.addFunc("hexDistance2", &Math::hexDistance2);
    cls.addFunc("hexEdge2", &Math::hexEdge2);
    cls.addFunc("gyroid3", &Math::gyroid3);
    cls.addFunc("gyroidFbm3", &Math::gyroidFbm3);
    cls.addFunc("swiss2", &Math::swiss2);
    cls.addFunc("hybrid2", &Math::hybrid2);
    cls.addFunc("jordan2", &Math::jordan2);
    cls.addFunc("gabor2", &Math::gabor2);
    cls.addFunc("gaborFbm2", &Math::gaborFbm2);
    cls.addFunc("valueDx2", &Math::valueDx2);
    cls.addFunc("valueDy2", &Math::valueDy2);
    cls.addFunc("valueSlope2", &Math::valueSlope2);
    cls.addFunc("isoLine2", &Math::isoLine2);
    cls.addFunc("banding2", &Math::banding2);
    cls.addFunc("fbmColor2", &Math::fbmColor2);
    cls.addFunc("white3", &Math::white3);
    cls.addFunc("value3", &Math::value3);
    cls.addFunc("worley3", &Math::worley3);

    cls.addFunc("bezierQuadratic", &Math::bezierQuadratic);
    cls.addFunc("bezierCubic", &Math::bezierCubic);
    cls.addFunc("bezierQuadratic2X", &Math::bezierQuadratic2X);
    cls.addFunc("bezierQuadratic2Y", &Math::bezierQuadratic2Y);
    cls.addFunc("bezierCubic2X", &Math::bezierCubic2X);
    cls.addFunc("bezierCubic2Y", &Math::bezierCubic2Y);
}

}  // namespace eve::math
