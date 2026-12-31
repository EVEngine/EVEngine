#include "sensing/Targeting.h"

#include "sensing/SensingGeometry.h"

#include <algorithm>
#include <cmath>
#include <exception>
#include <iterator>
#include <limits>
#include <set>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <utility>

namespace eve::sensing {
namespace {

bool isWorldSpace(CoordinateSpace space) noexcept {
    return space == CoordinateSpace::World2D || space == CoordinateSpace::World3D;
}

bool isGridSpace(CoordinateSpace space) noexcept {
    return space == CoordinateSpace::Grid2D || space == CoordinateSpace::Grid3D;
}

bool sameSpace(const TargetLocation& a, const TargetLocation& b) noexcept {
    return std::visit(
        [](const auto& left, const auto& right) {
            return left.isValid() && right.isValid() && left.space() == right.space();
        },
        a, b);
}

bool sameSpace(const TargetLocation& location, CoordinateSpace space) noexcept {
    return std::visit([space](const auto& value) { return value.isValid() && value.space() == space; }, location);
}

double distanceSquared(const TargetLocation& a, const TargetLocation& b) noexcept {
    return std::visit(
        [](const auto& left, const auto& right) -> double {
            if constexpr (std::is_same_v<std::decay_t<decltype(left)>, WorldPoint> &&
                          std::is_same_v<std::decay_t<decltype(right)>, WorldPoint>) {
                const double dx = static_cast<double>(left.x()) - right.x();
                const double dy = static_cast<double>(left.y()) - right.y();
                const double dz = static_cast<double>(left.z()) - right.z();
                return dx * dx + dy * dy + dz * dz;
            } else if constexpr (std::is_same_v<std::decay_t<decltype(left)>, GridPoint> &&
                                 std::is_same_v<std::decay_t<decltype(right)>, GridPoint>) {
                const double dx = static_cast<double>(left.x()) - right.x();
                const double dy = static_cast<double>(left.y()) - right.y();
                const double dz = static_cast<double>(left.z()) - right.z();
                return dx * dx + dy * dy + dz * dz;
            } else {
                return std::numeric_limits<double>::infinity();
            }
        },
        a, b);
}

bool contains(const TargetingSpec& spec, const TargetLocation& location) noexcept {
    if (spec.worldArea) {
        if (const auto* point = std::get_if<WorldPoint>(&location)) return spec.worldArea->contains(*point);
        return false;
    }
    if (spec.gridArea) {
        if (const auto* point = std::get_if<GridPoint>(&location)) return spec.gridArea->contains(*point);
        return false;
    }
    return true;
}

bool containsAllTags(const std::vector<std::string>& candidate, const std::vector<std::string>& required,
                     const std::vector<std::string>& excluded) {
    const std::set<std::string> tags(candidate.begin(), candidate.end());
    for (const auto& tag : required)
        if (!tags.contains(tag)) return false;
    for (const auto& tag : excluded)
        if (tags.contains(tag)) return false;
    return true;
}

bool inZone(const TargetCandidate& candidate, const std::optional<ZoneRef>& zone) {
    if (!zone) return true;
    return std::find(candidate.zones.begin(), candidate.zones.end(), *zone) != candidate.zones.end();
}

Result<TargetDomain> projectFaction(const FactionRelationFn& relation, std::string_view origin,
                                    std::string_view candidate) {
    try {
        return relation(origin, candidate);
    } catch (const std::exception& exception) {
        return Result<TargetDomain>::failure(
            Diagnostic::error(DiagnosticCode::Failed, exception.what(), "query.factionRelation"));
    } catch (...) {
        return Result<TargetDomain>::failure(
            Diagnostic::error(DiagnosticCode::Failed, "faction relation threw", "query.factionRelation"));
    }
}

std::optional<double> matchingDistance(const TargetingQuery& query, const TargetCandidate& candidate) {
    if (!candidate.subject.isValid() || !sameSpace(candidate.location, query.spec.space)) return std::nullopt;
    if (query.spec.domain != TargetDomain::Any && candidate.domain != query.spec.domain) return std::nullopt;
    if (!containsAllTags(candidate.tags, query.spec.requiredTags, query.spec.excludedTags)) return std::nullopt;
    if (!inZone(candidate, query.spec.zone) || !contains(query.spec, candidate.location)) return std::nullopt;

    const double distance = std::sqrt(distanceSquared(query.originLocation, candidate.location));
    if (distance < static_cast<double>(query.spec.minRange) || distance > static_cast<double>(query.spec.maxRange))
        return std::nullopt;
    return distance;
}

Result<void> validateWorldPair(WorldPoint minimum, WorldPoint maximum, CoordinateSpace expected,
                               const char* operation) {
    if (!minimum.isValid() || !maximum.isValid() || minimum.space() != expected || maximum.space() != expected)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              std::string(operation) + " requires two points in the same coordinate space", {}));
    if (minimum.x() > maximum.x() || minimum.y() > maximum.y() ||
        (expected == CoordinateSpace::World3D && minimum.z() > maximum.z()))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              std::string(operation) + " requires minimum coordinates not greater than maximum", {}));
    return Result<void>::success();
}

Result<void> validateGridPair(GridPoint minimum, GridPoint maximum, CoordinateSpace expected, const char* operation) {
    if (!minimum.isValid() || !maximum.isValid() || minimum.space() != expected || maximum.space() != expected)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              std::string(operation) + " requires two points in the same grid space", {}));
    if (minimum.x() > maximum.x() || minimum.y() > maximum.y() ||
        (expected == CoordinateSpace::Grid3D && minimum.z() > maximum.z()))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              std::string(operation) + " requires minimum cells not greater than maximum", {}));
    return Result<void>::success();
}

}  // namespace

std::optional<ZoneRef> ZoneRef::fromLogicalId(LogicalId id) {
    if (!id.isValid()) return std::nullopt;
    return ZoneRef(std::move(id));
}

Result<WorldPoint> WorldPoint::world2D(float x, float y) {
    if (!std::isfinite(x) || !std::isfinite(y))
        return Result<WorldPoint>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "World2D coordinates must be finite", {}));
    return Result<WorldPoint>::success(WorldPoint(CoordinateSpace::World2D, x, y, 0.f));
}

Result<WorldPoint> WorldPoint::world3D(float x, float y, float z) {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
        return Result<WorldPoint>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "World3D coordinates must be finite", {}));
    return Result<WorldPoint>::success(WorldPoint(CoordinateSpace::World3D, x, y, z));
}

GridPoint GridPoint::grid2D(std::int32_t x, std::int32_t y) noexcept {
    return GridPoint(CoordinateSpace::Grid2D, x, y, 0);
}

GridPoint GridPoint::grid3D(std::int32_t x, std::int32_t y, std::int32_t z) noexcept {
    return GridPoint(CoordinateSpace::Grid3D, x, y, z);
}

Result<WorldArea> WorldArea::circle2D(WorldPoint center, float radius) {
    if (!center.isValid() || center.space() != CoordinateSpace::World2D || !std::isfinite(radius) || radius < 0.f)
        return Result<WorldArea>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              "WorldArea.circle2D requires a finite World2D center and non-negative radius", {}));
    return Result<WorldArea>::success(WorldArea(Shape::Circle2D, center, {}, radius));
}

Result<WorldArea> WorldArea::box2D(WorldPoint minimum, WorldPoint maximum) {
    auto valid = validateWorldPair(minimum, maximum, CoordinateSpace::World2D, "WorldArea.box2D");
    if (!valid) return Result<WorldArea>::failure(valid.status());
    return Result<WorldArea>::success(WorldArea(Shape::Box2D, minimum, maximum, 0.f));
}

Result<WorldArea> WorldArea::sphere3D(WorldPoint center, float radius) {
    if (!center.isValid() || center.space() != CoordinateSpace::World3D || !std::isfinite(radius) || radius < 0.f)
        return Result<WorldArea>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              "WorldArea.sphere3D requires a finite World3D center and non-negative radius", {}));
    return Result<WorldArea>::success(WorldArea(Shape::Sphere3D, center, {}, radius));
}

Result<WorldArea> WorldArea::box3D(WorldPoint minimum, WorldPoint maximum) {
    auto valid = validateWorldPair(minimum, maximum, CoordinateSpace::World3D, "WorldArea.box3D");
    if (!valid) return Result<WorldArea>::failure(valid.status());
    return Result<WorldArea>::success(WorldArea(Shape::Box3D, minimum, maximum, 0.f));
}

Result<WorldArea> WorldArea::cone2D(WorldPoint apex, float dirX, float dirY, float halfAngleRadians, float range) {
    if (!apex.isValid() || apex.space() != CoordinateSpace::World2D || !std::isfinite(dirX) || !std::isfinite(dirY) ||
        !std::isfinite(halfAngleRadians) || !std::isfinite(range) || halfAngleRadians < 0.f ||
        halfAngleRadians > 3.14159265f || range < 0.f || (dirX == 0.f && dirY == 0.f)) {
        return Result<WorldArea>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument,
            "WorldArea.cone2D requires World2D apex, non-zero dir, halfAngle in [0,pi], non-negative range", {}));
    }
    auto direction = WorldPoint::world2D(dirX, dirY);
    if (!direction) return Result<WorldArea>::failure(direction.status());
    return Result<WorldArea>::success(
        WorldArea(Shape::Cone2D, apex, direction.value(), range, halfAngleRadians));
}

bool WorldArea::contains(WorldPoint point) const noexcept {
    if (!valid_ || !point.isValid() || point.space() != space_) return false;
    if (shape_ == Shape::Circle2D || shape_ == Shape::Sphere3D) {
        return detail::isWithinRadius(double(point.x()) - first_.x(), double(point.y()) - first_.y(),
                                      double(point.z()) - first_.z(), radius_);
    }
    if (shape_ == Shape::Cone2D) {
        return detail::isInsideCone2D(double(point.x()) - first_.x(), double(point.y()) - first_.y(), second_.x(),
                                      second_.y(), halfAngle_, radius_);
    }
    return point.x() >= first_.x() && point.x() <= second_.x() && point.y() >= first_.y() && point.y() <= second_.y() &&
           (shape_ == Shape::Box2D || (point.z() >= first_.z() && point.z() <= second_.z()));
}

Result<GridArea> GridArea::box2D(GridPoint minimum, GridPoint maximum) {
    auto valid = validateGridPair(minimum, maximum, CoordinateSpace::Grid2D, "GridArea.box2D");
    if (!valid) return Result<GridArea>::failure(valid.status());
    return Result<GridArea>::success(GridArea(Shape::Box2D, minimum, maximum));
}

Result<GridArea> GridArea::box3D(GridPoint minimum, GridPoint maximum) {
    auto valid = validateGridPair(minimum, maximum, CoordinateSpace::Grid3D, "GridArea.box3D");
    if (!valid) return Result<GridArea>::failure(valid.status());
    return Result<GridArea>::success(GridArea(Shape::Box3D, minimum, maximum));
}

bool GridArea::contains(GridPoint point) const noexcept {
    if (!valid_ || !point.isValid() || point.space() != space_) return false;
    return point.x() >= minimum_.x() && point.x() <= maximum_.x() && point.y() >= minimum_.y() &&
           point.y() <= maximum_.y() &&
           (shape_ == Shape::Box2D || (point.z() >= minimum_.z() && point.z() <= maximum_.z()));
}

Result<void> TargetingSpec::validate() const {
    if ((space != CoordinateSpace::World2D && space != CoordinateSpace::World3D && space != CoordinateSpace::Grid2D &&
         space != CoordinateSpace::Grid3D) ||
        (domain != TargetDomain::Any && domain != TargetDomain::Self && domain != TargetDomain::Ally &&
         domain != TargetDomain::Enemy && domain != TargetDomain::Neutral) ||
        (countPolicy != CountPolicy::FailIfOutOfRange && countPolicy != CountPolicy::TruncateToMax) ||
        (lineOfSight != LineOfSightMode::NotRequired && lineOfSight != LineOfSightMode::Required))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "Unknown targeting specification enum", {}));
    if ((isWorldSpace(space) && gridArea) || (isGridSpace(space) && worldArea))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "TargetingSpec area uses a different coordinate space", {}));
    if (worldArea && !worldArea->isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetingSpec world area must be valid", {}));
    if (gridArea && !gridArea->isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetingSpec grid area must be valid", {}));
    if (worldArea && worldArea->space() != space)
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "TargetingSpec world area does not match its space", {}));
    if (gridArea && gridArea->space() != space)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetingSpec grid area does not match its space", {}));
    if (minCount > maxCount)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetingSpec minCount exceeds maxCount", {}));
    if (!std::isfinite(minRange) ||
        (!(std::isfinite(maxRange) || maxRange == std::numeric_limits<float>::infinity())) || minRange < 0.f ||
        maxRange < minRange)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetingSpec range must be finite and ordered", {}));
    if (zone && !zone->isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetingSpec zone must be valid", {}));
    for (const auto& tag : requiredTags)
        if (tag.empty())
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "requiredTags cannot contain empty keys", {}));
    for (const auto& tag : excludedTags)
        if (tag.empty())
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "excludedTags cannot contain empty keys", {}));
    return Result<void>::success();
}

Result<void> TargetingQuery::validate() const {
    auto specResult = spec.validate();
    if (!specResult) return Result<void>::failure(specResult.status());
    if (!origin.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetingQuery origin must be non-nil", {}));
    if (!sameSpace(originLocation, spec.space))
        return Result<void>::failure(Diagnostic::error(
            DiagnosticCode::InvalidArgument, "TargetingQuery origin and spec use different coordinate spaces", {}));
    return Result<void>::success();
}

Result<void> TargetSet::addSubject(SubjectRef subject) {
    if (!subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet subject must be non-nil", {}));
    if (std::find(subjects_.begin(), subjects_.end(), subject) != subjects_.end())
        return Result<void>::success(Status::success(StatusCode::NoOp));
    subjects_.push_back(subject);
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> TargetSet::setPrimary(SubjectRef subject) {
    if (!subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet primary must be non-nil", {}));
    if (std::find(subjects_.begin(), subjects_.end(), subject) == subjects_.end())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "TargetSet primary must already be a member", {}));
    primary_ = subject;
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> TargetSet::setPoint(TargetLocation point) {
    if (!std::visit([](const auto& value) { return value.isValid(); }, point))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet point must be valid", {}));
    if (point_ && !sameSpace(*point_, point))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet points cannot mix coordinate spaces", {}));
    if (worldArea_ && (!std::get_if<WorldPoint>(&point) || std::get<WorldPoint>(point).space() != worldArea_->space()))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "TargetSet point and world area use different spaces", {}));
    if (gridArea_ && (!std::get_if<GridPoint>(&point) || std::get<GridPoint>(point).space() != gridArea_->space()))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "TargetSet point and grid area use different spaces", {}));
    point_ = std::move(point);
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> TargetSet::setArea(WorldArea area) {
    if (!area.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet world area must be valid", {}));
    if (gridArea_)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet cannot mix world and grid areas", {}));
    if (point_ && (!std::get_if<WorldPoint>(&*point_) || std::get<WorldPoint>(*point_).space() != area.space()))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "TargetSet point and world area use different spaces", {}));
    worldArea_ = std::move(area);
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> TargetSet::setArea(GridArea area) {
    if (!area.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet grid area must be valid", {}));
    if (worldArea_)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "TargetSet cannot mix world and grid areas", {}));
    if (point_ && (!std::get_if<GridPoint>(&*point_) || std::get<GridPoint>(*point_).space() != area.space()))
        return Result<void>::failure(Diagnostic::error(DiagnosticCode::InvalidArgument,
                                                       "TargetSet point and grid area use different spaces", {}));
    gridArea_ = std::move(area);
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> SensingCandidateProvider::upsert(TargetCandidate candidate) {
    if (!candidate.subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "candidate subject must be non-nil", {}));
    if (!std::visit([](const auto& value) { return value.isValid(); }, candidate.location))
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "candidate location must be valid", {}));
    for (const auto& tag : candidate.tags)
        if (tag.empty())
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "candidate tags cannot contain empty keys", {}));
    for (const auto& zone : candidate.zones)
        if (!zone.isValid())
            return Result<void>::failure(
                Diagnostic::error(DiagnosticCode::InvalidArgument, "candidate zones must be valid", {}));
    candidates_[candidate.subject.format()] = std::move(candidate);
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<void> SensingCandidateProvider::remove(SubjectRef subject) {
    if (!subject.isValid())
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument, "candidate subject must be non-nil", {}));
    if (candidates_.erase(subject.format()) == 0)
        return Result<void>::failure(
            Diagnostic::error(DiagnosticCode::NotFound, "candidate subject was not registered", {}));
    return Result<void>::success(Status::success(StatusCode::Applied));
}

Result<std::vector<TargetCandidate>> SensingCandidateProvider::query(const TargetingQuery& query) const {
    auto valid = query.validate();
    if (!valid) return Result<std::vector<TargetCandidate>>::failure(valid.status());
    std::vector<TargetCandidate> result;
    result.reserve(candidates_.size());
    for (const auto& [key, candidate] : candidates_) {
        (void)key;
        if (matchingDistance(query, candidate)) result.push_back(candidate);
    }
    return Result<std::vector<TargetCandidate>>::success(std::move(result));
}

SensingWorldCandidateProvider::SensingWorldCandidateProvider(const SensingWorldCandidateProvider& other)
    : world_(other.world_),
      relation_(other.relation_ ? std::make_shared<FactionRelationFn>(*other.relation_) : nullptr) {}

SensingWorldCandidateProvider& SensingWorldCandidateProvider::operator=(const SensingWorldCandidateProvider& other) {
    if (this != &other) {
        setFactionRelation(other.relation_ ? *other.relation_ : FactionRelationFn{});
        world_ = other.world_;
    }
    return *this;
}

void SensingWorldCandidateProvider::setFactionRelation(FactionRelationFn relation) {
    relation_ = relation ? std::make_shared<FactionRelationFn>(std::move(relation)) : nullptr;
}

Result<std::vector<TargetCandidate>> SensingWorldCandidateProvider::query(const TargetingQuery& query) const {
    auto valid = query.validate();
    if (!valid) return Result<std::vector<TargetCandidate>>::failure(valid.status());
    if (world_ == nullptr)
        return Result<std::vector<TargetCandidate>>::failure(Diagnostic::error(
            DiagnosticCode::Unsupported, "SensingWorldCandidateProvider has no bound SensingWorld", {}));
    if (query.spec.space != CoordinateSpace::World2D && query.spec.space != CoordinateSpace::World3D)
        return Result<std::vector<TargetCandidate>>::failure(Diagnostic::error(
            DiagnosticCode::Unsupported, "SensingWorldCandidateProvider supports world coordinates only", {}));
    if (query.spec.gridArea)
        return Result<std::vector<TargetCandidate>>::failure(Diagnostic::error(
            DiagnosticCode::Unsupported, "SensingWorldCandidateProvider does not support grid areas", {}));
    const auto relation        = relation_;
    const auto requestedDomain = query.spec.domain;
    const auto requestedZone   = query.spec.zone;
    if (requestedDomain != TargetDomain::Any && !relation)
        return Result<std::vector<TargetCandidate>>::failure(Diagnostic::error(
            DiagnosticCode::Unsupported,
            "TargetDomain filters require an injected FactionRelationFn on SensingWorldCandidateProvider", {}));

    const auto* originPoint = std::get_if<WorldPoint>(&query.originLocation);
    if (originPoint == nullptr || !originPoint->isValid() || originPoint->space() != query.spec.space)
        return Result<std::vector<TargetCandidate>>::failure(
            Diagnostic::error(DiagnosticCode::InvalidArgument,
                              "SensingWorldCandidateProvider origin must match the query world space", {}));

    QuerySpec spec;
    spec.minRange        = query.spec.minRange;
    spec.maxRange        = query.spec.maxRange;
    spec.requiredTags    = query.spec.requiredTags;
    spec.excludedTags    = query.spec.excludedTags;
    spec.minCount        = 0;
    spec.maxCount        = std::numeric_limits<std::uint32_t>::max();
    spec.countPolicy     = CountPolicy::TruncateToMax;
    spec.sortKey         = SortKey::DistanceAscending;

    spec.axes    = query.spec.space == CoordinateSpace::World3D ? QueryAxes::XYZ : QueryAxes::XY;
    const auto originId = query.origin.format();
    auto       queried  = world_->query(
        QueryOrigin{originPoint->x(), originPoint->y(), originId, originPoint->z(), query.spec.space}, spec);
    if (!queried) return Result<std::vector<TargetCandidate>>::failure(queried.status());

    std::string originFaction;
    const auto&                  worldFacts = world_->subjects();
    std::vector<std::string>     factions;
    std::vector<TargetCandidate> result;
    result.reserve(queried.value().size());
    if (relation) {
        if (const auto found = worldFacts.find(originId); found != worldFacts.end())
            originFaction = found->second.faction;
        factions.reserve(queried.value().size());
    }
    for (const auto& ranked : queried.value().ranked()) {
        auto persistent = PersistentId::parse(ranked.id);
        if (!persistent)
            return Result<std::vector<TargetCandidate>>::failure(Diagnostic::error(
                DiagnosticCode::InvalidArgument,
                "SensingWorld subject id must be a PersistentId UUID for Targeting adapters", "subject.id"));
        auto location = ranked.space == CoordinateSpace::World3D ? WorldPoint::world3D(ranked.x, ranked.y, ranked.z)
                                                                 : WorldPoint::world2D(ranked.x, ranked.y);
        if (!location) return Result<std::vector<TargetCandidate>>::failure(location.status());
        if (query.spec.worldArea && !query.spec.worldArea->contains(location.value())) continue;

        TargetCandidate candidate;
        candidate.subject  = SubjectRef::fromPersistentId(*persistent);
        candidate.location = std::move(location).takeValue();
        const auto& subjectFacts = worldFacts.at(ranked.id);
        if (relation) factions.push_back(subjectFacts.faction);
        candidate.tags.assign(subjectFacts.tags.begin(), subjectFacts.tags.end());
        candidate.zones.reserve(subjectFacts.zones.size());
        for (const auto& zoneText : subjectFacts.zones) {
            auto logical = LogicalId::parse(zoneText);
            if (!logical)
                return Result<std::vector<TargetCandidate>>::failure(
                    Diagnostic::error(DiagnosticCode::InvalidArgument,
                                      "SensingWorld subject zone must be a valid LogicalId", "subject.zones"));
            auto zone = ZoneRef::fromLogicalId(*logical);
            if (!zone)
                return Result<std::vector<TargetCandidate>>::failure(
                    Diagnostic::error(DiagnosticCode::InvalidArgument,
                                      "SensingWorld subject zone must form a valid ZoneRef", "subject.zones"));
            candidate.zones.push_back(*zone);
        }
        result.push_back(std::move(candidate));
    }
    // Relation callbacks run only after all candidate facts are detached from the world.
    if (relation) {
        for (std::size_t index = 0; index < result.size(); ++index) {
            auto domain = projectFaction(*relation, originFaction, factions[index]);
            if (!domain) return Result<std::vector<TargetCandidate>>::failure(domain.status());
            result[index].domain = std::move(domain).takeValue();
        }
    }
    std::erase_if(result, [&](const TargetCandidate& candidate) {
        return (requestedDomain != TargetDomain::Any && candidate.domain != requestedDomain) ||
               !inZone(candidate, requestedZone);
    });
    return Result<std::vector<TargetCandidate>>::success(std::move(result));
}

Result<TargetSet> TargetingResolver::resolve(const TargetingQuery& query) const {
    auto valid = query.validate();
    if (!valid) return Result<TargetSet>::failure(valid.status());

    auto* provider = cap::query<ISensingCandidateProvider>();
    if (!provider)
        return Result<TargetSet>::failure(
            Diagnostic::error(DiagnosticCode::Unsupported, "Targeting requires an ISensingCandidateProvider", {}));

    auto candidateResult = provider->query(query);
    if (!candidateResult) return Result<TargetSet>::failure(candidateResult.status());
    auto candidates = std::move(candidateResult).takeValue();

    ILineOfSightQuery* los = nullptr;
    if (query.spec.lineOfSight == LineOfSightMode::Required) {
        los = cap::query<ILineOfSightQuery>();
        if (!los)
            return Result<TargetSet>::failure(
                Diagnostic::error(DiagnosticCode::Unsupported,
                                  "Targeting line-of-sight was requested but no provider is registered", {}));
    }

    struct Ranked {
        SubjectRef      subject;
        double          distance = 0.0;
    };
    std::vector<Ranked> accepted;
    accepted.reserve(candidates.size());
    for (const auto& candidate : candidates) {
        if (!candidate.subject.isValid() ||
            !std::visit([](const auto& value) { return value.isValid(); }, candidate.location))
            return Result<TargetSet>::failure(Diagnostic::error(
                DiagnosticCode::InvariantViolation, "candidate provider returned an invalid candidate", {}));
        if (!sameSpace(candidate.location, query.spec.space))
            return Result<TargetSet>::failure(Diagnostic::error(DiagnosticCode::InvariantViolation,
                                                                "candidate provider mixed coordinate spaces", {}));
        const auto distance = matchingDistance(query, candidate);
        if (!distance) continue;
        if (los) {
            auto visible = los->query(query.originLocation, candidate.location);
            if (!visible) return Result<TargetSet>::failure(visible.status());
            if (!std::move(visible).takeValue().visible) continue;
        }
        accepted.push_back(Ranked{candidate.subject, *distance});
    }

    const bool truncate = query.spec.countPolicy == CountPolicy::TruncateToMax;
    if (truncate) {
        std::sort(accepted.begin(), accepted.end(), [](const Ranked& a, const Ranked& b) {
            if (a.distance != b.distance) return a.distance < b.distance;
            return a.subject.persistentId() < b.subject.persistentId();
        });
    }
    // Count identities, preserving provider order or the nearest eligible entry after ranking.
    std::unordered_set<SubjectRef> seen;
    seen.reserve(accepted.size());
    std::erase_if(accepted, [&](const Ranked& entry) { return !seen.insert(entry.subject).second; });

    if (truncate) {
        if (accepted.size() > static_cast<std::size_t>(query.spec.maxCount))
            accepted.resize(static_cast<std::size_t>(query.spec.maxCount));
        if (accepted.size() < static_cast<std::size_t>(query.spec.minCount))
            return Result<TargetSet>::failure(
                Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                  "target candidate count is below TargetingSpec.minCount after truncation", {}));
    } else if (accepted.size() < static_cast<std::size_t>(query.spec.minCount) ||
               accepted.size() > static_cast<std::size_t>(query.spec.maxCount)) {
        return Result<TargetSet>::failure(Diagnostic::error(DiagnosticCode::PreconditionViolation,
                                                            "target candidate count violates TargetingSpec", {}));
    }

    TargetSet result;
    for (const auto& entry : accepted) {
        auto added = result.addSubject(entry.subject);
        std::move(added).expect("TargetingResolver could not add a validated candidate");
    }
    return Result<TargetSet>::success(std::move(result));
}

std::string_view coordinateSpaceName(CoordinateSpace space) noexcept {
    switch (space) {
        case CoordinateSpace::World2D: return "world2d";
        case CoordinateSpace::World3D: return "world3d";
        case CoordinateSpace::Grid2D: return "grid2d";
        case CoordinateSpace::Grid3D: return "grid3d";
    }
    return "unknown";
}

}  // namespace eve::sensing
