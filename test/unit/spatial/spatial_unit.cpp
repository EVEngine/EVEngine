// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "spatial.cpp"
  ]
}
*/
// clang-format on

#include "common/Exception.h"
#include "spatial/BSPTree2D.h"
#include "spatial/BSPTree3D.h"
#include "spatial/Octree.h"
#include "spatial/QuadTree.h"
#include "spatial/Spatial.h"
#include "spatial/SpatialHash2D.h"
#include "spatial/SpatialHash3D.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <limits>
#include <memory>
#include <set>
#include <string>

using namespace eve::spatial;

namespace {
template <class Index>
std::set<int> ids(const Index& index) {
    std::set<int> result;
    for (int i = 0; i < index.getResultCount(); ++i) result.insert(index.getResultId(i));
    return result;
}
}  // namespace

TEST_CASE("Spatial 2D index contract") {
    SUB_CASE("spatial contract: quadtree upserts IDs and queries replace their result buffer") {
        QuadTree tree(0, 0, 100, 100, 6, 2);
        REQUIRE(tree.insert(1, 10, 10, 20, 20));
        REQUIRE(tree.insert(2, 50, 50, 60, 60));
        REQUIRE(tree.insert(3, 80, 10, 90, 20));
        REQUIRE(tree.insert(1, 10, 10, 20, 20));
        REQUIRE_EQ(tree.getCount(), 3);
        REQUIRE(tree.insert(4, 101, 101, 102, 102));
        REQUIRE_EQ(tree.getCount(), 4);
        REQUIRE(tree.contains(4));
        REQUIRE_EQ(tree.queryRect(0, 0, 30, 30), 1);
        REQUIRE_EQ(ids(tree), std::set<int>{1});
        REQUIRE_EQ(tree.queryPoint(55, 55), 1);
        REQUIRE_EQ(ids(tree), std::set<int>{2});
        REQUIRE_EQ(tree.queryCircle(85, 15, 5), 1);
        REQUIRE_EQ(ids(tree), std::set<int>{3});
        REQUIRE_EQ(tree.getResultId(1), -1);
        REQUIRE(tree.update(2, 11, 11, 12, 12));
        REQUIRE_EQ(tree.queryRect(0, 0, 30, 30), 2);
        REQUIRE_EQ(ids(tree), (std::set<int>{1, 2}));
        REQUIRE(!tree.update(99, 0, 0, 1, 1));
        REQUIRE(tree.remove(1));
        REQUIRE(!tree.remove(1));
        REQUIRE(!tree.contains(1));
        tree.clear();
        REQUIRE_EQ(tree.getCount(), 0);
        REQUIRE_EQ(tree.queryRect(0, 0, 100, 100), 0);
    };

    SUB_CASE("spatial contract: 2D hash deduplicates queries and reindexes moves and cell-size changes") {
        SpatialHash2D hash(16.f);
        REQUIRE(hash.insert(10, 0, 0, 8, 8));
        REQUIRE(hash.insert(11, 40, 40, 48, 48));
        REQUIRE(hash.insert(12, 14, 14, 18, 18));
        REQUIRE_EQ(hash.queryRect(0, 0, 20, 20), 2);
        REQUIRE_EQ(ids(hash), (std::set<int>{10, 12}));
        REQUIRE_EQ(hash.queryPoint(16, 16), 1);
        REQUIRE_EQ(ids(hash), std::set<int>{12});
        REQUIRE(hash.update(11, 0, 0, 2, 2));
        REQUIRE_EQ(hash.queryCircle(44, 44, 5), 0);
        REQUIRE_EQ(hash.queryRect(0, 0, 20, 20), 3);
        REQUIRE_EQ(ids(hash), (std::set<int>{10, 11, 12}));
        REQUIRE(hash.remove(12));
        REQUIRE(!hash.contains(12));
        hash.setCellSize(8.f);
        REQUIRE_EQ(hash.getCellSize(), 8.f);
        REQUIRE_EQ(hash.getCount(), 2);
        REQUIRE_EQ(hash.queryRect(0, 0, 20, 20), 2);
        REQUIRE_EQ(ids(hash), (std::set<int>{10, 11}));
        hash.clear();
        REQUIRE_EQ(hash.getCount(), 0);
    };
}

TEST_CASE("Spatial 3D index contract") {
    SUB_CASE("spatial contract: octree and 3D hash preserve volumetric point and range semantics") {
        Octree tree(0, 0, 0, 100, 100, 100, 6, 2);
        REQUIRE(tree.insert(1, 10, 10, 10, 20, 20, 20));
        REQUIRE(tree.insert(2, 70, 70, 70, 80, 80, 80));
        REQUIRE_EQ(tree.queryAABB(0, 0, 0, 30, 30, 30), 1);
        REQUIRE_EQ(ids(tree), std::set<int>{1});
        REQUIRE_EQ(tree.querySphere(75, 75, 75, 8), 1);
        REQUIRE_EQ(ids(tree), std::set<int>{2});
        REQUIRE(tree.update(1, 71, 71, 71, 72, 72, 72));
        REQUIRE_EQ(tree.queryAABB(0, 0, 0, 30, 30, 30), 0);
        REQUIRE_EQ(tree.querySphere(75, 75, 75, 10), 2);

        SpatialHash3D hash(16.f);
        REQUIRE(hash.insert(3, 0, 0, 0, 5, 5, 5));
        REQUIRE(hash.insert(4, 32, 32, 32, 40, 40, 40));
        REQUIRE_EQ(hash.queryPoint(2, 2, 2), 1);
        REQUIRE_EQ(ids(hash), std::set<int>{3});
        REQUIRE_EQ(hash.queryAABB(30, 30, 30, 50, 50, 50), 1);
        REQUIRE_EQ(ids(hash), std::set<int>{4});
        REQUIRE(hash.remove(4));
        REQUIRE_EQ(hash.querySphere(36, 36, 36, 4), 0);
    };

    SUB_CASE("spatial contract: BSP indexes survive subdivision and return only overlapping IDs") {
        BSPTree2D flat(0, 0, 200, 200, 10, 2);
        for (int i = 0; i < 20; ++i) {
            const float coordinate = float(i) * 8.f;
            REQUIRE(flat.insert(100 + i, coordinate, coordinate, coordinate + 4.f, coordinate + 4.f));
        }
        REQUIRE_EQ(flat.getCount(), 20);
        REQUIRE_EQ(flat.queryRect(0, 0, 20, 20), 3);
        REQUIRE_EQ(ids(flat), (std::set<int>{100, 101, 102}));
        REQUIRE_EQ(flat.queryCircle(1000, 1000, 1), 0);

        BSPTree3D volume(0, 0, 0, 100, 100, 100, 10, 2);
        REQUIRE(volume.insert(1, 5, 5, 5, 10, 10, 10));
        REQUIRE(volume.insert(2, 50, 50, 50, 55, 55, 55));
        REQUIRE_EQ(volume.queryAABB(0, 0, 0, 15, 15, 15), 1);
        REQUIRE_EQ(ids(volume), std::set<int>{1});
        REQUIRE_EQ(volume.querySphere(52, 52, 52, 5), 1);
        REQUIRE_EQ(ids(volume), std::set<int>{2});
    };
}

TEST_CASE("Spatial factory and invalid construction contract") {
    SUB_CASE("spatial contract: module factories return independent caller-owned indexes") {
        auto* module = Spatial::create();
        REQUIRE(module != nullptr);
        REQUIRE_EQ(module->getName(), "Spatial");
        REQUIRE(Spatial::create() == module);
        std::unique_ptr<QuadTree>      quad(module->newQuadTree(0, 0, 10, 10));
        std::unique_ptr<Octree>        oct(module->newOctree(0, 0, 0, 10, 10, 10));
        std::unique_ptr<SpatialHash2D> hash2(module->newSpatialHash2D(8.f));
        std::unique_ptr<SpatialHash3D> hash3(module->newSpatialHash3D(8.f));
        std::unique_ptr<BSPTree2D>     bsp2(module->newBSPTree2D(0, 0, 10, 10));
        std::unique_ptr<BSPTree3D>     bsp3(module->newBSPTree3D(0, 0, 0, 10, 10, 10));
        REQUIRE(quad.get() != nullptr);
        REQUIRE(oct.get() != nullptr);
        REQUIRE(hash2.get() != nullptr);
        REQUIRE(hash3.get() != nullptr);
        REQUIRE(bsp2.get() != nullptr);
        REQUIRE(bsp3.get() != nullptr);
        REQUIRE(quad->insert(1, 1, 1, 2, 2));
        REQUIRE_EQ(quad->queryPoint(1.5f, 1.5f), 1);
        REQUIRE_EQ(hash2->getCount(), 0);
    };

    SUB_CASE("spatial contract: invalid construction bounds reject before creating an index") {
        bool badBounds = false;
        try {
            QuadTree invalid(0, 0, 0, 10);
        } catch (const eve::Exception&) {
            badBounds = true;
        }
        REQUIRE(badBounds);
        bool badCell = false;
        try {
            SpatialHash2D invalid(0.f);
        } catch (const eve::Exception&) {
            badCell = true;
        }
        REQUIRE(badCell);
    };
}

TEST_CASE("Spatial split trees query root-held external bounds") {
    auto check2D = [&](auto& index) {
        REQUIRE(index.insert(1, 1, 1, 2, 2));
        REQUIRE(index.insert(2, 8, 8, 9, 9));
        REQUIRE(index.insert(3, 1, 9, 2, 12));
        REQUIRE(index.insert(4, 3, 13, 4, 14));
        REQUIRE_EQ(index.queryRect(1, 11, 2, 11), 1);
        CHECK_EQ(index.getResultId(0), 3);
        REQUIRE_EQ(index.queryCircle(3.5f, 13.5f, .1f), 1);
        CHECK_EQ(index.getResultId(0), 4);
        REQUIRE_EQ(index.queryPoint(1.f, 11.f), 1);
        CHECK_EQ(index.getResultId(0), 3);
    };
    auto check3D = [&](auto& index) {
        REQUIRE(index.insert(1, 1, 1, 1, 2, 2, 2));
        REQUIRE(index.insert(2, 8, 8, 8, 9, 9, 9));
        REQUIRE(index.insert(3, 1, 1, 9, 2, 2, 12));
        REQUIRE(index.insert(4, 3, 3, 13, 4, 4, 14));
        REQUIRE_EQ(index.queryAABB(1, 1, 11, 2, 2, 11), 1);
        CHECK_EQ(index.getResultId(0), 3);
        REQUIRE_EQ(index.querySphere(3.5f, 3.5f, 13.5f, .1f), 1);
        CHECK_EQ(index.getResultId(0), 4);
        REQUIRE_EQ(index.queryPoint(1.f, 1.f, 11.f), 1);
        CHECK_EQ(index.getResultId(0), 3);
    };
    QuadTree  quad(0, 0, 10, 10, 4, 1);
    BSPTree2D bsp2(0, 0, 10, 10, 4, 1);
    Octree    oct(0, 0, 0, 10, 10, 10, 4, 1);
    BSPTree3D bsp3(0, 0, 0, 10, 10, 10, 4, 1);
    check2D(quad);
    check2D(bsp2);
    check3D(oct);
    check3D(bsp3);
}

TEST_CASE("Spatial hashes validate range before publishing mutations") {
    const float   nan = std::numeric_limits<float>::quiet_NaN();
    SpatialHash2D hash2(1.f);
    REQUIRE(hash2.insert(7, -1, -1, 1, 1));
    REQUIRE(hash2.insert(8, 0, 0, 2, 2));
    REQUIRE(hash2.update(7, -1, -1, 1, 1));
    REQUIRE_EQ(hash2.queryPoint(0, 0), 2);
    CHECK_EQ(hash2.getResultId(0), 8);
    CHECK_EQ(hash2.getResultId(1), 7);
    REQUIRE(!hash2.update(7, 0, 0, nan, 1));
    REQUIRE(!hash2.insert(7, 0, 0, 1048576.f, 0));
    CHECK_THROWS(hash2.queryPoint(nan, 0));
    CHECK_THROWS((hash2.setCellSize(.00001f), false));
    CHECK_EQ(hash2.getCellSize(), 1.f);
    CHECK_EQ(hash2.getResultCount(), 2);
    CHECK_EQ(hash2.getResultId(1), 7);
    REQUIRE_EQ(hash2.queryPoint(-1, -1), 1);
    CHECK_EQ(hash2.getResultId(0), 7);

    SpatialHash3D hash3(1.f);
    REQUIRE(hash3.insert(7, -1, -1, -1, 1, 1, 1));
    REQUIRE(hash3.insert(8, 2097152.f, 0, 0, 2097152.f, 0, 0));
    REQUIRE_EQ(hash3.queryPoint(0, 0, 0), 1);
    CHECK_EQ(hash3.getResultId(0), 7);
    REQUIRE(!hash3.update(7, 0, 0, 0, 1048576.f, 0, 0));
    CHECK_THROWS(hash3.querySphere(0, 0, 0, std::numeric_limits<float>::infinity()));
    CHECK_THROWS((hash3.setCellSize(nan), false));
    CHECK_THROWS((hash3.setCellSize(.00001f), false));
    CHECK_EQ(hash3.getCellSize(), 1.f);
    CHECK_EQ(hash3.getResultCount(), 1);
    CHECK_EQ(hash3.getResultId(0), 7);
    REQUIRE_EQ(hash3.queryPoint(2097152.f, 0, 0), 1);
    CHECK_EQ(hash3.getResultId(0), 8);
    REQUIRE(hash3.insert(9, -2147483648.f, 0, 0, -2147483648.f, 0, 0));
    REQUIRE_EQ(hash3.queryPoint(-2147483648.f, 0, 0), 1);
    CHECK_EQ(hash3.getResultId(0), 9);
    REQUIRE(!hash3.insert(10, 2147483648.f, 0, 0, 2147483648.f, 0, 0));
}

#include <array>
#include <set>
#include "spatial/SpatialHash2D.h"
namespace test_rts_performance_semantics_migrated {
TEST_CASE("rts.performanceSpatialQueriesMatchBruteForceAcrossNegativeAndRepeatedBuckets") {
    eve::spatial::SpatialHash2D grid(2.f);
    const std::array            boxes{eve::spatial::makeAABB2(-8.f, -6.f, 6.f, 8.f),
                           eve::spatial::makeAABB2(-3.f, -2.f, -1.f, 0.f), eve::spatial::makeAABB2(0.f, 0.f, 0.f, 0.f),
                           eve::spatial::makeAABB2(1.f, -4.f, 3.f, -1.f)};
    for (int i = 0; i < 4; ++i) REQUIRE(grid.insert(i, boxes[i].minX, boxes[i].minY, boxes[i].maxX, boxes[i].maxY));
    for (int y = -9; y <= 9; ++y)
        for (int x = -9; x <= 9; ++x) {
            grid.queryCircle(float(x), float(y), 2.5f);
            std::set<int> expected, actual;
            for (int i = 0; i < 4; ++i)
                if (boxes[i].intersectsCircle(float(x), float(y), 2.5f)) expected.insert(i);
            for (int i = 0; i < grid.getResultCount(); ++i) REQUIRE(actual.insert(grid.getResultId(i)).second);
            CHECK(actual == expected);
        }
    REQUIRE(grid.update(0, 12.f, 12.f, 13.f, 13.f));
    grid.queryPoint(0.f, 0.f);
    CHECK_EQ(grid.getResultCount(), 1);
    CHECK_EQ(grid.getResultId(0), 2);
    eve::spatial::SpatialHash2D reference(2.f);
    grid.clear();
    for (int id = 0; id < 4; ++id) {
        REQUIRE(grid.insert(id, -1.f, -1.f, 3.f, 3.f));
        REQUIRE(reference.insert(id, -1.f, -1.f, 3.f, 3.f));
    }
    for (int id : {2, 0, 3, 1, 2}) {
        REQUIRE(grid.update(id, -0.5f, -0.5f, 2.5f, 2.5f));
        REQUIRE(reference.insert(id, -0.5f, -0.5f, 2.5f, 2.5f));
        for (float x : {-1.f, 0.f, 2.5f, 3.f}) {
            grid.queryCircle(x, 0.f, 3.f);
            reference.queryCircle(x, 0.f, 3.f);
            CHECK_EQ(grid.getResultCount(), reference.getResultCount());
            for (int index = 0; index < grid.getResultCount(); ++index)
                CHECK_EQ(grid.getResultId(index), reference.getResultId(index));
        }
    }
}
}  // namespace test_rts_performance_semantics_migrated
