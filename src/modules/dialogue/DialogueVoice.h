#pragma once
#include "common/Export.h"


#include "common/LifetimeWitness.h"
#include "common/Module.h"

#include <string>
#include <unordered_map>
#include <vector>

namespace eve::audio {
class Source;
}

namespace eve::dialogue {

/** @brief Localized voice assets, duration-based advance, and amplitude lip sync. */
class EVENGINE_API_ORCHESTRATION DialogueVoice : public Module {
public:
    Module_REG(DialogueVoice);
    /** @brief Dialogue voice. */
    ~DialogueVoice() override;

    /** @brief Register clip metadata; envelope is comma-separated 0..1 amplitudes. */
    bool registerClip(const std::string& lineId, const std::string& locale, float duration,
                      const std::string& envelope);
    /**
     * @brief Bind a playable source to the clip, stopping the previous active binding if replaced.
     * @ownership The caller owns the source. A destroyed source makes the binding unavailable.
     * @thread Playback owner thread only, including source destruction.
     * @reentrancy Does not invoke user callbacks.
     */
    bool bindSource(const std::string& lineId, const std::string& locale, audio::Source* source);
    /** @brief True when an available clip matches the locale or its default fallback. */
    bool hasClip(const std::string& lineId, const std::string& locale) const;
    /** @brief Clears . */
    void clear();

    /** @brief Play. */
    bool play(const std::string& lineId, const std::string& locale);
    /** @brief Stops . */
    void stop();
    /** @brief Updates . */
    void update(float dt);
    /** @brief True when playing. */
    bool isPlaying() const;
    /** @brief Returns the time. */
    float getTime() const;
    /** @brief Returns the duration. */
    float getDuration() const;
    /** @brief Returns the amplitude. */
    float getAmplitude() const;
    /** @brief Should auto advance. */
    bool shouldAutoAdvance() const;
    /** @brief Returns the current line id. */
    std::string getCurrentLineId() const;
    /** @brief Sets the envelope rate. */
    void setEnvelopeRate(float samplesPerSecond);
    /** @brief Returns the envelope rate. */
    float getEnvelopeRate() const { return envelopeRate_; }

private:
    struct Clip {
        float duration = 0.f;
        std::vector<float> envelope;
        audio::Source* source = nullptr;
        LifetimeWitness    sourceLifetime;

        bool isAvailable() const noexcept { return !source || sourceLifetime.isAlive(); }
    };

    static std::string key(const std::string& lineId, const std::string& locale);
    const Clip* resolve(const std::string& lineId, const std::string& locale) const;
    /**
     * @brief Return the current clip if its source binding is still available.
     * @return The current clip, or nullptr when inactive or when its source expired.
     * @ownership Borrowed from this DialogueVoice; the clip does not own its source.
     * @lifetime Use synchronously before the next playback or clip mutation, or source destruction.
     * @thread Playback owner thread only.
     * @reentrancy Does not invoke callbacks.
     */
    const Clip* activeClip() const noexcept { return current_ && current_->isAvailable() ? current_ : nullptr; }

    std::unordered_map<std::string, Clip> clips_;
    const Clip*                           current_ = nullptr;
    std::string currentLineId_;
    float elapsed_ = 0.f;
    float envelopeRate_ = 30.f;
    bool simulatedPlaying_ = false;
};

}  // namespace eve::dialogue
