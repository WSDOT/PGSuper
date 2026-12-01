Sign Conventions {#sign_conventions}
============================================

# Introduction
This document describes the sign conventions for loads, analysis results, and stresses. The coordinate systems are described in @ref coordinate_systems. It also describes the sign conventions for eccentricity, biaxial bending, lateral deflection, and girder orientation, and lists known issues with them.

Girders are shown in elevation with the start on the left and the end on the right. X is positive towards the end of the girder, Y is positive up, and Z is positive towards the viewer. Counterclockwise is as seen in this view.

# Summary

| Item | Positive values mean |
|---|---|
| Axial force | Tension |
| Shear | Up on the left face and down on the right face of a short piece of the girder (see below) |
| Moment | Tension on the bottom, compression on the top |
| Vertical deflection | Up |
| Lateral deflection | To the right, looking ahead on station |
| Rotation | Counterclockwise |
| Vertical reaction | Up, acting on the girder |
| Stress | Tension |
| Prestress force | Tension in the strand or tendon. This causes compression in the concrete |
| Loads in the analysis models | Forces in the +X and +Y directions, and counterclockwise moments. Gravity loads are negative |
| User defined point and distributed loads | **Down**, in the direction of gravity |
| User defined moment loads | Counterclockwise |

For a simple span girder with only gravity loads, the moment is positive, the shear is positive near the start and negative near the end, the deflection is negative, and the vertical reactions are positive. The rotation is negative at the start and positive at the end.

# Loads

## Analysis Models
Loads in the analysis models use the global directions of the model. For horizontal members, forces are positive to the right (+X) and up (+Y), and moments are positive counterclockwise. Gravity loads, such as girder self-weight and the slab, are negative.

The loads passed to `IExternalLoading::CreateConcentratedLoad` and `IExternalLoading::CreateUniformLoad` are in these directions.

## User Defined Loads
The sign convention for user input isn't the same as the sign convention for the analysis models.

| Load | Positive input | Applied to the analysis model as |
|---|---|---|
| Point load | Down | `Fy = -Magnitude` |
| Distributed load | Down | `WStart = -WStart`, `WEnd = -WEnd` |
| Moment load | Counterclockwise | `Mz = Magnitude` |

The signs of point and distributed loads are changed when they are applied to the model in `CGirderModelManager`. The sign of moment loads isn't changed. Don't change the sign before this point, or it will be changed twice.

## Equivalent Prestress Loads
The moments in `EquivPretensionLoad` are loads on the analysis model. They aren't bending moments in the girder. At the start of the strand force, a positive `Mx` is a counterclockwise moment. This is the load from strands below the centroid, and it causes upward deflection. The sign is reversed at the end of the strand force.

See "Lateral Deflection due to Strands" in @ref coordinate_systems for `My`.

# Analysis Results

## Raw Analysis Results
WBFL FEA2D and LBAM report forces at the left and right faces of a cut. These are the external forces that keep each part of the member in equilibrium. They aren't in the PGSuper sign convention. The left face is the end of the part to the left of the cut, and the right face is the start of the part to the right of the cut. On both faces, Fx is positive to the right, Fy is positive up, and Mz is positive counterclockwise. The forces on the two faces are equal and opposite when there isn't a concentrated load at the cut.

See `Sign_Conventions.md` in the WBFL FEA2D devdocs for more information, including diagrams.

PGSuper converts these results as follows

| Result | From the left face | From the right face |
|---|---|---|
| Axial force | `Fx` | `-Fx` |
| Shear | `-Fy` | `Fy` |
| Moment | `Mz` | `-Mz` |

Use the results from `IProductForces`, `ICombinedForces`, and `ILimitStateForces`. They have already been converted, so don't convert them again. If you get results directly from a FEA2D or LBAM model, you must convert them.

## Axial Force and Moment
Axial force is positive in tension.

Moment is positive when it causes tension on the bottom of the girder and compression on the top. This is sometimes called a sagging moment. Negative moments, such as those from gravity loads over the interior piers of a continuous girder, cause tension on the top.

Axial force and moment normally come from the left face. There isn't a left face at the start of the girder or segment, so the right face is used there.

The moment for the stress in an asymmetric section has two components, M<sub>x</sub> and M<sub>y</sub>. A positive moment described here is a positive M<sub>x</sub>. See "Biaxial Stress" in @ref coordinate_systems.

## Shear
Shear is positive when the force on the part of the girder to the left of the cut is down, and the force on the part to the right of the cut is up. This means that, on a short piece of the girder between two cuts, positive shear is up on its left face and down on its right face.

Shear is different on each side of a concentrated load or reaction, so it is a `WBFL::System::SectionValue`. `Left()` is the shear just to the left of the section and `Right()` is the shear just to the right. Both use the same sign convention. Don't change the sign of one of them to compare it with the other.

For live load, LBAM optimizes `Fy` using the sign convention of the left face and accounts for the opposite sign on the right face (see `SignFlip()` in the LBAM live loader). The minimum and maximum shears at **both** faces come from the opposite LBAM optimization

| PGSuper result | LBAM optimization | `Left()` | `Right()` |
|---|---|---|---|
| Minimum shear | `optMaximize` | `-FyMaxLeft` | `FyMaxRight` |
| Maximum shear | `optMinimize` | `-FyMinLeft` | `FyMinRight` |

The sign of the right face value isn't changed, but it still comes from the opposite optimization. The minimum and maximum simple/continuous envelopes are also swapped when getting live load shears from LBAM.

## Deflection and Rotation
Vertical deflection is positive up. Deflection from gravity loads is normally negative, and camber is positive. For live load, the largest downward deflection is the minimum value.

Lateral deflection is positive to the right, looking ahead on station. See "Lateral Deflection" in @ref coordinate_systems.

Rotation is positive counterclockwise. It has the same sign as the slope of the deflected shape, so it is positive when the girder slopes up towards the end.

## Reactions
Reactions are the forces that the supports apply to the girder, in the global directions of the analysis model. In `REACTION`, `Fx` is positive to the right, `Fy` is positive up, and `Mz` is positive counterclockwise. A negative `Fy` means that the support is holding the girder down (uplift).

## Minimum and Maximum Values
Minimum and maximum values are algebraic. They aren't based on absolute value. The minimum moment is the most negative moment (or the smallest positive moment), and the minimum stress is the most compressive stress (or the smallest tension). To get the value with the largest magnitude, compare the absolute values of both.

# Stresses
Tension is positive and compression is negative. This applies to the girder and the deck.

For uniaxial bending

f = N/A + M/S

N = axial force, positive in tension

M = moment, positive when it causes tension on the bottom

S = section modulus from `ISectionProperties::GetS`

`GetS` has a sign. It is negative for `TopGirder`, `TopDeck`, and `BottomDeck`, and positive for `BottomGirder`. With this sign, a positive moment gives compression on the top and tension on the bottom, so don't add another minus sign for the top. Use the absolute value when you need the magnitude of the section modulus.

The bending coefficient from `GetStressCoefficients` (`Cbx`) also has a sign, so the stress is `N*Ca + M*Cbx`. It is negative at the top of the girder and positive at the bottom for uniaxial bending.

For biaxial bending, see "Biaxial Stress" in @ref coordinate_systems. It has the equation and the signs of M<sub>x</sub> and M<sub>y</sub>.

## Stress due to Prestressing
Prestress force, P, is positive, but it compresses the concrete. The axial force on the concrete is N = -P. Vertical eccentricity, e, is positive when the prestressing is below the centroid. For uniaxial bending, the moment is M = -Pe, so

f = -P/A - Pe/S

S is negative at the top, so when e is positive the Pe term causes tension on the top and compression on the bottom.

The sign of the lateral eccentricity isn't the same for strands and tendons, and there are known errors in how it is used. See "Eccentricity" and "Known Issues" in @ref coordinate_systems before using it.

# Checking Signs in New Code
Use a case where you know the direction of the result. A simple span with gravity load checks the signs of moment, shear, vertical deflection, rotation, and reactions. Straight strands below the centroid check the signs of prestress moment, stress, and camber.

These cases don't check lateral bending. For lateral bending, use a case that has lateral eccentricity, girder orientation, or a non-zero I<sub>xy</sub>. If these are all zero, a lateral sign error won't change the results.
