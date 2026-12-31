#pragma once

namespace eve::touch::sdl {

class Touch;

/**
 * @brief Bind the live Touch module into the SDL event sink.
 * @ownership Borrowed; the most recently bound owner receives events.
 * @lifetime Valid from Touch construction until Touch destruction.
 * @thread Platform event/composition thread only. @reentrancy No callbacks.
 */
void bindTouchEventSinkOwner(Touch& owner) noexcept;

/**
 * @brief Clear the sink only if owner is still its current receiver.
 * @note Does not restore a previously replaced owner. Destroying an older owner leaves the current one bound.
 * @thread Platform event/composition thread only. @reentrancy No callbacks.
 */
void unbindTouchEventSinkOwner(Touch& owner) noexcept;

}  // namespace eve::touch::sdl
