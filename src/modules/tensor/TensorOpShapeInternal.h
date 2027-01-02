#pragma once

#include "common/Exception.h"
#include "tensor/Tensor.h"

#include <array>
#include <cstdint>
#include <limits>

namespace eve::tensor::shape_internal {

using Dimensions = std::array<int, Tensor::kMaxRank>;

inline Dimensions dimensionsOf(const Tensor &tensor) {
    Dimensions dimensions{};
    for (int axis = 0; axis < tensor.getRank(); ++axis) dimensions[axis] = tensor.getDim(axis);
    return dimensions;
}

inline void requireWhereShape(const Tensor *condition, const Tensor *a, const Tensor *b) {
    if (!condition || !a || !b) throw Exception("Tensor.where: null input");
    const int rank = a->getRank();
    if (rank < 1 || condition->getRank() != rank || b->getRank() != rank)
        throw Exception("Tensor.where: shape mismatch");
    for (int axis = 0; axis < rank; ++axis) {
        if (condition->getDim(axis) != a->getDim(axis) || a->getDim(axis) != b->getDim(axis))
            throw Exception("Tensor.where: shape mismatch");
    }
}

inline Dimensions embeddingShape(const Tensor *table, const Tensor *indices) {
    if (!table || !indices) throw Exception("Tensor.embedding: null input");
    if (table->getRank() != 2) throw Exception("Tensor.embedding: table rank 2 required");
    const int rank = indices->getRank();
    if (rank < 1 || rank >= Tensor::kMaxRank) throw Exception("Tensor.embedding: index rank out of range");
    const int width = table->getDim(1);
    if (static_cast<std::int64_t>(indices->getSize()) * width > (std::numeric_limits<int>::max)())
        throw Exception("Tensor.embedding: output size out of range");
    auto dimensions  = dimensionsOf(*indices);
    dimensions[rank] = width;
    return dimensions;
}

struct ConcatShape {
    Dimensions dimensions;
    int        rank;
    int        axis;
};

inline ConcatShape concatShape(const Tensor *const *inputs, int count, int axis) {
    if (!inputs || count < 2 || count > 4) throw Exception("Tensor.concat: 2..4 inputs required");
    if (!inputs[0]) throw Exception("Tensor.concat: null input");
    const int rank = inputs[0]->getRank();
    if (axis < 0) axis += rank;
    if (axis < 0 || axis >= rank) throw Exception("Tensor.concat: axis out of range");
    auto         dimensions = dimensionsOf(*inputs[0]);
    std::int64_t axisSize   = dimensions[axis];
    std::int64_t outputSize = inputs[0]->getSize();
    for (int input = 1; input < count; ++input) {
        const auto *tensor = inputs[input];
        if (!tensor) throw Exception("Tensor.concat: null input");
        if (tensor->getRank() != rank) throw Exception("Tensor.concat: rank mismatch");
        for (int dim = 0; dim < rank; ++dim) {
            if (dim != axis && tensor->getDim(dim) != dimensions[dim])
                throw Exception("Tensor.concat: dimensions mismatch on axis %d", dim);
        }
        axisSize += tensor->getDim(axis);
        outputSize += tensor->getSize();
    }
    if (axisSize > (std::numeric_limits<int>::max)() || outputSize > (std::numeric_limits<int>::max)())
        throw Exception("Tensor.concat: output size out of range");
    dimensions[axis] = static_cast<int>(axisSize);
    return {dimensions, rank, axis};
}

inline void requireSdpaShape(const Tensor *q, const Tensor *k, const Tensor *v, const Tensor *mask) {
    if (!q || !k || !v) throw Exception("Tensor.sdpa: null input");
    if (q->getRank() != 4 || k->getRank() != 4 || v->getRank() != 4) throw Exception("Tensor.sdpa: rank 4 required");
    if (q->getDim(0) != k->getDim(0) || q->getDim(0) != v->getDim(0) || q->getDim(1) != k->getDim(1) ||
        q->getDim(1) != v->getDim(1) || q->getDim(3) != k->getDim(3) || k->getDim(2) != v->getDim(2) ||
        q->getDim(3) != v->getDim(3))
        throw Exception("Tensor.sdpa: q/k/v shape mismatch");
    if (mask && (mask->getRank() != 4 || mask->getDim(0) != q->getDim(0) || mask->getDim(1) != q->getDim(1) ||
                 mask->getDim(2) != q->getDim(2) || mask->getDim(3) != k->getDim(2)))
        throw Exception("Tensor.sdpa: mask shape mismatch");
}

}  // namespace eve::tensor::shape_internal
