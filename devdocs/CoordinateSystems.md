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

Section stress points (`ISectionProperties::GetStressPoints`) are in Centroidal coordinates.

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
Eccentricity is **not** a Centroidal coordinate. The vertical eccentricity has the opposite sign of Y. The sign of the lateral eccentricity isn't the same for strands and tendons.

| Value | Source | Positive values mean | Relationship to Centroidal coordinates |
|---|---|---|---|
| Strand `ecc.Y()` | `GetEccentricity` | strands are below the centroid | `ecc.Y() = -Y` |
| Strand `ecc.X()` | `GetEccentricity` | strands are to the **left** of the centroid | `ecc.X() = -X` |
| Tendon `ecc.Y()` | `GetGirderTendonEccentricity`, `GetSegmentTendonEccentricity` | tendon is below the centroid | `ecc.Y() = -Y` |
| Tendon `ecc.X()` | `GetGirderTendonEccentricity`, `GetSegmentTendonEccentricity` | tendon is to the **right** | `ecc.X() = Xgs` (see below) |

Strand `ecc.X()` is computed only when `HasAsymmetricGirders()` is true. Otherwise it is 0. From the conversion above

`ecc.X() = -((Xleft + Xright)/2 - Xleft + cg.X())`

`cg.X()` is the strand CG from `GetStrandCG`, in Girder Section coordinates.

Tendon `ecc.X()` is the X coordinate of the duct in Girder Section coordinates. It isn't adjusted for the location of the centroid, so it is the lateral distance from the centroid only when X<sub>left</sub> = X<sub>right</sub>.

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

### Stress due to Prestressing
A prestress force P (positive value) located at (X<sub>p</sub>, Y<sub>p</sub>) in Centroidal coordinates causes

N = -P

M<sub>x</sub> = P(Y<sub>p</sub>)

M<sub>y</sub> = -P(X<sub>p</sub>)

A force to the left of the centroid has a negative X<sub>p</sub>, so M<sub>y</sub> is positive. When I<sub>xy</sub> = 0, this increases compression on the left side of the section and reduces it on the right side. Substituting the strand eccentricities, X<sub>p</sub> = -`ecc.X()` and Y<sub>p</sub> = -`ecc.Y()`, gives

M<sub>x</sub> = -P(`ecc.Y()`)

M<sub>y</sub> = **+**P(`ecc.X()`)

The signs are different because positive `ecc.Y()` is in the -Y direction and positive `ecc.X()` is in the -X direction, but positive M<sub>x</sub> causes tension at -Y and positive M<sub>y</sub> causes tension at +X. The stress due to strands is

`f = -P*(Ca + ecc.Y()*Cbx - ecc.X()*Cby)`

If the lateral eccentricity is positive to the right (e<sub>x</sub> = X<sub>p</sub>), then M<sub>y</sub> = -P(e<sub>x</sub>) and the stress is

`f = -P*(Ca + ecc.Y()*Cbx + ex*Cby)`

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
| `EquivPretensionLoad::My` | `P*ecc.X()` | `-P*ecc.X()` |

A positive `ecc.Y()` (strands below the centroid) causes upward deflection (+Y). In the same way, a positive `ecc.X()` (strands to the **left** of the centroid) causes deflection to the right (+X). The signs of these loads are correct for strand eccentricity that is positive to the left. The M<sub>x</sub> values in the table don't include the other equivalent loads for harped strands and precamber.

`EquivPretensionLoad::Mx` and `EquivPretensionLoad::My` are moments applied to the plane frame model. Their signs aren't the signs of M<sub>x</sub> and M<sub>y</sub> in the biaxial stress equation.

The model uses the vertical bending stiffness, E D/I<sub>yy</sub>. The lateral bending stiffness is E D/I<sub>xx</sub>, so the deflection from the M<sub>y</sub> loads is multiplied by I<sub>xx</sub>/I<sub>yy</sub> to get the direct lateral deflection.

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

### Eccentricity and Stress

- `CGirderModelManager::GetStress` computes `f = -P*(Ca + ecc.Y()*Cbx + ecc.X()*Cby)` for both strands and tendons. This is correct when the lateral eccentricity is positive to the right (tendons), but the sign of the lateral term is wrong when it is positive to the left (strands).
- `pgsStrandDesignTool::DebondLevel::ComputeReliefStress` has the same error for strands. It uses `My = -P*eccX`, where `eccX` is positive to the left.
- `WBFL::Stability::StabilityEngineer` computes `exps = Xleft - Xps`, which is positive to the left, and then uses `Myps = -Fpe*exps`. This should be `Myps = Fpe*exps`.
- When tendons are added to lifting and hauling stability problems, `Xps = Xleft - ecc.X()` is used. This is correct for strands. Tendon `ecc.X()` is positive to the right, so it puts tendons on the wrong side of the centroid.
- Tendon `ecc.X()` is described in the code as being relative to the centroid, but it isn't adjusted from Girder Section coordinates to Centroidal coordinates.
- `CBridgeAgentImp::GetEccentricity` only computes strand `ecc.X()` when `HasAsymmetricGirders()` is true, which requires I<sub>xy</sub> ≠ 0 for the first girder. When the section is symmetric and the strands aren't centered (`HasAsymmetricPrestressing()` is true), `ecc.X()` is 0, so the lateral moment, the stresses due to it, and the lateral deflection due to strands are not computed. The reports and graphs still switch to their asymmetric layouts in this case, using `HasAsymmetricGirders() || HasAsymmetricPrestressing()`. It hasn't been decided whether a symmetric section with strands that aren't centered should have biaxial results.
- The equivalent loads for debonded strands in `CAnalysisAgentImp::GetEquivPretensionLoads` compute their own lateral eccentricity, `ecc_x_start` and `ecc_x_end`, from the strand CG without checking `HasAsymmetricGirders()`. This isn't consistent with `GetEccentricity`. For a symmetric section with debonded strands that aren't centered, the debonding My loads are applied even though the My loads for the bonded strands are 0.

### Prestress Losses
`CPsLossEngineer` passes the strand eccentricities, with `ecc.X()` positive to the left, to the WBFL LRFD loss classes. These classes don't use the lateral eccentricity consistently. Some of these errors are wrong under any sign convention. They only change results when `ecc.X()` isn't zero, which only happens for asymmetric girders. Time-step losses only use the vertical strand position and aren't affected.

- `ElasticShortening::Update` evaluates fcgp at X = -`ecc.X()`, which is correct for strands, but uses `My = m_P*epsx`, where `m_P` is negative. For strands this should be `My = -m_P*epsx`. With I<sub>xy</sub> = 0, the lateral term is -P(e<sub>x</sub><sup>2</sup>)/I<sub>yy</sub>, which always adds compression. With the wrong sign, it reduces fcgp instead.
- `ApproximateLosses::UpdateLongTermLosses`, `ApproximateLosses2005::UpdateLongTermLosses`, and `RefinedLosses::UpdateLongTermLosses` compute the non-composite part of Δf<sub>cd</sub> with `Madlg*Ixx*ecc.X()/D`. This uses the dead load moment as if it were M<sub>y</sub>. The dead load moment is M<sub>x</sub>, so the lateral term should be `-Madlg*Ixy*ecc.X()/D` for strand eccentricity that is positive to the left.
- `RefinedLosses2005::UpdateLongTermLosses` computes the same term with `Madlg*Ixy*ecc.X()/D`. The form is correct, but the sign is only correct when the eccentricity is positive to the right.
- `RefinedLosses2005::UpdateLongTermLosses` (Δf<sub>cd</sub> due to long-term losses), `Losses::UpdatePostTensionLosses`, and `Losses::UpdateTemporaryStrandRemovalEffect` evaluate the stress at X = -`ecc.X()`, which is correct for strands, but set `my = 0`. The lateral moment due to the prestress force is left out.
- `RefinedLosses2005::UpdateLongTermLosses` (K<sub>id</sub>), `RefinedLosses2005::UpdateHaulingLosses` (K<sub>ih</sub>), and `PCIUHPCLosses::UpdateAutogenousShrinkageLoss` compute `DE = (e.Y()*Iyy + e.X()*Ixy)*m.Y() - (e.X()*Ixx + e.Y()*Ixy)*m.X()`. This should be the biaxial form of e<sup>2</sup>/r<sup>2</sup> in 1 + A e<sup>2</sup>/I. With I<sub>xy</sub> = 0, it gives DE/D = e<sub>y</sub>m<sub>y</sub>/I<sub>xx</sub> - e<sub>x</sub>m<sub>x</sub>/I<sub>yy</sub>. The lateral term should be added, not subtracted. This is wrong under either sign convention, because both points use the same convention.

### Orientation and Lateral Deflection
- Two of the `CAnalysisAgentImp::GetXDeflection` methods, for product forces and for load combinations, have the wrong sign for the lateral deflection due to girder orientation. They multiply the vertical deflection by a factor based on `-girder_orientation`, so a girder with positive orientation deflects to the right instead of the left. The minus sign should be removed. The method for limit states uses these results.
- Those two methods also have different factors. The one for product forces includes `Eci/Ec` and the one for load combinations doesn't. It hasn't been determined if this is an error, because they don't get the vertical deflection in the same way.
- `CSegmentModelManager::GetPretensionXDeflection` doesn't subtract the location of the first support when it adjusts for new support locations. It uses `LinInterp(poi.GetDistFromStart(), Y1, Y2, X2 - X1)`, but the first parameter should be `poi.GetDistFromStart() - X1`. All of the adjusted deflections are off by `-X1*(Y2 - Y1)/(X2 - X1)`. There isn't an error when the deflections at the supports are equal.
- The equivalent loads for segment tendons don't include `My`, so the direct lateral deflection due to tendons that are laterally eccentric isn't computed. It hasn't been determined if this is intentional.
- The Test Agent doesn't report lateral deflections, so the regression tests can't directly detect errors in them.

### Before Changing a Sign
Strand stresses and strand deflections don't agree with each other. The equivalent loads used for deflections have the correct sign for strand `ecc.X()`, but the stress calculation doesn't.

- Don't change the sign in `CGirderModelManager::GetStress` without also changing the tendon eccentricity. Both strands and tendons use this function, so changing only the stress equation corrects strands and breaks tendons.
- If strand `ecc.X()` is changed to be positive to the right, change the equivalent `My` loads from `P*ecc.X()` to `-P*ecc.X()` at the start of the strand force, and from `-P*ecc.X()` to `P*ecc.X()` at the end. This applies to straight, harped, temporary, and debonded strands. `GetEquivPretensionLoads` computes the eccentricity of debonded strands separately, so change that calculation too. If only the sign convention changes, the strand deflections must not change.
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
