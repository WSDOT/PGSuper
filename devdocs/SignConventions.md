Sign Conventions {#sign_conventions}
============================================

# Introduction
This document describes the sign conventions for loads, analysis results, eccentricity, stresses, deflection, and girder orientation. The coordinate systems are described in @ref coordinate_systems. How PGSuper computes biaxial stresses and lateral deflections is described in @ref biaxial_bending.

Girders are shown in elevation with the start on the left and the end on the right. X is positive towards the end of the girder, Y is positive up, and Z is positive towards the viewer. Counterclockwise is as seen in this view.

# Summary

| Item | Positive values mean |
|---|---|
| Axial force | Tension |
| Shear | Up on the left face and down on the right face of a short piece of the girder (see below) |
| Moment (M<sub>x</sub>) | Tension on the bottom, compression on the top |
| Lateral moment (M<sub>y</sub>) | Tension on the right side, looking ahead on station (when I<sub>xy</sub> = 0) |
| Vertical deflection | Up |
| Lateral deflection | To the right, looking ahead on station |
| Rotation | Counterclockwise |
| Vertical reaction | Up, acting on the girder |
| Stress | Tension |
| Prestress force | Tension in the strand or tendon. This causes compression in the concrete |
| Vertical eccentricity (`ecc.Y()`) | The strands or tendon are below the centroid |
| Lateral eccentricity (`ecc.X()`) | The strands or tendon are to the right of the centroid, looking ahead on station |
| Girder orientation | The right side of the girder is higher than the left side (counterclockwise) |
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
The moments in `EquivPretensionLoad` are loads on the analysis model. They aren't bending moments in the girder, and their signs aren't the signs of M<sub>x</sub> and M<sub>y</sub> in the stress equations. For strands, the loads are

| Load | Start of strand force | End of strand force |
|---|---|---|
| `EquivPretensionLoad::Mx` | `P*ecc.Y()` | `-P*ecc.Y()` |
| `EquivPretensionLoad::My` | `-P*ecc.X()` | `P*ecc.X()` |

At the start of the strand force, a positive `Mx` is a counterclockwise moment. A positive `ecc.Y()` (strands below the centroid) causes upward deflection (+Y). A positive `ecc.X()` (strands to the right of the centroid) shortens the right side of the girder and causes deflection to the left (-X), so the `My` loads have the opposite sign of the `Mx` loads. The `Mx` values in the table don't include the other equivalent loads for harped strands and precamber. `EquivPretensionLoad::ex` is the strand `ecc.X()`, so the loading details report shows M<sub>y</sub> = -(P)(e<sub>x</sub>).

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

For biaxial bending, the moment has two components. M<sub>x</sub> is the moment described above. M<sub>y</sub> is the moment about the Y axis. When I<sub>xy</sub> = 0, a positive M<sub>y</sub> causes tension on the right side (+X). See "Biaxial Stress" below.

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

Rotation is positive counterclockwise. It has the same sign as the slope of the deflected shape, so it is positive when the girder slopes up towards the end.

## Lateral Deflection
Lateral deflections (`GetXDeflection` and the `Dx` values from `ICamber`) use the directions of the Centroidal X and Y axes.

dx = lateral deflection. Positive values are to the right (+X), looking ahead on station

dy = vertical deflection. Positive values are up (+Y)

Strain due to bending is -X(dx'') - Y(dy''), where '' is the second derivative along the length of the girder. Using this with the biaxial stress equation gives

dx'' = -(M<sub>y</sub>I<sub>xx</sub> + M<sub>x</sub>I<sub>xy</sub>)/(E D)

dy'' = (M<sub>x</sub>I<sub>yy</sub> + M<sub>y</sub>I<sub>xy</sub>)/(E D)

When the section properties are constant along the girder, and the deflections are measured from the same supports, the direct and indirect deflections are related as follows

| Moment | Direct deflection | Indirect deflection |
|---|---|---|
| M<sub>x</sub> only | dy | dx = -(I<sub>xy</sub>/I<sub>yy</sub>)dy |
| M<sub>y</sub> only | dx | dy = -(I<sub>xy</sub>/I<sub>xx</sub>)dx |

Strands to the left of the centroid shorten the left side of the girder. With the girder supported at its ends, the direct lateral deflection at mid-span is to the right (+X).

When the girder orientation is positive, the lateral component of the girder self-weight is in the -X direction, so the lateral deflection due to girder orientation is to the left (-X).

How lateral deflections are computed is described in "Lateral Deflection" in @ref biaxial_bending.

## Reactions
Reactions are the forces that the supports apply to the girder, in the global directions of the analysis model. In `REACTION`, `Fx` is positive to the right, `Fy` is positive up, and `Mz` is positive counterclockwise. A negative `Fy` means that the support is holding the girder down (uplift).

## Minimum and Maximum Values
Minimum and maximum values are algebraic. They aren't based on absolute value. The minimum moment is the most negative moment (or the smallest positive moment), and the minimum stress is the most compressive stress (or the smallest tension). To get the value with the largest magnitude, compare the absolute values of both.

# Eccentricity
Eccentricity is **not** a Centroidal coordinate. The vertical eccentricity has the opposite sign of Y. The lateral eccentricity is positive to the right for both strands and tendons.

| Value | Source | Positive values mean | Relationship to Centroidal coordinates |
|---|---|---|---|
| Strand `ecc.Y()` | `GetEccentricity` | strands are below the centroid | `ecc.Y() = -Y` |
| Strand `ecc.X()` | `GetEccentricity` | strands are to the right of the centroid | `ecc.X() = X` |
| Tendon `ecc.Y()` | `GetGirderTendonEccentricity`, `GetSegmentTendonEccentricity` | tendon is below the centroid | `ecc.Y() = -Y` |
| Tendon `ecc.X()` | `GetGirderTendonEccentricity`, `GetSegmentTendonEccentricity` | tendon is to the right of the centroid | `ecc.X() = X` |

How `ecc.X()` is computed is described in "Lateral Eccentricity" in @ref biaxial_bending.

# Stresses
Tension is positive and compression is negative. This applies to the girder and the deck.

## Uniaxial Stress
For uniaxial bending

f = N/A + M/S

N = axial force, positive in tension

M = moment, positive when it causes tension on the bottom

S = section modulus from `ISectionProperties::GetS`

`GetS` has a sign. It is negative for `TopGirder`, `TopDeck`, and `BottomDeck`, and positive for `BottomGirder`. With this sign, a positive moment gives compression on the top and tension on the bottom, so don't add another minus sign for the top. Use the absolute value when you need the magnitude of the section modulus.

## Biaxial Stress
Biaxial stresses are computed in Centroidal coordinates.

D = I<sub>xx</sub>I<sub>yy</sub> - I<sub>xy</sub><sup>2</sup>

f(X,Y) = (M<sub>y</sub>I<sub>xx</sub> + M<sub>x</sub>I<sub>xy</sub>)X/D - (M<sub>x</sub>I<sub>yy</sub> + M<sub>y</sub>I<sub>xy</sub>)Y/D + N/A

N = axial force, positive in tension

M<sub>x</sub> = moment about the X axis. When I<sub>xy</sub> = 0, positive values cause tension at the bottom (-Y)

M<sub>y</sub> = moment about the Y axis. When I<sub>xy</sub> = 0, positive values cause tension on the right (+X)

This is the equation in "Biaxial Stresses" in the PGSuper Technical Guide, with the axial force called N instead of P because P is the prestress force below.

## Stress Coefficients
`GetStressCoefficients` provides the coefficients for these equations. Before modular ratio adjustments for deck stresses, they are

`Ca = 1/A`

`Cbx = (Ixy*X - Iyy*Y)/D` (stress due to a unit M<sub>x</sub>)

`Cby = (Ixx*X - Ixy*Y)/D` (stress due to a unit M<sub>y</sub>)

f = N(Ca) + M<sub>x</sub>(Cbx) + M<sub>y</sub>(Cby)

The coefficients have signs. For uniaxial bending, Cbx = 1/S, so it is negative at the top of the girder and positive at the bottom, and Cby = 0. Which stress point the coefficients are for is described in "Stresses" in @ref biaxial_bending.

## Stress due to Prestressing
Prestress force, P, is positive, but it compresses the concrete. A prestress force located at (X<sub>p</sub>, Y<sub>p</sub>) in Centroidal coordinates causes

N = -P

M<sub>x</sub> = P(Y<sub>p</sub>)

M<sub>y</sub> = -P(X<sub>p</sub>)

A force to the left of the centroid has a negative X<sub>p</sub>, so M<sub>y</sub> is positive. When I<sub>xy</sub> = 0, this increases compression on the left side of the section and reduces it on the right side. Substituting the eccentricities, X<sub>p</sub> = `ecc.X()` and Y<sub>p</sub> = -`ecc.Y()`, gives

M<sub>x</sub> = -P(`ecc.Y()`)

M<sub>y</sub> = -P(`ecc.X()`)

Both are negative because positive `ecc.Y()` is in the -Y direction and positive M<sub>x</sub> causes tension at -Y, and positive `ecc.X()` is in the +X direction and positive M<sub>y</sub> causes tension at +X. The stress due to strands or tendons is

`f = -P*(Ca + ecc.Y()*Cbx + ecc.X()*Cby)`

This is what `CGirderModelManager::GetStress` computes. For uniaxial bending, with e = `ecc.Y()`, this is

f = -P/A - Pe/S

S is negative at the top, so when e is positive the Pe term causes tension on the top and compression on the bottom.

# Girder Orientation
Girder orientation (`IGirder::GetOrientation`) is the slope of the girder cross section. It is 0 when the girder is plumb. `CBridgeGeometryModelBuilder::ComputeGirderOrientation` computes it from elevations at the left and right sides of the girder

orientation = (right elevation - left elevation)/(distance between left and right)

Positive values mean the right side is higher than the left side, looking ahead on station. This is a counterclockwise rotation.

When the orientation is positive, the component of gravity along the X axis of the girder is to the left (-X).
