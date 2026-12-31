#pragma once
#include <string>
namespace eve::physics::detail {
// Topology is immutable for the lifetime of a cloth. Compile only its solver paths
// so Metal does not have to lower both contact traversals into the same pipeline.
inline std::string layeredClothKernel(bool indexed) {
    return std::string("#version 450\n#define CLOTH_INDEXED ") + (indexed ? "1" : "0") + R"glsl(
layout(local_size_x = 64) in;
layout(binding = 0) readonly buffer A { vec4 a[]; };
layout(binding = 1) writeonly buffer B { vec4 b[]; };
layout(binding = 2) buffer H { vec4 history[]; };
layout(binding = 3) buffer L { vec4 links[]; };
layout(binding = 4) buffer Heads { uint heads[]; };
struct Ref {
    ivec4 cellID;
    uvec4 next;
};
layout(binding = 5) buffer Refs { Ref refs[]; };
layout(binding = 6) buffer Stats { uint stats[]; };
layout(binding = 7) buffer Output { float vertices[]; };
layout(push_constant) uniform Params { float d[32]; }
pc;
const uint NONE = 0xffffffffu;
uint       N() { return uint(pc.d[1]); }
uint       C() { return uint(pc.d[2]); }
uint R() { return uint(pc.d[3]); }
bool indexedMesh() { return CLOTH_INDEXED != 0; }
uint beginLink(uint i) { return indexedMesh() ? uint(links[2 * i].x) : i * 12; }
uint endLink(uint i) { return indexedMesh() ? uint(links[2 * i].y) : i * 12 + 12; }
uint beginFace(uint i) { return uint(links[2 * i].w); }
uint endFace(uint i) { return uint(links[2 * i + 1].x); }
uint layer(uint i) {
    if (indexedMesh())
        return uint(links[2 * i].z);
    return i / (C() * R());
}
uvec3 triangle(uint id) {
    if (indexedMesh())
        return uvec3(links[2 * N() + id].xyz);
    uint per = (C() - 1) * (R() - 1) * 2, sheet = id / per, local = id % per, cell = local / 2;
    uint t = sheet * C() * R() + (cell / (C() - 1)) * C() + cell % (C() - 1);
    return local % 2 == 0 ? uvec3(t, t + C(), t + 1) : uvec3(t + C(), t + C() + 1, t + 1);
}
ivec3 cellOf(vec3 p) { return ivec3(floor(p / pc.d[24])); }
uint bucket(ivec3 c) {
    uvec3 u = uvec3(c);
    return ((u.x * 73856093u) ^ (u.y * 19349663u) ^ (u.z * 83492791u)) & (uint(pc.d[19]) - 1);
}
void insertRef(uint slot, ivec3 cell, uint id) {
    refs[slot].cellID = ivec4(cell, int(id));
    refs[slot].next   = uvec4(atomicExchange(heads[bucket(cell)], slot), 0, 0, 0);
}
// All broad-phase boxes include the substep trajectory. Never use end-pose boxes for CCD.
void pointBounds(uint i, out ivec3 lo, out ivec3 hi) {
    lo = cellOf(min(a[i].xyz, history[i].xyz) - vec3(pc.d[6]));
    hi = cellOf(max(a[i].xyz, history[i].xyz) + vec3(pc.d[6]));
}
void bounds(uint t, out ivec3 lo, out ivec3 hi) {
    uvec3 ids = triangle(t);
    lo        = ivec3(2147483647);
    hi        = ivec3(-2147483647);
    for (uint k = 0; k < 3; k++) {
        ivec3 l, h;
        pointBounds(ids[k], l, h);
        lo = min(lo, l);
        hi = max(hi, h);
    }
}
bool boundedCells(ivec3 lo, ivec3 hi) {
    vec3 span = vec3(hi) - vec3(lo) + 1;
    return all(greaterThan(span, vec3(0))) && all(lessThanEqual(span, vec3(64))) && span.x * span.y * span.z <= 64;
}
void insertBox(uint id, ivec3 lo, ivec3 hi) {
    if (!boundedCells(lo, hi)) {
        atomicOr(stats[1], 1);
        atomicAdd(stats[3], 1);
        return;
    }
    for (int z = lo.z; z <= hi.z; z++)
        for (int y = lo.y; y <= hi.y; y++)
            for (int x = lo.x; x <= hi.x; x++) {
                uint slot = atomicAdd(stats[0], 1);
                if (slot >= uint(pc.d[20])) {
                    atomicOr(stats[1], 1);
                    atomicAdd(stats[3], 1);
                    continue;
                }
                insertRef(slot, ivec3(x, y, z), id);
            }
}
bool allowed(uint p, uint q) {
    if (layer(p) != layer(q)) return pc.d[16] > 0.5;
    if (pc.d[18] < 0.5) return false;
    if(indexedMesh()){
        if (p == q)
            return false;
        for (uint k = beginLink(p); k < endLink(p); ++k)
            if (uint(links[k].x) == q)
                return false;
        return true;
    }
    int dr = abs(int((p % (C() * R())) / C()) - int((q % (C() * R())) / C()));
    int dc = abs(int(p % C()) - int(q % C()));
    return dr > 2 || dc > 2;
}
vec3 at(uint i, float t) { return mix(history[i].xyz, a[i].xyz, t); }
// A unique triangle owns each topological edge, including boundary edges.
uint edgeOwner(uvec2 e) {
    uint low = min(e.x, e.y), high = max(e.x, e.y), r = (low % (C() * R())) / C(), c = low % C();
    uint sheet = layer(low) * (C() - 1) * (R() - 1) * 2;
    if (high / C() == low / C())
        return sheet + (r < R() - 1 ? (r * (C() - 1) + c) * 2 : ((r - 1) * (C() - 1) + c) * 2 + 1);
    if (high - low == C()) return sheet + (c < C() - 1 ? (r * (C() - 1) + c) * 2 : (r * (C() - 1) + c - 1) * 2 + 1);
    return sheet + (r * (C() - 1) + c - 1) * 2;
}
uvec2 triangleEdge(uint t, uint k) {
    uvec3 v = triangle(t);
    return uvec2(v[k], v[(k + 1) % 3]);
}
void edgeBounds(uvec2 e, out ivec3 lo, out ivec3 hi) {
    ivec3 l, h;
    pointBounds(e.x, lo, hi);
    pointBounds(e.y, l, h);
    lo = min(lo, l);
    hi = max(hi, h);
}
vec3 closestWeights(vec3 p, vec3 x, vec3 y, vec3 z) {
    vec3  ab = y - x, ac = z - x, ap = p - x;
    float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return vec3(1, 0, 0);
    vec3  bp = p - y;
    float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return vec3(0, 1, 0);
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) {
        float v = d1 / max(d1 - d3, 1e-20);
        return vec3(1 - v, v, 0);
    }
    vec3  cp = p - z;
    float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return vec3(0, 0, 1);
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) {
        float w = d2 / max(d2 - d6, 1e-20);
        return vec3(1 - w, 0, w);
    }
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 - d3 >= 0 && d5 - d6 >= 0) {
        float w = (d4 - d3) / max(d4 - d3 + d5 - d6, 1e-20);
        return vec3(0, 1 - w, w);
    }
    float det = va + vb + vc;
    if (abs(det) < 1e-20) return vec3(1, 0, 0);
    return vec3(1 - (vb + vc) / det, vb / det, vc / det);
}
// Conservative advancement uses a Lipschitz bound on relative vertex displacement.
// The iteration cap returns a conservative contact instead of silently missing a crossing.
// This is tolerance-bounded float CCD, not an exact arithmetic intersection predicate.
float pointSample(uint point, uvec3 ids, float time, out vec3 weights, out vec3 delta) {
    vec3 x = at(ids.x, time), y = at(ids.y, time), z = at(ids.z, time), p = at(point, time);
    weights = closestWeights(p, x, y, z);
    delta   = p - x * weights.x - y * weights.y - z * weights.z;
    return length(delta);
}
bool contact(uint point, uint t, out vec3 weights, out vec3 impulse) {
    uvec3 ids = triangle(t);
    for (uint k = 0; k < 3; k++)
        if (!allowed(point, ids[k])) return false;
    vec3  velocity = a[point].xyz - history[point].xyz;
    float speed    = 0;
    for (uint k = 0; k < 3; k++) speed = max(speed, length(velocity - (a[ids[k]].xyz - history[ids[k]].xyz)));
    float h = pc.d[6], tolerance = max(h * 1e-4, 1e-7), time = 0;
    vec3  delta;
    float dist = pointSample(point, ids, 0, weights, delta);
    // Retain the starting side even if a contact-shell point crosses this substep.
    if (dist > h + tolerance) {
        for (int step = 0; step < 64; step++) {
            if (dist <= h + tolerance) break;
            if (speed < 1e-12) return false;
            float advance = 0.9 * (dist - h) / speed;
            if (time + advance > 1) return false;
            time += advance;
            dist = pointSample(point, ids, time, weights, delta);
        }
    }
    vec3 normal;
    if (dist > 1e-8)
        normal = delta / dist;
    else {
        normal = cross(at(ids.y, time) - at(ids.x, time), at(ids.z, time) - at(ids.x, time));
        if (dot(normal, normal) < 1e-20) return false;
        normal     = normalize(normal);
        vec3 oldcp = vec3(0);
        for (uint k = 0; k < 3; k++) oldcp += history[ids[k]].xyz * weights[k];
        float side = dot(history[point].xyz - oldcp, normal);
        if (abs(side) < 1e-8) side = layer(point) > layer(ids.x) ? 1 : -1;
        normal *= side >= 0 ? 1 : -1;
    }
    vec3  separation = a[point].xyz, rel = velocity;
    float denom = a[point].w;
    for (uint k = 0; k < 3; k++) {
        separation -= a[ids[k]].xyz * weights[k];
        rel -= (a[ids[k]].xyz - history[ids[k]].xyz) * weights[k];
        denom += a[ids[k]].w * weights[k] * weights[k];
    }
    float depth = h - dot(separation, normal);
    if (depth <= 0 || denom < 1e-12) return false;
    vec3 tangent = rel - normal * dot(rel, normal);
    tangent *= min(1.0, pc.d[17] * depth / max(length(tangent), 1e-8));
    impulse = (normal * depth - tangent) / denom;
    return true;
}
vec2 segmentWeights(vec3 x, vec3 y, vec3 u, vec3 v) {
    vec3  d = y - x, e = v - u, r = x - u;
    float aa = dot(d, d), bb = dot(d, e), cc = dot(e, e), dd = dot(d, r), ee = dot(e, r);
    float s = 0, t = 0;
    if (aa <= 1e-20)
        t = cc > 1e-20 ? clamp(ee / cc, 0, 1) : 0;
    else if (cc <= 1e-20)
        s = clamp(-dd / aa, 0, 1);
    else {
        float det = aa * cc - bb * bb;
        s         = det > 1e-20 ? clamp((bb * ee - cc * dd) / det, 0, 1) : 0;
        t         = (bb * s + ee) / cc;
        if (t < 0) {
            t = 0;
            s = clamp(-dd / aa, 0, 1);
        } else if (t > 1) {
            t = 1;
            s = clamp((bb - dd) / aa, 0, 1);
        }
    }
    return vec2(s, t);
}
float edgeSample(uvec2 e, uvec2 f, float time, out vec2 weights, out vec3 delta) {
    vec3 x = at(e.x, time), y = at(e.y, time), u = at(f.x, time), v = at(f.y, time);
    weights = segmentWeights(x, y, u, v);
    delta   = mix(x, y, weights.x) - mix(u, v, weights.y);
    return length(delta);
}
bool orderedEdgeContact(uvec2 e, uvec2 f, out vec2 weights, out vec3 impulse) {
    for (uint j = 0; j < 2; j++)
        for (uint k = 0; k < 2; k++)
            if (!allowed(e[j], f[k])) return false;
    float speed = 0;
    for (uint j = 0; j < 2; j++)
        for (uint k = 0; k < 2; k++)
            speed = max(speed, length((a[e[j]].xyz - history[e[j]].xyz) - (a[f[k]].xyz - history[f[k]].xyz)));
    float h = pc.d[6], tolerance = max(h * 1e-4, 1e-7), time = 0;
    vec3  delta;
    float dist = edgeSample(e, f, 0, weights, delta);
    if (dist > h + tolerance)
        for (int step = 0; step < 64; step++) {
            if (dist <= h + tolerance) break;
            if (speed < 1e-12) return false;
            float advance = 0.9 * (dist - h) / speed;
            if (time + advance > 1) return false;
            time += advance;
            dist = edgeSample(e, f, time, weights, delta);
        }
    vec3 normal;
    if (dist > 1e-8)
        normal = delta / dist;
    else {
        normal =
            mix(history[e.x].xyz, history[e.y].xyz, weights.x) - mix(history[f.x].xyz, history[f.y].xyz, weights.y);
        if (dot(normal, normal) < 1e-20) normal = cross(at(e.y, time) - at(e.x, time), at(f.y, time) - at(f.x, time));
        if (dot(normal, normal) < 1e-20) return false;
        normal = normalize(normal);
    }
    vec2  ew = vec2(1 - weights.x, weights.x), fw = vec2(1 - weights.y, weights.y);
    float denom      = 0;
    vec3  separation = vec3(0), rel = vec3(0);
    for (uint k = 0; k < 2; k++) {
        denom += a[e[k]].w * ew[k] * ew[k] + a[f[k]].w * fw[k] * fw[k];
        separation += a[e[k]].xyz * ew[k] - a[f[k]].xyz * fw[k];
        rel += (a[e[k]].xyz - history[e[k]].xyz) * ew[k] - (a[f[k]].xyz - history[f[k]].xyz) * fw[k];
    }
    float depth = h - dot(separation, normal);
    if (depth <= 0 || denom < 1e-12) return false;
    vec3 tangent = rel - normal * dot(rel, normal);
    tangent *= min(1.0, pc.d[17] * depth / max(length(tangent), 1e-8));
    impulse = (normal * depth - tangent) / denom;
    return true;
}
// Both endpoint gathers evaluate the same ordered pair. This also fixes the
// closest-point ambiguity for parallel/degenerate segments and keeps reactions paired.
bool edgeContact(uvec2 e, uvec2 f, out vec2 weights, out vec3 impulse) {
    if (min(e.x, e.y) < min(f.x, f.y)) return orderedEdgeContact(e, f, weights, impulse);
    bool hit = orderedEdgeContact(f, e, weights, impulse);
    weights  = weights.yx;
    impulse  = -impulse;
    return hit;
}
// Block row-sum bound in mass-scaled coordinates. Every participant in a
// constraint uses the same denominator; one global scale preserves paired reactions.
float pointRow(uint point, uint t, vec3 w, float ownMass, float coefficient) {
    uvec3 ids   = triangle(t);
    float denom = a[point].w, total = sqrt(a[point].w);
    for (uint k = 0; k < 3; k++) {
        denom += a[ids[k]].w * w[k] * w[k];
        total += sqrt(a[ids[k]].w) * abs(w[k]);
    }
    return sqrt(ownMass) * abs(coefficient) * total / max(denom, 1e-12);
}
float edgeRow(uint i, uvec2 e, uvec2 f, vec2 w) {
    vec2  ew = vec2(1 - w.x, w.x), fw = vec2(1 - w.y, w.y);
    float denom = 0, total = 0;
    for (uint k = 0; k < 2; k++) {
        denom += a[e[k]].w * ew[k] * ew[k] + a[f[k]].w * fw[k] * fw[k];
        total += sqrt(a[e[k]].w) * ew[k] + sqrt(a[f[k]].w) * fw[k];
    }
    return sqrt(a[i].w) * (i == e.x ? ew.x : ew.y) * total / max(denom, 1e-12);
}
vec4 outgoing(uint i) {
    vec4 sum = vec4(0);
    vec3 w, j;
    if (stats[1] != 0) {
        for (uint t = 0; t < uint(pc.d[21]); t++)
            if (contact(i, t, w, j)) {
                sum += vec4(j * a[i].w, pointRow(i, t, w, a[i].w, 1));
                atomicAdd(stats[2], 1);
            }
    } else {
        ivec3 lo, hi;
        pointBounds(i, lo, hi);
        for (int z = lo.z; z <= hi.z; z++)
            for (int y = lo.y; y <= hi.y; y++)
                for (int x = lo.x; x <= hi.x; x++) {
                    ivec3 cell = ivec3(x, y, z);
                    uint  slot = heads[bucket(cell)];
                    while (slot != NONE) {
                        ivec4 ref = refs[slot].cellID;
                        ivec3 tl, th;
                        if (uint(ref.w) >= N())
                            bounds(uint(ref.w) - N(), tl, th);
                        else
                            tl = lo;
                        if (all(equal(ref.xyz, cell)) && uint(ref.w) >= N() && all(equal(cell, max(lo, tl))) &&
                            contact(i, uint(ref.w) - N(), w, j)) {
                            sum += vec4(j * a[i].w, pointRow(i, uint(ref.w) - N(), w, a[i].w, 1));
                            atomicAdd(stats[2], 1);
                        }
                        slot = refs[slot].next.x;
                    }
                }
    }
    return sum;
}
vec4 incomingTriangle(uint i, uint t) {
    uvec3 ids    = triangle(t);
    int   corner = ids.x == i ? 0 : (ids.y == i ? 1 : (ids.z == i ? 2 : -1));
    if (corner < 0) return vec4(0);
    vec4  sum = vec4(0);
    vec3  w, j;
    ivec3 lo, hi;
    bounds(t, lo, hi);
    if (stats[1] != 0) {
        for (uint point = 0; point < N(); point++)
            if (contact(point, t, w, j)) sum += vec4(-j * w[corner] * a[i].w, pointRow(point, t, w, a[i].w, w[corner]));
    } else {
        for (int z = lo.z; z <= hi.z; z++)
            for (int y = lo.y; y <= hi.y; y++)
                for (int x = lo.x; x <= hi.x; x++) {
                    ivec3 cell = ivec3(x, y, z);
                    uint  slot = heads[bucket(cell)];
                    while (slot != NONE) {
                        ivec4 ref = refs[slot].cellID;
                        ivec3 pl, ph;
                        if (uint(ref.w) < N())
                            pointBounds(uint(ref.w), pl, ph);
                        else
                            pl = lo;
                        if (all(equal(ref.xyz, cell)) && uint(ref.w) < N() && all(equal(cell, max(lo, pl))) &&
                            contact(uint(ref.w), t, w, j))
                            sum += vec4(-j * w[corner] * a[i].w, pointRow(uint(ref.w), t, w, a[i].w, w[corner]));
                        slot = refs[slot].next.x;
                    }
                }
    }
    return sum;
}
vec4 edgeAgainstTriangle(uint i, uvec2 e, uint t) {
    vec4 sum = vec4(0);
    if (indexedMesh() && pc.d[18] < 0.5 && layer(e.x) == layer(triangle(t).x)) return sum;
    vec3 j;
    vec2 w;
    for (uint k = 0; k < 3; k++) {
        uvec2 f = triangleEdge(t, k);
        if (indexedMesh() ? (uint(links[2*N()+t].w) & (1u<<k))==0u : edgeOwner(f)!=t) continue;
        // Conservative swept segment AABBs before the costly continuous contact solve.
        if (indexedMesh()) {
            vec3 el = min(min(a[e.x].xyz, a[e.y].xyz), min(history[e.x].xyz, history[e.y].xyz));
            vec3 eh = max(max(a[e.x].xyz, a[e.y].xyz), max(history[e.x].xyz, history[e.y].xyz));
            vec3 fl = min(min(a[f.x].xyz, a[f.y].xyz), min(history[f.x].xyz, history[f.y].xyz));
            vec3 fh = max(max(a[f.x].xyz, a[f.y].xyz), max(history[f.x].xyz, history[f.y].xyz));
            if (any(greaterThan(max(el - fh, fl - eh), vec3(pc.d[6] * 1.001 + 1e-7)))) continue;
        }
        if (edgeContact(e, f, w, j)) {
            sum += vec4(j * a[i].w * (i == e.x ? 1 - w.x : w.x), edgeRow(i, e, f, w));
            if (i == min(e.x, e.y) && min(e.x, e.y) < min(f.x, f.y))
                atomicAdd(stats[2], 1);
        }
    }
    return sum;
}
vec4 edgeCorrection(uint i, uvec2 e) {
    vec4 sum = vec4(0);
    if (stats[1] != 0) {
        for (uint t = 0; t < uint(pc.d[21]); t++) sum += edgeAgainstTriangle(i, e, t);
    } else {
        ivec3 lo, hi;
        edgeBounds(e, lo, hi);
        // Edge boxes can cover more cells than either endpoint or a triangle.
        if (!boundedCells(lo, hi)) {
            for (uint t = 0; t < uint(pc.d[21]); t++) sum += edgeAgainstTriangle(i, e, t);
        } else
            for (int z = lo.z; z <= hi.z; z++)
                for (int y = lo.y; y <= hi.y; y++)
                    for (int x = lo.x; x <= hi.x; x++) {
                        ivec3 cell = ivec3(x, y, z);
                        uint  slot = heads[bucket(cell)];
                        while (slot != NONE) {
                            ivec4 ref = refs[slot].cellID;
                            if (uint(ref.w) >= N() && all(equal(ref.xyz, cell))) {
                                uint  t = uint(ref.w) - N();
                                ivec3 tl, th;
                                bounds(t, tl, th);
                                if (all(equal(cell, max(lo, tl)))) sum += edgeAgainstTriangle(i, e, t);
                            }
                            slot = refs[slot].next.x;
                        }
                    }
    }
    return sum;
}
vec3 worldPoint(vec3 v) {
    vec4 pose = links[uint(pc.d[25])];
    float c = cos(pose.w), s = sin(pose.w);
    return pose.xyz + vec3(c*v.x+s*v.z, v.y, c*v.z-s*v.x);
}
// The guide bounds XPBD travel around a moving meridian. Do not change
// structural rest lengths. The waist follows the rigid root exactly.
vec3 motionCenter(uint i, out float travel) {
    vec3 v = links[uint(pc.d[29]) + i].xyz;
    vec4 guide = links[uint(pc.d[25])+17];
    travel = pc.d[30];
    if (guide.y > 0.0) {
        float drop = clamp(guide.x-v.y, 0.0, guide.y);
        float w = drop/guide.y;
        float turn = guide.w*w;
        float c = cos(turn), s = sin(turn);
        vec2 d = v.xz;
        float radius = max(length(d), 1e-6);
        float pitch = guide.z*(0.45+0.55*w);
        float radial = drop*sin(pitch);
        v.xz = vec2(c*d.x+s*d.y,c*d.y-s*d.x)*(1.0+radial/radius);
        v.y += drop*(1.0-cos(pitch)) + 0.22*radial;
        travel = mix(0.002, links[uint(pc.d[25])+18].x, w);
    }
    return worldPoint(v);
}
vec3 bodyProject(vec3 p, uint i) {
    for (uint k=0; k<uint(pc.d[8]); ++k) {
        uint base = uint(pc.d[25])+1+2*k;
        vec4 ar = links[base];
        vec3 start = worldPoint(ar.xyz), axis = worldPoint(links[base+1].xyz)-start;
        vec3 nearest = start + axis*clamp(dot(p-start,axis)/max(1e-14,dot(axis,axis)),0.0,1.0);
        vec3 delta = p-nearest;
        float r = ar.w + pc.d[6]*(1.0+float(layer(i)));
        if (dot(delta,delta) < r*r) {
            vec3 fallback = abs(axis.y)>abs(axis.x) ? vec3(1,0,0) : vec3(0,1,0);
            vec3 n = dot(delta,delta)>1e-14 ? normalize(delta) :
                     (dot(axis,axis)>1e-14 ? normalize(cross(axis,fallback)) : fallback);
            p = nearest + n*r;
            atomicAdd(stats[5],1);
        }
    }
    return p;
}
// Incident facets supply local drag. Only the current particle reads its
// own history, since the prediction dispatch also updates history in place.
vec3 airLoad(uint i, vec3 relative, float drag, float dt) {
    vec3 force = vec3(0);
    float area = 0;
    for (uint k=beginFace(i); k<endFace(i); ++k) {
        uvec3 t = triangle(uint(links[k].x));
        vec3 n = cross(a[t.y].xyz-a[t.x].xyz, a[t.z].xyz-a[t.x].xyz);
        float size = length(n);
        float u = dot(relative,n)/max(size,1e-10);
        force += n*u*min(drag*abs(u),0.55/dt);
        area += size;
    }
    return force/max(area,1e-10);
}
// One-sided separation for registered layers. The current meridian rotates
// with the cloth, not the character. No tangential or common displacement target.
vec3 shellContact(uint i, vec3 p, float fraction) {
    uint stride=N()/uint(pc.d[4]);
    vec2 dir=p.xz-links[uint(pc.d[25])].xz;
    dir /= max(length(dir),1e-7);
    vec3 normal = normalize(vec3(dir.x,0.33,dir.y));
    uint rest=uint(pc.d[29]);
    for (int side=-1;side<=1;side+=2) {
        int j=int(i)+side*int(stride);
        if (j<0 || j>=int(N())) continue;
        vec3 r=links[rest+i].xyz;
        vec3 q=links[rest+uint(j)].xyz;
        float gap=abs(length(r.xz)-length(q.xz))*fraction;
        float sep=float(side)*dot(a[j].xyz-p,normal);
        if (gap>sep) p-=float(side)*normal*(gap-sep)*(a[i].w/(a[i].w+a[j].w));
    }
    return p;
}
float foldAngle(vec3 e, vec3 n, vec3 m) {
    return atan(dot(e,cross(n,m)),dot(n,m));
}
// Each hinge owns one multiplier. Vertex threads gather its corrections in mode 1.
void solveFold(uint i) {
    vec4 cfg=links[uint(pc.d[25])+20];
    if (i>=uint(cfg.y)) return;
    uint k=uint(cfg.x)+6*i;
    uvec4 id=uvec4(links[k]);
    vec4 x=a[id.x], y=a[id.y], z=a[id.z], w=a[id.w];
    vec3 e=y.xyz-x.xyz, u=z.xyz-x.xyz, v=w.xyz-x.xyz;
    vec3 n=cross(e,u), m=cross(v,e);
    float l2=dot(e,e), nn=dot(n,n), mm=dot(m,m);
    vec4 state=links[k+1];
    if (pc.d[26]>0.5) {
        uint r=uint(pc.d[29]);
        vec3 p=links[r+id.x].xyz, t=links[r+id.y].xyz-p;
        state.x=foldAngle(normalize(t),normalize(cross(t,links[r+id.z].xyz-p)),
                          normalize(cross(links[r+id.w].xyz-p,t)));
        state.y=0;
    }
    if (l2<1e-14 || min(nn,mm)<1e-20) {
        for (uint j=2;j<6;j++) links[k+j]=vec4(0);
        links[k+1]=state;
        return;
    }
    float len=sqrt(l2);
    float err=foldAngle(e/len,n*inversesqrt(nn),m*inversesqrt(mm))-state.x;
    err-=6.28318530718*round(err/6.28318530718);
    vec3 gc=-len*n/nn, gd=-len*m/mm;
    vec3 gb=-(dot(u,e)*gc+dot(v,e)*gd)/l2, ga=-gb-gc-gd;
    float alpha=cfg.z/(pc.d[0]*pc.d[0]);
    float mass=x.w*dot(ga,ga)+y.w*dot(gb,gb)+z.w*dot(gc,gc)+w.w*dot(gd,gd);
    float dl=-0.115*(err+alpha*state.y)/max(mass+alpha,1e-10);
    state.y+=dl;
    links[k+1]=state;
    links[k+2]=vec4(ga*(x.w*dl),0);
    links[k+3]=vec4(gb*(y.w*dl),0);
    links[k+4]=vec4(gc*(z.w*dl),0);
    links[k+5]=vec4(gd*(w.w*dl),0);
}
void main() {
    uint i = gl_GlobalInvocationID.x, mode = uint(pc.d[7]);
    if (mode == 7) { solveFold(i); return; }
    if (mode == 2) {
        if (i < uint(pc.d[19])) heads[i] = NONE;
        if (i == 0) {
            stats[0] = 0;
            stats[1] = 0;
            stats[4] = 0;
            if (pc.d[26] > 0.5) {
                stats[2] = 0;
                stats[3] = 0;
                stats[5] = 0;
            }
        }
        return;
    }
    if (mode == 3) {
        ivec3 lo, hi;
        if (i < N()) {
            pointBounds(i, lo, hi);
            insertBox(i, lo, hi);
        }
        if (i < uint(pc.d[21])) {
            bounds(i, lo, hi);
            insertBox(N() + i, lo, hi);
        }
        return;
    }
    if (i >= N()) return;
    vec4  p  = a[i];
    float dt = pc.d[0];
    vec4 fabric = vec4(1,0,0,0);
    if (indexedMesh()) fabric=links[uint(pc.d[25])+19];
    if (mode == 0) {
        vec3 old = p.xyz, v = (old - history[i].xyz) * (1.0 - pc.d[15]);
        p.w = history[i].w;
        if (p.w > 0) {
            vec3 wind=vec3(pc.d[12],pc.d[13],pc.d[14]);
            if(fabric.y>0) wind=airLoad(i,wind-v/dt,fabric.y,dt);
            p.xyz += v + (vec3(pc.d[9],pc.d[10],pc.d[11])+wind)*dt*dt;
        }
        if (indexedMesh() && p.w > 0) {
            float radius;
            p.xyz += (motionCenter(i,radius) - old) * (pc.d[31] * dt * dt);
        }
        if (indexedMesh() && p.w == 0) p.xyz = worldPoint(links[uint(pc.d[29])+i].xyz);
        history[i].xyz = old;
        for (uint k=beginLink(i);k<endLink(i);++k) links[k].w = 0;
    } else if (mode == 1 && p.w > 0) {
        vec3 correction  = vec3(0);
        bool folds=false;
        if (indexedMesh()) folds=links[uint(pc.d[25])+20].w>0;
        if (folds) {
            uint base=uint(links[2*i+1].w);
            uint count=uint(links[base].x);
            for (uint j=1;j<=count;++j) correction+=links[uint(links[base+j].x)].xyz;
        }
        float relaxation = indexedMesh() ? min(0.2, 1.5 / float(endLink(i) - beginLink(i))) : 0.2;
        for (uint slot = beginLink(i); slot < endLink(i); ++slot) {
            vec4 edge = links[slot];
            if (edge.x < 0 || (folds && edge.z>1e-5))
                continue;
            vec4 q      = a[uint(edge.x)];
            vec3  delta = p.xyz - q.xyz;
            float dist  = length(delta);
            if (dist < 1e-8) continue;
            if (fabric.w>0 && edge.z>1e-5) edge.z*=fabric.x;
            float alpha = edge.z * pc.d[22] / (dt * dt),
                  dl    = (-(dist - edge.y) - alpha * edge.w) / (p.w + q.w + alpha) * relaxation;
            links[slot].w += dl;
            correction += delta / dist * (p.w * dl);
        }
        p.xyz += correction;
        p.y = max(p.y, pc.d[27]);
    } else if (mode == 6) {
        vec4 correction = outgoing(i);
        if (p.w > 0 && indexedMesh()){
            for (uint slot = beginFace(i); slot < endFace(i); ++slot) {
                uint t = uint(links[slot].x);
                correction += incomingTriangle(i, t);
                uint mask = uint(links[2 * N() + t].w);
                for (uint k = 0; k < 3; ++k) {
                    uvec2 e = triangleEdge(t, k);
                    if ((e.x == i || e.y == i) && (mask & (1u << k)) != 0u)
                        correction += edgeCorrection(i, e);
                }
            }
        } else if (p.w > 0) {
            uint local = i % (C() * R()), row = local / C(), col = local % C();
            for (int rr = int(row) - 1; rr <= int(row); rr++)
                for (int cc = int(col) - 1; cc <= int(col); cc++) {
                    if (rr < 0 || cc < 0 || rr >= int(R()) - 1 || cc >= int(C()) - 1) continue;
                    uint t = (layer(i) * (C() - 1) * (R() - 1) + uint(rr) * (C() - 1) + uint(cc)) * 2;
                    correction += incomingTriangle(i, t) + incomingTriangle(i, t + 1);
                    for (uint tri = t; tri < t + 2; tri++)
                        for (uint k = 0; k < 3; k++) {
                            uvec2 e = triangleEdge(tri, k);
                            if ((e.x == i || e.y == i) && edgeOwner(e) == tri) correction += edgeCorrection(i, e);
                        }
                }
        }
        // Reuse the vertex output as scratch before the final packing dispatch.
        // No draw can consume it during update (same-queue, pre-pass contract).
        for (uint k = 0; k < 4; k++) vertices[i * 4 + k] = correction[k];
        atomicMax(stats[4], floatBitsToUint(correction.w));
        return;
    } else if (mode == 4) {
        if (p.w > 0) {
            float rowMax = uintBitsToFloat(stats[4]);
            float scale  = min(pc.d[23], 0.9 / (max(1.0, rowMax) * (1.0 + pc.d[17])));
            vec3 dx = vec3(vertices[i * 4], vertices[i * 4 + 1], vertices[i * 4 + 2]) * scale;
            // Near pinned corners a tiny barycentric weight can amplify a finite penetration.
            if (indexedMesh()) dx *= min(1.0, 0.2 * pc.d[6] / max(1e-12, length(dx)));
            p.xyz += dx;
            p.y = max(p.y, pc.d[27]);
        }
    } else if (mode == 5) {
        vec3 normal=vec3(0);
        vec2 uv;
        if (indexedMesh()) {
            uv = links[2 * i + 1].yz;
            for (uint slot = beginFace(i); slot < endFace(i); ++slot) {
                uvec3 f = triangle(uint(links[slot].x));
                normal += cross(a[f.y].xyz - a[f.x].xyz, a[f.z].xyz - a[f.x].xyz);
            }
        } else {
            uint local = i % (C() * R()), row = local / C(), col = local % C();
            uint left = col > 0 ? i - 1 : i, right = col + 1 < C() ? i + 1 : i, up = row > 0 ? i - C() : i,
                 down = row + 1 < R() ? i + C() : i;
            normal    = cross(a[down].xyz - a[up].xyz, a[right].xyz - a[left].xyz);
            uv        = vec2(float(col) / float(C() - 1), float(row) / float(R() - 1));
        }
        normal      = dot(normal, normal) > 1e-12 ? normalize(normal) : vec3(0, 1, 0);
        float t     = pc.d[4] > 1 ? float(layer(i)) / (pc.d[4] - 1) : 0;
        for (uint side = 0; side < 2; side++) {
            uint base = (i + side * N()) * 22;
            for (uint k = 0; k < 22; k++) vertices[base + k] = 0;
            for (uint k = 0; k < 3; k++) {
                vertices[base + k]     = p[k];
                vertices[base + 3 + k] = normal[k] * (side == 0 ? 1 : -1);
            }
            vertices[base + 6]  = uv.x;
            vertices[base + 7]  = uv.y;
            vertices[base + 14] = 0.2 + 0.7 * t;
            vertices[base + 15] = 0.65 - 0.3 * t;
            vertices[base + 16] = 0.9 - 0.65 * t;
            if (pc.d[28] < -1.5) {
                vec3 color = links[uint(pc.d[29]) + N() + i].xyz;
                float diffuse = 0.58 + 0.42 * abs(dot(normal, normalize(vec3(-0.65, 0.45, -0.7))));
                for (uint k=0; k<3; ++k) vertices[base+14+k] = color[k] * diffuse;
            }
            vertices[base + 17] = 1;
        }
        return;
    }
    if (indexedMesh() && p.w > 0 && pc.d[30] > 0) {
        float radius;
        vec3 rest = motionCenter(i,radius);
        vec3 offset = p.xyz - rest;
        p.xyz = rest + offset * min(1.0, radius / max(1e-12, length(offset)));
    }
    if (indexedMesh() && p.w>0 && (mode==1 || mode==4)) {
        if (pc.d[16]>0.5 && fabric.z>0) p.xyz=shellContact(i,p.xyz,fabric.z);
        p.xyz=bodyProject(p.xyz,i);
    }
    b[i] = p;
}
)glsl";
}
}
