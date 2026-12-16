Biaxial Bending {#biaxial_bending}
============================================

# Introduction
Girders with asymmetric sections or asymmetric prestressing bend about both axes of the section until they are erected. This document describes when bending is biaxial and how PGSuper computes biaxial stresses and lateral deflections. The coordinate systems are described in @ref coordinate_systems, and the signs of eccentricity, stress, moment and deflection are described in @ref sign_conventions.

# When Bending is Biaxial
`HasBiaxialBending()` is true when `HasAsymmetricGirders()` or `HasAsymmetricPrestressing()` is true. `HasAsymmetricGirders()` is only true for girder sections that implement `IAsymmetricSection`.

Bending is biaxial only until the segment is erected. After the segment is erected, bending is uniaxial. I<sub>xy</sub> is taken as 0 and the coefficient for M<sub>y</sub>, Cby, is 0.

## Ignoring Biaxial Bending
`CBridgeAgentImp::IsBiaxialBendingIgnored()` turns off biaxial bending. When it is true, `HasAsymmetricGirders()` and `HasAsymmetricPrestressing()` return false, so `HasBiaxialBending()` is false and everything is uniaxial:
- strand `ecc.X()` is 0, so there is no M<sub>y</sub> due to prestressing (stresses, cracking moment, losses and lateral deflection),
- debonded strands don't have a lateral eccentricity,
- there is one stress point at the top and bottom of the girder, and I<sub>xy</sub> isn't used.

It is true when either of these is true:
- the girder section implements `IAsymmetricSection` and `IAsymmetricSection::IgnoreBiaxialBending` returns TRUE. No section in WBFL does at present.
- the "super secret" registry setting `IgnoreBiaxialBending` in the `Settings` section of the PGSuper registry key (`HKEY_CURRENT_USER\Software\Washington State Department of Transportation\PGSuper\Settings`) is `Yes`. A value of `No` overrides the girder section and forces biaxial bending. Any other value, or no value, leaves the choice to the girder section.

The registry setting is for developers, to compare uniaxial and biaxial results. It isn't in the user interface or the project criteria, and it applies to every project opened on the computer. Results don't record it, so don't leave it set when running the regression tests. It is read once and cached until the bridge model is rebuilt, so change it before opening a project.

# Stress Points
Section stress points (`ISectionProperties::GetStressPoints`) are in Centroidal coordinates. Before the segment is erected, when `HasAsymmetricGirders()` or `HasAsymmetricPrestressing()` is true, the girder stress points are at the corners of the section. Sections that implement `IAsymmetricSection` provide them. Other sections are taken to be symmetric, and the stress points are at X = -W/2 and X = W/2 at the top and bottom of the girder, where W is the top or bottom width. Otherwise there is one stress point on the Y axis.

# Lateral Eccentricity
Strand `ecc.X()` is computed only when `HasAsymmetricGirders()` or `HasAsymmetricPrestressing()` is true. Otherwise it is 0. It is converted from Girder Section coordinates the same way as tendon `ecc.X()`

`ecc.X() = cg.X() + GetGirderSectionOriginOffset()`

`cg.X()` is the strand CG from `GetStrandCG`, in Girder Section coordinates. Before the deck is composite, this is the same as "Converting from Girder Section Coordinates" in @ref coordinate_systems.

Tendon `ecc.X()` is converted from the duct location in Girder Section coordinates, X<sub>gs</sub>, with `GetGirderSectionOriginOffset`. The offset is the X coordinate of the center of the bounding box of the girder (without the deck) minus the X coordinate of the centroid of the section in that interval, both in Bridge Section coordinates, so it is correct for composite sections.

The WBFL LRFD loss classes (`Losses`, `ElasticShortening` and derived classes) use the same strand eccentricity. `PsLossEngineer::GetLossParameters` passes `GetEccentricity` to them unchanged.

# Stresses
The biaxial stress equation and its coefficients are described in "Biaxial Stress" in @ref sign_conventions.

`GetStressCoefficients` provides the coefficients at the controlling stress point. Before erection, the controlling stress point is the one with the most extreme Cbx, so it is chosen by vertical bending alone. The stress at another corner can be more extreme, because of M<sub>y</sub> due to prestressing and because the corners don't have the same Cbx when I<sub>xy</sub> ≠ 0. An overload of `GetStressCoefficients` takes the index of a stress point (from `GetStressPoints`) and returns the coefficients at that point. `IPretensionStresses::GetStressAtPoint` uses it to compute the stress due to prestressing at that point.

## Stress Checks
The stress checks before erection (`pgsDesigner2::CheckSegmentStresses` and `CheckSegmentStressesAtRelease`) compute the total stress at each stress point of the top and bottom of the girder and use the most extreme one: the most compressive for compression checks and the most tensile for tension checks (`pgsDesigner2::GetStressPointStresses`). The stress due to external loads is only computed at the controlling stress point. Before erection, external loads only cause M<sub>x</sub>, so the stress at another point is the stress at the controlling point times the ratio of their Cbx values. The stress check artifact records the stress point where the demand occurs, and the Test Agent reports it as ID 122060.

The tension checks with reinforcement (`pgsDesigner2::SetAlternativeTensileStressPoints`) use the stresses at the left-most and right-most stress points of the top and bottom of the girder.

The controlling stress point is still used, with the same stress across the width of the girder,
- with time-step analysis, which doesn't model biaxial bending,
- when there is post-tensioning,
- at the erection interval of tilted girders, because the stresses due to external loads include the lateral stresses due to tilt.

# Lateral Deflection
The signs of lateral deflection, and the relationship between direct and indirect deflections, are described in "Lateral Deflection" in @ref sign_conventions. See "Lateral Deflections" in the PGSuper Technical Guide for more information.

## Lateral Deflection due to Strands
Deflections are computed with a plane frame model. The equivalent M<sub>y</sub> loads (`EquivPretensionLoad::My`, see "Equivalent Prestress Loads" in @ref sign_conventions) are applied to the model in the same way as the M<sub>x</sub> loads.

The model uses the vertical bending stiffness, E D/I<sub>yy</sub>. The lateral bending stiffness is E D/I<sub>xx</sub>, so the deflection from the M<sub>y</sub> loads is multiplied by I<sub>xx</sub>/I<sub>yy</sub> to get the direct lateral deflection.

## Lateral Deflection due to Tendons
The equivalent loads for segment tendons don't include M<sub>y</sub>, so there is no direct lateral deflection due to tendons. Spliced girder sections (I, NU, and U girders) are symmetric, so a tendon in a single web is on the centerline, and the tendons in the two webs of a U girder have equal and opposite lateral eccentricity. Girder tendons are stressed after erection, when bending is uniaxial.

## Lateral Deflection due to Girder Orientation
Lateral deflection due to girder orientation occurs at erection. For small angles, using the downward (negative) deflection dy due to girder self-weight

dx = (orientation)(I<sub>xx</sub>/I<sub>yy</sub>)dy

This equation is for I<sub>xy</sub> = 0, with dy based on the same modulus of elasticity and supports as dx. If dy is based on a different modulus, it must be adjusted.

## Changing Support Locations
When the support locations change, lateral deflections are adjusted so they are zero at the new supports. For supports at X<sub>1</sub> and X<sub>2</sub> in Segment Coordinates, with deflections D<sub>1</sub> and D<sub>2</sub>, the amount to subtract at X<sub>s</sub> is

D<sub>1</sub> + (D<sub>2</sub> - D<sub>1</sub>)(X<sub>s</sub> - X<sub>1</sub>)/(X<sub>2</sub> - X<sub>1</sub>)

X<sub>s</sub> is measured from the start of the segment, so X<sub>1</sub> must be subtracted from it.
