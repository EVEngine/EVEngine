#pragma once
#include "common/Export.h"

#include "common/Result.h"
#include "common/Time.h"
#include "growth/GrowthCalendar.h"
#include "growth/GrowthEvents.h"
#include "growth/Organism.h"

#include <cstdint>

namespace eve::growth {

/**
 * @brief Owner of calendar, RNG seed, and the sole simulation advance path.
 *
 * The process-wide owner drives one active ECS table per Growth episode.
 * Callers use instance() and inject SimulationStep (or explicit sim days).
 */
class EVENGINE_API_FOUNDATION GrowthWorld {
public:
    GrowthWorld(const GrowthWorld&)            = delete;
    GrowthWorld& operator=(const GrowthWorld&) = delete;

    /** @brief Seconds of SimulationStep.delta that equal one simulation day. */
    [[nodiscard]] Result<void> setSecondsPerSimDay(double seconds) noexcept;
    [[nodiscard]] double       secondsPerSimDay() const noexcept { return secondsPerSimDay_; }

    /** @brief Deterministic seed for disease / yield hash streams. */
    void                        setRngSeed(std::uint64_t seed) noexcept { rngSeed_ = seed; }
    [[nodiscard]] std::uint64_t rngSeed() const noexcept { return rngSeed_; }

    [[nodiscard]] GrowthCalendar&       calendar() noexcept { return calendar_; }
    [[nodiscard]] const GrowthCalendar& calendar() const noexcept { return calendar_; }
    [[nodiscard]] GrowthEventLog&       events() noexcept { return events_; }
    [[nodiscard]] const GrowthEventLog& events() const noexcept { return events_; }

    /**
     * @brief Converts a fixed SimulationStep into fractional sim days and advances.
     * @cost Linear in live organism count for the fractional day span.
     */
    [[nodiscard]] Result<void> step(const SimulationStep& step);

    /**
     * @brief Advances every live organism by simulation days (may be fractional).
     * @param days Finite, non-negative simulation duration.
     * @return Success, possibly with warnings for blocked periodic work. InvalidArgument is returned
     *         before applying any slice if the duration or resulting day is out of range.
     * @note Call on the current ECS table's owner thread. New organisms join on the next admitted slice,
     *       subject to the caller's enclosing ECS defer scope. No callbacks are invoked.
     * @cost Visits and orders live organisms by logical birth ID once per day slice, then performs their event work.
     */
    [[nodiscard]] Result<void> advanceDays(double days);

    /**
     * @brief Starts pair_gestation on carrier when both partners satisfy the species rules.
     * @cost Cheap validation + component write; offspring spawn on later advance.
     */
    [[nodiscard]] Result<void> tryBreed(Organism& carrier, Organism& partner);

    /**
     * @brief Triggers a solo reproduction pulse for self_bud / fission / spore_burst.
     * @remarks Interval modes also fire automatically from advanceDays; this forces one attempt.
     * @cost Cheap validation; may spawn organisms immediately.
     */
    [[nodiscard]] Result<void> tryReproduce(Organism& organism);

    /** @brief Clears organisms' world-facing bookkeeping used by tests (events + calendar). */
    void resetForTests();

    /** @brief Process-wide world used by Organism helpers and the Growth module. */
    [[nodiscard]] static GrowthWorld& instance();
    /**
     * @brief Clear organisms in the current ECS table and begin a fresh Growth episode.
     * @note Call on the table owner thread before ending the current Growth episode.
     *       The process-wide World object's address stays valid across reset.
     */
    static void resetInstance();

private:
    friend class Organism;

    GrowthWorld()                                  = default;
    GrowthWorld& operator=(GrowthWorld&&) noexcept = default;

    enum class BirthMode { Gestation, Interval, Forced };
    [[nodiscard]] bool canAssignBirthIds(std::uint64_t count) const noexcept;
    /**
     * @brief Create one organism after admitting its identity.
     * @param species Definition borrowed only during construction.
     * @return The initialized ECS organism.
     * @ownership The caller borrows the organism from the current ECS table.
     * @lifetime Valid until entity release or destruction of the table.
     */
    Organism*            createOrganism(const SpeciesDef& species);
    void                 applyDaySlice(Organism& organism, double days, std::int64_t dayIndexForHash,
                                       std::vector<Diagnostic>& warnings);
    void                 drainNeeds(Organism& organism, const SpeciesDef& species, double days);
    [[nodiscard]] double growthMultiplier(Organism& organism, const SpeciesDef& species);
    void                 advanceGrowth(Organism& organism, const SpeciesDef& species, double days);
    void advanceDisease(Organism& organism, const SpeciesDef& species, double days, std::int64_t dayIndexForHash);
    [[nodiscard]] Result<void> advanceProduce(Organism& organism, const SpeciesDef& species, double days);
    [[nodiscard]] Result<void> advanceReproduction(Organism& organism, const SpeciesDef& species, double days);
    [[nodiscard]] Result<void> spawnOffspring(Organism& parent, const SpeciesDef& species, BirthMode mode);
    void                       emit(GrowthEventKind kind, Organism& organism, std::string detail);

    GrowthCalendar calendar_;
    GrowthEventLog events_;
    double         secondsPerSimDay_ = 60.0;
    std::uint64_t  rngSeed_          = 1;
    std::uint64_t  lastBirthId_      = 0;
};

}  // namespace eve::growth
