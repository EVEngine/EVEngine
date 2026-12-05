#include "animation/AnimClipBinary.h"
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>
#include "animation/AnimClip.h"
#include "animation/AnimParallelInternal.h"
#include "animation/AnimSkeleton.h"
#include "animation/AnimationBinaryReaderInternal.h"

namespace eve::animation {
class AnimClipBinaryAccess {
public:
    static void resize(AnimClip& clip, int bone, int kind, std::size_t count) {
        clip.ensureBone(bone);
        auto& track = clip.tracks_[bone];
        if (kind == 0)
            track.positions.resize(count);
        else if (kind == 1)
            track.rotations.resize(count);
        else
            track.scales.resize(count);
    }
    static void write(AnimClip& clip, int bone, int kind, std::size_t key, float time, float x, float y, float z,
                      float w) {
        auto& track = clip.tracks_[bone];
        if (kind == 0)
            track.positions[key] = {time, x, y, z};
        else if (kind == 2)
            track.scales[key] = {time, x, y, z};
        else {
            TransformTRS rotation;
            rotation.qx = x;
            rotation.qy = y;
            rotation.qz = z;
            rotation.qw = w;
            rotation.normalizeRotation();
            track.rotations[key] = {time, rotation.qx, rotation.qy, rotation.qz, rotation.qw};
        }
    }
};
using detail::AnimationBinaryReader;

eve::Result<int> loadAnimationTrackBatch(std::span<const AnimationTrackInput> inputs, const AnimSkeleton& skeleton,
                                         int workerCount) {
    try {
        if (workerCount < 0 || workerCount > 8 || inputs.size() > 64)
            throw std::runtime_error("invalid animation batch size or worker count");
        std::size_t total = 0;
        for (std::size_t i = 0; i < inputs.size(); ++i) {
            if (inputs[i].bytes.size() > 256 * 1024 * 1024 - total)
                throw std::runtime_error("animation batch exceeds 256 MiB limit");
            total += inputs[i].bytes.size();
            for (std::size_t j = 0; j < i; ++j)
                if (&inputs[i].destination.get() == &inputs[j].destination.get())
                    throw std::runtime_error("duplicate animation batch destination");
        }
        std::vector<AnimClip> candidates(inputs.size());
        for (std::size_t i = 0; i < inputs.size(); ++i) candidates[i].setName(inputs[i].destination.get().getName());
        const int             workers = detail::parallelAnimationItems(inputs.size(), workerCount, [&](std::size_t i) {
            auto loaded = loadAnimationTracks(candidates[i], inputs[i].bytes, skeleton);
            if (!loaded.ok()) throw std::runtime_error(loaded.status().describe());
        });
        for (std::size_t i = 0; i < inputs.size(); ++i) inputs[i].destination.get().adopt(candidates[i]);
        return eve::Result<int>::success(workers, eve::Status::success(eve::StatusCode::Applied));
    } catch (const std::exception& error) {
        return eve::Result<int>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, error.what(),
                                                                "animation-track-batch", {}, "animation"));
    }
}

eve::Result<void> loadAnimationTracks(AnimClip& destination, std::span<const std::byte> bytes,
                                      const AnimSkeleton& skeleton) {
    try {
        constexpr std::string_view cookedMagic("EVANIM\0\1", 8);
        if (bytes.size() >= cookedMagic.size() &&
            std::memcmp(bytes.data(), cookedMagic.data(), cookedMagic.size()) == 0)
            return loadCookedAnimationClip(destination, bytes, skeleton, destination.getName());
        if (bytes.size() > 128 * 1024 * 1024) throw std::runtime_error("animation track file exceeds 128 MiB limit");
        AnimationBinaryReader reader(bytes);
        if (reader.integer() != 0x43415645 || reader.integer() != 1)
            throw std::runtime_error("unsupported animation track schema");
        const auto count = reader.integer();
        if (count > static_cast<unsigned>(skeleton.getBoneCount())) throw std::runtime_error("too many bone tracks");
        const float duration = reader.number(), rate = reader.number();
        const auto  flags = reader.integer();
        if (duration < 0 || rate <= 0 || flags > 1) throw std::runtime_error("invalid animation settings");
        AnimClip candidate(reader.string());
        candidate.setDuration(duration);
        candidate.setSampleRate(rate);
        candidate.setLoop(flags != 0);
        std::vector<bool> seen(skeleton.getBoneCount(), false);
        for (unsigned track = 0; track < count; ++track) {
            const int bone = skeleton.findBone(reader.string());
            if (bone < 0 || seen[bone]) throw std::runtime_error("unknown or duplicate bone track");
            seen[bone] = true;
            for (int kind = 0; kind < 3; ++kind) {
                const auto keys       = reader.integer();
                const int  components = kind == 1 ? 4 : 3;
                if (keys > 1000000) throw std::runtime_error("too many animation keys");
                reader.require(static_cast<std::size_t>(keys) * (components + 1) * 4);
                AnimClipBinaryAccess::resize(candidate, bone, kind, keys);
                float previous = -1.f;
                for (unsigned key = 0; key < keys; ++key) {
                    const float time = reader.number();
                    if (time < 0 || time > duration || time <= previous)
                        throw std::runtime_error("invalid key time order");
                    previous      = time;
                    const float x = reader.number(), y = reader.number(), z = reader.number();
                    float       w = 1.f;
                    if (kind == 1) {
                        w                = reader.number();
                        const float norm = x * x + y * y + z * z + w * w;
                        if (!std::isfinite(norm) || norm < 1e-12f) throw std::runtime_error("invalid key quaternion");
                    }
                    AnimClipBinaryAccess::write(candidate, bone, kind, key, time, x, y, z, w);
                }
            }
        }
        if (!reader.finished()) throw std::runtime_error("unknown trailing animation data");
        destination.adopt(candidate);
        return eve::Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
    } catch (const std::exception& error) {
        return eve::Result<void>::failure(eve::Diagnostic::error(eve::DiagnosticCode::InvalidArgument, error.what(),
                                                                 "animation-tracks", {}, "animation"));
    }
}

Result<std::unique_ptr<AnimSkeleton>> decodeCookedSkeleton(std::span<const std::byte> bytes) {
    try {
        constexpr std::string_view magic("EVSKEL\0\1", 8);
        if (bytes.size() < 12 || bytes.size() > 128U * 1024U * 1024U ||
            std::memcmp(bytes.data(), magic.data(), magic.size()) != 0)
            throw std::runtime_error("unsupported cooked skeleton schema or size");
        AnimationBinaryReader reader(bytes);
        reader.skip(magic.size());
        const auto count = reader.integer();
        if (count == 0 || count > 65535U) throw std::runtime_error("invalid cooked skeleton bone count");
        reader.require(static_cast<std::size_t>(count) * 49U);
        auto skeleton = std::make_unique<AnimSkeleton>();
        for (std::uint32_t index = 0; index < count; ++index) {
            const auto parent = reader.integer();
            if (parent != UINT32_MAX && parent >= index)
                throw std::runtime_error("cooked skeleton parent must precede its child");
            const int   bone = skeleton->addBone(reader.string(), parent == UINT32_MAX ? -1 : static_cast<int>(parent));
            const float px = reader.number(), py = reader.number(), pz = reader.number();
            const float qx = reader.number(), qy = reader.number(), qz = reader.number(), qw = reader.number();
            const float sx = reader.number(), sy = reader.number(), sz = reader.number();
            const float norm = qx * qx + qy * qy + qz * qz + qw * qw;
            if (!std::isfinite(norm) || norm < 1e-12f) throw std::runtime_error("invalid cooked bind rotation");
            skeleton->setBindPosition(bone, px, py, pz);
            skeleton->setBindRotation(bone, qx, qy, qz, qw);
            skeleton->setBindScale(bone, sx, sy, sz);
        }
        if (!reader.finished()) throw std::runtime_error("unexpected cooked skeleton data");
        return Result<std::unique_ptr<AnimSkeleton>>::success(std::move(skeleton));
    } catch (const std::exception& error) {
        return Result<std::unique_ptr<AnimSkeleton>>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, error.what(), "animation.cooked-skeleton"));
    }
}

Result<void> loadCookedAnimationClip(AnimClip& destination, std::span<const std::byte> bytes,
                                     const AnimSkeleton& skeleton, std::string name) {
    try {
        constexpr std::string_view magic("EVANIM\0\1", 8);
        if (bytes.size() < 28 || bytes.size() > 128U * 1024U * 1024U ||
            std::memcmp(bytes.data(), magic.data(), magic.size()) != 0)
            throw std::runtime_error("unsupported cooked animation schema or size");
        AnimationBinaryReader reader(bytes);
        reader.skip(magic.size());
        const float duration = reader.number(), rate = reader.number();
        const auto  loop = reader.integer(), markers = reader.integer(), tracks = reader.integer();
        if (duration < 0.f || rate <= 0.f || loop > 1 || markers > 65535U ||
            tracks > static_cast<std::uint32_t>(skeleton.getBoneCount()))
            throw std::runtime_error("invalid cooked animation settings");
        AnimClip candidate(std::move(name));
        candidate.setDuration(duration);
        candidate.setSampleRate(rate);
        candidate.setLoop(loop != 0);
        for (std::uint32_t i = 0; i < markers; ++i) {
            const float time = reader.number();
            if (time < 0.f || time > duration) throw std::runtime_error("invalid cooked marker time");
            candidate.addSyncMarker(time, reader.string());
        }
        std::vector<bool> seen(static_cast<std::size_t>(skeleton.getBoneCount()));
        for (std::uint32_t track = 0; track < tracks; ++track) {
            const auto bone = reader.integer();
            if (bone >= seen.size() || seen[bone]) throw std::runtime_error("invalid or duplicate cooked bone track");
            seen[bone]                   = true;
            const std::uint32_t counts[] = {reader.integer(), reader.integer(), reader.integer()};
            for (int kind = 0; kind < 3; ++kind) {
                const auto count    = counts[kind];
                const bool rotation = kind == 1;
                if (count > 1'000'000U) throw std::runtime_error("too many cooked animation keys");
                reader.require(static_cast<std::size_t>(count) * (rotation ? 20U : 16U));
                AnimClipBinaryAccess::resize(candidate, static_cast<int>(bone), kind, count);
                float previous = -1.f;
                for (std::uint32_t key = 0; key < count; ++key) {
                    const float time = reader.number();
                    if (time < 0.f || time > duration || time <= previous)
                        throw std::runtime_error("invalid cooked key time order");
                    previous      = time;
                    const float x = reader.number(), y = reader.number(), z = reader.number();
                    const float w    = rotation ? reader.number() : 1.f;
                    const float norm = x * x + y * y + z * z + w * w;
                    if (rotation && (!std::isfinite(norm) || norm < 1e-12f))
                        throw std::runtime_error("invalid cooked key rotation");
                    AnimClipBinaryAccess::write(candidate, static_cast<int>(bone), kind, key, time, x, y, z, w);
                }
            }
        }
        if (!reader.finished()) throw std::runtime_error("unexpected cooked animation data");
        destination.adopt(candidate);
        return Result<void>::success(eve::Status::success(eve::StatusCode::Applied));
    } catch (const std::exception& error) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, error.what(), "animation.cooked-clip"));
    }
}
}  // namespace eve::animation
