Coordinate Systems {#coordinate_systems}
============================================

# Introduction
This document describes the various coordinate systems used by the PGSuper/PGSplice software. The sign conventions for loads, analysis results, and stresses are described in @ref sign_conventions.

# General Directions
PGSuper™ uses two "general directions"; Left/Right and Start/End.

Left and Right refer to the left and right hand side of something, looking head on station. Examples are left traffic barrier, right curb line, end right offset.

Start/End refers to the start or end of something looking at the bridge, girder, or other element in elevation. The start end of an element is nearest the first pier and end end is nearest the last pier. Examples are start of bridge, start of girder, and end of segment.

# General Bridge Layout
![General Bridge Layout](CoordSys_BridgeLayout.png){html: width=800}

The general bridge layout is made up of the following components

Bridge = the entire bridge

Spans = the units of the bridge between the permanent piers

Group = a collection of girders with the same arrangement of segments, temporary supports, and permanent supports. All of the girders in a group start and end at the same piers. A group can be made up of one or more spans. There are two groups in the figure above. Group one has 6 girders, starts and Abutment 1 and ends at Pier 3. Group 2 has 4 girders, starts at Pier 3 and ends at Pier 4. Another way to think of a group is a group of segments that are post-tensioned together to make a girder. Post-tensioning and precast-segments never cross a group boundary.

Girder = a collection of segments

Segment = a precast element

# Global Coordinates
The global coordinate system defines points in a 3D global space

Xg = Positive values are East

Yg = Positive values are North

Zg = Elevation

![](CoordSys_GlobalCoordinates.png)

# Local Coordinates
The local coordinate system defines points in a 3D global space. The origin of the local coordinate system is at the intersection of the alignment and the pierline of the first pier. The direction of the local and global coordinates are aligned (there only translation, no rotation).

# Route Coordinates
Route coordinates are measured along the curvilinear path that represents the roadway alignment that is known as the Profile Grade Line.

Station = distance along path from starting point

Offset = distance from the path, measured normal to the path. Positive values are to the right, looking ahead on station

Elevation = elevation

![](CoordSys_RouteCoordinates.png)

# Bridge Line Coordinates
Bridge Line coordinates are measured along the curvilinear path that represents the Bridge Line. The Bridge Line is a path that is parallel to and the alignment and offset from the alignment by an arbitrary distance.

X<sub>b</sub> = distance along bridge line

X<sub>b</sub> = 0 at the intersection of the reference line of the first pier and the bridge line.

Offset = distance from the bridge line, measured normal to the path. Positive values are to the right, looking ahead on station

![](CoordSys_BridgeLineCoordinates.png)

# Bridge Section Coordinates
Bridge Section Coordinates are a planar coordinate system located at each cross sectional cut of the bridge. Cross section cuts are taken normal to the alignment. The origin of the X axis is at the roadway alignment. The origin of the Y axis is at an elevation of 0. Girder, deck, and traffic barriers cross sections are located in Bridge Section Coordinates.

Xb = normal distance from the alignment (same as Offset in the Route Coordinate System)

Yb = elevation (same as Elevation in the Route Coordinate System)

![](CoordSys_BridgeSectionCoordinates.png)

# Girder Section Coordinate System
Girder Section Coordinates are a planar coordinate system that lays in the same plan as the Bridge Cross Section coordinates. The origin of the coordinate system is the top center of the rectangle that surrounds the girder cross section. Each girder has its own Girder Section coordinates. Strands, tendons and rebar are defined in Girder Section coordinates.

![](CoordSys_GirderSectionCoordinates.png)

X = 0 at the center of the bounding box. Positive values are to the right, looking ahead on station

Y = 0 at the top of the bounding box. Positive values are up, so points in the girder have negative Y values

The origin is at the center of the bounding box. This isn't always the centerline of the web. When the left and right overhangs of the top flange aren't equal and the top flange is the widest part of the girder, the X coordinate of the centerline of the web is

X<sub>web</sub> = (W<sub>left</sub> - W<sub>right</sub>)/2

W<sub>left</sub> and W<sub>right</sub> are measured from the centerline of the web to the left and right edges of the top flange. When the left side is wider, the web is to the right of the origin. Strand grids are defined relative to the centerline of the web. For sections that support asymmetry (`IAsymmetricSection`), `CStrandGridModel::OnInitialize` shifts the strand grids by this amount so the strand positions are in Girder Section coordinates. If the bottom flange is wider than the top flange, it uses the left and right widths of the bottom flange instead. `GetStrandCG` returns the CG of the strands in these coordinates.

# Centroidal/Stress Point Coordinate System
Centroidal coordinates (also known as stress point coordinates) are a planar coordinate system that lays in plane of the girder cross section. The origin of the coordinate system is the centroid of the girder cross section. Each girder has its own Centroidal coordinates.

![](CoordSys_CentroidalCoordinates.png)

X = 0 at the centroid. Positive values are to the right, looking ahead on station

Y = 0 at the centroid. Positive values are up

Section stress points (`ISectionProperties::GetStressPoints`) are in Centroidal coordinates. Before the segment is erected, when `HasAsymmetricGirders()` or `HasAsymmetricPrestressing()` is true, the girder stress points are at the corners of the section. Sections that implement `IAsymmetricSection` provide them. Other sections are taken to be symmetric, and the stress points are at X = -W/2 and X = W/2 at the top and bottom of the girder, where W is the top or bottom width. Otherwise there is one stress point on the Y axis.

## Distances to the Edges of the Section
X<sub>left</sub> and X<sub>right</sub> (`GetXleft`, `GetXright`) are distances, not coordinates. For a section with its centroid at x<sub>cg</sub>, and left and right edges at x<sub>min</sub> and x<sub>max</sub>

X<sub>left</sub> = x<sub>cg</sub> - x<sub>min</sub>

X<sub>right</sub> = x<sub>max</sub> - x<sub>cg</sub>

Both are positive when the centroid is between the edges. In Centroidal coordinates, the left edge is at X = -X<sub>left</sub> and the right edge is at X = +X<sub>right</sub>. The width of the section is X<sub>left</sub> + X<sub>right</sub>.

## Converting from Girder Section Coordinates
The origin of Girder Section coordinates is at the center of the bounding box. This is (X<sub>left</sub> + X<sub>right</sub>)/2 from the left edge, and the centroid is X<sub>left</sub> from the left edge. For a point at X<sub>gs</sub> in Girder Section coordinates, the Centroidal coordinate is

X = (X<sub>left</sub> + X<sub>right</sub>)/2 - X<sub>left</sub> + X<sub>gs</sub> = (X<sub>right</sub> - X<sub>left</sub>)/2 + X<sub>gs</sub>

The two X coordinates are the same only when X<sub>left</sub> = X<sub>right</sub>. This conversion uses the bounding box of the girder. X<sub>left</sub>, X<sub>right</sub>, and X<sub>gs</sub> must be for the same section.

## Eccentricity
Eccentricity is **not** a Centroidal coordinate. The vertical eccentricity has the opposite sign of Y. The lateral eccentricity is positive to the right for both strands and tendons.

| Value | Source | Positive values mean | Relationship to Centroidal coordinates |
|---|---|---|---|
| Strand `ecc.Y()` | `GetEccentricity` | strands are below the centroid | `ecc.Y() = -Y` |
| Strand `ecc.X()` | `GetEccentricity` | strands are to the right of the centroid | `ecc.X() = X` |
| Strand `ecc.X()`, `ecc.Y()` | WBFL LRFD loss classes (`Losses`, `ElasticShortening` and derived classes) | same as `GetEccentricity` | `PsLossEngineer::GetLossParameters` passes `GetEccentricity` unchanged |
| Tendon `ecc.Y()` | `GetGirderTendonEccentricity`, `GetSegmentTendonEccentricity` | tendon is below the centroid | `ecc.Y() = -Y` |
| Tendon `ecc.X()` | `GetGirderTendonEccentricity`, `GetSegmentTendonEccentricity` | tendon is to the right of the centroid | `ecc.X() = X` |

Strand `ecc.X()` was positive to the left before December 2026. Before then, the strand stresses used it as if it were positive to the right, so the lateral term of the strand stresses had the wrong sign for asymmetric girders.

The WBFL LRFD loss classes also used strand `ecc.X()` positive to the left before December 2026, and their lateral terms had sign errors: the lateral moment of the prestress force had the wrong sign or was left out, the dead load moment was used as M<sub>y</sub>, and the lateral term of 1 + Ae<sup>2</sup>/I was subtracted. These only changed losses for asymmetric girders.

Strand `ecc.X()` is computed only when `HasAsymmetricGirders()` or `HasAsymmetricPrestressing()` is true. Otherwise it is 0. `HasAsymmetricGirders()` is only true for girder sections that implement `IAsymmetricSection`. It is converted from Girder Section coordinates the same way as tendon `ecc.X()` (see below)

`ecc.X() = cg.X() + GetGirderSectionOriginOffset()`

`cg.X()` is the strand CG from `GetStrandCG`, in Girder Section coordinates. Before the deck is composite, this is the same as the conversion above.

Tendon `ecc.X()` is converted from the duct location in Girder Section coordinates, X<sub>gs</sub>, with `GetGirderSectionOriginOffset`. The offset is the X coordinate of the center of the bounding box of the girder (without the deck) minus the X coordinate of the centroid of the section in that interval, both in Bridge Section coordinates, so it is correct for composite sections.

## Biaxial Stress
Biaxial stresses are computed in Centroidal coordinates. Tension is positive.

D = I<sub>xx</sub>I<sub>yy</sub> - I<sub>xy</sub><sup>2</sup>

f(X,Y) = (M<sub>y</sub>I<sub>xx</sub> + M<sub>x</sub>I<sub>xy</sub>)X/D - (M<sub>x</sub>I<sub>yy</sub> + M<sub>y</sub>I<sub>xy</sub>)Y/D + N/A

N = axial force, positive in tension

M<sub>x</sub> = moment about the X axis. When I<sub>xy</sub> = 0, positive values cause tension at the bottom (-Y)

M<sub>y</sub> = moment about the Y axis. When I<sub>xy</sub> = 0, positive values cause tension on the right (+X)

This is the equation in "Biaxial Stresses" in the PGSuper Technical Guide, with the axial force called N instead of P because P is the prestress force below.

`GetStressCoefficients` provides the coefficients for this equation at the controlling stress point. Before modular ratio adjustments for deck stresses, they are

`Ca = 1/A`

`Cbx = (Ixy*X - Iyy*Y)/D` (stress due to a unit M<sub>x</sub>)

`Cby = (Ixx*X - Ixy*Y)/D` (stress due to a unit M<sub>y</sub>)

f = N(Ca) + M<sub>x</sub>(Cbx) + M<sub>y</sub>(Cby)

After the segment is erected, bending is uniaxial. I<sub>xy</sub> is taken as 0 and Cby = 0.

Before erection, the controlling stress point is the one with the most extreme Cbx, so it is chosen by vertical bending alone. The stress at another corner can be more extreme, because of M<sub>y</sub> due to prestressing and because the corners don't have the same Cbx when I<sub>xy</sub> ≠ 0. An overload of `GetStressCoefficients` takes the index of a stress point (from `GetStressPoints`) and returns the coefficients at that point. `IPretensionStresses::GetStressAtPoint` uses it to compute the stress due to prestressing at that point.

The stress checks before erection (`pgsDesigner2::CheckSegmentStresses` and `CheckSegmentStressesAtRelease`) compute the total stress at each stress point of the top and bottom of the girder and use the most extreme one: the most compressive for compression checks and the most tensile for tension checks (`pgsDesigner2::GetStressPointStresses`). The stress due to external loads is only computed at the controlling stress point. Before erection, external loads only cause M<sub>x</sub>, so the stress at another point is the stress at the controlling point times the ratio of their Cbx values. The stress check artifact records the stress point where the demand occurs, and the Test Agent reports it as ID 122060. The tension checks with reinforcement (`pgsDesigner2::SetAlternativeTensileStressPoints`) use the stresses at the left-most and right-most stress points of the top and bottom of the girder. The controlling stress point is still used, with the same stress across the width of the girder,
- with time-step analysis, which doesn't model biaxial bending,
- when there is post-tensioning,
- at the erection interval of tilted girders, because the stresses due to external loads include the lateral stresses due to tilt.

### Ignoring Biaxial Bending
`CBridgeAgentImp::IsBiaxialBendingIgnored()` turns off biaxial bending. When it is true, `HasAsymmetricGirders()` and `HasAsymmetricPrestressing()` return false, so `HasBiaxialBending()` is false and everything is uniaxial:
- strand `ecc.X()` is 0, so there is no M<sub>y</sub> due to prestressing (stresses, cracking moment, losses and lateral deflection),
- debonded strands don't have a lateral eccentricity,
- there is one stress point at the top and bottom of the girder, and I<sub>xy</sub> isn't used.

It is true when either of these is true:
- the girder section implements `IAsymmetricSection` and `IAsymmetricSection::IgnoreBiaxialBending` returns TRUE. No section in WBFL does at present.
- the "super secret" registry setting `IgnoreBiaxialBending` in the `Settings` section of the PGSuper registry key (`HKEY_CURRENT_USER\Software\Washington State Department of Transportation\PGSuper\Settings`) is `Yes`. A value of `No` overrides the girder section and forces biaxial bending. Any other value, or no value, leaves the choice to the girder section.

The registry setting is for developers, to compare uniaxial and biaxial results. It isn't in the user interface or the project criteria, and it applies to every project opened on the computer. Results don't record it, so don't leave it set when running the regression tests.

### Stress due to Prestressing
A prestress force P (positive value) located at (X<sub>p</sub>, Y<sub>p</sub>) in Centroidal coordinates causes

N = -P

M<sub>x</sub> = P(Y<sub>p</sub>)

M<sub>y</sub> = -P(X<sub>p</sub>)

A force to the left of the centroid has a negative X<sub>p</sub>, so M<sub>y</sub> is positive. When I<sub>xy</sub> = 0, this increases compression on the left side of the section and reduces it on the right side. Substituting the eccentricities, X<sub>p</sub> = `ecc.X()` and Y<sub>p</sub> = -`ecc.Y()`, gives

M<sub>x</sub> = -P(`ecc.Y()`)

M<sub>y</sub> = -P(`ecc.X()`)

Both are negative because positive `ecc.Y()` is in the -Y direction and positive M<sub>x</sub> causes tension at -Y, and positive `ecc.X()` is in the +X direction and positive M<sub>y</sub> causes tension at +X. The stress due to strands or tendons is

`f = -P*(Ca + ecc.Y()*Cbx + ecc.X()*Cby)`

This is what `CGirderModelManager::GetStress` computes.

## Girder Orientation
Girder orientation (`IGirder::GetOrientation`) is the slope of the girder cross section. It is 0 when the girder is plumb. `CBridgeGeometryModelBuilder::ComputeGirderOrientation` computes it from elevations at the left and right sides of the girder

orientation = (right elevation - left elevation)/(distance between left and right)

Positive values mean the right side is higher than the left side, looking ahead on station. This is a counterclockwise rotation.

When the orientation is positive, the component of gravity along the X axis of the girder is to the left (-X).

## Lateral Deflection
Lateral deflections (`GetXDeflection` and the `Dx` values from `ICamber`) use the directions of the Centroidal X and Y axes.

dx = lateral deflection. Positive values are to the right (+X)

dy = vertical deflection. Positive values are up (+Y)

Strain due to bending is -X(dx'') - Y(dy''), where '' is the second derivative along the length of the girder. Using this with the biaxial stress equation gives

dx'' = -(M<sub>y</sub>I<sub>xx</sub> + M<sub>x</sub>I<sub>xy</sub>)/(E D)

dy'' = (M<sub>x</sub>I<sub>yy</sub> + M<sub>y</sub>I<sub>xy</sub>)/(E D)

When the section properties are constant along the girder, and the deflections are measured from the same supports, the direct and indirect deflections are related as follows

| Moment | Direct deflection | Indirect deflection |
|---|---|---|
| M<sub>x</sub> only | dy | dx = -(I<sub>xy</sub>/I<sub>yy</sub>)dy |
| M<sub>y</sub> only | dx | dy = -(I<sub>xy</sub>/I<sub>xx</sub>)dx |

See "Lateral Deflections" in the PGSuper Technical Guide for more information.

### Lateral Deflection due to Strands
Strands to the left of the centroid shorten the left side of the girder. With the girder supported at its ends, the direct deflection at mid-span is to the right (+X).

Deflections are computed with a plane frame model. The equivalent M<sub>y</sub> loads are applied to the model in the same way as the M<sub>x</sub> loads. For strands, the loads are

| Load | Start of strand force | End of strand force |
|---|---|---|
| `EquivPretensionLoad::Mx` | `P*ecc.Y()` | `-P*ecc.Y()` |
| `EquivPretensionLoad::My` | `-P*ecc.X()` | `P*ecc.X()` |

A positive `ecc.Y()` (strands below the centroid) causes upward deflection (+Y). A positive `ecc.X()` (strands to the right of the centroid) shortens the right side of the girder and causes deflection to the left (-X), so the `My` loads have the opposite sign of the `Mx` loads. The M<sub>x</sub> values in the table don't include the other equivalent loads for harped strands and precamber. `EquivPretensionLoad::ex` is the strand `ecc.X()`, so the loading details report shows M<sub>y</sub> = -(P)(e<sub>x</sub>).

`EquivPretensionLoad::Mx` and `EquivPretensionLoad::My` are moments applied to the plane frame model. Their signs aren't the signs of M<sub>x</sub> and M<sub>y</sub> in the biaxial stress equation.

The model uses the vertical bending stiffness, E D/I<sub>yy</sub>. The lateral bending stiffness is E D/I<sub>xx</sub>, so the deflection from the M<sub>y</sub> loads is multiplied by I<sub>xx</sub>/I<sub>yy</sub> to get the direct lateral deflection.

### Lateral Deflection due to Tendons
The equivalent loads for segment tendons don't include M<sub>y</sub>, so there is no direct lateral deflection due to tendons. Spliced girder sections (I, NU, and U girders) are symmetric, so a tendon in a single web is on the centerline, and the tendons in the two webs of a U girder have equal and opposite lateral eccentricity. Girder tendons are stressed after erection, when bending is uniaxial.

### Lateral Deflection due to Girder Orientation
Lateral deflection due to girder orientation occurs at erection. The lateral component of the girder self-weight is in the -X direction when the orientation is positive, so the lateral deflection is to the left (-X). For small angles, using the downward (negative) deflection dy due to girder self-weight

dx = (orientation)(I<sub>xx</sub>/I<sub>yy</sub>)dy

This equation is for I<sub>xy</sub> = 0, with dy based on the same modulus of elasticity and supports as dx. If dy is based on a different modulus, it must be adjusted.

### Changing Support Locations
When the support locations change, lateral deflections are adjusted so they are zero at the new supports. For supports at X<sub>1</sub> and X<sub>2</sub> in Segment Coordinates, with deflections D<sub>1</sub> and D<sub>2</sub>, the amount to subtract at X<sub>s</sub> is

D<sub>1</sub> + (D<sub>2</sub> - D<sub>1</sub>)(X<sub>s</sub> - X<sub>1</sub>)/(X<sub>2</sub> - X<sub>1</sub>)

X<sub>s</sub> is measured from the start of the segment, so X<sub>1</sub> must be subtracted from it.

## Known Issues
The code or its comments don't agree with the information above, or are incomplete, in the places listed below. **Remove each item from this list when it is fixed.**

### Designer
These were found when the strand stresses were corrected for asymmetric girders (Mantis 1689), using the designer log for the CrownedDeckGirderHead_ParabolicTransformed and 4B_5B20_ShearKey regression models.

- When the Service III tension check fails in `RefineDesignForAllowableStress`, the designer only tries to increase f'c. When the tension limit doesn't depend on f'c (for example, a limit of 0), no concrete strength can satisfy it and the design is aborted with `StressExceedsConcreteStrength`. Strands aren't added. In CrownedDeckGirderHead, 39 strands leave 0.05 to 0.09 ksi of bottom tension and the design is aborted.
- The Service III bottom tension computed by the designer is larger than the spec check's for the same final design, for symmetric and asymmetric girders. In 4B_5B20_ShearKey, span 1 at 32.25 ft, the designer computes 0.811 ksi for the exterior girder and 0.588 ksi for the interior girder. The spec check computes 0.657 ksi and 0.405 ksi. The designer aborts the exterior girder design, but the spec check passes it. The cause hasn't been found.

### Before Changing a Sign
Strand stresses and the equivalent loads used for strand deflections use the same sign for strand `ecc.X()`. A change to one must be made to the other.

The Test Agent reports the strand lateral eccentricity and the lateral deflections due to strands and girder orientation (IDs 56030-56034) for bridges with asymmetric girders, asymmetric prestressing, or girders that aren't plumb.

- Stability analysis of lifting uses the absolute value of the total lateral camber. The sign of the total doesn't matter, but the strand and girder self-weight deflections are added first, so the sign of each one does.
- Before changing the sign of an eccentricity, check everything that uses it, including stability analysis, equivalent prestress loads, lateral deflections, and reports. The loading details report shows the equation for the equivalent `My` load.

# Girder Path Coordinate System
The Girder Path Coordinate system is a one-dimensional piecewise linear coordinate system that follows the centerline of a girder. The origin of the coordinate system is at the intersection of the centerline of pier where the girder begins and the projected centerline of the girder.

![](CoordSys_GirderPathCoordinates.png)

NOTE: if the bearing offset at the start abutment is input as 0, then the Pier Reference Line is at the CL Bearing. The start face of the first coordinate will be at a negative position in this coordinate system.

# Segment Path Coordinate System
The Segment Path Coordinate system is a one-dimensional coordinate system measured along the centerline of a precast segment. The origin is located at the intersection of the centerline of the support at the start of the segment (this could be a pier or a temporary support) and the projected segment centerline. The coordinate system ends at the Pier/Temp Support Reference Line for the next segment.

The segment coordinate system is longer than the segment and includes the closure joint between segments.

![](CoordSys_SegmentPathCoordinates.png)

# Girder Coordinate System
The Girder Coordinate system is similar to the Girder Path Coordinate System. The origin is located at the left face of the first segment in the girder.

![](CoordSys_GirderCoordinates.png)

# Segment Coordinate System
The Segment Coordinate System is similar to the Segment Path Coordinate System. The origin is located at the left face of a segment.

This coordinate system is the same as Point Of Interest locations.

For spliced girders, points of interest are located at the centerline of closure joints at the end of a segment. The closure joint POI will have a coordinate value that is greater than the length of the segment.

![](CoordSys_SegmentCoordinates.png)

# Girder Line Coordinate System
The Girder Line Coordinate system is similar to the Girder Coordinate System. The origin is located at the left face of the first segment in the first girder the bridge. Girder Line coordinate system starts at the first segment in the first group and ends at the last segment in the last group.

![](CoordSys_GirderLineCoordinates.png)

# Span Coordinate System
The Span Coordinate system is a one-dimensional piecewise linear coordinate system measured along the centerline of the girder. The origin of the coordinate system is located at the intersection of the CL Pier and the centerline of girder for each span, except for the first span, where it begins at the CL Bearing.

![](CoordSys_SpanCoordinates.png)

# Segment Dimensions
![](CoordSys_SegmentDimensions.png)

NOTE: The layout length can be shorter than the length if the bearing offset is zero. The Pier/TS Reference Line will be located at the CL Bearing.
