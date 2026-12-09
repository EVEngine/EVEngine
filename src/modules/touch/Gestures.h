#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace eve::touch {
/** @brief Pixel-space point; positive Y points down. */
struct TouchPoint {
    double x = 0, y = 0;
};
/** @brief Input contact lifecycle, including focus-loss cancellation. */
enum class ContactPhase { Down, Move, Up, Cancel };
/** @brief Standard gesture kinds; Custom identifies a registered sequence. */
enum class GestureKind { Tap, DoubleTap, LongTap, Pan, Swipe, Zoom, Rotate, Custom };
/** @brief Continuous gesture lifecycle; discrete gestures use Completed. */
enum class GesturePhase { Began, Changed, Ended, Cancelled, Completed };
/** @brief Explicit admission outcome. Rejected input never changes recognition state. */
enum class TouchAdmission {
    Accepted,
    InvalidInput,
    InvalidTime,
    UnknownContact,
    DuplicateContact,
    DuplicateDefinition,
    CapacityExceeded
};
/** @brief Observable outcome of removing a custom gesture definition. */
enum class GestureRemoval { Removed, NotFound };
/** @brief Gesture thresholds in pixels and seconds. All are positive and finite. */
struct GestureSettings {
    double slop = 12, tapSeconds = .3, doubleTapSeconds = .35, longTapSeconds = .6, swipeSeconds = .5,
           swipeDistance = 60;
};
/** @brief Owning contact sample; time is injected monotonic seconds, never wall time. */
struct ContactSample {
    ContactPhase phase = ContactPhase::Down;
    int64_t      id    = 0;
    TouchPoint   position;
    double       time = 0;
};
/** @brief Owning event. Delta/velocity are pixels and pixels/s; scale is relative to pair start, angle radians. */
struct GestureEvent {
    GestureKind  kind  = GestureKind::Tap;
    GesturePhase phase = GesturePhase::Completed;
    int64_t      id    = 0;
    TouchPoint   position, delta, velocity;
    double       time = 0, scale = 1, angle = 0;
    std::string  custom;
};
/**
 * @brief Owner-thread recognizer with a bounded owning event queue and no callbacks.
 * @note Single owner; copies own independent state. Inputs and outputs are values.
 * Call advance with injected seconds for stationary long presses. Same samples produce
 * identical ordering; floating results are tolerance-bounded (1e-6). No persistent state.
 * At most 16 contacts, 64 custom definitions and 256 events; oldest events are evicted
 * with an observable dropped count. Pair gestures use the first two contacts in press order.
 */
class GestureRecognizer {
public:
    /** @brief Set thresholds atomically; success cancels contacts and resets sequence progress.
     * @note Long-press threshold must exceed the tap timeout. Queued events are retained.
     */
    [[nodiscard]] TouchAdmission configure(GestureSettings settings) {
        for (double v : {settings.slop, settings.tapSeconds, settings.doubleTapSeconds, settings.longTapSeconds,
                         settings.swipeSeconds, settings.swipeDistance})
            if (!std::isfinite(v) || v <= 0) return TouchAdmission::InvalidInput;
        if (settings.longTapSeconds <= settings.tapSeconds) return TouchAdmission::InvalidInput;
        cancel();
        settings_ = settings;
        return TouchAdmission::Accepted;
    }
    /** @brief Admit one sample atomically; non-finite, stale and unmatched samples are rejected. */
    [[nodiscard]] TouchAdmission submit(const ContactSample& s) {
        if (!std::isfinite(s.time) || !finite(s.position) || std::abs(s.position.x) > 1e9 ||
            std::abs(s.position.y) > 1e9 || s.time < 0)
            return TouchAdmission::InvalidInput;
        if (s.time < now_) return TouchAdmission::InvalidTime;
        if (s.phase != ContactPhase::Down && s.phase != ContactPhase::Move && s.phase != ContactPhase::Up &&
            s.phase != ContactPhase::Cancel)
            return TouchAdmission::InvalidInput;
        auto it = find(s.id);
        if (s.phase == ContactPhase::Down) {
            if (it != contacts_.end()) return TouchAdmission::DuplicateContact;
            if (contacts_.size() == 16) return TouchAdmission::CapacityExceeded;
        } else if (it == contacts_.end())
            return TouchAdmission::UnknownContact;
        const auto admitted = advance(s.time);
        (void)admitted;
        if (s.phase == ContactPhase::Down) {
            contacts_.push_back({s.id, s.position, s.position, s.time, s.time});
            if (contacts_.size() > 1) {
                lastTap_.reset();
                for (auto& c : contacts_) {
                    c.multi = true;
                }
            }
            startPair();
            return TouchAdmission::Accepted;
        }
        it                    = find(s.id);
        auto&        c        = *it;
        const auto   previous = c.position;
        const double elapsed  = s.time - c.updated;
        c.position            = s.position;
        c.updated             = s.time;
        c.maxDistance         = std::max(c.maxDistance, distance(c.start, c.position));
        const TouchPoint delta{c.position.x - previous.x, c.position.y - previous.y};
        const TouchPoint velocity = elapsed > 0 ? TouchPoint{delta.x / elapsed, delta.y / elapsed} : TouchPoint{};
        if (s.phase != ContactPhase::Cancel && !c.multi) {
            if (!c.pan && !c.longTap && c.maxDistance > settings_.slop) {
                lastTap_.reset();
                c.pan = true;
                emit({GestureKind::Pan, GesturePhase::Began, c.id, c.position, {}, {}, s.time});
            }
            if (c.pan && s.phase == ContactPhase::Move)
                emit({GestureKind::Pan, GesturePhase::Changed, c.id, c.position, delta, velocity, s.time});
        }
        updatePair(s.time);
        if (s.phase == ContactPhase::Up || s.phase == ContactPhase::Cancel) {
            const bool cancelled = s.phase == ContactPhase::Cancel;
            if (cancelled) lastTap_.reset();
            if (c.pan)
                emit({GestureKind::Pan, cancelled ? GesturePhase::Cancelled : GesturePhase::Ended, c.id, c.position,
                      delta, velocity, s.time});
            const double duration = s.time - c.started;
            if (!cancelled && !c.multi && !c.longTap) {
                if (!c.pan && duration <= settings_.tapSeconds && c.maxDistance <= settings_.slop) {
                    emit({GestureKind::Tap, GesturePhase::Completed, c.id, c.position, {}, {}, s.time});
                    if (lastTap_ && s.time - lastTap_->time <= settings_.doubleTapSeconds &&
                        distance(lastTap_->position, c.position) <= settings_.slop * 2) {
                        emit({GestureKind::DoubleTap, GesturePhase::Completed, c.id, c.position, {}, {}, s.time});
                        lastTap_.reset();
                    } else
                        lastTap_ = Tap{c.position, s.time};
                } else if (c.pan && duration > 0 && duration <= settings_.swipeSeconds &&
                           distance(c.start, c.position) >= settings_.swipeDistance) {
                    emit({GestureKind::Swipe,
                          GesturePhase::Completed,
                          c.id,
                          c.position,
                          {c.position.x - c.start.x, c.position.y - c.start.y},
                          {(c.position.x - c.start.x) / duration, (c.position.y - c.start.y) / duration},
                          s.time});
                }
            }
            if (pair_ && (pair_->first == c.id || pair_->second == c.id)) endPair(cancelled, s.time);
            contacts_.erase(it);
            startPair();
        }
        return TouchAdmission::Accepted;
    }
    /** @brief Advance long-press timers; rejects non-monotonic or non-finite seconds. */
    [[nodiscard]] TouchAdmission advance(double seconds) {
        if (!std::isfinite(seconds) || seconds < 0) return TouchAdmission::InvalidInput;
        if (seconds < now_) return TouchAdmission::InvalidTime;
        now_ = seconds;
        for (auto& c : contacts_) {
            if (!c.multi && !c.pan && !c.longTap && c.maxDistance <= settings_.slop &&
                now_ - c.started >= settings_.longTapSeconds) {
                c.longTap = true;
                lastTap_.reset();
                emit({GestureKind::LongTap, GesturePhase::Completed, c.id, c.position, {}, {}, now_});
            }
        }
        return TouchAdmission::Accepted;
    }
    /** @brief Cancel every active gesture, reset sequence progress and tap history; retain queued events. */
    void cancel() {
        endPair(true, now_);
        for (const auto& c : contacts_)
            if (c.pan) emit({GestureKind::Pan, GesturePhase::Cancelled, c.id, c.position, {}, {}, now_});
        contacts_.clear();
        lastTap_.reset();
        for (auto& d : definitions_) d.progress = 0;
    }
    /**
     * @brief Register an owning ordered sequence of completed standard gestures (1..16).
     * @param name Unique nonempty UTF-8 name (up to 128 bytes).
     * @param sequence Standard discrete kinds: Tap, DoubleTap, LongTap, Swipe.
     * @param maxGap Maximum seconds between matching completions; positive and finite.
     * @return Admission status; invalid/duplicate/full definitions leave state unchanged.
     * @cost Linear in existing definitions plus sequence length; register once during setup.
     */
    [[nodiscard]] TouchAdmission define(std::string name, std::vector<GestureKind> sequence, double maxGap) {
        if (name.empty() || name.size() > 128 || sequence.empty() || sequence.size() > 16 || !std::isfinite(maxGap) ||
            maxGap <= 0)
            return TouchAdmission::InvalidInput;
        for (auto kind : sequence)
            if (kind != GestureKind::Tap && kind != GestureKind::DoubleTap && kind != GestureKind::LongTap &&
                kind != GestureKind::Swipe)
                return TouchAdmission::InvalidInput;
        for (const auto& d : definitions_)
            if (d.name == name) return TouchAdmission::DuplicateDefinition;
        if (definitions_.size() == 64) return TouchAdmission::CapacityExceeded;
        definitions_.push_back({std::move(name), std::move(sequence), maxGap});
        return TouchAdmission::Accepted;
    }
    /** @brief Remove a named custom definition; reports normal absence without mutation. */
    [[nodiscard]] GestureRemoval removeDefinition(const std::string& name) {
        auto it = std::find_if(definitions_.begin(), definitions_.end(), [&](const auto& d) { return d.name == name; });
        if (it == definitions_.end()) return GestureRemoval::NotFound;
        definitions_.erase(it);
        return GestureRemoval::Removed;
    }
    /** @brief Transfer all queued events to the caller; each event is delivered once.
     * @cost Linear in queued events (at most 256), including owned custom names; consume once per frame.
     */
    [[nodiscard]] std::vector<GestureEvent> drain() {
        std::vector<GestureEvent> out(events_.begin(), events_.end());
        events_.clear();
        return out;
    }
    /** @brief Total queue overflow count since construction. */
    [[nodiscard]] uint64_t droppedEvents() const { return dropped_; }

private:
    GestureSettings settings_;
    struct Contact {
        int64_t    id;
        TouchPoint start, position;
        double     started, updated;
        double     maxDistance = 0;
        bool       pan = false, longTap = false, multi = false;
    };
    struct Tap {
        TouchPoint position;
        double     time;
    };
    struct Pair {
        int64_t    first, second;
        double     distance, angle, scale = 1, rotation = 0;
        TouchPoint center;
    };
    struct Definition {
        std::string              name;
        std::vector<GestureKind> sequence;
        double                   gap;
        size_t                   progress = 0;
        double                   last     = 0;
    };
    std::vector<Contact>           contacts_;
    std::vector<Definition>        definitions_;
    std::deque<GestureEvent>       events_;
    std::optional<Tap>             lastTap_;
    std::optional<Pair>            pair_;
    double                         now_     = 0;
    uint64_t                       dropped_ = 0;
    static bool                    finite(TouchPoint p) { return std::isfinite(p.x) && std::isfinite(p.y); }
    static double                  distance(TouchPoint a, TouchPoint b) { return std::hypot(a.x - b.x, a.y - b.y); }
    std::vector<Contact>::iterator find(int64_t id) {
        return std::find_if(contacts_.begin(), contacts_.end(), [id](const auto& c) { return c.id == id; });
    }
    void enqueue(GestureEvent e) {
        if (events_.size() == 256) {
            events_.pop_front();
            ++dropped_;
        }
        events_.push_back(std::move(e));
    }
    void emit(GestureEvent e) {
        enqueue(e);
        if (e.phase != GesturePhase::Completed || e.kind == GestureKind::Custom) return;
        for (auto& d : definitions_) {
            if (e.kind == GestureKind::DoubleTap && d.sequence[d.progress] != GestureKind::DoubleTap) continue;
            if (e.time - d.last > d.gap) d.progress = 0;
            if (e.kind == d.sequence[d.progress])
                ++d.progress;
            else
                d.progress = e.kind == d.sequence[0] ? 1 : 0;
            d.last = e.time;
            if (d.progress == d.sequence.size()) {
                auto custom   = e;
                custom.kind   = GestureKind::Custom;
                custom.custom = d.name;
                enqueue(std::move(custom));
                d.progress = 0;
            }
        }
    }
    void startPair() {
        if (pair_ || contacts_.size() < 2) return;
        auto& a = contacts_[0];
        auto& b = contacts_[1];
        // End single-finger drags before promoting the contacts to a pair.
        for (auto& c : contacts_)
            if (c.pan) {
                emit({GestureKind::Pan, GesturePhase::Cancelled, c.id, c.position, {}, {}, now_});
                c.pan = false;
            }
        const double length = distance(a.position, b.position);
        if (length < 1e-6) return;
        pair_ = Pair{a.id,
                     b.id,
                     length,
                     std::atan2(b.position.y - a.position.y, b.position.x - a.position.x),
                     1,
                     0,
                     {(a.position.x + b.position.x) / 2, (a.position.y + b.position.y) / 2}};
        pairEvent(GesturePhase::Began, now_);
    }
    void updatePair(double time) {
        if (!pair_) {
            startPair();
            return;
        }
        auto& a            = *find(pair_->first);
        auto& b            = *find(pair_->second);
        pair_->scale       = distance(a.position, b.position) / pair_->distance;
        const double angle = std::atan2(b.position.y - a.position.y, b.position.x - a.position.x);
        pair_->rotation += std::remainder(angle - pair_->angle, 2 * 3.14159265358979323846);
        pair_->angle  = angle;
        pair_->center = {(a.position.x + b.position.x) / 2, (a.position.y + b.position.y) / 2};
        pairEvent(GesturePhase::Changed, time);
    }
    void pairEvent(GesturePhase phase, double time) {
        GestureEvent e{GestureKind::Zoom, phase,          pair_->first, pair_->center, {}, {}, time,
                       pair_->scale,      pair_->rotation};
        emit(e);
        e.kind = GestureKind::Rotate;
        emit(e);
    }
    void endPair(bool cancelled, double time) {
        if (!pair_) return;
        pairEvent(cancelled ? GesturePhase::Cancelled : GesturePhase::Ended, time);
        pair_.reset();
    }
};
}  // namespace eve::touch
