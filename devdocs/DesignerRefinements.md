Designer Refinements {#designer_refinements}
============================================
Open work on the girder designer: how to make the outer design loop more efficient, and other items found while restructuring the designer log. See @ref designer for how the designer differs from the specification check, and @ref designer_log for how to capture and read designer logs.

# Open items
* Collect designer logs from many projects and quantify where design time goes and why the outer loop restarts (see [Plan](#plan)).
* Decide on efficiency changes based on that data (see [Efficiency ideas](#efficiency_ideas)).
* Condense the logging done by `pgsDesigner2::Check()` ("Final Check for Interval ..."). It writes several lines per POI, has no pass/fail, and uses the old format. It runs after a design and is about a quarter of the WF66G log below.
* Consider whether `PGS_DESIGN_LOG_DETAIL` should instead follow `WBFL::System::Logger::Verbosity()` so there is one verbosity control in the application. `WBFL::System::Logger` was considered as the basis for the designer log and not used. It is a single, static, application-wide log (the EAF log). The design tools and handling checkers already share a `LogContext&`, and the designer log needs scopes and per-iteration prefixes.
* When adding strands in `pgsDesigner2::RefineDesignForUltimateMoment` doesn't increase the capacity, the designer restores the original number of strands and tries to increase f'c by 500 psi (`Bump500`). If the concrete strength controller refuses the increase, the design ends with the outcome `UltimateMomentCapacity`. Why the capacity can go *down* when strands are added hasn't been investigated (the added strands are presumably higher in the section). Adding strands in a different order, or trying the next strand increment, might be a better response than giving up.

# Analysis of a sample design (WF66G, 128 ft)
Design run 2026-12-08 with a Release build and the designer log enabled: span 1, girder 1 of the Unsymmetric_Horizontal_Transverse_Tension_Tie regression model (Miscellaneous-TxAT), designed with `/TxDT`. WF66G, 128 ft segment. Design options: harping, design for minimum concrete strength, minimize harping fill order, design haunch, no shear design, lifting and hauling design, strand slope design.

## Result
Outcome: Success. f'c = 5.5 ksi, f'ci = 4.7 ksi, Np = 38 (Ns = 26, Nh = 12), Nt = 0, slab offset 11.25 in, harped strands raised to the top limit at the ends (4 in from top). Lifting at 3 ft, hauling overhangs 5.5 ft.

The design is tight. Each parameter is controlled by a real limit:

Parameter | Controlled by | Demand vs. limit | Use
----------|---------------|------------------|----
Np = 38 | ServiceIII bottom tension at midspan (project criteria target 0.0 ksi) | -0.021 vs. 0.0 ksi | ~100%
f'c = 5.5 ksi | Cast deck ServiceI bottom compression near the ends (x = 3 ft and 125 ft) | -2.454 vs. -2.475 ksi | 99%
f'ci = 4.7 ksi | Lifting (release compression alone needs about 4.5 ksi) | -2.872 vs. -3.055 ksi at release | 94%

The end-region bottom compression at deck casting is what sets f'c. The harped strands are already at the highest end location, so with a harped strategy the only way to reduce it further would be to change the strand arrangement (e.g. debonding, which this strategy does not use).

## How efficiently it was reached
5 outer iterations and 15.3 s (13.3 s in the outer loop). A design that converged directly would have taken about 2 iterations (roughly 6 s).

Iteration | Start state | Time | How it ended
----------|-------------|------|-------------
0 | f'c 5.0, f'ci 4.0, Np 0, slab 11.25 | 3.4 s | End-zone design changed concrete strength (f'c and f'ci increased)
1 | f'c 5.1, f'ci 4.9, Np 39, slab 11.75 | 3.2 s | End-zone design changed concrete strength (f'ci decreased)
2 | f'c 5.1, f'ci 4.6, Np 37, slab 11.0 | 2.5 s | End-zone design changed concrete strength (f'ci increased, f'c decreased)
3 | f'c 5.0, f'ci 4.7, Np 38, slab 11.25 | 1.4 s | Allowable stress refinement: Cast deck bottom compression -2.454 > -2.25 ksi, f'c 5.0 to 5.5
4 | f'c 5.5, f'ci 4.7, Np 38, slab 11.25 | 2.9 s | All steps passed

Observations:

1. **Iterations 0 through 2 oscillated.** f'ci went 4.9, 4.6, 4.7; f'c 5.1, 5.0; Np 39, 37, 38; slab offset 11.75, 11.0, 11.25. Slab offset, camber, number of strands, and the release strength required for lifting all depend on each other. Every one of these iterations was restarted by end-zone (lifting/hauling) design changing concrete strength.
2. **The requirement that actually sets f'c was found late.** The cast deck compression check is only evaluated in allowable stress refinement, which is reached after end-zone design stops restarting. That happened for the first time in iteration 3. Every earlier f'c change made for hauling (5.0 and 5.1 ksi) was wasted work, because 5.5 ksi overrides all of them.
3. **Slab offset design is the largest cost.** `DesignSlabOffset` took 7.6 s of 15.3 s (50%) in 10 calls, two per outer iteration (inside mid-zone design and in the outer loop). `DesignMidZone` as a whole took 8.9 s.
4. **The last iteration only confirms convergence.** Iteration 4 changed nothing and took 2.9 s.

Time by design step (scopes are nested, so parents include their children):

Step | Total time | Calls
-----|-----------|------
DesignMidZone | 8.9 s | 5
DesignSlabOffset | 7.6 s | 10
DesignEndZone (harping) | 2.5 s | 5
DesignForLiftingHarping | 1.9 s | 10
DesignMidZoneInitialStrands | 1.8 s | 9
RefineDesignForAllowableStress | 0.9 s | 2
DesignForShipping | 0.6 s | 5
RefineDesignForUltimateMoment | 0.4 s | 1

# Efficiency ideas {#efficiency_ideas}
These are candidates only. They change design behavior, and none of them are implemented. They should be evaluated against many designs (see [Plan](#plan)) and the design regression tests.

* **Establish the f'c floor earlier.** Evaluate final-stage allowable stresses, especially end-region bottom compression at deck casting and final service compression, before or during mid-zone design instead of after end-zone design converges. In the sample this would have set f'c = 5.5 ksi in iteration 0 and avoided the hauling-driven f'c changes.
* **Don't restart for changes that can't matter.** Don't restart the outer loop when handling design lowers f'c or f'ci while another check already requires a higher value, or when a change is within one rounding increment of a value already seen.
* **Reduce slab offset design cost.** Avoid computing it twice per iteration, or skip it when the inputs it depends on (strands, f'ci, f'c) haven't changed since the last call.
* **Damp the lifting f'ci oscillation.** The concrete strength controller already has exponential backoff for decreases; check why f'ci still moved 4.9 to 4.6 to 4.7.
* **Skip the confirmation iteration** when the only change in the last iteration was an f'c increase for a stress check that has since passed. Needs care; the final full-POI check and the spec check are safety nets.

# Plan {#plan}
1. Collect designer logs from many projects in Release builds:
   * Set `PGS_DESIGN_LOG=1` and `PGS_DESIGN_LOG_FILE=<folder>\` so each project gets `{project}_Designer.log` (see @ref designer_log for the Command Prompt and PowerShell syntax). The regression batch files start many processes in parallel, which is why the file name should include `{project}` (or `{pid}`).
   * `/TxDT` designs every girder in a project and writes the results to a `.Test` file. `RegressionTest\Design.bat` runs it on 15 of the projects in `RegressionTest\Current\Designer-TxDT`; to design all of them, run `/TxDT` on each `.pgs` file in that folder and its subfolders (165 projects). `/TestR` runs the full regression suite, which also designs PGSuper girders.
   * Command-line design outside the test agent would need some tweaks (e.g. a switch that designs every girder in a project with the project's design options, saves, and exits, without writing test output).
2. Extract metrics from each log with a script: outcome, number of outer iterations, total time, time by scope name, restart reasons and outcome flags by iteration, oscillating values (f'c, f'ci, Np, slab offset), which check set f'c, f'ci and Np, and `[WARN]` lines.
3. Rank the causes of restarts and time across all designs, then pick efficiency changes from the list above (or new ones) based on the data.
4. For any change, compare the design results before and after across the same set of projects and the design regression tests.
