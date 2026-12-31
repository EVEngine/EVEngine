#pragma once
#include "common/Export.h"


#include "common/Data.h"
#include "common/Module.h"
#include "common/Result.h"

namespace eve {
namespace sound {

class Decoder;
class SoundData;

/**
 * @brief Sound module: decodes compressed audio and produces SoundData buffers.
 * Script: `sound <- eve.Sound();`
 */
class EVENGINE_API_PLATFORM Sound : public Module {
public:
    Module_REG(Sound);

    /** @brief Sound. */
    Sound();
    /** @brief Sound. */
    ~Sound() override;

    /**
     * @brief Creates a streaming decoder over raw encoded data.
     * @ownership Caller owns the returned decoder; its encoded data is retained after this call.
     * @lifetime Independent of the input Data object; valid until caller deletes it.
     * @thread Browser calls must run on the main thread. @reentrancy Does not invoke application callbacks.
     * @throws eve::Exception for invalid data, unsupported browser codecs, or decode timeout.
     * @cost Browser builds decode the entire clip once into PCM before returning; reuse the decoder or SoundData.
     */
    Decoder *newDecoder(Data *data, int bufferSize = 16384);
    /** @brief Fully decodes data into a SoundData buffer. */
    SoundData *newSoundData(Data *data);
    /**
     * @brief Decodes from the decoder's current position until end of stream.
     * @param decoder Borrowed decoder used synchronously on its owning thread.
     * @return Caller-owned PCM on success.
     * @throws eve::Exception if the decoder is null or stops before reaching end of stream.
     * @cost Linear in the remaining decoded bytes, which are held in memory.
     */
    SoundData *newSoundDataFromDecoder(Decoder *decoder);
    /**
     * @brief Decodes a sound file from a VFS path through the unified resource
     * cache. Repeated loads of one path share a single decoded buffer; a file
     * change refreshes it in place (see ResourceManager).
     * @param path The VFS path of the audio file.
     * @return The cached SoundData.
     * @throws eve::Exception when the file cannot be read or decoded.
     */
    SoundData *newSoundDataFromFile(std::string path);
    /**
     * @brief Schedule VFS read and decoding into the shared SoundData cache.
     * @param path Plain audio file path, without resource parameters.
     * @return Cache submission result. The script binding exposes its success flag.
     * Unsupported environments and invalid paths fail without synchronous decoding.
     * @thread Game thread. Repeating a pending request does not start a second decode.
     */
    [[nodiscard]] Result<void> requestSoundData(std::string path);
    /**
     * @brief Poll without reading a file or waiting for a worker.
     * @return "pending", "ready" or "unavailable" (not requested, failed or evicted).
     * @thread Game thread. Use newSoundDataFromFile on ready to borrow the cached PCM.
     */
    [[nodiscard]] std::string soundDataStatus(std::string path);
    /** @brief Creates an empty PCM buffer (e.g. for synthesis). */
    SoundData *newSoundDataEmpty(int samples, int rate, int bitDepth, int channels);
};

}  // namespace sound
}  // namespace eve
