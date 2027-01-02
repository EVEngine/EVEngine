import unittest

from camera_trajectories import FRAME_COUNT, TRAJECTORY_FRAMES, summarize


class CameraTraceTests(unittest.TestCase):
    def setUp(self):
        self.frames = [
            dict(
                frame=i,
                captured_id=i,
                present_ns=i * 10_000_000,
                head=True,
                chest=True,
                inside=False,
                swept=False,
                visible=True,
                eye_error=0.0,
            )
            for i in range(1, FRAME_COUNT + 1)
        ]

        self.frames[-1].update(head=False, chest=False, visible=False)

    def test_incomplete_evidence(self):
        self.frames[12]["captured_id"] -= 1
        self.assertEqual(summarize(self.frames)["status"], "unknown")
        self.assertIsNone(summarize(self.frames[:-1])["safe_visible_fraction"])

    def test_hidden_and_unsafe_measure_different_conditions(self):
        for frame in self.frames[:26]:
            frame.update(head=False, visible=False)
        result = summarize(self.frames)
        self.assertAlmostEqual(result["safe_visible_fraction"], 94 / 120)
        self.assertEqual(result["longest_hidden_ms"], 260)
        self.assertEqual(result["status"], "fail")

    def test_weight_by_time_and_report_slow_capture(self):
        self.frames[0]["head"] = False
        self.frames[0]["present_ns"] -= 100_000_000
        result = summarize(self.frames)
        self.assertAlmostEqual(result["safe_visible_fraction"], 1190 / 1300)
        self.assertFalse(result["capture_cadence_met"])

    def test_recovery_and_swept_penetration(self):
        self.assertEqual(summarize(self.frames)["status"], "pass")
        self.frames[TRAJECTORY_FRAMES + 1]["eye_error"] = 0.1
        self.assertFalse(summarize(self.frames)["recovery_met"])
        self.frames[0]["swept"] = True
        self.assertTrue(summarize(self.frames)["camera_crossing"])


if __name__ == "__main__":
    unittest.main()
