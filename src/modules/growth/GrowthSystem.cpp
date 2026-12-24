#include "growth/GrowthSystem.h"

#include "common/Diagnostic.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numeric>

namespace eve::growth {
namespace {

double clampPermille(double value) {
    if (!std::isfinite(value)) return 0.0;
    return std::clamp(value, 0.0, 1000.0);
}

std::uint64_t splitmix64(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

double unitHash(std::uint64_t seed, std::uint64_t stream, std::uint64_t key) {
    const std::uint64_t mixed = splitmix64(seed ^ (stream + 0x9e3779b97f4a7c15ULL) ^ key);
    return static_cast<double>(mixed >> 11) * (1.0 / 9007199254740992.0);  // [0,1)
}

double meterValue(const Organism::VitalNeeds& needs, const std::string& id) {
    auto it = needs.meters.find(id);
    if (it == needs.meters.end()) return 0.0;
    return it->second;
}

bool anyLethalEmpty(const Organism::VitalNeeds& needs, const SpeciesDef& species) {
    bool sawLethal = false;
    bool allLethalEmpty = true;
    for (const NeedMeterDef& need : species.needs) {
        if (!need.lethalWhenEmpty) continue;
        sawLethal = true;
        if (meterValue(needs, need.id) > 0.0) allLethalEmpty = false;
    }
    return sawLethal && allLethalEmpty;
}

bool isStressed(const Organism::VitalNeeds& needs, const SpeciesDef& species) {
    for (const NeedMeterDef& need : species.needs) {
        if (meterValue(needs, need.id) < need.minPermille) return true;
    }
    return false;
}

bool isSoloMode(ReproductionMode mode) {
    return mode == ReproductionMode::SelfBud || mode == ReproductionMode::Fission ||
           mode == ReproductionMode::SporeBurst;
}

int offspringCount(const ReproductionDef& def) {
    return std::max(1, std::midpoint(def.offspringCountMin, def.offspringCountMax));
}

struct PeriodicWork {
    int    count;
    double remainder;
};

Result<PeriodicWork> planPeriodicWork(double elapsed, double interval, int availableEvents) {
    const double remainder      = std::fmod(elapsed, interval);
    const double periods        = std::round((elapsed - remainder) / interval);
    const double tolerance      = std::min(1e-12, interval * 0.5);
    const bool   closesBoundary = remainder > 0.0 && interval - remainder <= tolerance;
    const double count          = periods + (closesBoundary ? 1.0 : 0.0);
    if (!std::isfinite(count) || count > availableEvents) {
        return Result<PeriodicWork>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                               "periodic work exceeds the event log count range",
                                                               "growth.advance"));
    }
    return Result<PeriodicWork>::success({static_cast<int>(count), closesBoundary ? 0.0 : remainder});
}

}  // namespace

GrowthWorld& GrowthWorld::instance() {
    static GrowthWorld world;
    return world;
}

bool GrowthWorld::canAssignBirthIds(std::uint64_t count) const noexcept {
    return count <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) - lastBirthId_;
}

Organism* GrowthWorld::createOrganism(const SpeciesDef& species) {
    auto* organism = Organism::createFromSpecies(species, static_cast<OrganismId>(lastBirthId_ + 1));
    ++lastBirthId_;
    return organism;
}

void GrowthWorld::resetInstance() {
    {
        auto organisms = ecs::View<Organism, Organism::Growth>();
        for (auto it = organisms.begin(); it != organisms.end(); ++it) it.entity()->release();
    }
    instance() = GrowthWorld{};
}

Result<void> GrowthWorld::setSecondsPerSimDay(double seconds) noexcept {
    if (!(seconds > 0.0) || !std::isfinite(seconds)) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "secondsPerSimDay must be finite and > 0",
                                                       "growth.world.secondsPerSimDay"));
    }
    secondsPerSimDay_ = seconds;
    return Result<void>::success();
}

void GrowthWorld::emit(GrowthEventKind kind, Organism& organism, std::string detail) {
    GrowthEvent event;
    event.kind       = kind;
    event.organismId = organism.stableId();
    event.speciesId  = organism.speciesId();
    event.detail     = std::move(detail);
    events_.push(std::move(event));
}

void GrowthWorld::resetForTests() {
    calendar_.reset();
    events_.clear();
}

Result<void> GrowthWorld::step(const SimulationStep& step) {
    if (step.delta.nanoseconds() < 0) {
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "SimulationStep.delta must be non-negative", "growth.world.step"));
    }
    const double days = step.delta.seconds() / secondsPerSimDay_;
    return advanceDays(days);
}

Result<void> GrowthWorld::advanceDays(double days) {
    if (!std::isfinite(days) || days < 0.0) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "days must be finite and >= 0",
                                                       "growth.world.advanceDays"));
    }
    if (days == 0.0) return Result<void>::success();

    std::vector<Diagnostic> warnings;
    std::vector<Organism*>  ordered;
    const auto              finish = [&warnings] {
        if (warnings.empty()) return Result<void>::success();
        return Result<void>::success(Status(StatusCode::Applied, std::move(warnings)));
    };
    const auto applySlice = [this, &ordered, &warnings](double slice) {
        const std::int64_t dayForHash = calendar_.dayIndex();
        // The View defers structure changes. Children created by this slice
        // become visible to the next slice after the View releases its defer scope.
        auto organisms = ecs::View<Organism, Organism::Growth>();
        ordered.clear();
        for (auto it = organisms.begin(); it != organisms.end(); ++it) {
            if (!it.entity()->isDead()) ordered.push_back(it.entity());
        }
        std::sort(ordered.begin(), ordered.end(),
                  [](Organism* lhs, Organism* rhs) { return lhs->stableId() < rhs->stableId(); });
        for (Organism* organism : ordered) applyDaySlice(*organism, slice, dayForHash, warnings);
        ordered.clear();
    };
    constexpr double dayBoundaryTolerance = 1e-12;
    const double     fraction             = calendar_.dayFraction_;
    if (fraction + days + dayBoundaryTolerance < 1.0) {
        applySlice(days);
        calendar_.dayFraction_ += days;
        return finish();
    }

    // Split before subtracting slices. A double with a large integer part
    // may round away subtraction of one day and never decrease.
    double       wholePart      = 0.0;
    const double fractionalPart = std::modf(days, &wholePart);
    const auto   overflow       = [] {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                               "calendar day would exceed Int64", "growth.world.advanceDays"));
    };
    if (wholePart >= 0x1p63) return overflow();
    const auto   wholeDays     = static_cast<std::int64_t>(wholePart);
    const double firstSlice    = std::min(days, 1.0 - fraction);
    const auto   fullSlices    = wholeDays > 0 ? wholeDays - 1 : 0;
    const double tail          = wholeDays > 0 ? fractionalPart + fraction : days - firstSlice;
    const auto   tailCrossings = static_cast<std::int64_t>(tail + dayBoundaryTolerance);
    const auto   crossings     = 1 + fullSlices + tailCrossings;
    if (crossings > std::numeric_limits<std::int64_t>::max() - calendar_.dayIndex()) return overflow();

    bool hasOrganisms = false;
    {
        auto organisms = ecs::View<Organism, Organism::Growth>();
        hasOrganisms   = organisms.begin() != organisms.end();
    }
    if (hasOrganisms) {
        applySlice(firstSlice);
        calendar_.advanceAdmittedWholeDays(1);
        for (std::int64_t i = 0; i < fullSlices; ++i) {
            applySlice(1.0);
            calendar_.advanceAdmittedWholeDays(1);
        }
        double remaining = tail;
        for (std::int64_t i = 0; i < tailCrossings; ++i) {
            const double slice = std::min(remaining, 1.0);
            applySlice(slice);
            calendar_.advanceAdmittedWholeDays(1);
            remaining -= slice;
        }
        if (remaining > 0.0) applySlice(remaining);
    } else {
        calendar_.advanceAdmittedWholeDays(crossings);
    }
    calendar_.dayFraction_ = std::max(0.0, tail - static_cast<double>(tailCrossings));
    return finish();
}

void GrowthWorld::drainNeeds(Organism& organism, const SpeciesDef& species, double days) {
    auto& needs = *organism.vitalNeeds();
    for (const NeedMeterDef& need : species.needs) {
        const double current = meterValue(needs, need.id);
        needs.meters[need.id] = clampPermille(current - need.drainPerDay * days);
    }
    if (anyLethalEmpty(needs, species)) {
        organism.growth()->dead = true;
        emit(GrowthEventKind::Died, organism, "neglect");
    }
}

double GrowthWorld::growthMultiplier(Organism& organism, const SpeciesDef& species) {
    if (organism.isDead()) return 0.0;
    const auto& needs = *organism.vitalNeeds();
    for (const NeedMeterDef& need : species.needs) {
        if (need.requiredForGrowth && meterValue(needs, need.id) < need.minPermille) return 0.0;
    }

    double mul = 1.0;
    const std::string seasonId = calendar_.seasonId();
    if (!species.seasonMulById.empty()) {
        auto it = species.seasonMulById.find(seasonId);
        if (it != species.seasonMulById.end()) mul = it->second;
    } else if (!species.seasonMul.empty()) {
        const int index = calendar_.seasonIndex();
        if (index >= 0 && index < static_cast<int>(species.seasonMul.size())) {
            mul = species.seasonMul[static_cast<std::size_t>(index)];
        } else {
            mul = species.seasonMul.back();
        }
    }
    if (organism.isDiseased()) mul *= organism.health()->diseaseGrowthMul;
    if (!(mul > 0.0) || !std::isfinite(mul)) return 0.0;
    return mul;
}

void GrowthWorld::advanceGrowth(Organism& organism, const SpeciesDef& species, double days) {
    auto& growth = *organism.growth();
    if (growth.dead || growth.mature || growth.harvested) return;
    if (growth.stageIndex < 0 || growth.stageIndex >= static_cast<int>(species.stages.size())) return;

    const double mul = growthMultiplier(organism, species);
    if (mul <= 0.0) return;

    double remaining = days * mul;
    while (remaining > 0.0 && !growth.mature && !growth.dead) {
        const GrowthStageDef& stage = species.stages[static_cast<std::size_t>(growth.stageIndex)];
        const double          need  = stage.durationDays - growth.stageProgressDays;
        if (remaining + 1e-12 < need) {
            growth.stageProgressDays += remaining;
            remaining = 0.0;
            break;
        }
        remaining -= need;
        growth.stageProgressDays = 0.0;
        if (growth.stageIndex + 1 >= static_cast<int>(species.stages.size())) {
            growth.mature = true;
            emit(GrowthEventKind::Matured, organism, stage.id);
            break;
        }
        ++growth.stageIndex;
        emit(GrowthEventKind::StageChanged, organism, species.stages[static_cast<std::size_t>(growth.stageIndex)].id);
    }
}

void GrowthWorld::advanceDisease(Organism& organism, const SpeciesDef& species, double days,
                                 std::int64_t dayIndexForHash) {
    auto& health = *organism.health();
    if (!health.activeDiseaseId.empty()) {
        health.diseaseDaysLeft -= days;
        if (health.diseaseDaysLeft <= 0.0) {
            health.activeDiseaseId.clear();
            health.diseaseDaysLeft  = 0.0;
            health.diseaseGrowthMul = 1.0;
            emit(GrowthEventKind::Cured, organism, {});
        }
        return;
    }

    if (species.diseases.empty() || days <= 0.0) return;
    if (!isStressed(*organism.vitalNeeds(), species)) return;

    const double resist = std::clamp(species.baseDiseaseResist, 0.0, 1.0);
    for (std::size_t i = 0; i < species.diseases.size(); ++i) {
        const DiseaseSusceptibility& disease = species.diseases[i];
        const double                 chance  = std::clamp(disease.chancePerDay * days * (1.0 - resist), 0.0, 1.0);
        const double                 roll    = unitHash(rngSeed_, 0xD15EA5EULL,
                                                        splitmix64(splitmix64(static_cast<std::uint64_t>(organism.stableId())) ^
                                                                   static_cast<std::uint64_t>(dayIndexForHash)) ^
                                                            static_cast<std::uint64_t>(i));
        if (roll < chance) {
            health.activeDiseaseId  = disease.diseaseId;
            health.diseaseDaysLeft  = disease.durationDays;
            health.diseaseGrowthMul = disease.growthMul;
            emit(GrowthEventKind::Diseased, organism, disease.diseaseId);
            break;
        }
    }
}

Result<void> GrowthWorld::advanceProduce(Organism& organism, const SpeciesDef& species, double days) {
    if (!organism.isMature() || organism.isDead() || !(species.produceIntervalDays > 0.0) ||
        species.produceYield.empty())
        return Result<void>::success();

    auto& produce = *organism.produce();
    produce.daysSinceProduce += days;
    auto work = planPeriodicWork(produce.daysSinceProduce, species.produceIntervalDays,
                                 std::numeric_limits<int>::max() - events_.count());
    if (!work) return Result<void>::failure(work.status());
    for (int i = 0; i < work.value().count; ++i) {
        emit(GrowthEventKind::Produced, organism, species.produceYield.front().itemId);
    }
    produce.daysSinceProduce = work.value().remainder;
    return Result<void>::success();
}

Result<void> GrowthWorld::spawnOffspring(Organism& parent, const SpeciesDef& species, BirthMode mode) {
    const auto& def         = species.reproduction;
    const auto& offspringId = def.offspringSpeciesId.empty() ? species.id : def.offspringSpeciesId;
    const auto* offspring   = SpeciesRegistry::find(offspringId);
    if (!offspring) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::NotFound,
                                                       "unknown offspring species: " + offspringId,
                                                       "growth.reproduction.offspringSpeciesId"));
    }
    const int count = offspringCount(def);
    const int parentEvents =
        (mode != BirthMode::Gestation ? 1 : 0) + (def.parentDiesOnBirth || def.parentResetsStagesOnBirth ? 1 : 0);
    if (!canAssignBirthIds(static_cast<std::uint64_t>(count)) ||
        count > std::numeric_limits<int>::max() - events_.count() - parentEvents) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "offspring exceed event or identity capacity",
                                                       "growth.reproduction"));
    }

    std::vector<Organism*> children;
    children.reserve(static_cast<std::size_t>(count));
    ecs::ScopedDefer defer;
    try {
        for (int i = 0; i < count; ++i) {
            const auto nextId = static_cast<OrganismId>(lastBirthId_ + 1 + static_cast<std::uint64_t>(i));
            children.push_back(Organism::createFromSpecies(*offspring, nextId));
        }
    } catch (...) {
        for (Organism* child : children) child->release();
        throw;
    }
    lastBirthId_ += static_cast<std::uint64_t>(count);

    auto& repro = *parent.reproduction();
    switch (mode) {
        case BirthMode::Gestation:
            repro.pregnant              = false;
            repro.gestationProgressDays = 0.0;
            break;
        case BirthMode::Interval:
            repro.daysSinceReproduce = std::max(0.0, repro.daysSinceReproduce - def.intervalDays);
            emit(GrowthEventKind::Bred, parent, "auto:" + species.kindId);
            break;
        case BirthMode::Forced:
            repro.daysSinceReproduce = 0.0;
            emit(GrowthEventKind::Bred, parent, "forced:" + species.kindId);
            break;
    }
    for (Organism* child : children) emit(GrowthEventKind::Offspring, *child, offspringId);

    auto& growth = *parent.growth();
    if (def.parentDiesOnBirth) {
        growth.dead = true;
        emit(GrowthEventKind::Died, parent, "fission");
    } else if (def.parentResetsStagesOnBirth) {
        growth.stageIndex        = 0;
        growth.stageProgressDays = 0.0;
        growth.mature            = false;
        growth.harvested         = false;
        emit(GrowthEventKind::StageChanged, parent, species.stages.front().id);
    }
    return Result<void>::success();
}

Result<void> GrowthWorld::advanceReproduction(Organism& organism, const SpeciesDef& species, double days) {
    auto& repro = *organism.reproduction();
    const ReproductionDef& def = species.reproduction;

    if (def.mode == ReproductionMode::PairGestation) {
        if (!repro.pregnant) return Result<void>::success();
        repro.gestationProgressDays += days;
        if (repro.gestationProgressDays + 1e-12 < def.gestationDays) return Result<void>::success();
        return spawnOffspring(organism, species, BirthMode::Gestation);
    }

    if (!isSoloMode(def.mode) || !organism.isMature() || organism.isDead() || !(def.intervalDays > 0.0))
        return Result<void>::success();

    repro.daysSinceReproduce += days;
    if (def.parentDiesOnBirth || def.parentResetsStagesOnBirth) {
        const double tolerance = std::min(1e-12, def.intervalDays * 0.5);
        if (repro.daysSinceReproduce + tolerance >= def.intervalDays)
            return spawnOffspring(organism, species, BirthMode::Interval);
        return Result<void>::success();
    }
    const auto eventBudget = std::numeric_limits<int>::max() - events_.count();
    const auto perPulse    = 1 + static_cast<std::int64_t>(offspringCount(def));
    auto work = planPeriodicWork(repro.daysSinceReproduce, def.intervalDays, static_cast<int>(eventBudget / perPulse));
    if (!work) return Result<void>::failure(work.status());
    for (int i = 0; i < work.value().count; ++i) {
        auto birth = spawnOffspring(organism, species, BirthMode::Interval);
        if (!birth) return birth;
    }
    organism.reproduction()->daysSinceReproduce = work.value().remainder;
    return Result<void>::success();
}

void GrowthWorld::applyDaySlice(Organism& organism, double days, std::int64_t dayIndexForHash,
                                std::vector<Diagnostic>& warnings) {
    const SpeciesDef* species = SpeciesRegistry::find(organism.speciesId());
    if (!species || organism.isDead()) return;
    drainNeeds(organism, *species, days);
    if (organism.isDead()) return;
    advanceDisease(organism, *species, days, dayIndexForHash);
    if (organism.isDead()) return;
    advanceGrowth(organism, *species, days);
    const auto report = [&warnings](Result<void> operation) {
        if (operation) return;
        for (const auto& diagnostic : operation.diagnostics()) {
            warnings.push_back(Diagnostic::warning(diagnostic.code(), diagnostic.message(), diagnostic.path()));
        }
    };
    report(advanceProduce(organism, *species, days));
    report(advanceReproduction(organism, *species, days));
}

Result<void> GrowthWorld::tryBreed(Organism& carrier, Organism& partner) {
    if (&carrier == &partner) {
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "cannot breed an organism with itself", "growth.world.tryBreed"));
    }
    if (carrier.isDead() || partner.isDead()) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "dead organisms cannot breed", "growth.world.tryBreed"));
    }
    if (!carrier.isMature() || !partner.isMature()) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "both organisms must be mature", "growth.world.tryBreed"));
    }
    const SpeciesDef* species = SpeciesRegistry::find(carrier.speciesId());
    if (!species) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "unknown species", "growth.world.tryBreed"));
    }
    const ReproductionDef& def = species->reproduction;
    if (def.mode != ReproductionMode::PairGestation || !def.requiresPartner) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "species reproduction.mode is not pair_gestation",
                                                       "growth.world.tryBreed"));
    }
    if (def.partnerMustSameSpecies && carrier.speciesId() != partner.speciesId()) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument, "partners must share a species",
                                                       "growth.world.tryBreed"));
    }
    if (!(def.gestationDays > 0.0)) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "species cannot breed", "growth.world.tryBreed"));
    }
    if (carrier.isPregnant() || partner.isPregnant()) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "a partner is already pregnant", "growth.world.tryBreed"));
    }

    auto& repro                 = *carrier.reproduction();
    repro.pregnant              = true;
    repro.gestationProgressDays = 0.0;
    emit(GrowthEventKind::Bred, carrier, partner.speciesId());
    return Result<void>::success();
}

Result<void> GrowthWorld::tryReproduce(Organism& organism) {
    if (organism.isDead()) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "dead organisms cannot reproduce", "growth.world.tryReproduce"));
    }
    if (!organism.isMature()) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                       "organism must be mature", "growth.world.tryReproduce"));
    }
    const SpeciesDef* species = SpeciesRegistry::find(organism.speciesId());
    if (!species) {
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "unknown species", "growth.world.tryReproduce"));
    }
    const ReproductionDef& def = species->reproduction;
    if (!isSoloMode(def.mode)) {
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "species reproduction.mode is not a solo mode",
                                                       "growth.world.tryReproduce"));
    }
    return spawnOffspring(organism, *species, BirthMode::Forced);
}

}  // namespace eve::growth
