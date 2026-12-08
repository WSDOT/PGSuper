Designer {#designer}
============================================

# Introduction
This document describes how the girder designer (`pgsDesigner2`) differs from the specification check, and how it estimates and adjusts the number of strands. See @ref designer_log for how to capture and read designer logs, and @ref designer_refinements for open work on the designer.

# Section properties used during design {#design_section_properties}
`CEngAgentImp::CreateDesignArtifact` designs with different section property settings than the project uses. Its `DesignOverrider` (EngAgentImp.cpp) makes a copy of the project's specification entry, changes the copy, and uses it until the design ends:
* Transformed section properties are changed to gross.
* A haunch described by a parabola (`hspDetailedDescription`) is changed to a constant fillet depth (`hspConstFilletDepth`).

The design artifact records these changes with the design notes `dnTransformedSectionsSetToGross` and `dnParabolicHaunchSetToConstant`.

The specification check after the design uses the project's settings. When either setting was changed, the stresses, cambers and capacities that the designer computes for its final configuration can differ from the ones the specification check computes for the same configuration. The designer can reject a configuration that the specification check would pass, or accept one that it fails.

Example: the 4B_5B20_ShearKey regression model uses a parabolic haunch. At 32.25 ft in span 1, the designer computes a Service III bottom tension of 0.593 ksi for the exterior girder (40 strands, limit 0.601 ksi) and 0.588 ksi for the interior girder (34 strands, limit 0.589 ksi). The specification check of the same designs computes 0.439 ksi and 0.405 ksi. The stress due to prestress is the same in both, and so are the stresses due to loads applied before the overlay is composite. The difference is in the loads applied to the composite section (barrier, overlay and live load). Service III bottom stress due to external loads:

| Girder | Designer | Spec check, parabolic haunch | Spec check, constant fillet |
|---|---|---|---|
| Exterior | 3.532 ksi | 3.376 ksi | 3.533 ksi |
| Interior | 3.739 ksi | 3.552 ksi | 3.739 ksi |

The last column is the specification check of the input model with the haunch changed to a constant fillet. It matches the designer, so the overrider explains the entire difference. For this model, the designer's tension is higher than the specification check's, so the designs are conservative for this check.

Designer logs of projects with transformed properties or a parabolic haunch show the overridden values. Keep this in mind when comparing them with the specification check.

Removing the overrides would make the designer and the specification check agree, but the overrides were probably added for convergence. With a parabolic haunch, the composite section properties depend on the assumed excess camber, which the designer iterates. That would need to be tested with the design regression tests.

# Strand estimate {#designer_strand_estimate}
`pgsDesigner2::DesignMidZoneInitialStrands` estimates the prestress force needed for the tension limits from the stress due to prestressing at release

P<sub>reqd</sub> = f<sub>pre</sub>/(1/A<sub>g</sub> + e/S)

For asymmetric girders or asymmetric prestressing (`HasAsymmetricGirders()` or `HasAsymmetricPrestressing()`), it uses the stress coefficients at the controlling stress point at release instead, the same way the specification check computes the stress due to prestressing (see "Stress due to Prestressing" in @ref sign_conventions)

P<sub>reqd</sub> = f<sub>pre</sub>/(Ca + `ecc.Y()`Cbx + `ecc.X()`Cby)

The eccentricity needed to satisfy the bottom compression limit is computed from the same coefficients, holding `ecc.X()` at its current value.

# When no concrete strength satisfies a stress limit {#designer_conc_failed}
When a stress check fails in `pgsDesigner2::RefineDesignForAllowableStress`, the designer computes the concrete strength that would satisfy it. When no concrete strength can (`ConcFailed`), the response depends on the check:
* Bottom tension after release: the designer adds strands (`AddStrands`) and makes the new number the minimum number of permanent strands for the remaining iterations, the same as `RefineDesignForUltimateMoment` does. It sets the outcomes `PermanentStrandsChanged` and `ChangedForAllowableStress`, and the outer design loop restarts. This happens when the tension limit doesn't depend on f'c (for example, a limit of 0) and the strand estimate is a little short.
* Any other check, or when no more strands can be added: the design ends with the outcome `StressExceedsConcreteStrength`.
