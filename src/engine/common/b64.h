#pragma once

#include "common/Export.h"
#include "common/config.h"

#include <stddef.h>


namespace eve
{

/**
 * @brief Base64-encode data.
 *
 * @param src The data to encode.
 * @param srclen The size in bytes of the data.
 * @param linelen The maximum length of each line in the encoded string.
 *        0 disables wrapping. Nonzero widths wrap after max(1, linelen/4)
 *        complete four-character groups; a completed line ends in LF.
 * @param dstlen Receives the actual encoded length excluding NUL, only on success.
 * @return A string containing the base64-encoded data (allocated with new[]).
 * @ownership Caller owns the returned buffer and releases it with delete[].
 * @lifetime The returned buffer is independent of src and remains valid until freed.
 * @throws eve::Exception for nonempty null input, allocation failure, or input/output
 * sizes beyond PTRDIFF_MAX (including the output terminator).
 * @thread Caller synchronizes the input buffer and output length. @reentrancy No callbacks.
 */
EVENGINE_API_FOUNDATION char *b64_encode(const char *src, size_t srclen, size_t linelen, size_t &dstlen);

/**
 * @brief Decode exactly srclen bytes of base64 data, without requiring a NUL terminator.
 *
 * @param src The string containing the base64 data.
 * @param srclen The length of the string.
 * @param dstlen Receives the actual decoded length, only on success.
 * @return A chunk of memory containing the binary data (allocated with new[]).
 * @ownership Caller owns the returned buffer and releases it with delete[].
 * @lifetime The returned buffer is independent of src and remains valid until freed.
 * @remarks Preserves the legacy tolerant format: skips all non-alphabet bytes (including
 * padding and whitespace), accepts two/three-character tail groups, and ignores a lone tail digit.
 * @throws eve::Exception for nonempty null input, allocation failure, or srclen beyond PTRDIFF_MAX.
 * @thread Caller synchronizes the input buffer and output length. @reentrancy No callbacks.
 */
EVENGINE_API_FOUNDATION char *b64_decode(const char *src, size_t srclen, size_t &dstlen);

} // eve

