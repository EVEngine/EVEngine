#pragma once

/**
 * @file Module-private: defines Skeleton2D/3D Pimpl storage.
 * Must NOT be included from public module headers — only from .cpp under src/modules/ik/.
 */

#include "common/Exception.h"
#include "ik/Skeleton2D.h"
#include "ik/Skeleton3D.h"

#include "ik.hpp"

#include <limits>
#include <utility>

namespace eve::ik {

template <unsigned Dimensions>
struct SkeletonStorage {
    ::ik::skeleton<Dimensions> sk;
    ::ik::ecs<Dimensions>      state{1};

    SkeletonStorage() : bones_{sk.root}, stableIdsByNative_{0} { sk.topologicalSort(); }

    int boneCount() const { return static_cast<int>(bones_.size()); }

    /**
     * @brief Finds a bone by its engine creation-order ID, or returns null.
     * @ownership The native skeleton owns the returned bone.
     * @lifetime A non-null borrow stays valid until this storage is destroyed.
     */
    ::ik::bone<Dimensions>* boneAt(int stableId) const {
        if (stableId < 0 || stableId >= boneCount()) return nullptr;
        return bones_[static_cast<std::size_t>(stableId)];
    }

    /**
     * @brief Gets the stable ID of a bone belonging to this storage.
     * @ownership Borrows a non-null bone owned by the native skeleton.
     * @lifetime The borrow is used only during this call.
     */
    int stableIdOf(const ::ik::bone<Dimensions>* bone) const { return stableIdsByNative_[bone->id]; }

    /**
     * @brief Appends a native child, then restores its engine pose ordering.
     * @ownership The native tree owns the new child after successful insertion.
     * @lifetime The caller borrows the parent from this storage for the call.
     */
    int appendBone(::ik::bone<Dimensions>& parent, float length) {
        const int id = boneCount();
        if (id == (std::numeric_limits<int>::max)()) throw Exception("IK skeleton bone capacity exceeded");
        const auto            size = static_cast<unsigned>(id) + 1;
        ::ik::ecs<Dimensions> next(size);
        bones_.reserve(size);
        stableIdsByNative_.reserve(size);
        // The dependency numbers bones in traversal order. Save the old
        // order so existing pose records can follow their bones after sorting.
        const auto oldOrder = sk.bones();
        parent.children.reserve(parent.children.size() + 1);
        auto* child = parent.createBone(length);
        try {
            sk.topologicalSort();
        } catch (...) {
            parent.children.pop_back();
            delete child;
            for (std::size_t old = 0; old < oldOrder.size(); ++old) oldOrder[old]->id = static_cast<unsigned>(old);
            for (auto* bone : oldOrder) {
                bone->child_count = static_cast<unsigned>(bone->children.size());
                bone->child_begin = bone->children.empty() ? 0 : bone->children.front()->id;
            }
            throw;
        }
        for (std::size_t old = 0; old < oldOrder.size(); ++old) {
            const unsigned slot     = oldOrder[old]->id;
            next.position_[slot]    = state.position_[old];
            next.orientation_[slot] = state.orientation_[old];
            next.scale_[slot]       = state.scale_[old];
            next.rotation_[slot]    = state.rotation_[old];
        }
        bones_.push_back(child);
        stableIdsByNative_.resize(size);
        for (std::size_t stable = 0; stable < bones_.size(); ++stable)
            stableIdsByNative_[bones_[stable]->id] = static_cast<int>(stable);
        state.position_.swap(next.position_);
        state.orientation_.swap(next.orientation_);
        state.scale_.swap(next.scale_);
        state.rotation_.swap(next.rotation_);
        return id;
    }

private:
    // IDs exposed by the engine are indices in creation order. The inverse
    // lookup is derived from the native traversal and never identifies a bone.
    std::vector<::ik::bone<Dimensions>*> bones_;
    std::vector<int>                     stableIdsByNative_;
};

struct Skeleton2D::Impl : SkeletonStorage<2> {};
struct Skeleton3D::Impl : SkeletonStorage<3> {};

}  // namespace eve::ik
