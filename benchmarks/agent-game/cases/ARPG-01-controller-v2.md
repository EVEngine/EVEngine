# ARPG-01 common controller revision 2

For a new batch, freeze `arpg_policy_v2.py` and the adjacent ARPG-01.spec.json
by digest on both arms. Construct `default_policy()` once per run and call its
`decide(snapshot)` on the same observation schedule as the original examiner.
The adapter continues to send only the returned held keys and one edge input.
The policy uses range, view yaw, fixed pillar geometry and current gate state
to test LOS at one metre. Healing, evasion and available skill actions precede
optional lock acquisition. After requesting a lock on a target, normal movement
or basic attacks resume until the target changes or the player moves at least
one metre. Retry/restart resets suppression. A failed lock cannot consume all
subsequent decisions. Preserve the original batch and controller version when
reporting historical results. Replaying snapshots tests decisions only; native
inputs in a new session are required to evaluate combat outcomes.
