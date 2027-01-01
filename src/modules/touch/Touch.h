#pragma once

#include "common/Export.h"
#include "common/Module.h"
#include "touch/Controls.h"
#include "touch/Gestures.h"

#include <vector>
#include <limits>

namespace eve::touch
{

/**
 * @brief Active touch-point query interface (positions in window pixels).
 */
class EVENGINE_API_BACKENDS Touch : public Module {
public:
	Module_REG(Touch);
	/** @brief One active contact; id is unique only for the duration of the press. */
	struct TouchInfo
	{
		int64_t id;  // Identifier. Only unique for the duration of the touch-press.
		double x;  // Position in pixels along the x-axis.
		double y;  // Position in pixels along the y-axis.
		double dx; // Amount in pixels moved along the x-axis.
		double dy; // Amount in pixels moved along the y-axis.
		double pressure;
	};

	/** @brief Releases touch tracking state. */
	virtual ~Touch() {}

	/**
	 * @brief Gets all currently active touches.
	 **/
	virtual const std::vector<TouchInfo> &getTouches() const = 0;

	/**
	 * @brief Gets a specific touch, using its ID.
	 **/
	virtual const TouchInfo &getTouch(int64_t id) const = 0;

	/** @brief Number of currently active touches. */
	int getTouchCount() const { return int(getTouches().size()); }
        /** @brief X pixel position of the touch at dense index. @throws eve::Exception if out of range. */
        double getTouchX(int index) const;
        /** @brief Y pixel position of the touch at dense index. @throws eve::Exception if out of range. */
        double getTouchY(int index) const;

        /** @brief Borrow recognizer on owner thread; valid until this module is destroyed. No callbacks. */
        GestureRecognizer& gestures() { return gestures_; }
        /** @brief Sample platform input time and publish owning gesture events for this frame; owner thread only. */
        void updateGestures();
        /** @brief Borrow this frame's event snapshot until next updateGestures; main thread only. */
        const std::vector<GestureEvent>& getGestures() const { return gestureFrame_; }
        /** @brief Cancel contacts and control capture on focus loss; no callbacks. */
        void cancelGestures();
        /** @brief Borrow the module-owned primary screen joystick until module destruction; owner thread only. */
        TouchJoystick& joystick() { return joystick_; }
        /** @brief Borrow the module-owned primary screen button until module destruction; owner thread only. */
        TouchButton& button() { return button_; }
        /** @brief Route a pixel-space sample through enabled controls, then gestures; main thread only. */
        [[nodiscard]] TouchAdmission submitContact(const ContactSample& sample);
        /** @brief Enable or disable primary screen controls; changing mode cancels all active captures. */
        void enableControls(bool enabled);

    private:
        GestureRecognizer         gestures_;
        std::vector<GestureEvent> gestureFrame_;
        TouchJoystick             joystick_;
        TouchButton               button_;
        bool                      controlsEnabled_ = false;
};  // Touch

} // eve::touch
