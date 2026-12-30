# SIM-01 evaluation

Status is pass/partial/fail/unknown per group with evidence, never inferred from assertion counts. Independent fixture adapters may be written after delivery, but contract, expected values, reference functions and normal input policy are frozen before creation.

- S01: Native launch/title/ordinary inputs.
- S02: 64x64 exact obstacle layout and coordinates.
- S03: 20/100/300 actual productive workers.
- S04: Fixed20Hz deterministic tick/order/ties.
- S05: Movement/path shortest and static collision.
- S06: Building success cost/footprint/revision.
- S07: Atomic invalid/insufficient placement rejection.
- S08: No disconnection and path invalidation.
- S09: Worker claim exclusivity/lifecycle.
- S10: Mining timing/capacity/finite transfer.
- S11: Warehouse deposit and carrying return.
- S12: Economy invariant every observed tick.
- S13: Invalid/depleted/unreachable task recovery.
- S14: Turret range/nearest target/ID ties.
- S15: Turret cooldown and exactly-once damage.
- S16: Enemy spawn count/timing/lanes.
- S17: Enemy core route/attack cadence.
- S18: Wave progression and victory.
- S19: Ordinary defeat and full reset.
- S20: Pause freezes all simulation facts.
- S21: Speed1/2/4 accumulates fixed ticks.
- S22: Input edges/held mouse no repeat.
- S23: Canonical read-only atomic state and logs.
- S24: Independent fixture binds production rules.
- S25: Full three-wave normal-input completion.
- S26: 20-worker timing/RSS observation.
- S27: 100-worker timing/RSS observation.
- S28: 300-worker timing/RSS observation.
- S29: Authentic native image/video evidence.
- S30: Maintainability/source and change-stage boundary.

Common input policy: title chooses tier, Enter; B and attempt turrets in frozen cell order [20,37],[26,37],[32,37],[38,37],[44,37],[32,45],[26,43],[38,43], only when bank>=40. Each cell attempted at most twice with0.5real second between attempts; after two rejections skip that cell and continue next; if no affordable/unattempted cells remain, wait for outcome. Press B only when build_mode=false; click exact cell center translated to client screen coordinates (never auto-center shooter input). A successful cell is never attempted again. Tab twice for4x. F12 at milestones. No other gameplay intervention. Stop on victory/defeat, simulated time150seconds, or180real seconds; missing progress fails/unknown honestly. Actual runtime tiers separately use same policy at20/100/300, warmup first10simseconds, observe until end or150seconds. Performance collection native actual simulation, memory from host /proc; frame and compute units/overhead verified where possible. Capture disabled except F12; no recorder running during timing. Never rank engine GPU performance from distinct software pipelines.

Independent reference expectations: exact map, cardinal connectivity, ore conservation, scheduled spawn counts and timing, tower damage/cooldown, fixed step counts. Isolated test injection is never used in normal-input run. Use at least three fresh native runs for tier variance only if time permits; otherwise label one trace per tier, not statistically stable.

Grader: same existing rubric;3 visual and3 source sessions per engine; images equal count and video windows equal timestamps/sample counts. Do not give visual grader engine names/costs. Source contains generated game only; no SDK/header/engine implementation/auth files. No weighted total winner. Grading/coordinator token separate.

Numeric tolerance: resource/count/tick/grid equality exact; timer boundaries exact fixed ticks; snapshot time permits1e-6 float error; independently measured wall timing observational, no hard FPS threshold. Native samples accept next published tick within4ticks of scheduled still anchor; videos disclose actual intervals. Performance must show sim_seconds/real_seconds, backlog, productive/idle worker fractions and ore remaining, not just compute/frame medians.
