// clang-format off
/* eve-test-policy:
{
  "schema": "evengine.test-policy",
  "version": 1,
  "origins": [
    "growth.cpp"
  ]
}
*/
// clang-format on

#include "growth/Growth.h"
#include "growth/GrowthCalendar.h"
#include "growth/GrowthSystem.h"
#include "growth/Organism.h"
#include "growth/Species.h"
#include "zeroerr/assert.h"
#include "zeroerr/unittest.h"

#include <limits>
#include <string>
#include <type_traits>

using namespace eve::growth;

static_assert(!std::is_default_constructible_v<GrowthWorld>);
static_assert(!std::is_copy_constructible_v<GrowthWorld>);
static_assert(!std::is_copy_assignable_v<GrowthWorld>);

namespace {

struct CleanGrowth {
    CleanGrowth() {
        GrowthWorld::resetInstance();
        SpeciesRegistry::clear();
    }
    ~CleanGrowth() {
        GrowthWorld::resetInstance();
        SpeciesRegistry::clear();
    }
};

SpeciesDef wheat() {
    SpeciesDef def;
    def.id          = "crop.wheat";
    def.displayName = "Wheat";
    def.kindId      = "plant";
    def.kind        = OrganismKind::Plant;
    def.stages      = {{"seed", 1.0}, {"sprout", 1.0}, {"ripe", 1.0}};
    def.needs       = {
        NeedMeterDef{"water", 100.0, 100.0, true, true},
        NeedMeterDef{"fertility", 10.0, 50.0, true, true},
    };
    def.seasonMul        = {1.0, 1.2, 0.8, 0.2};
    def.harvestYield     = {{"item.wheat", 2, 2}};
    def.diseases         = {{"blight", 1.0, 2.0, 0.25}};
    def.baseDiseaseResist = 0.0;
    return def;
}

SpeciesDef cow() {
    SpeciesDef def;
    def.id          = "animal.cow";
    def.displayName = "Cow";
    def.kindId      = "animal";
    def.kind        = OrganismKind::Animal;
    def.stages      = {{"calf", 2.0}, {"adult", 1.0}};
    def.needs       = {
        NeedMeterDef{"water", 50.0, 100.0, true, true},
        NeedMeterDef{"food", 50.0, 100.0, true, true},
    };
    def.seasonMul           = {1.0, 1.0, 1.0, 1.0};
    def.produceIntervalDays = 2.0;
    def.produceYield        = {{"item.milk", 1, 1}};
    def.reproduction.mode              = ReproductionMode::PairGestation;
    def.reproduction.gestationDays     = 3.0;
    def.reproduction.requiresPartner   = true;
    def.reproduction.offspringSpeciesId = "animal.cow";
    return def;
}

void keepHydrated(Organism& organism) {
    const SpeciesDef* species = SpeciesRegistry::find(organism.speciesId());
    REQUIRE(species != nullptr);
    for (const NeedMeterDef& need : species->needs) {
        REQUIRE(organism.refillNeed(need.id, 1000.0).ok());
    }
}

void setNeed(Organism& organism, const std::string& id, double value) {
    organism.vitalNeeds()->meters[id] = value;
}

}  // namespace

TEST_CASE("growth.species.registry_json_and_lookup") {
    CleanGrowth clean;
    auto        registered = SpeciesRegistry::registerSpecies(wheat());
    REQUIRE(registered.ok());
    CHECK(SpeciesRegistry::has("crop.wheat"));
    CHECK_EQ(SpeciesRegistry::count(), 1);

    const char* json =
        "[{\"id\":\"animal.chicken\",\"kind\":\"animal\",\"stages\":["
        "{\"id\":\"chick\",\"durationDays\":1},{\"id\":\"hen\",\"durationDays\":1}],"
        "\"foodDrainPerDay\":20,\"canBreed\":true,\"gestationDays\":2}]";
    auto loaded = SpeciesRegistry::loadFromJson(json);
    REQUIRE(loaded.ok());
    CHECK_EQ(loaded.value(), 1);
    CHECK(SpeciesRegistry::has("animal.chicken"));
    const SpeciesDef* chicken = SpeciesRegistry::find("animal.chicken");
    REQUIRE(chicken != nullptr);
    CHECK_EQ(static_cast<int>(chicken->reproduction.mode), static_cast<int>(ReproductionMode::PairGestation));
    CHECK(chicken->hasNeed("food"));
}

TEST_CASE("growth.species.registry_import_publishes_only_after_validation") {
    CleanGrowth clean;
    REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());

    auto invalid = SpeciesRegistry::loadFromJson(R"([
        {"id":"crop.wheat","stages":[{"id":"replacement","durationDays":1}]},
        {"id":"crop.new","stages":[{"id":"new","durationDays":1}]},
        {"id":"crop.bad","stages":[{"id":"bad","durationDays":0}]}
    ])");
    REQUIRE(!invalid.ok());
    REQUIRE_EQ(SpeciesRegistry::count(), 1);
    REQUIRE(!SpeciesRegistry::has("crop.new"));
    const auto* original = SpeciesRegistry::find("crop.wheat");
    REQUIRE(original != nullptr);
    REQUIRE_EQ(original->stages.front().id, "seed");

    auto imported = SpeciesRegistry::loadFromJson(R"([
        {"id":"crop.wheat","stages":[{"id":"earlier","durationDays":1}]},
        {"id":"crop.new","stages":[{"id":"new","durationDays":1}]},
        {"id":"crop.wheat","kind":"plant","stages":[{"id":"last","durationDays":2}]}
    ])");
    REQUIRE(imported.ok());
    REQUIRE_EQ(imported.value(), 3);
    REQUIRE_EQ(SpeciesRegistry::count(), 2);
    REQUIRE(SpeciesRegistry::has("crop.new"));
    const auto* replacement = SpeciesRegistry::find("crop.wheat");
    REQUIRE(replacement != nullptr);
    REQUIRE_EQ(replacement->stages.front().id, "last");
    REQUIRE(replacement->hasNeed("fertility"));
}

TEST_CASE("growth.crop.water_gate_and_stage") {
    CleanGrowth clean;
    REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());
    auto planted = Organism::createOrganism("crop.wheat");
    REQUIRE(planted.ok());
    Organism* crop = planted.value();
    CHECK_EQ(crop->stageId(), std::string("seed"));
    CHECK(!crop->isMature());

    setNeed(*crop, "water", 0.0);
    REQUIRE(GrowthWorld::instance().advanceDays(2.0).ok());
    CHECK_EQ(crop->stageIndex(), 0);

    REQUIRE(crop->waterBy(1000.0).ok());
    REQUIRE(crop->fertilize(1000.0).ok());
    REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    CHECK_EQ(crop->stageIndex(), 1);
    CHECK_EQ(crop->stageId(), std::string("sprout"));
}

TEST_CASE("growth.crop.mature_and_harvest") {
    CleanGrowth clean;
    REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());
    auto planted = Organism::createOrganism("crop.wheat");
    REQUIRE(planted.ok());
    Organism* crop = planted.value();
    for (int i = 0; i < 6; ++i) {
        keepHydrated(*crop);
        REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    }
    CHECK(crop->isMature());
    auto yield = crop->harvest();
    REQUIRE(yield.ok());
    REQUIRE_EQ(yield.value().size(), static_cast<std::size_t>(1));
    CHECK_EQ(yield.value()[0].itemId, std::string("item.wheat"));
    CHECK_EQ(yield.value()[0].count, 2);
    CHECK(crop->isHarvested());
    CHECK(!crop->harvest().ok());
}

TEST_CASE("growth.crop.winter_slower_than_spring") {
    CleanGrowth clean;
    REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());
    auto springCrop = Organism::createOrganism("crop.wheat");
    REQUIRE(springCrop.ok());
    keepHydrated(*springCrop.value());
    REQUIRE(GrowthWorld::instance().advanceDays(0.5).ok());
    const double springProgress = springCrop.value()->stageProgressDays();
    CHECK(springProgress > 0.4);

    GrowthWorld::resetInstance();
    REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());
    REQUIRE(GrowthWorld::instance().calendar().setDaysPerSeason(28).ok());
    REQUIRE(GrowthWorld::instance().calendar().advanceWholeDays(28 * 3).ok());
    CHECK_EQ(GrowthWorld::instance().calendar().seasonId(), std::string("winter"));
    auto winterCrop = Organism::createOrganism("crop.wheat");
    REQUIRE(winterCrop.ok());
    keepHydrated(*winterCrop.value());
    REQUIRE(GrowthWorld::instance().advanceDays(0.5).ok());
    const double winterProgress = winterCrop.value()->stageProgressDays();
    CHECK(winterProgress + 1e-6 < springProgress);
}

TEST_CASE("growth.livestock.feed_produce_breed") {
    CleanGrowth clean;
    REQUIRE(SpeciesRegistry::registerSpecies(cow()).ok());

    auto a = Organism::createOrganism("animal.cow");
    auto b = Organism::createOrganism("animal.cow");
    REQUIRE(a.ok());
    REQUIRE(b.ok());

    for (int i = 0; i < 5; ++i) {
        keepHydrated(*a.value());
        keepHydrated(*b.value());
        REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    }
    CHECK(a.value()->isMature());
    CHECK(b.value()->isMature());

    GrowthWorld::instance().events().clear();
    keepHydrated(*a.value());
    keepHydrated(*b.value());
    REQUIRE(GrowthWorld::instance().advanceDays(2.0).ok());
    bool produced = false;
    for (int i = 0; i < GrowthWorld::instance().events().count(); ++i) {
        const GrowthEvent* event = GrowthWorld::instance().events().at(i);
        if (event && event->kind == GrowthEventKind::Produced) produced = true;
    }
    CHECK(produced);

    REQUIRE(GrowthWorld::instance().tryBreed(*a.value(), *b.value()).ok());
    CHECK(a.value()->isPregnant());
    const int before = static_cast<int>(Organism::liveOrganisms().size());
    for (int i = 0; i < 4; ++i) {
        keepHydrated(*a.value());
        keepHydrated(*b.value());
        REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    }
    CHECK(!a.value()->isPregnant());
    CHECK(static_cast<int>(Organism::liveOrganisms().size()) > before);
}

TEST_CASE("growth.disease.infects_when_stressed") {
    CleanGrowth clean;
    REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());
    GrowthWorld::instance().setRngSeed(7);
    auto planted = Organism::createOrganism("crop.wheat");
    REQUIRE(planted.ok());
    setNeed(*planted.value(), "water", 0.0);
    REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    CHECK(planted.value()->isDiseased());
    CHECK_EQ(planted.value()->diseaseId(), std::string("blight"));
}

TEST_CASE("growth.calendar.and_module_facade") {
    CleanGrowth clean;
    Growth      module;
    REQUIRE(module.setDaysPerSeason(10).ok());
    CHECK_EQ(module.seasonName(), std::string("spring"));
    REQUIRE(module.advanceDays(10).ok());
    CHECK_EQ(module.seasonName(), std::string("summer"));
    REQUIRE(module.advanceDays(20).ok());
    CHECK_EQ(module.seasonName(), std::string("winter"));
}

TEST_CASE("growth.xeno.crystal_needs_and_fission") {
    CleanGrowth clean;
    const char* json = R"json({
      "id": "xeno.void_crystal",
      "kind": "xeno.crystal",
      "stages": [
        {"id": "shard", "durationDays": 1},
        {"id": "lattice", "durationDays": 1}
      ],
      "needs": [
        {"id": "radiation", "drainPerDay": 40, "minPermille": 100, "requiredForGrowth": true, "lethalWhenEmpty": true},
        {"id": "ether", "drainPerDay": 20, "minPermille": 50, "requiredForGrowth": true, "lethalWhenEmpty": false}
      ],
      "seasonMulById": {"bloom": 1.5, "void": 0.25},
      "produceIntervalDays": 2,
      "produceYield": [{"itemId": "item.crystal_dust", "minCount": 1, "maxCount": 1}],
      "harvestYield": [{"itemId": "item.crystal_core", "minCount": 1, "maxCount": 1}],
      "reproduction": {
        "mode": "fission",
        "intervalDays": 10,
        "offspringCountMin": 1,
        "offspringCountMax": 1,
        "parentResetsStagesOnBirth": true
      }
    })json";
    REQUIRE(SpeciesRegistry::loadFromJson(json).ok());
    REQUIRE(GrowthWorld::instance()
                .calendar()
                .setSeasonLayoutFromJson(R"json([{"id":"bloom","days":10},{"id":"void","days":10}])json")
                .ok());

    auto created = Organism::createOrganism("xeno.void_crystal");
    REQUIRE(created.ok());
    Organism* crystal = created.value();
    CHECK_EQ(crystal->kindId(), std::string("xeno.crystal"));
    CHECK_EQ(static_cast<int>(crystal->kind()), static_cast<int>(OrganismKind::Custom));
    CHECK(crystal->needPermille("radiation") > 900.0);

    for (int i = 0; i < 4; ++i) {
        REQUIRE(crystal->refillNeed("radiation", 1000.0).ok());
        REQUIRE(crystal->refillNeed("ether", 1000.0).ok());
        REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    }
    CHECK(crystal->isMature());

    GrowthWorld::instance().events().clear();
    REQUIRE(crystal->refillNeed("radiation", 1000.0).ok());
    REQUIRE(crystal->refillNeed("ether", 1000.0).ok());
    REQUIRE(GrowthWorld::instance().advanceDays(2.0).ok());
    bool produced = false;
    for (int i = 0; i < GrowthWorld::instance().events().count(); ++i) {
        const GrowthEvent* event = GrowthWorld::instance().events().at(i);
        if (event && event->kind == GrowthEventKind::Produced) produced = true;
    }
    CHECK(produced);

    const int before = static_cast<int>(Organism::liveOrganisms().size());
    REQUIRE(GrowthWorld::instance().tryReproduce(*crystal).ok());
    CHECK(static_cast<int>(Organism::liveOrganisms().size()) > before);
    CHECK(!crystal->isMature());  // parentResetsStagesOnBirth
    CHECK_EQ(crystal->stageId(), std::string("shard"));

    for (int i = 0; i < 4; ++i) {
        REQUIRE(crystal->refillNeed("radiation", 1000.0).ok());
        REQUIRE(crystal->refillNeed("ether", 1000.0).ok());
        REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    }
    CHECK(crystal->isMature());
    auto yield = crystal->harvest();
    REQUIRE(yield.ok());
    CHECK_EQ(yield.value()[0].itemId, std::string("item.crystal_core"));
}

TEST_CASE("growth.xeno.slime_self_bud_and_custom_calendar") {
    CleanGrowth clean;
    const char* json = R"json({
      "id": "xeno.slime",
      "kind": "xeno.slime",
      "stages": [{"id": "blob", "durationDays": 1}, {"id": "colony", "durationDays": 1}],
      "needs": [{"id": "moisture", "drainPerDay": 30, "minPermille": 50, "lethalWhenEmpty": true}],
      "reproduction": {"mode": "self_bud", "intervalDays": 1, "offspringCountMin": 2, "offspringCountMax": 2}
    })json";
    REQUIRE(SpeciesRegistry::loadFromJson(json).ok());
    auto slime = Organism::createOrganism("xeno.slime");
    REQUIRE(slime.ok());
    for (int i = 0; i < 3; ++i) {
        REQUIRE(slime.value()->refillNeed("moisture", 1000.0).ok());
        REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    }
    CHECK(slime.value()->isMature());
    const int before = static_cast<int>(Organism::liveOrganisms().size());
    REQUIRE(slime.value()->refillNeed("moisture", 1000.0).ok());
    REQUIRE(GrowthWorld::instance().advanceDays(1.0).ok());
    CHECK(static_cast<int>(Organism::liveOrganisms().size()) >= before + 2);
}

TEST_CASE("growth.calendar.custom_layout_json") {
    CleanGrowth clean;
    Growth      module;
    REQUIRE(module
                .setSeasonLayoutFromJson(
                    R"json([{"id":"rise","days":5},{"id":"peak","days":5},{"id":"fall","days":5}])json")
                .ok());
    CHECK_EQ(module.seasonName(), std::string("rise"));
    REQUIRE(module.advanceDays(5.0).ok());
    CHECK_EQ(module.seasonName(), std::string("peak"));
    REQUIRE(module.advanceDays(5.0).ok());
    CHECK_EQ(module.seasonName(), std::string("fall"));
}

TEST_CASE("growth.calendar.admits_exact_integers_and_rejects_cursor_overflow_atomically") {
    CleanGrowth clean;
    auto&       world    = GrowthWorld::instance();
    auto&       calendar = world.calendar();
    REQUIRE(calendar.setSeasonLayoutFromJson(R"([{"id":"short","days":5.0},{"id":"long","days":6}])").ok());
    REQUIRE_EQ(calendar.seasonLayout().front().days, 5);
    REQUIRE(!calendar.setSeasonLayoutFromJson(R"([{"id":"replace","days":1},{"id":"fraction","days":2.5}])").ok());
    REQUIRE(!calendar.setSeasonLayoutFromJson(R"([{"id":"wide","days":2147483650}])").ok());
    REQUIRE_EQ(calendar.seasonLayout().front().id, "short");
    REQUIRE_EQ(calendar.seasonCount(), 2);

    REQUIRE(!SpeciesRegistry::loadFromJson(R"({
        "id":"fraction","stages":[{"id":"young","durationDays":1}],
        "harvestYield":[{"itemId":"crop","minCount":2.5}]
    })")
                 .ok());
    REQUIRE(!SpeciesRegistry::loadFromJson(R"({
        "id":"wide","stages":[{"id":"young","durationDays":1}],
        "harvestYield":[{"itemId":"crop","minCount":2147483650}]
    })")
                 .ok());
    REQUIRE_EQ(SpeciesRegistry::count(), 0);

    // This duration cannot decrease by repeatedly subtracting one in double.
    REQUIRE(world.advanceDays(0x1p54).ok());
    REQUIRE_EQ(calendar.dayIndex(), std::int64_t{1} << 54);
    calendar.reset();
    REQUIRE(calendar.advanceWholeDays(std::numeric_limits<std::int64_t>::max()).ok());
    REQUIRE(!calendar.advanceWholeDays(1).ok());
    REQUIRE_EQ(calendar.dayIndex(), std::numeric_limits<std::int64_t>::max());

    REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());
    auto crop = Organism::createOrganism("crop.wheat");
    REQUIRE(crop.ok());
    const auto water = crop.value()->waterPermille();
    REQUIRE(!world.advanceDays(1.25).ok());
    REQUIRE_EQ(crop.value()->waterPermille(), water);
    REQUIRE_EQ(crop.value()->stageProgressDays(), 0.0);
    REQUIRE_EQ(world.events().count(), 0);
    REQUIRE_EQ(calendar.dayIndex(), std::numeric_limits<std::int64_t>::max());
}

TEST_CASE("growth.calendar.slices_newborns_in_later_days_and_resets_fraction") {
    CleanGrowth clean;
    auto&       world = GrowthWorld::instance();
    REQUIRE(world.advanceDays(0.75).ok());
    world.calendar().reset();
    REQUIRE(world.advanceDays(0.5).ok());
    REQUIRE_EQ(world.calendar().dayIndex(), 0);
    REQUIRE(world.advanceDays(0.5 - 5e-13).ok());
    REQUIRE_EQ(world.calendar().dayIndex(), 1);
    world.calendar().reset();

    REQUIRE(SpeciesRegistry::loadFromJson(R"([
        {"id":"parent","stages":[{"id":"adult","durationDays":0.5}],
         "reproduction":{"mode":"self_bud","intervalDays":1,"offspringSpeciesId":"child"}},
        {"id":"child","stages":[{"id":"young","durationDays":1.25}]}
    ])")
                .ok());
    REQUIRE(Organism::createOrganism("parent").ok());
    REQUIRE(world.advanceDays(2.5).ok());
    REQUIRE_EQ(world.calendar().dayIndex(), 2);
    int young  = 0;
    int mature = 0;
    for (Organism* organism : Organism::liveOrganisms()) {
        if (organism->speciesId() != "child") continue;
        if (organism->isMature()) {
            ++mature;
        } else {
            ++young;
            REQUIRE_EQ(organism->stageProgressDays(), 0.5);
        }
    }
    REQUIRE_EQ(mature, 1);
    REQUIRE_EQ(young, 1);
}

TEST_CASE("growth.replay.birth_ids_order_events_after_reset") {
    CleanGrowth clean;
    Growth      module;
    const auto* originalWorld = &GrowthWorld::instance();
    const auto  play          = [&] {
        module.resetWorld();
        REQUIRE(&GrowthWorld::instance() == originalWorld);
        module.setRngSeed(42);
        REQUIRE(SpeciesRegistry::registerSpecies(wheat()).ok());
        REQUIRE(!module.spawn("missing").ok());
        REQUIRE(!module.spawnAnimal("crop.wheat").ok());
        auto first  = module.plant("crop.wheat");
        auto second = module.plant("crop.wheat");
        REQUIRE(first.ok());
        REQUIRE(second.ok());
        REQUIRE_EQ(static_cast<std::uint64_t>(first.value()->stableId()), 1u);
        REQUIRE_EQ(static_cast<std::uint64_t>(second.value()->stableId()), 2u);
        REQUIRE(module.advanceDays(1.0).ok());
        REQUIRE_EQ(module.eventCount(), 2);
        REQUIRE_EQ(module.eventOrganismId(0), 1u);
        REQUIRE_EQ(module.eventOrganismId(1), 2u);
    };
    play();
    play();
}

TEST_CASE("growth.reproduction.missing_offspring_preserves_timer_and_retries") {
    CleanGrowth clean;
    auto&       world = GrowthWorld::instance();
    REQUIRE(SpeciesRegistry::loadFromJson(R"({
        "id":"parent","stages":[{"id":"adult","durationDays":0.1}],
        "reproduction":{"mode":"self_bud","intervalDays":1,"offspringSpeciesId":"child"}
    })")
                .ok());
    auto created = Organism::createOrganism("parent");
    REQUIRE(created.ok());
    auto* parent = created.value();
    REQUIRE(world.advanceDays(0.25).ok());
    REQUIRE(parent->isMature());
    world.events().clear();
    auto forced = world.tryReproduce(*parent);
    REQUIRE(!forced.ok());
    REQUIRE_EQ(parent->reproduction()->daysSinceReproduce, 0.25);
    REQUIRE_EQ(world.events().count(), 0);

    auto blocked = world.advanceDays(0.75);
    REQUIRE(blocked.ok());
    REQUIRE_EQ(blocked.diagnostics().size(), 1u);
    REQUIRE_EQ(blocked.diagnostics().front().code(), eve::DiagnosticCode::NotFound);
    REQUIRE(!parent->isDead());
    REQUIRE_EQ(parent->reproduction()->daysSinceReproduce, 1.0);
    REQUIRE_EQ(world.events().count(), 0);

    REQUIRE(SpeciesRegistry::loadFromJson(R"({"id":"child","stages":[{"id":"young","durationDays":1}]})").ok());
    REQUIRE(world.advanceDays(0.25).ok());
    REQUIRE_EQ(parent->reproduction()->daysSinceReproduce, 0.25);
    REQUIRE_EQ(world.events().count(), 2);
    REQUIRE_EQ(world.events().at(0)->kind, GrowthEventKind::Bred);
    REQUIRE_EQ(world.events().at(1)->kind, GrowthEventKind::Offspring);
    REQUIRE_EQ(static_cast<std::uint64_t>(world.events().at(1)->organismId), 2u);
}

TEST_CASE("growth.reproduction.periodic_work_rejects_unrepresentable_counts") {
    CleanGrowth clean;
    auto&       world = GrowthWorld::instance();
    REQUIRE(SpeciesRegistry::loadFromJson(R"({
        "id":"tiny","stages":[{"id":"adult","durationDays":0.1}],
        "produceIntervalDays":1e-20,"produceYield":[{"itemId":"fruit","minCount":1,"maxCount":1}],
        "reproduction":{"mode":"self_bud","intervalDays":1e-20}
    })")
                .ok());
    auto created = Organism::createOrganism("tiny");
    REQUIRE(created.ok());
    auto step = world.advanceDays(1.0);
    REQUIRE(step.ok());
    REQUIRE_EQ(step.diagnostics().size(), 2u);
    REQUIRE_EQ(world.calendar().dayIndex(), 1);
    REQUIRE_EQ(world.events().count(), 1);
    REQUIRE_EQ(Organism::liveOrganisms().size(), 1u);
}
