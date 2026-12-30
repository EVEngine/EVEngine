#pragma once

namespace eve::keyboard {
class Keyboard;
}

namespace eve::keyboard::sdl {

/**
 * @brief Bind the live Keyboard module into the SDL event sink.
 * @ownership Borrowed; the most recently bound module controls key-repeat filtering.
 * @lifetime Valid from Keyboard construction until Keyboard destruction.
 * @thread Platform event/composition thread only. @reentrancy No callbacks.
 */
void bindKeyboardEventSinkOwner(eve::keyboard::Keyboard& owner) noexcept;

/** @brief Clears only the matching current owner; does not restore a previously replaced owner.
 * @thread Platform event/composition thread only. @reentrancy No callbacks. */
void unbindKeyboardEventSinkOwner(eve::keyboard::Keyboard& owner) noexcept;

/** @brief Query playtest key state consumed by the host event pump, on the host thread. */
bool injectedKeyDown(int scancode) noexcept;

}  // namespace eve::keyboard::sdl
